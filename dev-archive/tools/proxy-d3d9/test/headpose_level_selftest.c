/* headpose_level_selftest.c - 2026-12-17 (Tefa: "prototype really needs a setting for the world scale ... plus the
 * world dissapears around me with just head movement"). No game, no headset.
 *
 * Checks, with the chase camera turned and tilted the way it is in play (looking down at Alex):
 *   1. a level head stays level in the world (the head's turn is levelled, as before);
 *   2. a lean forward / step sideways / rise of the real head moves the eye LEVEL in the world, along the camera's
 *      heading (until b016 it went along the tilted camera axes, into the street);
 *   3. the controllers get the same treatment (a grip held level in front stays level and in front);
 *   4. the world scale divides the movement (2 = half as far), and a nonsense scale counts as 1;
 *   5. culling reads back exactly the pose that was written (current_pose == published pose), and nothing once the
 *      writing stops.
 * The test includes headpose.c itself to reach its frame-local state. -DPLANT_NO_LEVEL_MOVE=1 plants the old
 * behaviour (movement not levelled): that build must FAIL.
 * Build: see test/run_tests.sh. Exit 0 = pass. */
#include "../src/headpose.c"

#include <stdio.h>

void log_msg(const char *fmt, ...) { (void)fmt; }

#ifdef PLANT_NO_LEVEL_MOVE
/* the old code: only the rotation was levelled */
#define LEVEL_UNDER_TEST(h) do { double x = (h)->x_m, y = (h)->y_m, z = (h)->z_m; headpose_tracked_to_cam(h); \
    (h)->x_m = x / g_xr_scale; (h)->y_m = y / g_xr_scale; (h)->z_m = z / g_xr_scale; } while (0)
#else
#define LEVEL_UNDER_TEST(h) headpose_tracked_to_cam(h)
#endif

static int fails, checks;
static void check(int ok, const char *what) {
    checks++;
    if (!ok) { fails++; printf("FAIL: %s\n", what); }
}

/* camera->world, rows = camera right, up, forward (left-handed, forward +z) in the world, then position */
static void make_cam(float C[16], double yaw_deg, double pitch_deg) {
    double y = yaw_deg / 57.29578, p = pitch_deg / 57.29578;   /* pitch > 0 = looking down */
    double f[3] = { sin(y) * cos(p), -sin(p), cos(y) * cos(p) };
    double r[3] = { cos(y), 0, -sin(y) };
    double u[3] = { f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0] };
    if (u[1] < 0) for (int i = 0; i < 3; i++) u[i] = -u[i];
    for (int i = 0; i < 3; i++) { C[i] = (float)r[i]; C[4 + i] = (float)u[i]; C[8 + i] = (float)f[i]; }
    C[3] = C[7] = C[11] = 0;
    C[12] = 1834.5f; C[13] = 22.7f; C[14] = -1422.25f; C[15] = 1;
}

static void to_world_dir(const double v[3], const float C[16], double out[3]) {
    for (int c = 0; c < 3; c++) out[c] = v[0] * C[c] + v[1] * C[4 + c] + v[2] * C[8 + c];
}

static HeadPose ident(void) {
    HeadPose h;
    memset(&h, 0, sizeof h);
    h.has_rot = 1;
    h.rot[0] = h.rot[4] = h.rot[8] = 1;
    return h;
}

int main(void) {
    char what[160];
    static const double pitches[] = { -20, 0, 15, 38, 68 };
    static const double yaws[] = { 0, 40, -135 };
    for (unsigned a = 0; a < sizeof yaws / sizeof *yaws; a++)
        for (unsigned b = 0; b < sizeof pitches / sizeof *pitches; b++) {
            float C[16];
            make_cam(C, yaws[a], pitches[b]);
            double heading[3] = { sin(yaws[a] / 57.29578), 0, cos(yaws[a] / 57.29578) };
            double right[3] = { cos(yaws[a] / 57.29578), 0, -sin(yaws[a] / 57.29578) };
            g_xr_scale = 1.0f;
            level_frame(C, 0.0);

            /* 1. a level head: its forward in the world is the heading, its up is world up */
            HeadPose h = ident();
            LEVEL_UNDER_TEST(&h);
            double fw[3], up[3], rf[3] = { h.rot[6], h.rot[7], h.rot[8] }, ru[3] = { h.rot[3], h.rot[4], h.rot[5] };
            to_world_dir(rf, C, fw);
            to_world_dir(ru, C, up);
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: level head looks along the heading", yaws[a], pitches[b]);
            check(fabs(fw[0] - heading[0]) < 1e-5 && fabs(fw[1]) < 1e-5 && fabs(fw[2] - heading[2]) < 1e-5, what);
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: level head's up is world up", yaws[a], pitches[b]);
            check(fabs(up[1] - 1) < 1e-5, what);

            /* 2. lean 0.3 m forward, 0.2 m right, 0.1 m up: level in the world, along heading / right / up */
            h = ident();
            h.z_m = 0.3; h.x_m = 0.2; h.y_m = 0.1;
            LEVEL_UNDER_TEST(&h);
            double d[3] = { h.x_m, h.y_m, h.z_m }, dw[3];
            to_world_dir(d, C, dw);
            double want[3];
            for (int i = 0; i < 3; i++) want[i] = 0.3 * heading[i] + 0.2 * right[i];
            want[1] += 0.1;
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: lean forward/right/up moves the eye level", yaws[a], pitches[b]);
            check(fabs(dw[0] - want[0]) < 1e-5 && fabs(dw[1] - want[1]) < 1e-5 && fabs(dw[2] - want[2]) < 1e-5, what);

            /* 3. a controller 0.4 m in front, 0.25 m down, held level: in the world, in front along the heading */
            HeadPose g = ident();
            g.z_m = 0.4; g.y_m = -0.25;
            LEVEL_UNDER_TEST(&g);
            double gd[3] = { g.x_m, g.y_m, g.z_m }, gw[3], gf[3] = { g.rot[6], g.rot[7], g.rot[8] }, gfw[3];
            to_world_dir(gd, C, gw);
            to_world_dir(gf, C, gfw);
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: controller sits in front, 0.25 m down", yaws[a], pitches[b]);
            check(fabs(gw[0] - 0.4 * heading[0]) < 1e-5 && fabs(gw[1] + 0.25) < 1e-5 && fabs(gw[2] - 0.4 * heading[2]) < 1e-5, what);
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: controller held level points along the heading", yaws[a], pitches[b]);
            check(fabs(gfw[1]) < 1e-5, what);

            /* 4. world scale */
            g_xr_scale = 2.0f;
            h = ident(); h.z_m = 0.3;
            LEVEL_UNDER_TEST(&h);
            double s2[3] = { h.x_m, h.y_m, h.z_m }, s2w[3];
            to_world_dir(s2, C, s2w);
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: world scale 2 halves a lean", yaws[a], pitches[b]);
            check(fabs(sqrt(s2w[0] * s2w[0] + s2w[1] * s2w[1] + s2w[2] * s2w[2]) - 0.15) < 1e-5, what);
            g_xr_scale = -3.0f;
            h = ident(); h.z_m = 0.3;
            LEVEL_UNDER_TEST(&h);
            _snprintf(what, sizeof what, "yaw %.0f pitch %.0f: a nonsense world scale counts as 1", yaws[a], pitches[b]);
            check(fabs(sqrt(h.x_m * h.x_m + h.y_m * h.y_m + h.z_m * h.z_m) - 0.3) < 1e-5, what);
            g_xr_scale = 1.0f;
        }

    /* 6. the culling planes' camera->world equals what the picture is drawn with: C x slot = H x C */
    {
        float C[16], slot[16], m[16];
        make_cam(C, 40, 30);
        HeadPose hh = ident();
        double a = 0.7;
        hh.rot[0] = cos(a); hh.rot[2] = -sin(a); hh.rot[6] = sin(a); hh.rot[8] = cos(a);
        hh.x_m = 0.1; hh.y_m = 0.45; hh.z_m = 0.2;
        headpose_slot(C, &hh, slot);
        headpose_culling_camera(C, &hh, m);
        double worst = 0;
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
            double v = 0;
            for (int k = 0; k < 4; k++) v += (double)C[i * 4 + k] * slot[k * 4 + j];
            double e = fabs(v - m[i * 4 + j]) / (fabs(v) > 1 ? fabs(v) : 1);
            if (e > worst) worst = e;
        }
        check(worst < 1e-4, "culling camera = C x slot (what View::SetupCamera draws with)");
    }

    /* 5. culling reads the pose that was written */
    HeadPose w = ident(), r;
    w.x_m = 0.11; w.y_m = -0.22; w.z_m = 0.33; w.rot[0] = 0.8; w.rot[2] = 0.6; w.rot[6] = -0.6; w.rot[8] = 0.8;
    check(!current_pose(&r), "nothing published yet: culling untouched");
    publish_used(&w);
    check(current_pose(&r) && !memcmp(&r, &w, sizeof w), "culling reads exactly the written pose");
    w.z_m = 0.5;
    publish_used(&w);
    check(current_pose(&r) && r.z_m == 0.5, "the next frame's pose replaces it");
    publish_used(NULL);
    check(!current_pose(&r), "writing stopped: culling back to the game's own camera");

    printf("headpose level: %d checks, %d failed\nRESULT: %s\n", checks, fails, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
