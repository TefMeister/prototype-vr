/* firstperson.c - the first-person view (2026-12-03, Build PC, fullauto; Tefa's priority of the day: "please focus
 * on getting first person view and movable hands in prototype").
 *
 * While prototype_firstperson.txt is beside the exe, the eye point is added to the head pose going into the scene
 * View (headpose.c), so the eye sits at Alex's head and any head turn (keys or headset) turns about it.
 *
 * Where the eye point comes from (fp.anchor, changeable live through the connector):
 *   1 ROOT (default): his shoulders (since 2026-12-17; fp.eyeheight / [vr] EyeHeight), before that where his eyes are when he stands, fixed to his body: Alex's world position (fp_anchor.c, the
 *     reader's chain) + FP_EYE_HEIGHT_M up and FP_EYE_FWD_M forward along his own axes. Steady: it follows Alex, not
 *     his animated head, which is what a headset wearer wants. 2026-12-05: his world position is at his HIPS (his
 *     pose's joints are measured from Character_Root: the root joints read 0 live, the head 0.55 m up), so the eyes
 *     are 0.671 m above it (rest Eye_L/R 1.738 m minus Character_Root 1.067 m), not the 1.74 m used until b009,
 *     which put the eye about a metre above his head.
 *   2 EYES: the midpoint of his Eye_L and Eye_R joints, as animated (bobs with every step and blow).
 *   0 FIXED: a point fixed in the chase camera's axes (forward 3.85 m, up 0.40 m, found live first; the chase camera
 *     orbits Alex at a steady distance, so it lands near him, but measured live it sits about 0.5 m above his feet,
 *     chest height, and it drifts whenever the chase distance changes).
 * Anything that cannot be read falls back to FIXED for that frame. fp.forward / fp.up / fp.side then nudge the eye
 * (camera axes, metres) on top of the anchor in modes 1 and 2. */
#include <windows.h>
#include <stdlib.h>
#include "firstperson.h"
#include "fp_anchor.h"
#include "xr_picture.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* ---- Settings ------------------------------------------------------------------------------------------------- */
#define FP_SWITCH_FILE   "prototype_firstperson.txt"
#define FP_FIXED_UP_M    0.40f      /* mode FIXED: above the chase camera's line, camera axes                */
#define FP_FIXED_FWD_M   3.85f      /* mode FIXED: in front of it                                            */
#define FP_EYE_HEIGHT_M  0.671f     /* his eyes above his world position (= his hips), alex.p3d rest            */
#define FP_SHOULDER_M    0.450f     /* his shoulders above it (rest Shoulder_L/R y 1.517 - Character_Root 1.067) */
#define FP_EYE_FWD_M     0.114f     /* mode ROOT: his eyes in front of it (rest z -0.094 vs Character_Root +0.020) */
#define FP_HEIGHT_MIN_M  0.0f       /* [vr] EyeHeight is refused outside this range (metres above his hips)       */
#define FP_HEIGHT_MAX_M  1.2f
#define FP_INI           "prototype_vr.ini"
#define FP_POLL_MS       500u
#define FP_RING          3          /* his place in the last pictures                                        */
#define FP_CUT_M         2.0f       /* moved further than this between two pictures: a load or a cut, no delay */
#define FP_MOVED_M       0.001f
enum { FP_FIXED = 0, FP_ROOT = 1, FP_EYES = 2 };

float g_fp_up, g_fp_forward, g_fp_side;          /* nudges, camera axes, metres */
/* 2026-12-17, Tefa: "camera lowered to Alex shoulders": mode ROOT puts the eye at his SHOULDER height by default
 * (0.45 m above his hips, 0.22 m under his eyes). [vr] EyeHeight in prototype_vr.ini (metres above his hips:
 * 0.45 shoulders, 0.67 his eyes), fp.eyeheight live. */
float g_fp_eye_height = FP_SHOULDER_M;
int g_fp_on, g_fp_anchor = FP_ROOT, g_fp_used = -1;
static float g_off[3];                            /* this frame's eye point in the camera's axes */

void log_msg(const char *fmt, ...);     /* proxy.c */

static int switch_there(void) {
    static char path[MAX_PATH];
    if (!path[0]) {
        DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
        while (n && path[n - 1] != '\\') n--;
        lstrcpynA(path + n, FP_SWITCH_FILE, MAX_PATH - (int)n);
    }
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

static void read_eye_height(void) {
    char path[MAX_PATH], buf[32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    while (n && path[n - 1] != '\\') n--;
    lstrcpynA(path + n, FP_INI, MAX_PATH - (int)n);
    if (!GetPrivateProfileStringA("vr", "EyeHeight", "", buf, sizeof buf, path) || !buf[0]) return;
    float v = (float)atof(buf);
    if (v >= FP_HEIGHT_MIN_M && v <= FP_HEIGHT_MAX_M) g_fp_eye_height = v;
    else log_msg("FIRSTPERSON: [vr] EyeHeight=%s is outside %.1f-%.1f m, kept %.2f", buf, FP_HEIGHT_MIN_M, FP_HEIGHT_MAX_M,
                 g_fp_eye_height);
}

int firstperson_on(void) {
    static DWORD last;
    DWORD now = GetTickCount();
    if (now - last >= FP_POLL_MS) {
        last = now;
        int on = switch_there();
        if (on != g_fp_on) {
            g_fp_on = on;
            if (on) read_eye_height();
            log_msg("FIRSTPERSON: %s (anchor %d: 0 fixed, 1 Alex + eye height, 2 his eye joints); eye height %.2f m above "
                    "his hips (0.45 shoulders, 0.67 eyes)", on ? "ON - prototype_firstperson.txt is there" : "off",
                    g_fp_anchor, g_fp_eye_height);
        }
    }
    return g_fp_on;
}

/* Measured 2026-12-24 (b022, walking 5.2 m/s, about 140 pictures a second): the game moves Alex in steps of about 12 cm every second or
 * third picture, and its camera follows one picture LATER. The eye went with him at once, his drawn body did not: for one picture in
 * three the hands were a whole step (12 cm) nearer to the eye and the near plane cut them. So the eye takes the place he had one
 * picture ago. A cut (over FP_CUT_M) starts afresh. */
int g_fp_delay = 1;
static float g_ring[FP_RING][16];            /* [0] = this picture */
static int g_ring_n;
static LONG g_both, g_alex_only, g_cam_only, g_pics;
static float gap(const float *a, const float *b) {
    return sqrtf((a[12] - b[12]) * (a[12] - b[12]) + (a[13] - b[13]) * (a[13] - b[13]) + (a[14] - b[14]) * (a[14] - b[14]));
}
const float *firstperson_alex(const void *go, const float *C) {
    static const void *who;
    static LONG tick;
    static float cam[16];
    const float *T = go ? fp_object_transform(go) : NULL;
    if (!T) { g_ring_n = 0; return NULL; }
    if (go != who || (g_ring_n && gap(T, g_ring[0]) > FP_CUT_M)) g_ring_n = 0;
    who = go;
    if (g_ring_n && tick != g_xrpic_presents) {                 /* a new picture: everything one place back */
        if (C) {
            const int a = gap(T, g_ring[0]) > FP_MOVED_M, c = gap(C, cam) > FP_MOVED_M;
            g_pics++; g_both += a && c; g_alex_only += a && !c; g_cam_only += c && !a;
        }
        memmove(g_ring[1], g_ring[0], sizeof g_ring - sizeof g_ring[0]);
        if (g_ring_n < FP_RING) g_ring_n++;
    } else if (!g_ring_n) {
        g_ring_n = 1;
    }
    tick = g_xrpic_presents;
    if (C) memcpy(cam, C, sizeof cam);
    memcpy(g_ring[0], T, sizeof g_ring[0]);
    int back = g_fp_delay < 0 ? 0 : g_fp_delay;
    if (back > g_ring_n - 1) back = g_ring_n - 1;
    return g_ring[back];
}
void firstperson_describe_sync(char *out, size_t room) {
    _snprintf(out, room, "%ld pictures: Alex and the camera moved together in %ld, only Alex in %ld, only the camera in %ld (since last asked)",
              g_pics, g_both, g_alex_only, g_cam_only);
    g_pics = g_both = g_alex_only = g_cam_only = 0;
}

/* the world eye point for the chosen anchor; 1 = found */
static int eye_world(float e[3], const float C[16]) {
    void *go = fp_player_object();
    if (!go) return 0;
    if (g_fp_anchor == FP_EYES) {
        static int jl = -2, jr = -2;
        if (jl == -2) { jl = fp_joint_index(go, "Eye_L"); jr = fp_joint_index(go, "Eye_R"); }
        float l[3], r[3];
        if (jl < 0 || jr < 0 || !fp_joint_world(go, jl, l) || !fp_joint_world(go, jr, r)) return 0;
        for (int c = 0; c < 3; c++) e[c] = 0.5f * (l[c] + r[c]);
        return 1;
    }
    const float *T = firstperson_alex(go, C);
    if (!T) return 0;
    for (int c = 0; c < 3; c++) e[c] = T[12 + c] + g_fp_eye_height * T[4 + c] - FP_EYE_FWD_M * T[8 + c];   /* he faces -Z */
    return 1;
}

void firstperson_update(const float C[16]) {
    float e[3];
    int used = FP_FIXED;
    g_off[0] = 0.0f; g_off[1] = FP_FIXED_UP_M; g_off[2] = FP_FIXED_FWD_M;
    if (g_fp_anchor != FP_FIXED && eye_world(e, C)) {
        float d[3] = { e[0] - C[12], e[1] - C[13], e[2] - C[14] };
        for (int a = 0; a < 3; a++) g_off[a] = d[0] * C[4 * a] + d[1] * C[4 * a + 1] + d[2] * C[4 * a + 2];
        used = g_fp_anchor;
    }
    if (used != g_fp_used) {
        g_fp_used = used;
        log_msg("FIRSTPERSON: eye from %s: %.2f %.2f %.2f m in the camera's axes", used == FP_FIXED ? "the fixed point" :
                used == FP_ROOT ? "Alex + eye height" : "his eye joints", g_off[0], g_off[1], g_off[2]);
    }
}

void firstperson_apply(HeadPose *h) {
    h->x_m += g_off[0] + g_fp_side;
    h->y_m += g_off[1] + g_fp_up;
    h->z_m += g_off[2] + g_fp_forward;
}

void firstperson_eye_cam(float out[3]) {
    out[0] = g_off[0] + g_fp_side;
    out[1] = g_off[1] + g_fp_up;
    out[2] = g_off[2] + g_fp_forward;
}
