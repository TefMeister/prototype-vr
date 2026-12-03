/* hands_ik.c - (reader, 2026-12-03, static only: compile-checked, NOT run, NOT in the proxy build)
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

typedef struct { float m[4][4]; } Mat4;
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

/* ---- one arm ---------------------------------------------------------------------------------------- */
typedef struct {
    int valid;
    Mat4 wrist;     /* wanted Wrist joint matrix in Alex's MODEL space (rows = joint axes, row 3 = position) */
    V3 pole;        /* model-space point the elbow should bend towards (e.g. shoulder + (+-0.3, -0.6, +0.3)) */
} HandGoal;

/* Overwrites A[] for shoulder, elbow, forarm, wrist; marks them in `mod`. Returns 1 if written. */
static int solve_arm(Mat4 *A, int sh, int el, int fa, int wr, const HandGoal *g, unsigned char *mod) {
    V3 S = row(&A[sh], 3), E0 = row(&A[el], 3), F0 = row(&A[fa], 3), W0 = row(&A[wr], 3);
    float L1 = len(sub(E0, S)), L2 = len(sub(W0, E0)), Lf = len(sub(F0, E0));
    if (L1 < 0.05f || L2 < 0.05f) return 0;
    V3 T = row(&g->wrist, 3), dir = sub(T, S);
    float d = len(dir);
    if (!norm(&dir)) return 0;
    float dmin = fabsf(L1 - L2) + 1e-3f, dmax = (L1 + L2) * 0.999f;
    if (d < dmin) d = dmin;
    if (d > dmax) d = dmax;                                            /* out of reach: hand stops short */
    V3 u = sub(g->pole, S);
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
    rotate_rows(&A[sh], R);                                             /* shoulder keeps its position  */
    delta_rot(R, fo0, n0, fo1, n1);
    rotate_rows(&A[el], R); setrow(&A[el], 3, E, 1);
    rotate_rows(&A[fa], R); setrow(&A[fa], 3, add(E, mul(fo1, Lf)), 1); /* twist joint: follows the elbow */
    A[wr] = g->wrist; setrow(&A[wr], 3, W, 1);                          /* wrist turns with the controller */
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

/* ---- the hook: one rel32 call patch, runs right before the skinner reads Pose->S --------------------- */
typedef void (__fastcall *SkinStartFn)(void *skinState, void *edx);
static volatile LONG g_seq;                 /* seqlock: odd while the headset side writes */
static HandGoal g_goal[2];                  /* model-space goals, written by hands_set_goals() */
static void *volatile g_alex_pose;          /* set each frame by the game-thread side (see note) */
static const int kL[4] = { 16, 17, 18, 19 }, kR[4] = { 44, 45, 46, 47 };

/* Writer side (headset/game thread). Goals in Alex's MODEL space: wristModel = wristWorld x inverse(alexWorld). */
void hands_set_goals(void *alexPose, const HandGoal *left, const HandGoal *right) {
    InterlockedIncrement(&g_seq);
    if (left) g_goal[0] = *left; else g_goal[0].valid = 0;
    if (right) g_goal[1] = *right; else g_goal[1].valid = 0;
    g_alex_pose = alexPose;
    InterlockedIncrement(&g_seq);
}

static void __fastcall skin_start_hook(void *skinState, void *edx) {
    void *pose = *(void **)((char *)skinState + OFF_SKINSTATE_POSE);
    if (pose && pose == g_alex_pose) {
        HandGoal g[2];
        LONG s0;
        do { s0 = g_seq; memcpy(g, g_goal, sizeof g); } while ((s0 & 1) || s0 != g_seq);
        hands_apply_to_pose(pose, &g[0], &g[1], kL, kR);   /* idempotent: safe for each of Alex's skins */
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
