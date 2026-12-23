/* view_yaw_selftest.c - the decoupled turn (2026-12-23). No game, no headset.
 *
 * Plays a camera through the shipped code (view_yaw.c, and headpose.c's levelling, included here to reach its
 * per-frame state) and checks where the wearer ends up looking IN THE WORLD, plus the eye's lean and the pad's walk:
 *   1. the game swings its camera (an attack), the player is not turning: the view, the lean and the walking direction
 *      stay where they were, with the camera level or tilted, and across the +-180 deg seam;
 *   2. the player turns with the stick: the view turns with the camera, also after a swing;
 *   3. a swing WHILE the player turns goes through (it cannot be told apart);
 *   4. a cut (heading or place jumps) is taken as it is; 5. switched off, the view follows the game's camera.
 * -DPLANT_NO_HOLD=1 feeds the levelling 0 instead of the held turn: it must FAIL. Exit 0 = all passed. */
#include "../src/headpose.c"
#include <stdio.h>

void log_msg(const char *fmt, ...) { (void)fmt; }
#define DEG 57.29577951308232

static int fails, checks;
static void check(int ok, const char *what) { checks++; if (!ok) { fails++; printf("FAIL  %s\n", what); } }

static void cam(float C[16], double yaw_deg, double pitch_deg, double px) {
    double y = yaw_deg / DEG, p = pitch_deg / DEG;                            /* pitch > 0 = looking down */
    double f[3] = { sin(y) * cos(p), -sin(p), cos(y) * cos(p) }, r[3] = { cos(y), 0, -sin(y) };
    double u[3] = { sin(y) * sin(p), cos(p), cos(y) * sin(p) };
    for (int i = 0; i < 3; i++) { C[i] = (float)r[i]; C[4 + i] = (float)u[i]; C[8 + i] = (float)f[i]; }
    C[3] = C[7] = C[11] = 0; C[15] = 1;
    C[12] = (float)px; C[13] = 22.7f; C[14] = -140.0f;
}
static double diff(double a, double b) { return fabs(remainder(a - b, 360.0)); }

typedef struct { double look, up_y, lean, walk; } Seen;       /* world headings in degrees; up_y = the head's up */
static ViewYaw vy;

/* one frame of the game; the head is turned head_deg to the right, leaning 0.3 m the way it faces */
static Seen frame_at(double yaw, double pitch, double px, int turning, int on, double head_deg) {
    float C[16];
    Seen s;
    cam(C, yaw, pitch, px);
    double off = view_yaw_step(&vy, C, turning, on);
#ifdef PLANT_NO_HOLD
    level_frame(C, 0.0);
#else
    level_frame(C, off);
#endif
    HeadPose h;
    memset(&h, 0, sizeof h);
    double a = head_deg / DEG;
    h.has_rot = 1;
    h.rot[0] = cos(a); h.rot[2] = -sin(a); h.rot[4] = 1; h.rot[6] = sin(a); h.rot[8] = cos(a);
    h.x_m = 0.3 * sin(a); h.z_m = 0.3 * cos(a);
    g_xr_scale = 1.0f;
    headpose_tracked_to_cam(&h);
    double fw[3], up[3], d[3];
    for (int c = 0; c < 3; c++) {
        fw[c] = h.rot[6] * C[c] + h.rot[7] * C[4 + c] + h.rot[8] * C[8 + c];
        up[c] = h.rot[3] * C[c] + h.rot[4] * C[4 + c] + h.rot[5] * C[8 + c];
        d[c] = h.x_m * C[c] + h.y_m * C[4 + c] + h.z_m * C[8 + c];
    }
    s.look = atan2(fw[0], fw[2]) * DEG;
    s.up_y = up[1];
    s.lean = atan2(d[0], d[2]) * DEG;
    /* the pad: stick straight forward; the game walks along its own camera's heading */
    XrPadMap m;
    PadState p;
    QuestSample q;
    XrPadOpts o = { 1, 0, 1, (float)off };
    memset(&m, 0, sizeof m);
    memset(&q, 0, sizeof q);
    q.ly = 1.0f; q.head_yaw = (float)a;
    xrpad_map(&m, &q, &o, 1, 0, &p);
    s.walk = yaw + atan2(p.lx, p.ly) * DEG;
    return s;
}
static void expect(Seen s, double want, const char *what) {
    char b[200];
    _snprintf(b, sizeof b, "%s: look %.2f lean %.2f walk %.2f, wanted %.2f", what, s.look, s.lean, s.walk, want);
    check(diff(s.look, want) < 0.05 && diff(s.lean, want) < 0.05 && diff(s.walk, want) < 0.1 && fabs(s.up_y - 1) < 1e-4, b);
}

int main(void) {
    static const double starts[] = { 0, 100, 175, -178 }, pitches[] = { 0, 12, 55 }, heads[] = { 0, 40, -110 };
    for (int a = 0; a < 4; a++) for (int b = 0; b < 3; b++) for (int c = 0; c < 3; c++) {
        double yaw = starts[a], pit = pitches[b], head = heads[c], px = 0;
        memset(&vy, 0, sizeof vy);
        expect(frame_at(yaw, pit, px, 0, 1, head), yaw + head, "start");
        for (int i = 0; i < 20; i++) expect(frame_at(yaw += 5, pit, px += 0.2, 0, 1, head), starts[a] + head, "the game swings, the view stays");
        for (int i = 0; i < 10; i++) expect(frame_at(yaw -= 3, pit, px, 1, 1, head), starts[a] + head - 3 * (i + 1), "the player turns, the view turns");
        yaw += 170;
        expect(frame_at(yaw, pit, px, 0, 1, head), yaw + head, "a cut to another heading is taken");
        yaw += 10;
        expect(frame_at(yaw, pit, px, 0, 1, head), yaw - 10 + head, "and holding goes on from there");
        expect(frame_at(yaw, pit, px += 50, 0, 1, head), yaw + head, "a cut to another place is taken");
        frame_at(yaw += 10, pit, px, 0, 1, head);
        expect(frame_at(yaw, pit, px, 0, 0, head), yaw + head, "switched off: the game's camera leads");
        yaw += 10;
        expect(frame_at(yaw, pit, px, 0, 0, head), yaw + head, "and keeps leading");
    }
    float up[16];
    cam(up, 0, 90, 0);
    memset(&vy, 0, sizeof vy);
    vy.off = 0.4;
    up[8] = up[10] = 0;
    check(view_yaw_step(&vy, up, 0, 1) == 0.4, "straight down has no heading: keep the last");
    printf("view yaw: %d checks, %d failed\nRESULT: %s\n", checks, fails, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
