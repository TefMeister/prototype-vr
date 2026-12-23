/* view_yaw.c - see view_yaw.h. Checked by test/view_yaw_selftest.c. */
#include "view_yaw.h"
#include <math.h>

/* ---- Settings ------------------------------------------------------------------------------------------------- */
#define CUT_DEG       30.0       /* the camera's heading jumps further than this in one frame: a cut, not a swing  */
#define CUT_M         8.0        /* ... or its place does (falling fast is about 2 m a frame at 30 frames)         */
#define MIN_LEVEL     1e-3       /* looking (almost) straight up or down: there is no heading, keep the last one   */
#define VY_PI         3.14159265358979323846

static double wrap(double a) {
    while (a > VY_PI) a -= 2 * VY_PI;
    while (a < -VY_PI) a += 2 * VY_PI;
    return a;
}

double view_yaw_step(ViewYaw *s, const float C[16], int turning, int enabled) {
    if (!enabled) { s->have = 0; s->off = 0.0; return 0.0; }
    double fx = C[8], fz = C[10];
    if (!(sqrt(fx * fx + fz * fz) > MIN_LEVEL)) return s->off;
    double yaw = atan2(fx, fz);
    if (s->have) {
        double d = wrap(yaw - s->yaw), dx = C[12] - s->pos[0], dy = C[13] - s->pos[1], dz = C[14] - s->pos[2];
        if (fabs(d) > CUT_DEG * VY_PI / 180.0 || dx * dx + dy * dy + dz * dz > CUT_M * CUT_M) s->off = 0.0;
        else if (!turning) s->off = wrap(s->off - d);
    }
    s->have = 1;
    s->yaw = yaw;
    s->pos[0] = C[12]; s->pos[1] = C[13]; s->pos[2] = C[14];
    return s->off;
}
