/* hands_ik.c - (written by the hands reader 2026-12-03, tested offline on Alex's rest skeleton; taken into the build
 * the same day by the live session, with two options: the elbow pole from the animated elbow, and a wrist that
 * follows the forearm until the controller-to-wrist alignment is measured)
 * Moves Alex's arms so each wrist sits on a motion-controller pose, by overwriting his arm joints in the
 * pure3d pose right before the engine skins his mesh.
 *
 * Engine facts used (prototypeenginef.dll, static base 0x10000000; see the inbox note of the same day):
 *   pure3d::Pose (vtable 0x10e54fb4, +4 refcount). PoseData lives at Pose+0x10 (posedata.cpp):
 *     Pose+0x0c Skeleton*            Pose+0x18 joint rotations, quat (x,y,z,w), 16 B/joint
 *     Pose+0x30 local matrices L[]   Pose+0x34 model-space A[] (A[i] = L[i] x A[parent])
 *     Pose+0x38 skinning S[]         (S[i] = invBind[i] x A[i]; this is what the skinner reads)
 *     Pose+0x40 dirty flags (bit0 locals from channels, bit1 A+S from locals)   Pose+0x4c evaluate counter
 *   Skeleton+0x3c inverse bind matrices[]   Skeleton+0x40 parent index u16[]   Skeleton+8 joint count
 *   SkinState::Advance 0x10721160 -> `call 0x10720cf0` at 0x107211c0 = start skinning (CPU, skin.cpp win32);
 *     the skinner reads *(*(SkinState+0x70) + 0x38), i.e. Pose->S, right after that call starts.
 *   All matrices are 4x4 floats, row vectors (v' = v x M), row 3 = translation, metres, y up, model faces -Z.
 *
 * Alex arm chain (alex_reg_body/arms/left_arm skeletons agree, measured from art.rcf alex.p3d):
 *   L: Clavicle 15, Shoulder 16, Elbow 17, Forarm 18 (twist), Wrist 19; fingers 20-34; L_Wrist_Grapple 65 (child of 17)
 *   R: Clavicle 43, Shoulder 44, Elbow 45, Forarm 46 (twist), Wrist 47; fingers 48-62; R_Wrist_Grapple 66 (child of 47)
 *   Upper arm 0.2942 m, forearm 0.2965 m (0.1544 elbow->forarm + 0.1421 forarm->wrist, collinear). Bones run
 *   along the joint's local +X on the left and -X on the right. The code measures lengths live from A[] instead.
 */
#include <windows.h>
#include <math.h>
#include <string.h>
#include "hands_ik.h"

#define VA_SKIN_START_CALL   0x107211c0u   /* E8 2B FB FF FF : call 0x10720cf0 (SkinState start skinning) */
#define VA_SKIN_START        0x10720cf0u   /* void __thiscall (SkinState*), no stack args                  */
#define OFF_SKINSTATE_POSE   0x70
#define OFF_POSE_SKELETON    0x0c
#define OFF_POSE_LOCAL       0x30
#define OFF_POSE_MODEL       0x34
#define OFF_POSE_SKIN        0x38
#define OFF_SKEL_NJOINTS     0x08
#define OFF_SKEL_INVBIND     0x3c
#define OFF_SKEL_PARENTS     0x40
#define MAX_JOINTS           256
#ifndef HANDS_SLIDE_MAX_M
#define HANDS_SLIDE_MAX_M    0.80f        /* the shoulder comes along at most this far (worst need seen: 0.64 m, 2026-12-24) */
#endif
#define HANDS_POLE_DROP_M    0.25f        /* the elbow bends towards the animated elbow, this far lower */
#define HANDS_MATCH_TOL      0.002f       /* metres / matrix units: a skin is Alex's when root and head match this well */
#define HANDS_ROOT_JOINT     1
#define HANDS_HEAD_JOINT     37
#define HEAD_FIRST_JOINT     37           /* Head; 38-42 Jaw, Brow, EyeLid, Eye_R, Eye_L are its children */
#define HEAD_LAST_JOINT      42
#define HEAD_NECK_JOINT      36
#define HEAD_SHRINK          0.001f       /* the head's vertices pulled into its joint: gone from the first-person view */
#define HANDS_TWIST_SHARE    0.5f         /* the forearm twist joint takes this much of the wrist's roll (no candy-wrap) */
#define HANDS_TWIST_MIN_PROJ 0.2f         /* skip the share when the wrist is bent so far that its roll is unclear */

typedef struct { float x, y, z; } V3;

/* ---- tiny maths (row vectors) ---------------------------------------------------------------------- */
static V3 v3(float x, float y, float z) { V3 r = { x, y, z }; return r; }
static V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 mul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float len(V3 a) { return sqrtf(dot(a, a)); }
static int norm(V3 *a) { float l = len(*a); if (l < 1e-6f) return 0; *a = mul(*a, 1.0f / l); return 1; }
static V3 row(const Mat4 *M, int r) { return v3(M->m[r][0], M->m[r][1], M->m[r][2]); }
static void setrow(Mat4 *M, int r, V3 v, float w) { M->m[r][0] = v.x; M->m[r][1] = v.y; M->m[r][2] = v.z; M->m[r][3] = w; }

static void matmul(Mat4 *out, const Mat4 *a, const Mat4 *b) {          /* out = a x b */
    Mat4 t;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            t.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j] + a->m[i][3] * b->m[3][j];
    *out = t;
}

/* Rigid inverse (rotation rows orthonormal; Alex's transform has scale 1 [hypothesis]). */
void hands_rigid_inverse(Mat4 *out, const Mat4 *M) {
    Mat4 r;
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) r.m[i][j] = M->m[j][i]; r.m[i][3] = 0; }
    V3 t = row(M, 3);
    for (int j = 0; j < 3; j++) r.m[3][j] = -(t.x * r.m[0][j] + t.y * r.m[1][j] + t.z * r.m[2][j]);
    r.m[3][3] = 1;
    *out = r;
}

/* Basis rows: [d, n, d x n]. R = Bold^T x Bnew maps old directions onto new ones (v_new = v_old x R). */
static void delta_rot(float R[3][3], V3 dOld, V3 nOld, V3 dNew, V3 nNew) {
    V3 bo[3] = { dOld, nOld, cross(dOld, nOld) }, bn[3] = { dNew, nNew, cross(dNew, nNew) };
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            R[i][j] = 0;
            for (int k = 0; k < 3; k++) R[i][j] += (&bo[k].x)[i] * (&bn[k].x)[j];
        }
}

static void rotate_rows(Mat4 *M, const float R[3][3]) {               /* M.rot = M.rot x R, position kept */
    for (int i = 0; i < 3; i++) {
        float a = M->m[i][0], b = M->m[i][1], c = M->m[i][2];
        for (int j = 0; j < 3; j++) M->m[i][j] = a * R[0][j] + b * R[1][j] + c * R[2][j];
    }
}

/* Rodrigues on each axis row: turn M's rotation by th radians about the unit axis k (position kept). */
static void rotate_about(Mat4 *M, V3 k, float th) {
    float c = cosf(th), s = sinf(th);
    for (int r = 0; r < 3; r++) {
        V3 v = row(M, r);
        V3 out = add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1.0f - c)));
        M->m[r][0] = out.x; M->m[r][1] = out.y; M->m[r][2] = out.z;
    }
}

/* The controller's grip frame -> Alex's Wrist joint (2026-12-05). K rows: the grip's +X, +Y and forward (OpenXR -Z),
 * row 3 the grip point, all in Alex's model space. Alex's rest hand in each wrist's own axes (alex.p3d, measured
 * 2026-12-05 with handframe.py): LEFT fingers +X, index side +Y, the fingers curl to -Z (palm faces -Z); RIGHT is the
 * mirror: fingers -X, index side -Y, palm faces +Z. OpenXR's grip: forward along the straightened index finger, +X out
 * of the left palm and into the right palm (so +X points right on both hands), +Y up the thumb side.
 * The wrist joint sits back_m behind the grip point along the fingers and palm_m towards the back of the hand. */
void hands_wrist_from_grip(Mat4 *out, const Mat4 *K, int right, float back_m, float palm_m) {
    V3 x = row(K, 0), y = row(K, 1), f = row(K, 2), p = row(K, 3);
    V3 palm = right ? mul(x, -1.0f) : x;                               /* the palm's outward normal */
    if (!right) { setrow(out, 0, f, 0); setrow(out, 1, y, 0); setrow(out, 2, mul(x, -1.0f), 0); }
    else { setrow(out, 0, mul(f, -1.0f), 0); setrow(out, 1, mul(y, -1.0f), 0); setrow(out, 2, mul(x, -1.0f), 0); }
    setrow(out, 3, sub(sub(p, mul(f, back_m)), mul(palm, palm_m)), 1);
}

/* ---- one arm ---------------------------------------------------------------------------------------- */

/* What the arms were asked and what they could do, since hands.reach was last read (PRO-019): the farthest any hand stopped short of
 * its controller, and the box the shoulders moved in (Alex's model space: side, up, forward is -Z). Counters may lose a beat between
 * the skin threads; good enough to read a cause from. */
HandReach g_hands_reach;
/* The eye sits still over Alex's hips, but his shoulders swing with the animation: up to 0.4 m back in the fighting stance, 0.6 m down
 * when he climbs (measured 2026-12-24, b023). Then the arm is too short for the controller, the hand stopped up to 0.64 m nearer to
 * the eye and was cut or gone. 1 = the shoulder slides towards the hand by what is missing; the arm keeps its length. */
int g_hands_slide = 1;
static void note_reach(V3 S, float want, float can, float slid) {
    HandReach *r = &g_hands_reach;
    const float s[3] = { S.x, S.y, S.z }, miss = want > can ? want - can : 0.0f;
    if (!r->n) for (int c = 0; c < 3; c++) r->lo[c] = r->hi[c] = s[c];
    for (int c = 0; c < 3; c++) { if (s[c] < r->lo[c]) r->lo[c] = s[c]; if (s[c] > r->hi[c]) r->hi[c] = s[c]; }
    if (miss > r->miss) r->miss = miss;
    if (miss > HANDS_SHORT_M) r->n_short++;
    if (miss - slid > r->left) r->left = miss - slid;
    r->n++;
}

/* Overwrites A[] for shoulder, elbow, forarm, wrist; marks them in `mod`. Returns 1 if written. */
static int solve_arm(Mat4 *A, int sh, int el, int fa, int wr, const HandGoal *g, unsigned char *mod) {
    V3 S = row(&A[sh], 3), E0 = row(&A[el], 3), F0 = row(&A[fa], 3), W0 = row(&A[wr], 3);
    float L1 = len(sub(E0, S)), L2 = len(sub(W0, E0)), Lf = len(sub(F0, E0));
    if (L1 < 0.05f || L2 < 0.05f) return 0;
    V3 T = row(&g->wrist, 3), dir = sub(T, S);
    float d = len(dir);
    if (!norm(&dir)) return 0;
    float dmin = fabsf(L1 - L2) + 1e-3f, dmax = (L1 + L2) * 0.999f;
    float slid = g_hands_slide && d > dmax ? fminf(d - dmax, HANDS_SLIDE_MAX_M) : 0.0f;
    note_reach(S, d, dmax, slid);
    if (slid > 0.0f) { S = add(S, mul(dir, slid)); E0 = add(E0, mul(dir, slid)); W0 = add(W0, mul(dir, slid)); d -= slid; }
    if (d < dmin) d = dmin;
    if (d > dmax) d = dmax;                                            /* still out of reach: hand stops short */
    V3 pole = g->pole_auto ? add(E0, v3(0.0f, -HANDS_POLE_DROP_M, 0.0f)) : v3(g->pole[0], g->pole[1], g->pole[2]);
    V3 u = sub(pole, S);
    u = sub(u, mul(dir, dot(u, dir)));
    if (!norm(&u)) { u = sub(E0, S); u = sub(u, mul(dir, dot(u, dir))); if (!norm(&u)) return 0; }
    float a = (L1 * L1 - L2 * L2 + d * d) / (2 * d), h2 = L1 * L1 - a * a;
    V3 E = add(add(S, mul(dir, a)), mul(u, h2 > 0 ? sqrtf(h2) : 0));
    V3 W = add(S, mul(dir, d));

    V3 up0 = sub(E0, S), fo0 = sub(W0, E0), up1 = sub(E, S), fo1 = sub(W, E);
    norm(&up0); norm(&fo0); norm(&up1); norm(&fo1);
    V3 n0 = cross(up0, fo0), n1 = cross(up1, fo1);
    if (!norm(&n0)) { n0 = row(&A[sh], 2); n0 = sub(n0, mul(up0, dot(n0, up0))); if (!norm(&n0)) return 0; }
    if (!norm(&n1)) { n1 = cross(up1, u); if (!norm(&n1)) return 0; }

    float R[3][3];
    delta_rot(R, up0, n0, up1, n1);
    rotate_rows(&A[sh], R); setrow(&A[sh], 3, S, 1);                    /* its own place, or slid (above) */
    delta_rot(R, fo0, n0, fo1, n1);
    rotate_rows(&A[el], R); setrow(&A[el], 3, E, 1);
    rotate_rows(&A[fa], R); setrow(&A[fa], 3, add(E, mul(fo1, Lf)), 1); /* twist joint: follows the elbow */
    Mat4 ride = A[wr];
    rotate_rows(&ride, R);                                              /* the wrist riding along with the forearm */
    if (g->use_rot) {                                                   /* the wrist turns with the controller... */
        V3 a = row(&ride, 1), b = row(&g->wrist, 1);
        a = sub(a, mul(fo1, dot(a, fo1))); b = sub(b, mul(fo1, dot(b, fo1)));
        if (len(a) > HANDS_TWIST_MIN_PROJ && len(b) > HANDS_TWIST_MIN_PROJ) {   /* ...and the forearm takes part of its roll */
            norm(&a); norm(&b);
            rotate_about(&A[fa], fo1, HANDS_TWIST_SHARE * atan2f(dot(cross(a, b), fo1), dot(a, b)));
        }
        A[wr] = g->wrist;
    } else A[wr] = ride;
    setrow(&A[wr], 3, W, 1);
    mod[sh] = mod[el] = mod[fa] = mod[wr] = 1;
    return 1;
}

/* Apply both hands to a pose. Recomputes every child of a moved joint (fingers, grapple helpers) from the
 * engine's own local matrices, then rewrites the skinning matrices of everything that moved.
 * jL/jR = {shoulder, elbow, forarm, wrist} indices (Alex: {16,17,18,19} and {44,45,46,47}). */
int hands_apply_to_pose(void *pose, const HandGoal *left, const HandGoal *right, const int jL[4], const int jR[4]) {
    char *P = (char *)pose;
    char *skel = *(char **)(P + OFF_POSE_SKELETON);
    if (!skel) return 0;
    unsigned n = *(unsigned *)(skel + OFF_SKEL_NJOINTS);
    Mat4 *L = *(Mat4 **)(P + OFF_POSE_LOCAL), *A = *(Mat4 **)(P + OFF_POSE_MODEL), *S = *(Mat4 **)(P + OFF_POSE_SKIN);
    const Mat4 *IB = *(Mat4 **)(skel + OFF_SKEL_INVBIND);
    const unsigned short *par = *(unsigned short **)(skel + OFF_SKEL_PARENTS);
    if (!L || !A || !S || !IB || !par || n == 0 || n > MAX_JOINTS) return 0;
    unsigned char mod[MAX_JOINTS] = { 0 }, set[MAX_JOINTS];
    int done = 0;
    if (left && left->valid) done |= solve_arm(A, jL[0], jL[1], jL[2], jL[3], left, mod);
    if (right && right->valid) done |= solve_arm(A, jR[0], jR[1], jR[2], jR[3], right, mod);
    if (!done) return 0;
    memcpy(set, mod, sizeof set);
    for (unsigned i = 1; i < n; i++)                                    /* parents come before children */
        if (!set[i] && mod[par[i]]) { matmul(&A[i], &L[i], &A[par[i]]); mod[i] = 1; }
    for (unsigned i = 0; i < n; i++)
        if (mod[i]) matmul(&S[i], &IB[i], &A[i]);
    return 1;
}

/* PRO-003 (2026-12-05): hide Alex's own head in first person. Only the skinning matrices S change (A stays as the
 * engine made it, so the root/head match in is_alex() keeps working): S = S x (shrink about the head joint), for the
 * head and its children, and with mode 2 the neck too. Mode 0 = off. */
int g_hide_head = 2;   /* 2026-12-05 live: 2 leaves less of the hood ring than 1 */
static void hide_head(void *pose) {
    char *P = (char *)pose;
    char *skel = *(char **)(P + OFF_POSE_SKELETON);
    Mat4 *A = *(Mat4 **)(P + OFF_POSE_MODEL), *S = *(Mat4 **)(P + OFF_POSE_SKIN);
    if (!skel || !A || !S || *(unsigned *)(skel + OFF_SKEL_NJOINTS) <= HEAD_LAST_JOINT) return;
    int first = g_hide_head >= 2 ? HEAD_NECK_JOINT : HEAD_FIRST_JOINT;
    V3 h = row(&A[g_hide_head >= 2 ? HEAD_NECK_JOINT : HEAD_FIRST_JOINT], 3);
    Mat4 M;                                                            /* v -> (v - h) * k + h */
    memset(&M, 0, sizeof M);
    M.m[0][0] = M.m[1][1] = M.m[2][2] = HEAD_SHRINK; M.m[3][3] = 1;
    setrow(&M, 3, mul(h, 1.0f - HEAD_SHRINK), 1);
    for (int j = first; j <= HEAD_LAST_JOINT; j++) {
        Mat4 base;
        matmul(&base, &(*(Mat4 **)(skel + OFF_SKEL_INVBIND))[j], &A[j]);   /* fresh S, so a second skin pass cannot shrink twice */
        matmul(&S[j], &base, &M);
    }
}

/* ---- the hook: one rel32 call patch, runs right before the skinner reads Pose->S --------------------- */
typedef void (__fastcall *SkinStartFn)(void *skinState, void *edx);
volatile LONG g_hands_applied, g_hands_alex_skins;
static volatile LONG g_seq;                 /* seqlock: odd while the headset side writes */
static HandGoal g_goal[2];                  /* model-space goals, written by hands_set_goals() */
static void *volatile g_alex_pose;          /* set each frame by the game-thread side (see note) */
static const int kL[4] = { 16, 17, 18, 19 }, kR[4] = { 44, 45, 46, 47 };

void *hands_alex_pose(void) { return g_alex_pose; }

/* Writer side (headset/game thread). Goals in Alex's MODEL space: wristModel = wristWorld x inverse(alexWorld). */
void hands_set_goals(void *alexPose, const HandGoal *left, const HandGoal *right) {
    InterlockedIncrement(&g_seq);
    if (left) g_goal[0] = *left; else g_goal[0].valid = 0;
    if (right) g_goal[1] = *right; else g_goal[1].valid = 0;
    g_alex_pose = alexPose;
    InterlockedIncrement(&g_seq);
}

/* what the hook sees, for the connector (2026-12-03: the first live run bent nothing; is it called, with which poses?) */
volatile LONG g_hands_skin_calls;
void *volatile g_hands_seen_pose[HANDS_SEEN_MAX];
volatile LONG g_hands_seen_joints[HANDS_SEEN_MAX];
static void note_pose(void *pose) {
    for (int i = 0; i < HANDS_SEEN_MAX; i++) {
        if (g_hands_seen_pose[i] == pose) return;
        if (!g_hands_seen_pose[i]) {
            const char *skel = *(char **)((char *)pose + OFF_POSE_SKELETON);
            g_hands_seen_joints[i] = skel ? (LONG)*(unsigned *)(skel + OFF_SKEL_NJOINTS) : -1;
            g_hands_seen_pose[i] = pose;
            return;
        }
    }
}
/* Alex's skins carry their own Poses (seen live 2026-12-03: the hook never saw his attribute Pose), and every human
 * shares the 67-joint skeleton, so a skin is his only when its root and head joints sit where his own Pose has them
 * (model space; the arms are not compared, since this very hook moves them). */
static int same_joint(const Mat4 *a, const Mat4 *b) {
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++)
            if (fabsf(a->m[r][c] - b->m[r][c]) > HANDS_MATCH_TOL) return 0;
    return 1;
}
static int is_alex(void *pose) {
    void *a = g_alex_pose;
    if (!a) return 0;
    if (pose == a) return 1;
    if (*(void **)((char *)pose + OFF_POSE_SKELETON) != *(void **)((char *)a + OFF_POSE_SKELETON)) return 0;
    const Mat4 *A = *(Mat4 **)((char *)pose + OFF_POSE_MODEL), *B = *(Mat4 **)((char *)a + OFF_POSE_MODEL);
    if (!A || !B) return 0;
    return same_joint(&A[HANDS_ROOT_JOINT], &B[HANDS_ROOT_JOINT]) && same_joint(&A[HANDS_HEAD_JOINT], &B[HANDS_HEAD_JOINT]);
}

/* which threads run the skin hook (the reader's tearing question: is it the camera hook's thread?) */
volatile LONG g_hands_skin_tid, g_hands_skin_tid_other;
void (*g_hands_note_skin)(void);

static void __fastcall skin_start_hook(void *skinState, void *edx) {
    void *pose = *(void **)((char *)skinState + OFF_SKINSTATE_POSE);
    LONG tid = (LONG)GetCurrentThreadId();
    if (tid != g_hands_skin_tid && InterlockedCompareExchange(&g_hands_skin_tid, tid, 0) != 0 && tid != g_hands_skin_tid)
        g_hands_skin_tid_other = tid;
    InterlockedIncrement(&g_hands_skin_calls);
    if (g_hands_note_skin) g_hands_note_skin();
    if (pose) note_pose(pose);
    if (pose && is_alex(pose)) {
        InterlockedIncrement(&g_hands_alex_skins);
        HandGoal g[2];
        LONG s0;
        do { s0 = g_seq; memcpy(g, g_goal, sizeof g); } while ((s0 & 1) || s0 != g_seq);
        if (hands_apply_to_pose(pose, &g[0], &g[1], kL, kR))   /* idempotent: safe for each of Alex's skins */
            InterlockedIncrement(&g_hands_applied);
        if (g_hide_head) hide_head(pose);
    }
    ((SkinStartFn)VA_SKIN_START)(skinState, edx);
}

/* Patch the one call site (5 bytes, rel32 only). Returns 1 on success, 0 if the bytes are not as expected. */
int hands_install(void) {
    unsigned char *p = (unsigned char *)VA_SKIN_START_CALL;
    static const unsigned char want[5] = { 0xE8, 0x2B, 0xFB, 0xFF, 0xFF };
    if (GetModuleHandleA("prototypeenginef.dll") != (HMODULE)0x10000000) return 0;
    if (memcmp(p, want, 5)) return 0;
    DWORD old;
    if (!VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    LONG rel = (LONG)((char *)skin_start_hook - (char *)(p + 5));
    memcpy(p + 1, &rel, 4);          /* not 4-byte aligned: install once at start-up, before the first frame */
    VirtualProtect(p + 1, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return 1;
}
