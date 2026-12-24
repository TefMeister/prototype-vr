/* hands_twist_selftest.c - the wrist turns with the controller (PRO-002, 2026-12-05). No game, no headset.
 * A stand-in pose carries Alex's two arm chains at their rest frames (model space, measured from alex.p3d by the
 * hands reader, dev-archive/recon/2026-12-03-hands-reader/alex_arm_bones.txt) and one finger joint per hand.
 * Checks: a controller held straight ahead gives a hand pointing ahead, thumb side up, palm facing in (both hands);
 * the IK puts the wrist on the goal with the goal's turn; a 45 deg roll of one controller rolls only that hand by 45 deg
 * and its forearm twist joint by half; re-applying changes nothing.
 * -DPLANT_MIRROR=1 feeds a mirrored grip frame (+X flipped): it must FAIL. Exit 0 = all passed. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/hands_ik.c"

#define NJ 67
static Mat4 Lm[NJ], Am[NJ], Sm[NJ], IB[NJ];
static unsigned short par[NJ];
static int fails;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static int near3(V3 a, V3 b, float tol) { return len(sub(a, b)) < tol; }

static void set_frame(int j, float r[3][3], V3 p) {
    for (int i = 0; i < 3; i++) setrow(&Am[j], i, v3(r[i][0], r[i][1], r[i][2]), 0);
    setrow(&Am[j], 3, p, 1);
}

/* rest frames, rows = joint x, y, z axes; positions in metres (alex_arm_bones.txt, MODEL-SPACE REST FRAMES) */
static void build_pose(void) {
    for (int i = 0; i < NJ; i++) { memset(&Am[i], 0, sizeof(Mat4)); for (int k = 0; k < 4; k++) Am[i].m[k][k] = 1; par[i] = 0; }
    float shL[3][3] = { { 0.508f, -0.86f, -0.038f }, { -0.055f, 0.011f, -0.998f }, { 0.859f, 0.51f, -0.042f } };
    float elL[3][3] = { { 0.482f, -0.834f, -0.267f }, { -0.171f, 0.21f, -0.963f }, { 0.859f, 0.51f, -0.042f } };
    float wrL[3][3] = { { 0.521f, -0.78f, -0.347f }, { 0.009f, 0.411f, -0.912f }, { 0.854f, 0.471f, 0.221f } };
    float shR[3][3] = { { 0.508f, 0.86f, 0.038f }, { -0.055f, -0.011f, 0.998f }, { 0.859f, -0.51f, 0.042f } };
    float elR[3][3] = { { 0.482f, 0.834f, 0.267f }, { -0.171f, -0.21f, 0.963f }, { 0.859f, -0.51f, 0.042f } };
    float wrR[3][3] = { { 0.521f, 0.78f, 0.347f }, { 0.009f, -0.411f, 0.912f }, { 0.854f, -0.471f, -0.221f } };
    V3 SL = v3(0.214f, 1.517f, 0.045f), EL = v3(0.363f, 1.264f, 0.033f), WL = v3(0.506f, 1.016f, -0.046f);
    V3 SR = v3(-0.214f, 1.517f, 0.045f), ER = v3(-0.363f, 1.264f, 0.033f), WR = v3(-0.506f, 1.016f, -0.046f);
    set_frame(16, shL, SL); set_frame(17, elL, EL); set_frame(19, wrL, WL);
    set_frame(18, elL, add(EL, mul(sub(WL, EL), 0.1544f / 0.2965f)));
    set_frame(44, shR, SR); set_frame(45, elR, ER); set_frame(47, wrR, WR);
    set_frame(46, elR, add(ER, mul(sub(WR, ER), 0.1544f / 0.2965f)));
    par[16] = 15; par[17] = 16; par[18] = 17; par[19] = 18; par[20] = 19;
    par[44] = 43; par[45] = 44; par[46] = 45; par[47] = 46; par[48] = 47;
    Am[20] = Am[19]; setrow(&Am[20], 3, add(WL, mul(row(&Am[19], 0), 0.095f)), 1);    /* left finger base: +X  */
    Am[48] = Am[47]; setrow(&Am[48], 3, add(WR, mul(row(&Am[47], 0), -0.095f)), 1);   /* right finger base: -X */
    for (int i = 0; i < NJ; i++) {                                     /* locals and inverse binds from the frames */
        Mat4 ip;
        if (i && par[i]) { hands_rigid_inverse(&ip, &Am[par[i]]); matmul(&Lm[i], &Am[i], &ip); } else Lm[i] = Am[i];
        hands_rigid_inverse(&IB[i], &Am[i]);
        matmul(&Sm[i], &IB[i], &Am[i]);
    }
}

/* a grip frame in Alex's model space (he faces -Z, his right is -X, up +Y): forward f, rolled by roll_deg about f */
static Mat4 grip(V3 at, float roll_deg) {
    V3 right = v3(-1, 0, 0), up = v3(0, 1, 0), f = v3(0, 0, -1);
    float t = roll_deg * 3.14159265f / 180.0f;
    V3 r2 = add(mul(right, cosf(t)), mul(cross(f, right), sinf(t)));   /* Rodrigues, right is perpendicular to f */
    V3 u2 = add(mul(up, cosf(t)), mul(cross(f, up), sinf(t)));
#if PLANT_MIRROR
    r2 = mul(r2, -1.0f);
#endif
    Mat4 K;
    setrow(&K, 0, r2, 0); setrow(&K, 1, u2, 0); setrow(&K, 2, f, 0); setrow(&K, 3, at, 1);
    return K;
}

static float angle_about(V3 a, V3 b, V3 k) {                      /* signed angle a -> b about k, degrees */
    a = sub(a, mul(k, dot(a, k))); b = sub(b, mul(k, dot(b, k))); norm(&a); norm(&b);
    return atan2f(dot(cross(a, b), k), dot(a, b)) * 180.0f / 3.14159265f;
}

int main(void) {
    static const int jL[4] = { 16, 17, 18, 19 }, jR[4] = { 44, 45, 46, 47 };
    char pose[0x50], skel[0x50];
    memset(pose, 0, sizeof pose); memset(skel, 0, sizeof skel);
    *(unsigned *)(skel + 8) = NJ; *(void **)(skel + 0x3c) = IB; *(void **)(skel + 0x40) = par;
    *(void **)(pose + 0x0c) = skel; *(void **)(pose + 0x30) = Lm; *(void **)(pose + 0x34) = Am; *(void **)(pose + 0x38) = Sm;
    const V3 fwd = v3(0, 0, -1), up = v3(0, 1, 0), inL = v3(-1, 0, 0), inR = v3(1, 0, 0);

    /* 1. straight-ahead controllers -> hands straight ahead, thumb side up, palms facing in */
    Mat4 KL = grip(v3(0.25f, 1.25f, -0.40f), 0), KR = grip(v3(-0.25f, 1.25f, -0.40f), 0), WLg, WRg;
    hands_wrist_from_grip(&WLg, &KL, 0, 0.08f, 0.02f);
    hands_wrist_from_grip(&WRg, &KR, 1, 0.08f, 0.02f);
    check(near3(row(&WLg, 0), fwd, 1e-4f) && near3(row(&WLg, 1), up, 1e-4f), "left: fingers (+X) ahead, index side (+Y) up");
    check(near3(mul(row(&WLg, 2), -1), inL, 1e-4f), "left: palm (-Z) faces in, towards his right");
    check(near3(mul(row(&WRg, 0), -1), fwd, 1e-4f) && near3(mul(row(&WRg, 1), -1), up, 1e-4f), "right: fingers (-X) ahead, index side (-Y) up");
    check(near3(row(&WRg, 2), inR, 1e-4f), "right: palm (+Z) faces in, towards his left");
    check(near3(row(&WLg, 3), v3(0.25f + 0.02f, 1.25f, -0.40f + 0.08f), 1e-4f), "left wrist 8 cm behind the grip, 2 cm out from the palm");
    check(near3(row(&WRg, 3), v3(-0.25f - 0.02f, 1.25f, -0.40f + 0.08f), 1e-4f), "right wrist 8 cm behind the grip, 2 cm out from the palm");

    /* 2. the IK puts both wrists on their goals with the goals' turn */
    build_pose();
    HandGoal gl = { 0 }, gr = { 0 };
    gl.valid = gr.valid = 1; gl.use_rot = gr.use_rot = 1;
    gl.pole[0] = 0.6f; gl.pole[1] = 0.9f; gl.pole[2] = 0.3f;     /* fixed elbow aims: the game's pole_auto follows the */
    gr.pole[0] = -0.6f; gr.pole[1] = 0.9f; gr.pole[2] = 0.3f;    /* animated elbow, which is fresh every frame there   */
    gl.wrist = WLg; gr.wrist = WRg;
    float up0 = len(sub(row(&Am[17], 3), row(&Am[16], 3)));
    check(hands_apply_to_pose(pose, &gl, &gr, jL, jR) == 1, "applied");
    float rotErr = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 3; c++) rotErr = fmaxf(rotErr, fabsf(Am[19].m[r][c] - WLg.m[r][c]));
    check(rotErr < 1e-4f, "left wrist joint = the goal (turn and place)");
    check(fabsf(len(sub(row(&Am[17], 3), row(&Am[16], 3))) - up0) < 1e-4f, "upper arm keeps its length");
    check(near3(row(&Am[20], 3), add(row(&WLg, 3), mul(fwd, 0.095f)), 1e-3f), "left finger base sits 9.5 cm ahead of the wrist");
    check(near3(row(&Am[48], 3), add(row(&WRg, 3), mul(fwd, 0.095f)), 1e-3f), "right finger base sits 9.5 cm ahead of the wrist");
    Mat4 faL0 = Am[18], wrR0 = Am[47], faR0 = Am[46];

    /* 3. roll the LEFT controller 45 deg about its forward: only the left hand rolls 45, its forearm twist 22.5 */
    Mat4 KL45 = grip(v3(0.25f, 1.25f, -0.40f), 45), WL45;
    hands_wrist_from_grip(&WL45, &KL45, 0, 0.08f, 0.02f);
    gl.wrist = WL45;
    hands_apply_to_pose(pose, &gl, &gr, jL, jR);
    float wroll = angle_about(row(&WLg, 1), row(&Am[19], 1), fwd);
    V3 bone = sub(row(&Am[19], 3), row(&Am[17], 3)); norm(&bone);
    float froll = angle_about(row(&faL0, 1), row(&Am[18], 1), bone);
    printf("      left wrist rolled %.2f deg, its forearm twist %.2f deg\n", wroll, froll);
    check(fabsf(fabsf(wroll) - 45.0f) < 0.1f, "left hand rolled 45 deg");
    check(fabsf(froll - 0.5f * wroll) < 0.5f, "left forearm twist took half the roll");
    float rmove = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 3; c++)
        rmove = fmaxf(rmove, fmaxf(fabsf(Am[47].m[r][c] - wrR0.m[r][c]), fabsf(Am[46].m[r][c] - faR0.m[r][c])));
    check(rmove < 1e-5f, "right hand and forearm did not move");

    /* 4. idempotent */
    Mat4 w1 = Am[19], f1 = Am[18];
    hands_apply_to_pose(pose, &gl, &gr, jL, jR);
    float d = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 3; c++) d = fmaxf(d, fmaxf(fabsf(Am[19].m[r][c] - w1.m[r][c]), fabsf(Am[18].m[r][c] - f1.m[r][c])));
    check(d < 1e-4f, "re-applying the same goals changes nothing");

    /* 5. his shoulder swung back 0.4 m (the fighting stance): the hand still gets to the controller, the arm keeps its length */
    for (int side = 0; side < 2; side++) {
        build_pose();
        const int *j = side ? jR : jL;
        for (int k = 0; k < 4; k++) setrow(&Am[j[k]], 3, add(row(&Am[j[k]], 3), v3(0, 0, 0.4f)), 1);
        const Mat4 *want = side ? &WRg : &WLg;
        float need = len(sub(row(want, 3), row(&Am[j[0]], 3)));
        gl.wrist = WLg; gr.wrist = WRg;
        hands_apply_to_pose(pose, &gl, &gr, jL, jR);
        V3 s = row(&Am[j[0]], 3), e = row(&Am[j[1]], 3), w = row(&Am[j[3]], 3);
        printf("      %s: controller %.2f m from the shoulder, arm %.2f m\n", side ? "right" : "left", need, 0.2938f + 0.2965f);
        check(need > 0.65f, "(the case is really out of reach)");
        check(near3(w, row(want, 3), 1e-3f), "out of reach: the hand is on the controller");
        check(fabsf(len(sub(e, s)) - 0.294f) < 0.003f && fabsf(len(sub(w, e)) - 0.2965f) < 0.003f, "... and the arm keeps its length");
    }

    printf(fails ? "hands twist: %d FAILED\n" : "hands twist: all passed\n", fails);
    return fails ? 1 : 0;
}
