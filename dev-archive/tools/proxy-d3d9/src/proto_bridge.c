/* proto_bridge.c - Prototype's end of MCP Game Bridge³ (2026-12-03, Build PC, fullauto).
 *
 * The live connector: an AI session can see the frame (`shot`), read the add-on's log (`log`), read and set what is
 * registered below, and feed keys and mouse while another window is in front (0ut-0f-f0cus, `in`). Copied in shape
 * from Hard Reset's hr_bridge.c, the first D3D9 32-bit game on the bridge.
 *
 * Two Prototype-specific points:
 *   - the game's code, input included, lives in prototypeenginef.dll; prototypef.exe is a 7 KB DRM stub. So
 *     0ut-0f-f0cus patches the ENGINE's imports, not the exe's (OOFF_MODULE).
 *   - Present and Reset are reached by device vtable patch, the same way camhunt.c reaches
 *     SetVertexShaderConstantF (the device is not wrapped; wrap_d3d9.c says why).
 *
 * Always on in this dev build; the pipe is mcp-game-bridge-<pid>. */
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "proto_bridge.h"
#include "headpose.h"
#include "firstperson.h"
#include "fp_anchor.h"
#include "hands.h"
#include "hands_ik.h"
#include "bridge.h"
#include "bridge_d3d9.h"
#include "xr_picture.h"
#include "ooff.h"
#include "ooff_cmd.h"
#include "xr_pad.h"

void log_msg(const char *fmt, ...);     /* proxy.c */

/* ---- Settings ------------------------------------------------------------------------------------------------- */
#define HOST_NAME        "prototype-vr"
#define HOST_VERSION     "proxy-d3d9"
#define OOFF_MODULE      "prototypeenginef.dll"   /* whose imports 0ut-0f-f0cus patches: the game's input lives here */
#define IDX_DEV_RESET    16
#define IDX_DEV_PRESENT  17

typedef HRESULT (STDMETHODCALLTYPE *PresentFn)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
typedef HRESULT (STDMETHODCALLTYPE *ResetFn)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);
typedef char present_slot_check[(offsetof(struct IDirect3DDevice9Vtbl, Present) == IDX_DEV_PRESENT * sizeof(void *)) ? 1 : -1];
typedef char reset_slot_check[(offsetof(struct IDirect3DDevice9Vtbl, Reset) == IDX_DEV_RESET * sizeof(void *)) ? 1 : -1];

static PresentFn g_real_present;
static ResetFn   g_real_reset;

static int       g_ooff;

/* ---- what Prototype answers ----------------------------------------------------------------------------------- */
static void get_camera(char *out, size_t room, void *ctx) {
    (void)ctx;
    float c[16];
    if (!headpose_scene_camera(c)) { _snprintf(out, room, "none"); return; }
    /* row-vector camera->world: rows 0-2 = right, up, forward; row 3 = position */
    _snprintf(out, room, "pos %.3f %.3f %.3f fwd %.3f %.3f %.3f up %.3f %.3f %.3f", c[12], c[13], c[14], c[8], c[9], c[10],
              c[4], c[5], c[6]);
}
static void get_head(char *out, size_t room, void *ctx) { (void)ctx; headpose_describe(out, room); }
static void get_alex(char *out, size_t room, void *ctx) {
    (void)ctx;
    void *go = fp_player_object();
    const float *T = go ? fp_object_transform(go) : NULL;
    if (!T) { _snprintf(out, room, "unreadable"); return; }
    float l[3] = {0}, r[3] = {0};
    int jl = fp_joint_index(go, "Eye_L"), jr = fp_joint_index(go, "Eye_R");
    int eyes = jl >= 0 && jr >= 0 && fp_joint_world(go, jl, l) && fp_joint_world(go, jr, r);
    _snprintf(out, room, "pos %.3f %.3f %.3f fwd %.3f %.3f %.3f | eyes(joints %d %d) %s %.3f %.3f %.3f", T[12], T[13], T[14],
              -T[8], -T[9], -T[10], jl, jr, eyes ? "at" : "unread", 0.5f * (l[0] + r[0]), 0.5f * (l[1] + r[1]), 0.5f * (l[2] + r[2]));
}
static void get_hands(char *out, size_t room, void *ctx) {
    (void)ctx;
    _snprintf(out, room, "on=%d | L %s %.3f %.3f %.3f | R %s %.3f %.3f %.3f | Alex skins seen %ld, arms bent %ld", g_hands_on,
              g_hands_valid[0] ? "tracked" : "-", g_hands_goal[0][0], g_hands_goal[0][1], g_hands_goal[0][2],
              g_hands_valid[1] ? "tracked" : "-", g_hands_goal[1][0], g_hands_goal[1][1], g_hands_goal[1][2],
              g_hands_alex_skins, g_hands_applied);
    size_t n = strlen(out);
    _snprintf(out + n, room - n, " | threads: camera %ld, skin %ld, skin also %ld", g_hands_cam_tid, g_hands_skin_tid,
              g_hands_skin_tid_other);
    n = strlen(out);
    _snprintf(out + n, room - n, " | skin calls %ld, alex pose %p, poses seen:", g_hands_skin_calls, hands_alex_pose());
    for (int i = 0; i < HANDS_SEEN_MAX && g_hands_seen_pose[i]; i++) {
        n = strlen(out);
        _snprintf(out + n, room - n, " %p/%ld", g_hands_seen_pose[i], g_hands_seen_joints[i]);
    }
}
static void get_sync(char *out, size_t room, void *ctx) { (void)ctx; firstperson_describe_sync(out, room); }
static void get_hands_reach(char *out, size_t room, void *ctx) {
    (void)ctx;
    HandReach r = g_hands_reach;
    g_hands_reach.n = g_hands_reach.n_short = 0; g_hands_reach.miss = g_hands_reach.left = 0.0f;
    _snprintf(out, room, "arm too short in %ld of %ld, worst %.3f m, still missing after the slide %.3f m; shoulders side %.2f..%.2f up %.2f..%.2f ahead %.2f..%.2f",
              r.n_short, r.n, r.miss, r.left, r.lo[0], r.hi[0], r.lo[1], r.hi[1], -r.hi[2], -r.lo[2]);
}
static void cmd_fade(int argc, const char **argv, bridge_reply *r, void *ctx) {
    (void)ctx;
    if (argc != 2) { bridge_reply_err(r, "fade <alpha 0..1>"); return; }
    void *go = fp_player_object();
    if (!go) { bridge_reply_err(r, "Alex cannot be read"); return; }
    int ok = fp_set_fade(go, (float)atof(argv[1]));
    log_msg("FIRSTPERSON: SetCameraFade %.2f sent to Alex -> %d", atof(argv[1]), ok);
    bridge_reply_line(r, "SetCameraFade %.2f sent, engine answered %d", atof(argv[1]), ok);
}

/* head <yaw> <pitch> <x> <y> <z>: a head pose in the camera's own axes (deg, m), as the number pad would set it;
 * head off: back to no pose. A headset (prototype_headset.txt) wins over this while it runs. */
static void cmd_head(int argc, const char **argv, bridge_reply *r, void *ctx) {
    (void)ctx;
    HeadPose h;
    memset(&h, 0, sizeof h);
    if (argc == 2 && !_stricmp(argv[1], "off")) { headpose_set_pose(&h); bridge_reply_line(r, "head pose cleared"); return; }
    if (argc != 6) { bridge_reply_err(r, "head <yaw> <pitch> <x> <y> <z>  (deg, deg, m, m, m; camera axes, z forward) | head off"); return; }
    h.yaw_rad = atof(argv[1]) / 57.29578;
    h.pitch_rad = atof(argv[2]) / 57.29578;
    h.x_m = atof(argv[3]); h.y_m = atof(argv[4]); h.z_m = atof(argv[5]);
    headpose_set_pose(&h);
    bridge_reply_line(r, "head pose set: yaw %.1f pitch %.1f offset %.2f %.2f %.2f", h.yaw_rad * 57.29578, h.pitch_rad * 57.29578,
                      h.x_m, h.y_m, h.z_m);
}

/* quest <ms> <buttons-hex> <lt> <rt> <lgrip> <rgrip> <lx> <ly> <rx> <ry>: a pretend sample of the Quest controllers for
 * that long, through the same map (bits: 1 A, 2 B, 4 X, 8 Y, 10 menu, 20 / 40 stick clicks, 80 left thumb rest). */
static void cmd_quest(int argc, const char **argv, bridge_reply *r, void *ctx) {
    (void)ctx;
    QuestSample q;
    memset(&q, 0, sizeof q);
    if (argc == 2 && !_stricmp(argv[1], "off")) { xrpad_test_sample(NULL, 0); bridge_reply_line(r, "let go"); return; }
    if (argc != 11) { bridge_reply_err(r, "quest <ms> <buttons-hex> <lt> <rt> <lgrip> <rgrip> <lx> <ly> <rx> <ry> | quest off"); return; }
    float *f[8] = { &q.lt, &q.rt, &q.lg, &q.rg, &q.lx, &q.ly, &q.rx, &q.ry };
    q.buttons = (unsigned)strtoul(argv[2], NULL, 16);
    for (int i = 0; i < 8; i++) *f[i] = (float)atof(argv[3 + i]);
    xrpad_test_sample(&q, (unsigned)atoi(argv[1]));
    bridge_reply_line(r, "pretend Quest controllers for %d ms: buttons 0x%02X", atoi(argv[1]), q.buttons);
}
static void get_pad(char *out, size_t room, void *ctx) {
    (void)ctx;
    _snprintf(out, room, "asked for a pad %ld times, read %ld times, last Quest buttons sent 0x%04lX, a pad in use %d, view held "
              "%.1f deg away from the game camera", g_xrpad_caps, g_xrpad_reads, g_xrpad_last, xrpad_pad_in_use(),
              headpose_view_off_deg());
}

/* ---- the device's Present and Reset ---------------------------------------------------------------------------- */
static HRESULT STDMETHODCALLTYPE hooked_present(IDirect3DDevice9 *dev, const RECT *s, const RECT *d, HWND w, const RGNDATA *rg) {
    bridge_frame_mark();
    bridge_d3d9_shot(dev, 0);
    xrpic_present(dev);                              /* the game's picture for the headset */
    return g_real_present(dev, s, d, w, rg);
}
static HRESULT STDMETHODCALLTYPE hooked_reset(IDirect3DDevice9 *dev, D3DPRESENT_PARAMETERS *pp) {
    HRESULT hr;
    log_msg("RESET: the game resets the device (%ux%u windowed=%d) on thread %lu ...", pp ? pp->BackBufferWidth : 0,
            pp ? pp->BackBufferHeight : 0, pp ? pp->Windowed : -1, GetCurrentThreadId());
    bridge_d3d9_reset();
    xrpic_reset();
    hr = g_real_reset(dev, pp);
    log_msg("RESET: done, hr=0x%08lX", (unsigned long)hr);
    return hr;
}
static int patch_slot(void **vtable, int idx, void *mine, void **real) {
    DWORD old;
    if (!VirtualProtect(&vtable[idx], sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) return 0;
    *real = vtable[idx];
    vtable[idx] = mine;
    VirtualProtect(&vtable[idx], sizeof(void *), old, &old);
    return 1;
}

static void to_log(const char *line) { log_msg("BRIDGE: %s", line); }

/* ---- life ------------------------------------------------------------------------------------------------------ */
void proto_bridge_log(const char *line) { bridge_log_line(line); }

void proto_bridge_install(void *device, HWND wnd) {
    static int done;
    if (done || !device) return;
    done = 1;

    void **vtable = *(void ***)device;
    int ok = patch_slot(vtable, IDX_DEV_PRESENT, (void *)hooked_present, (void **)&g_real_present) &&
             patch_slot(vtable, IDX_DEV_RESET, (void *)hooked_reset, (void **)&g_real_reset);
    if (!ok) { log_msg("BRIDGE: could not patch Present/Reset (%lu); no pictures", GetLastError()); }

    ooff_config cfg;
    ooff_default_config(&cfg);
    cfg.hook_module = OOFF_MODULE;
    g_ooff = wnd ? ooff_install(wnd, &cfg) : 0;
    log_msg("BRIDGE: 0ut-0f-f0cus %s on %s (%d hooks): keys and mouse reach the game behind other windows",
            g_ooff ? "installed" : "NOT installed", OOFF_MODULE, g_ooff);

    xrpad_install(GetModuleHandleA(OOFF_MODULE));    /* after 0ut-0f-f0cus: its pad sits under the Quest's */

    bridge_set_log(to_log);
    bridge_set_api("d3d9");
    if (g_ooff) bridge_set_input(ooff_command);
    bridge_allow_mem(1);
    if (wnd) bridge_set_window(wnd);
    bridge_var_fn("camera", get_camera, NULL, NULL, "the scene camera's camera->world: position, forward, up (game units)");
    bridge_var_fn("head", get_head, NULL, NULL, "the head pose going into the scene View now, and where it comes from");
    bridge_var("fp.on", BRIDGE_BOOL, &g_fp_on, 0, "first person on (prototype_firstperson.txt)");
    bridge_var("fp.anchor", BRIDGE_I32, &g_fp_anchor, 1, "first-person eye from: 0 a fixed point, 1 Alex + eye height, 2 his eye joints");
    bridge_var("fp.used", BRIDGE_I32, &g_fp_used, 0, "the anchor actually used this frame (falls back to 0 when Alex cannot be read)");
    bridge_var("fp.forward", BRIDGE_F32, &g_fp_forward, 1, "first-person eye nudge: metres forward (camera axes)");
    bridge_var("fp.eyeheight", BRIDGE_F32, &g_fp_eye_height, 1, "first-person eye height above Alex's hips, metres: 0.45 his shoulders (default), 0.67 his eyes");
    bridge_var("fp.up", BRIDGE_F32, &g_fp_up, 1, "first-person eye nudge: metres up (camera axes)");
    bridge_var("fp.side", BRIDGE_F32, &g_fp_side, 1, "first-person eye nudge: metres right (camera axes)");
    bridge_var_fn("alex", get_alex, NULL, NULL, "Alex's world position and forward (the reader's chain), and his eye joints");
    bridge_var("fp.hidehead", BRIDGE_I32, &g_hide_head, 1, "hide Alex's own head in first person: 0 off, 1 head, 2 head and neck");
    bridge_var("hands.slide", BRIDGE_I32, &g_hands_slide, 1, "1 = the shoulder comes along when the arm is too short for the controller, 0 = the hand stops short");
    bridge_var("hands.twist", BRIDGE_I32, &g_hands_twist, 1, "1 = the hand turns with the controller, 0 = it rides with the forearm");
    bridge_var_fn("hands.reach", get_hands_reach, NULL, NULL, "hands that stopped short of the controllers (arm too short) since last asked, and where the shoulders were");
    bridge_var("fp.delay", BRIDGE_I32, &g_fp_delay, 1, "the eye takes Alex's place of this many pictures ago: 1 = where his body is drawn, 0 = as before b023");
    bridge_var_fn("fp.sync", get_sync, NULL, NULL, "in how many pictures Alex and the game camera moved together, or one without the other");
    bridge_var("hands.back", BRIDGE_F32, &g_hands_back, 1, "grip point -> wrist joint, metres back along the fingers");
    bridge_var("hands.palm", BRIDGE_F32, &g_hands_palm, 1, "grip point -> wrist joint, metres towards the back of the hand");
    bridge_var("xr.scale", BRIDGE_F32, &g_xr_scale, 1, "world scale: head and hand movement divided by it (1 one to one, 1.5 the world feels bigger)");
    bridge_var("xr.level", BRIDGE_I32, &g_xr_level, 1, "1 = only the head tilts the view (the game camera's pitch is taken out)");
    bridge_var("xr.picture", BRIDGE_I32, (void *)&g_xrpic_on, 0, "1 = the game's picture goes to the headset ([vr] Picture)");
    bridge_var("xr.copies", BRIDGE_I32, (void *)&g_xrpic_copies, 0, "game pictures copied for the headset so far");
    bridge_var("xr.uploads", BRIDGE_I32, (void *)&g_xrpic_uploads, 0, "pictures sent into the headset swapchain so far");
    bridge_var_fn("hands", get_hands, NULL, NULL, "switch, each controller tracked, its wrist goal in Alex's model space, arms bent so far");
    bridge_var_fn("pad", get_pad, NULL, NULL, "how often the game asks for and reads the pad, and what the Quest controllers send");
    bridge_var("pad.on", BRIDGE_I32, &g_xrpad_on, 1, "1 = the Quest controllers are an Xbox pad ([vr] Pad)");
    bridge_var("pad.headwalk", BRIDGE_I32, &g_xrpad_head_walk, 1, "1 = the left stick walks where the head looks ([vr] HeadWalk)");
    bridge_var("pad.pitch", BRIDGE_I32, &g_xrpad_stick_pitch, 1, "1 = the right stick's up / down reaches the game in play ([vr] StickPitch)");
    bridge_var("pad.restdpad", BRIDGE_I32, &g_xrpad_rest_dpad, 1, "1 = left thumb rest + right stick = D-pad ([vr] RestDpad)");
    bridge_var("xr.holdview", BRIDGE_I32, &g_view_hold, 1, "1 = the game's own camera turns (attacks, drift) do not turn the view ([vr] HoldView)");
    bridge_cmd("quest", cmd_quest, NULL, 0, "quest <ms> <buttons-hex> <lt> <rt> <lgrip> <rgrip> <lx> <ly> <rx> <ry> | quest off: pretend Quest controllers");
    bridge_cmd("fade", cmd_fade, NULL, BRIDGE_CMD_ON_FRAME, "fade <0..1>: the engine's own SetCameraFade on Alex (0 = hidden, 1 = normal) [test]");
    bridge_cmd("head", cmd_head, NULL, 0, "head <yaw> <pitch> <x> <y> <z> | head off: a head pose in camera axes (deg, m)");
    if (bridge_start(HOST_NAME, HOST_VERSION))
        log_msg("BRIDGE: MCP Game Bridge %s started: pipe mcp-game-bridge-%lu", BRIDGE_VERSION, GetCurrentProcessId());
    else
        log_msg("BRIDGE: could not start");
}
