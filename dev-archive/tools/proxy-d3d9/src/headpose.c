/* headpose.c - the per-frame head-pose writer (board row 2026-09-29, built 2026-09-30 by /pd, NOT yet run).
 *
 * Every frame pure3d::ViewPass::Render (0x10768670) calls 0x107545a0(View, Camera), a 2-argument stdcall
 * that stores the camera in the View and runs View::SetupCamera, which builds the view from
 * Invert(cam+0x90 x View+0x2c). This file puts a 5-byte jump on 0x107545a0 and, for calls coming from
 * ViewPass::Render with the scene camera (near 0.3, far 7500), writes inv(C) x H x C into View+0x2c just
 * before SetupCamera reads it (headpose_math.c). H comes from the number pad for now; a headset replaces
 * it later.
 *
 * Nothing is written until a head key is first pressed, so the game is untouched by default.
 *
 * A HEADSET (2026-10-12, headpose_xr.c): while prototype_headset.txt sits next to the exe, the headset's head pose
 * replaces the keys (numpad 5 then recentres); removing the file hands it back to the keys.
 *
 * Keys (the number pad is unbound in this game; NumLock must be on):
 *   4 / 6  turn left / right  (YAW_STEP_DEG)        8 / 2  look up / down (PITCH_STEP_DEG)
 *   1 / 3  move left / right  (MOVE_STEP_M)         7 / 9  move down / up (MOVE_STEP_M)
 *   5      back to no head pose                     0      which Views get the pose: all, then each alone
 *   .      HUD markers and scene culling follow the head: off / on (headpose_markers.c)
 *
 * Which of the three Views is on screen is not known statically; every View seen is numbered in the
 * log the first time it appears, and numpad 0 narrows the pose to one of them to tell them apart.
 */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "headpose.h"
#include "headpose_math.h"
#include "headpose_markers.h"
#include "xr_picture.h"
#include "headpose_xr.h"
#include "firstperson.h"
#include "hands.h"
#include "hands_ik.h"
#include "view_yaw.h"
#include "xr_pad.h"
#include "jitterlog.h"           /* declarations only; the recorder lives in headpose_xr.c */

void log_msg(const char *fmt, ...);     /* proxy.c */

/* ---- Settings ------------------------------------------------------------------------------------- */
#define ENGINE_DLL          "prototypeenginef.dll"
#define ENGINE_STATIC_BASE  0x10000000u
#define VA_VIEW_SET_CAMERA  0x107545a0u   /* stdcall (View *, Camera *), ret 8                          */
#define VA_RENDER_RETURN    0x10768738u   /* the return address inside pure3d::ViewPass::Render          */
#define OFF_VIEW_POSE       0x2c          /* View: the 4x4 multiplied with cam+0x90 in SetupCamera       */
#define OFF_CAM_NEAR        0x20
#define OFF_CAM_FAR         0x24
#define OFF_CAM_HFOV        0x14
#define OFF_CAM_VFOV        0x18
#define OFF_CAM_TO_WORLD    0x90
#define SCENE_NEAR          0.3f
#define SCENE_FAR           7500.0f
#define YAW_STEP_DEG        5.0
#define PITCH_STEP_DEG      5.0
#define MOVE_STEP_M         0.10
#define KEY_POLL_MS         30u
#define MAX_VIEWS           8
#define PATCH_LEN           5
#define OPCODE_JMP_REL32    0xE9          /* x86 jmp with a 32-bit relative target, 5 bytes in all       */
static const uint8_t EXPECTED_PROLOGUE[PATCH_LEN] = {0x8B, 0x44, 0x24, 0x08, 0x56};  /* mov eax,[esp+8]; push esi */

/* ---- State ---------------------------------------------------------------------------------------- */
typedef void (__stdcall *SetCameraFn)(void *view, void *camera);
static SetCameraFn g_trampoline;
static uintptr_t   g_render_return;
static HeadPose    g_pose;
static int         g_active;            /* set by the first head key; nothing is written before it */
static int         g_from_xr;           /* this frame's pose came from the headset (headpose_xr.c)  */
static HeadPose    g_xr_pose;
static int         g_target;            /* 0 = every View, k = only the k-th View seen             */
static void       *g_views[MAX_VIEWS];
static int         g_view_count;
static unsigned long g_writes, g_skipped;
static float       g_last_cam[16];      /* the scene camera's camera->world, last frame (for the connector)  */
static volatile int g_have_cam;
static double      g_view_off;          /* the held turn, see level_frame                                  */

double headpose_view_off_deg(void) { return g_view_off * 57.29578; }

int headpose_scene_camera(float out[16]) {
    if (!g_have_cam) return 0;
    memcpy(out, g_last_cam, sizeof g_last_cam);
    return 1;
}

void headpose_describe(char *out, size_t room) {
    const HeadPose *h = g_from_xr ? &g_xr_pose : g_active ? &g_pose : NULL;
    if (!h) { _snprintf(out, room, "none (no key pressed, no headset)"); return; }
    _snprintf(out, room, "%s yaw %.1f pitch %.1f offset %.2f %.2f %.2f m, %lu writes", g_from_xr ? "headset" : "keys/bridge",
              h->yaw_rad * 57.29578, h->pitch_rad * 57.29578, h->x_m, h->y_m, h->z_m, g_writes);
}

static int view_number(void *view, void *cam) {
    for (int i = 0; i < g_view_count; i++)
        if (g_views[i] == view) return i + 1;
    if (g_view_count >= MAX_VIEWS) return 0;
    g_views[g_view_count++] = view;
    log_msg("HEADPOSE: scene View #%d = %p (camera %p, hfov %.2f deg)", g_view_count, view, cam,
            *(float *)((char *)cam + OFF_CAM_HFOV) * 57.29578f);
    return g_view_count;
}

static void log_pose(const char *why) {
    log_msg("HEADPOSE: %s -> yaw %+.1f deg, pitch %+.1f deg, offset (%+.2f, %+.2f, %+.2f) m, applied to %s%d "
            "(%d Views seen, %lu writes, %lu skipped so far)", why, g_pose.yaw_rad * 57.29578,
            g_pose.pitch_rad * 57.29578, g_pose.x_m, g_pose.y_m, g_pose.z_m,
            g_target ? "View #" : "every View, count ", g_target ? g_target : g_view_count, g_view_count,
            g_writes, g_skipped);
}

/* HeadPoseSource for headpose_markers.c: EXACTLY the pose the scene View got last frame (levelled, scaled, at the
 * first-person eye). 2026-12-17 (Tefa: "the world dissapears around me with just head movement"): until b016 this
 * rebuilt the pose without the levelling (xr.level), so culling looked along the game camera's own pitch while the
 * picture looked where the head looks, and things the head looked at were culled. Now the hook publishes the pose it
 * wrote and culling reads that one (two slots, so another thread never reads a half-written pose). */
static HeadPose g_used[2];
static volatile LONG g_used_idx = -1;
static void publish_used(const HeadPose *h) {
    if (!h) { InterlockedExchange(&g_used_idx, -1); return; }
    LONG next = g_used_idx == 0 ? 1 : 0;
    g_used[next] = *h;
    InterlockedExchange(&g_used_idx, next);
}
static int current_pose(HeadPose *h) {
    LONG i = g_used_idx;
    if (i < 0) return 0;
    *h = g_used[i];
    return 1;
}

/* World scale (2026-12-17, Tefa: "prototype really needs a setting for the world scale"): tracked head and hand
 * movement is divided by it before it reaches the game. 1 = one to one; 1.5 = the world feels half as big again
 * (a step of the head moves the view less); 0.75 = smaller. [vr] WorldScale in prototype_vr.ini, xr.scale live. */
float g_xr_scale = 1.0f;
#define XR_SCALE_MIN 0.25f
#define XR_SCALE_MAX 4.0f
static double g_lvl[9];                 /* this frame: tracking axes -> camera axes (identity unless levelling) */
static int    g_lvl_on;

static void poll_keys(void) {
    static DWORD last;
    static SHORT was_decimal;
    static SHORT was[10];
    static const struct { int vk; const char *what; } keys[10] = {
        {VK_NUMPAD0, "numpad 0: next View choice"}, {VK_NUMPAD1, "numpad 1: move left"},
        {VK_NUMPAD2, "numpad 2: look down"},       {VK_NUMPAD3, "numpad 3: move right"},
        {VK_NUMPAD4, "numpad 4: turn left"},       {VK_NUMPAD5, "numpad 5: reset"},
        {VK_NUMPAD6, "numpad 6: turn right"},      {VK_NUMPAD7, "numpad 7: move down"},
        {VK_NUMPAD8, "numpad 8: look up"},         {VK_NUMPAD9, "numpad 9: move up"},
    };
    DWORD now = GetTickCount();
    if (now - last < KEY_POLL_MS) return;
    last = now;
    for (int k = 0; k < 10; k++) {
        SHORT down = (GetAsyncKeyState(keys[k].vk) & 0x8000) != 0;
        if (down && !was[k]) {
            double yaw = YAW_STEP_DEG / 57.29578, pitch = PITCH_STEP_DEG / 57.29578;
            switch (k) {
            case 0: g_target = g_target >= g_view_count ? 0 : g_target + 1; break;
            case 1: g_pose.x_m -= MOVE_STEP_M; break;
            case 2: g_pose.pitch_rad -= pitch; break;
            case 3: g_pose.x_m += MOVE_STEP_M; break;
            case 4: g_pose.yaw_rad -= yaw; break;
            case 5: memset(&g_pose, 0, sizeof g_pose); if (g_from_xr) headpose_xr_recentre(); break;
            case 6: g_pose.yaw_rad += yaw; break;
            case 7: g_pose.y_m -= MOVE_STEP_M; break;
            case 8: g_pose.pitch_rad += pitch; break;
            case 9: g_pose.y_m += MOVE_STEP_M; break;
            }
            g_active = 1;
            log_pose(keys[k].what);
        }
        was[k] = down;
    }
    SHORT dec = (GetAsyncKeyState(VK_DECIMAL) & 0x8000) != 0;
    if (dec && !was_decimal) headpose_markers_toggle();
    was_decimal = dec;
}

static int is_scene_camera(void *cam) {
    float n = *(float *)((char *)cam + OFF_CAM_NEAR), f = *(float *)((char *)cam + OFF_CAM_FAR);
    return fabsf(n - SCENE_NEAR) < 1e-3f && fabsf(f - SCENE_FAR) < 1.0f;
}

/* Only the head tilts the view (Tefa's rule, every game): with the headset on, the game camera's own pitch and roll
 * are taken out under the head. Final head axes = rot * R_C (rows: right, up, forward; R_C = the camera's rows in the
 * world); wanted = rot * L, L = the camera turned only left/right. So rot' = rot * L * R_C^T. The offset is a
 * translation in the camera's axes and does not depend on rot, so first person's eye spot is untouched. */
int g_xr_level = 1;
/* 2026-12-17: the levelling now also turns the tracked MOVEMENT (head offset, controller positions and turns), not
 * only the head's turn: the tracker's axes are level, so a lean forward used to go along the game camera's tilted
 * forward (down into the street when the chase camera looked down), and the hands sat turned by that pitch.
 * level_frame works out M once a frame; tracked_to_cam applies it with the world scale. */
/* 2026-12-23, the decoupled turn: `off` turns the levelled axes away from the game camera's heading (view_yaw.c), so
 * a swing of the game's camera leaves the view, the lean and the hands where they were. */
static ViewYaw g_view_yaw;
static void level_frame(const float *C, double off) {
    double R[3][3], L[3][3], M[3][3];
    g_lvl_on = 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) R[i][j] = C[i * 4 + j];
    double fx = R[2][0], fz = R[2][2], rx = R[0][0], rz = R[0][2];
    double fn = sqrt(fx * fx + fz * fz), rn = sqrt(rx * rx + rz * rz);
    if (fn < 1e-6 || rn < 1e-6) return;
    L[0][0] = rx / rn; L[0][1] = 0; L[0][2] = rz / rn;
    L[1][0] = 0;       L[1][1] = 1; L[1][2] = 0;
    L[2][0] = fx / fn; L[2][1] = 0; L[2][2] = fz / fn;
    for (int i = 0; i < 3; i += 2) {                              /* turn both level axes by `off` */
        double x = L[i][0], z = L[i][2];
        L[i][0] = x * cos(off) + z * sin(off);
        L[i][2] = z * cos(off) - x * sin(off);
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {     /* M = L * R^T */
        double s = 0;
        for (int k = 0; k < 3; k++) s += L[i][k] * R[j][k];
        M[i][j] = s;
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) g_lvl[i * 3 + j] = M[i][j];
    g_lvl_on = 1;
}

/* A tracked pose (head or controller, tracking axes, metres) -> camera axes: movement divided by the world scale,
 * then turned by this frame's levelling (rot' = rot * M, d' = d * M). */
void headpose_tracked_to_cam(HeadPose *h) {
    double s = g_xr_scale;
    if (!(s >= XR_SCALE_MIN && s <= XR_SCALE_MAX)) s = 1.0;
    double d[3] = { h->x_m / s, h->y_m / s, h->z_m / s };
    if (g_lvl_on) {
        const double *M = g_lvl;
        double r2[9], d2[3];
        for (int j = 0; j < 3; j++) d2[j] = d[0] * M[j] + d[1] * M[3 + j] + d[2] * M[6 + j];
        if (h->has_rot) {
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
                r2[i * 3 + j] = h->rot[i * 3] * M[j] + h->rot[i * 3 + 1] * M[3 + j] + h->rot[i * 3 + 2] * M[6 + j];
            memcpy(h->rot, r2, sizeof r2);
        }
        memcpy(d, d2, sizeof d);
    }
    h->x_m = d[0]; h->y_m = d[1]; h->z_m = d[2];
}

static void __stdcall hook_set_camera(void *view, void *cam) {
    if ((uintptr_t)__builtin_return_address(0) == g_render_return && view && cam && is_scene_camera(cam)) {
        g_from_xr = headpose_xr_poll(&g_xr_pose);
        if (g_from_xr) {                               /* the picture for the headset goes with this pose */
            float q[4], p[3];
            headpose_xr_raw(q, p);
            xrpic_note_frame(q, p, *(float *)((char *)cam + OFF_CAM_HFOV), *(float *)((char *)cam + OFF_CAM_VFOV));
        }
        memcpy(g_last_cam, (char *)cam + OFF_CAM_TO_WORLD, sizeof g_last_cam);
        g_have_cam = 1;
        poll_keys();
        int number = view_number(view, cam);
        int fp = firstperson_on();
        const float *C = (const float *)((char *)cam + OFF_CAM_TO_WORLD);
        xrpad_note_scene();
        /* hold the view against the game's own turns: in first person only (outside, the camera circles Alex and must
         * keep looking at him), and only for a player on a pad (the mouse and the keys are not seen by us and must keep
         * turning the view). A frame without a headset pose leaves the held turn alone, or one miss would jump it. */
        int hold = fp && g_fp_used != 0 && g_xr_level && g_view_hold && xrpad_pad_in_use();
        if (g_from_xr || !hold) g_view_off = view_yaw_step(&g_view_yaw, C, xrpad_player_turning(), hold);
        xrpad_set_view_off(g_from_xr ? (float)g_view_off : 0.0f);
        if (g_from_xr && g_xr_level) level_frame(C, g_view_off); else g_lvl_on = 0;
        if (!fp) hands_frame(NULL);                   /* hands need first person: this clears them */
        if (g_active || g_from_xr || fp) {
            static const HeadPose none;
            HeadPose eye = g_from_xr ? g_xr_pose : g_active ? g_pose : none;
            if (g_from_xr) headpose_tracked_to_cam(&eye);   /* world scale + levelling (turn AND movement) */
            if (fp) {
                firstperson_update(C);
                hands_frame(C);                       /* the controllers -> Alex's wrist goals (hands.c) */
                firstperson_apply(&eye);
            }
            const HeadPose *h = g_target == 0 || g_target == number ? &eye : &none;
            float slot[16];
            if (headpose_slot(C, h, slot)) {
                memcpy((char *)view + OFF_VIEW_POSE, slot, sizeof slot);
                publish_used(h);                      /* culling and markers use this very pose */
                g_writes++;
                if (g_from_xr && h == &eye)     /* jitter recorder: the camera just took the headset pose */
                    jl_camera_ypr((float)(remainder(atan2(h->rot[6], h->rot[8]) - g_view_off, 6.283185307179586) *
                                          57.29578), (float)(asin(h->rot[7]) * 57.29578),   /* less the held turn */
                                  (float)(atan2(-h->rot[3], h->rot[4]) * 57.29578), (float)h->x_m, (float)h->y_m, (float)h->z_m);
            } else {
                publish_used(NULL);
                g_skipped++;
            }
        } else {
            publish_used(NULL);
        }
    }
    g_trampoline(view, cam);
}

static void write_jump(uint8_t *at, const void *to) {
    int32_t rel = (int32_t)((uintptr_t)to - ((uintptr_t)at + PATCH_LEN));
    at[0] = OPCODE_JMP_REL32;
    memcpy(at + 1, &rel, 4);
}

void headpose_set_pose(const HeadPose *h) {
    g_pose = *h;
    g_active = 1;
}

int headpose_install_at(void *at, uintptr_t render_return) {
    uint8_t *target = at;
    g_render_return = render_return;
    if (memcmp(target, EXPECTED_PROLOGUE, PATCH_LEN) != 0) {
        log_msg("HEADPOSE: REFUSING - the bytes at %p are %02X %02X %02X %02X %02X, not the expected prologue "
                "(a different game build, or someone else hooked it). The game runs unchanged.", target,
                target[0], target[1], target[2], target[3], target[4]);
        return 0;
    }
    uint8_t *tramp = VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) { log_msg("HEADPOSE: VirtualAlloc failed (%lu) - not installed", GetLastError()); return 0; }
    memcpy(tramp, target, PATCH_LEN);            /* the two whole instructions we overwrite */
    write_jump(tramp + PATCH_LEN, target + PATCH_LEN);
    g_trampoline = (SetCameraFn)tramp;
    DWORD old;
    if (!VirtualProtect(target, PATCH_LEN, PAGE_EXECUTE_READWRITE, &old)) {
        log_msg("HEADPOSE: VirtualProtect failed (%lu) - not installed", GetLastError());
        return 0;
    }
    write_jump(target, (const void *)hook_set_camera);
    VirtualProtect(target, PATCH_LEN, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, PATCH_LEN);
    return 1;
}

void headpose_install(void) {
    static int tried;
    if (tried) return;
    tried = 1;
    HMODULE engine = GetModuleHandleA(ENGINE_DLL);
    if (!engine) { log_msg("HEADPOSE: %s is not loaded - not installed", ENGINE_DLL); return; }
    uintptr_t delta = (uintptr_t)engine - ENGINE_STATIC_BASE;
    if (headpose_install_at((void *)(VA_VIEW_SET_CAMERA + delta), VA_RENDER_RETURN + delta)) {
        headpose_markers_install(delta, current_pose);
        log_msg("HANDS: the skin hook %s (acts only with prototype_hands.txt)", hands_install() ? "is in" :
                "could NOT go in (engine moved, or the call bytes differ) - no hands this run");
        log_msg("HEADPOSE: installed on %p (engine at %p). Numpad 4/6 turn, 8/2 look, 1/3 and 7/9 move, 5 reset, "
                "0 picks which View. Nothing is written until the first key.",
                (void *)(VA_VIEW_SET_CAMERA + delta), (void *)engine);
    }
}
