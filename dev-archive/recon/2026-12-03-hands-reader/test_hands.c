/* test_hands.c - offline check of hands_ik.c against Alex's rest skeleton (i686 build; no game involved). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "hands_ik.c"
static Mat4 Lm[67], Am[67], Sm[67], IB[67]; static unsigned short par[67];
static void inv_rigid(Mat4 *o, const Mat4 *m) { hands_rigid_inverse(o, m); }
int main(int argc, char **argv) {
    FILE *f = fopen(argc > 1 ? argv[1] : "extract/alex_body_rest.bin", "rb"); unsigned n; if (!f || fread(&n, 4, 1, f) != 1) return 2;
    for (unsigned i = 0; i < n; i++) { unsigned p; if (fread(&p, 4, 1, f) != 1 || fread(&Lm[i], 64, 1, f) != 1) return 2; par[i] = (unsigned short)p; }
    for (unsigned i = 0; i < n; i++) { if (i == 0) Am[0] = Lm[0]; else matmul(&Am[i], &Lm[i], &Am[par[i]]); inv_rigid(&IB[i], &Am[i]); }
    for (unsigned i = 0; i < n; i++) matmul(&Sm[i], &IB[i], &Am[i]);
    struct { char b[0x50]; } pose; char skel[0x50]; memset(&pose, 0, sizeof pose); memset(skel, 0, sizeof skel);
    *(unsigned *)(skel + 8) = n; *(void **)(skel + 0x3c) = IB; *(void **)(skel + 0x40) = par;
    *(void **)(pose.b + 0x0c) = skel; *(void **)(pose.b + 0x30) = Lm; *(void **)(pose.b + 0x34) = Am; *(void **)(pose.b + 0x38) = Sm;
    Mat4 fingerRel0; { Mat4 iw; hands_rigid_inverse(&iw, &Am[19]); matmul(&fingerRel0, &Am[22], &iw); }
    HandGoal gl = { 1 }, gr = { 0 };
    gl.wrist = Am[19];                                   /* rest wrist orientation, moved forward and up */
    gl.wrist.m[3][0] = 0.25f; gl.wrist.m[3][1] = 1.35f; gl.wrist.m[3][2] = -0.40f;
    gl.pole = v3(0.6f, 0.9f, 0.3f);
    int ok = hands_apply_to_pose(&pose, &gl, &gr, kL, kR);
    V3 S = row(&Am[16], 3), E = row(&Am[17], 3), F = row(&Am[18], 3), W = row(&Am[19], 3);
    printf("applied %d  wrist (%.3f %.3f %.3f)  upper %.4f  forearm %.4f  elbow->forarm %.4f\n", ok, W.x, W.y, W.z,
           len(sub(E, S)), len(sub(W, E)), len(sub(F, E)));
    float orth = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float d = dot(row(&Am[16], i), row(&Am[16], j)); orth = fmaxf(orth, fabsf(d - (i == j))); }
    printf("shoulder frame orthonormal err %.2e\n", orth);
    V3 x = row(&Am[16], 0), up = sub(E, S); norm(&up); printf("shoulder +X . upper-arm dir = %.4f (want 1)\n", dot(x, up));
    V3 xe = row(&Am[17], 0), fo = sub(W, E); norm(&fo); printf("elbow +X . forearm dir     = %.4f (want 1)\n", dot(xe, fo));
    Mat4 iw, rel; hands_rigid_inverse(&iw, &Am[19]); matmul(&rel, &Am[22], &iw);
    float fe = 0; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) fe = fmaxf(fe, fabsf(rel.m[i][j] - fingerRel0.m[i][j]));
    printf("index fingertip relative to wrist changed by %.2e (want 0)\n", fe);
    float se = 0; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) se = fmaxf(se, fabsf(Sm[30 + 15].m[i][j] - (i == j)));
    printf("S[45] (Elbow_R, not driven) identity err %.2e (want 0)\n", se);
    Mat4 chk; matmul(&chk, &IB[19], &Am[19]); float sk = 0; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) sk = fmaxf(sk, fabsf(chk.m[i][j] - Sm[19].m[i][j]));
    printf("S[19] == invBind x A err %.2e\n", sk);
    int again = hands_apply_to_pose(&pose, &gl, &gr, kL, kR); V3 E2 = row(&Am[17], 3);
    printf("re-apply %d: elbow moved %.2e (idempotent, want ~0)\n", again, len(sub(E2, E)));
    return 0;
}
