/* hands.c - the controllers -> Alex's wrist goals, once a frame from the scene-camera hook (2026-12-03, Build PC;
 * Tefa: "movable hands").
 *
 * While prototype_hands.txt is beside the exe (and first person is on), each tracked controller is placed the way
 * the head is: its position from where the head was at the recentre, in the chase camera's axes, added to the
 * first-person eye point (firstperson.c). That point goes to the world through the camera's camera->world C, then
 * into Alex's MODEL space through the inverse of his world transform (fp_anchor.c), and becomes that arm's wrist
 * goal for hands_ik.c, which bends the arm in his pose right before the engine skins him.
 *
 * First pass (2026-12-03): the wrist went to the grip point and rode along with the forearm.
 * 2026-12-05: the hand turns with the controller (hands.twist): the grip frame is turned into Alex's wrist frame by
 * hands_wrist_from_grip (measured from his rest hand), and the goal moves from the grip point back to the wrist
 * (hands.back along the fingers, hands.palm towards the back of the hand). The elbow still bends towards the
 * animated elbow. */
#include <windows.h>
#include <string.h>
#include "hands.h"
#include "hands_ik.h"
#include "headpose_xr_hands.h"
#include "firstperson.h"
#include "fp_anchor.h"
#include "headpose.h"
#include "xr_pad.h"
#include <math.h>
#include <stdio.h>

void log_msg(const char *fmt, ...);     /* proxy.c */

/* ---- Settings ------------------------------------------------------------------------------------------------- */
#define HANDS_SWITCH_FILE  "prototype_hands.txt"
#define HANDS_POLL_MS      500u
#define HANDS_BACK_M       0.08f  /* grip point -> wrist joint, along the fingers (his finger bases sit 0.095 m out) */
#define HANDS_PALM_M       0.02f  /* grip point -> wrist joint, towards the back of the hand (the grip is in the fist) */

#define HANDS_STEADY_MAX_M 2.0f   /* he moved further than this between the camera and his skins: not corrected     */

int g_hands_on;
float g_hands_goal[2][3];   /* the last wrist goals, Alex's model space (for the connector) */
int g_hands_valid[2];
int g_hands_twist = 1;               /* 1 = the hand turns with the controller, 0 = it rides with the forearm (b007) */
float g_hands_back = HANDS_BACK_M, g_hands_palm = HANDS_PALM_M;   /* live through the connector */
int g_hands_steady = 1;              /* see rebase() */
LONG g_hands_cam_tid;                /* the camera hook's thread, beside hands_ik.c's skin-hook thread */

static int switch_there(void) {
    static char path[MAX_PATH];
    if (!path[0]) {
        DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
        while (n && path[n - 1] != '\\') n--;
        lstrcpynA(path + n, HANDS_SWITCH_FILE, MAX_PATH - (int)n);
    }
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

static void poll_switch(void) {
    static DWORD last;
    DWORD now = GetTickCount();
    if (now - last < HANDS_POLL_MS) return;
    last = now;
    int on = switch_there();
    if (on != g_hands_on) {
        g_hands_on = on;
        log_msg("HANDS: %s", on ? "ON - prototype_hands.txt is there (needs first person and the headset)" : "off");
    }
}

/* row-vector point / direction through a 4x4 */
static void xform_point(const float p[3], const float M[16], float out[3]) {
    for (int c = 0; c < 3; c++) out[c] = p[0] * M[c] + p[1] * M[4 + c] + p[2] * M[8 + c] + M[12 + c];
}
static void xform_dir(const float d[3], const float M[16], float out[3]) {
    for (int c = 0; c < 3; c++) out[c] = d[0] * M[c] + d[1] * M[4 + c] + d[2] * M[8 + c];
}

/* The eye is placed from Alex's transform when the scene camera runs, the goals are made against that same transform, and he is
 * drawn from the transform he has when his skins are made. Seen 2026-12-24 (b020): sprinting, the hands jump nearer and farther
 * and drop out of the picture for a frame, while the goals stand still within 1 cm. If he moved in between, the goals are put back
 * where the eye expects them: wrist (his space then) -> world -> his space now. g_hands_steady 0 = as before.
 * MEASURED the same day (b021, two sprints and a walk): he never moves in between (0.000 m in 5,000 skins), so this corrects
 * nothing and is NOT the cause of the jumping hands. Kept for its readout, hands.lag, until the cause is known (PRO-019). */
static SRWLOCK g_cam_lock = SRWLOCK_INIT;
static Mat4 g_cam_T;                 /* Alex's transform the goals were made against */
static int g_cam_T_ok;
static volatile float g_lag, g_lag_max;
static volatile LONG g_lag_n, g_lag_moved;

static void rebase(HandGoal g[2]) {
    void *go = fp_player_object();
    const float *N = go ? fp_object_transform(go) : NULL;
    Mat4 now, inv, was;
    if (!N) return;
    memcpy(&now, N, sizeof now);
    AcquireSRWLockShared(&g_cam_lock);
    was = g_cam_T;
    const int ok = g_cam_T_ok;
    ReleaseSRWLockShared(&g_cam_lock);
    if (!ok) return;
    float d2 = 0.0f;
    for (int c = 0; c < 3; c++) d2 += (now.m[3][c] - was.m[3][c]) * (now.m[3][c] - was.m[3][c]);
    const float lag = sqrtf(d2);
    g_lag = lag;
    if (lag > g_lag_max) g_lag_max = lag;
    InterlockedIncrement(&g_lag_n);
    if (!memcmp(&now, &was, sizeof now)) return;
    InterlockedIncrement(&g_lag_moved);
    if (!g_hands_steady || !(lag < HANDS_STEADY_MAX_M)) return;      /* further = a load or a teleport, not a step */
    hands_rigid_inverse(&inv, &now);
    hands_rebase_goals(g, &was, &inv);
}
void hands_rebase_goals(HandGoal g[2], const Mat4 *was, const Mat4 *inv_now) {
    for (int h = 0; h < 2; h++) {
        if (!g[h].valid) continue;
        for (int r = 0; r < 4; r++) {
            float w[3], m[3];
            if (r < 3) { xform_dir(g[h].wrist.m[r], &was->m[0][0], w); xform_dir(w, &inv_now->m[0][0], m); }
            else { xform_point(g[h].wrist.m[r], &was->m[0][0], w); xform_point(w, &inv_now->m[0][0], m); }
            memcpy(g[h].wrist.m[r], m, sizeof m);
        }
    }
}
void hands_describe_lag(char *out, size_t room) {
    _snprintf(out, room, "%.3f max %.3f m, moved in %ld of %ld skins since last asked", g_lag, g_lag_max,
              InterlockedExchange(&g_lag_moved, 0), InterlockedExchange(&g_lag_n, 0));
    g_lag_max = 0.0f;
}

void hands_frame(const float C[16]) {
    g_hands_note_skin = xrpad_note_body;
    g_hands_rebase = rebase;
    static int was_set;
    g_hands_cam_tid = (LONG)GetCurrentThreadId();
    poll_switch();
    HeadPose hp[2];
    int v[2] = { 0, 0 };
    void *go = NULL, *pose = NULL;
    const float *T = NULL;
    if (g_fp_on && (go = fp_player_object()) && (T = fp_object_transform(go)) && (pose = fp_player_pose(go))) {
        if (!(g_hands_on && xrh_latest(hp, v))) v[0] = v[1] = 0;   /* no arm goals: the head hide still needs his pose */
        Mat4 Tm, invT;
        memcpy(&Tm, T, sizeof Tm);
        hands_rigid_inverse(&invT, &Tm);
        AcquireSRWLockExclusive(&g_cam_lock);
        g_cam_T = Tm;
        g_cam_T_ok = 1;
        ReleaseSRWLockExclusive(&g_cam_lock);
        const float *iT = &invT.m[0][0];
        float eye[3];
        firstperson_eye_cam(eye);
        HandGoal g[2];
        memset(g, 0, sizeof g);
        for (int h = 0; h < 2; h++) {
            g_hands_valid[h] = v[h];
            if (!v[h]) continue;
            headpose_tracked_to_cam(&hp[h]);   /* world scale + levelling, as the head (2026-12-17) */
            float cam[3] = { eye[0] + (float)hp[h].x_m, eye[1] + (float)hp[h].y_m, eye[2] + (float)hp[h].z_m }, w[3];
            Mat4 K;                                              /* the grip frame in Alex's model space */
            memset(&K, 0, sizeof K);
            xform_point(cam, C, w);
            xform_point(w, iT, &K.m[3][0]);
            K.m[3][3] = 1.0f;
            for (int r = 0; r < 3; r++) {                        /* rows: the grip's +X, +Y, forward (camera axes) */
                float a[3] = { (float)hp[h].rot[3 * r], (float)hp[h].rot[3 * r + 1], (float)hp[h].rot[3 * r + 2] }, aw[3];
                xform_dir(a, C, aw);
                xform_dir(aw, iT, &K.m[r][0]);
            }
            hands_wrist_from_grip(&g[h].wrist, &K, h, g_hands_back, g_hands_palm);
            memcpy(g_hands_goal[h], &g[h].wrist.m[3][0], sizeof g_hands_goal[h]);
            g[h].valid = 1;
            g[h].pole_auto = 1;
            g[h].use_rot = g_hands_twist;
        }
        hands_set_goals(pose, &g[0], &g[1]);
        was_set = 1;
        return;
    }
    if (was_set) { hands_set_goals(NULL, NULL, NULL); was_set = 0; }
}
