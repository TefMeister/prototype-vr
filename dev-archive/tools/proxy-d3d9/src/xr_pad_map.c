/* xr_pad_map.c - see xr_pad_map.h. Checked by test/xr_pad_selftest.c. */
#include "xr_pad_map.h"
#include <math.h>
#include <string.h>

/* ---- Settings ------------------------------------------------------------------------------------------------- */
#define STICK_DEAD      0.15f    /* a stick closer to the middle than this counts as let go (as in The Darkness)   */
#define GRIP_ON         0.50f    /* a grip squeezed past this is a bumper held ...                                 */
#define GRIP_OFF        0.40f    /* ... until it is let go to here (a power menu must not flicker)                 */
#define TRIGGER_HELD    0.30f    /* the left trigger past this counts as "picking a target"                        */
#define DPAD_REACH      0.60f    /* thumb rest: the right stick must go this far for a D-pad press                 */
#define MENU_HOLD_MS    600u     /* the menu button held this long = START; let go sooner = one BACK               */
#define BACK_TAP_MS     100u     /* a BACK tap lasts at least this long ...                                        */
#define BACK_TAP_READS  3        /* ... and at least this many reads, so a slow frame cannot swallow it            */

static float dead(float *x, float *y) {
    float len = sqrtf(*x * *x + *y * *y);
    if (!(len >= STICK_DEAD)) *x = *y = 0.0f;      /* a NaN lands here too */
    return len;
}
static short axis(float v) { return (short)(v <= -1.0f ? -32768 : v >= 1.0f ? 32767 : v * 32767.0f); }
static unsigned char trig(float v) { return (unsigned char)(!(v > 0.0f) ? 0 : v >= 1.0f ? 255 : v * 255.0f + 0.5f); }

void xrpad_turn_stick(float *x, float *y, double turn) {
    double c = cos(turn), s = sin(turn), x0 = *x, y0 = *y;
    *x = (float)(x0 * c + y0 * s);
    *y = (float)(y0 * c - x0 * s);
}

void xrpad_map(XrPadMap *s, const QuestSample *q, const XrPadOpts *o, int in_play, unsigned now_ms, PadState *out) {
    static const struct { unsigned quest; unsigned short pad; } same[] = {
        { QB_A, PAD_A }, { QB_B, PAD_X }, { QB_X, PAD_B }, { QB_Y, PAD_Y }, { QB_LSTICK, PAD_LS }, { QB_RSTICK, PAD_RS } };
    unsigned b = 0;
    memset(out, 0, sizeof *out);
    for (unsigned i = 0; i < sizeof same / sizeof same[0]; i++) if (q->buttons & same[i].quest) b |= same[i].pad;

    const float g[2] = { q->lg, q->rg };
    for (int h = 0; h < 2; h++) s->grip[h] = g[h] >= (s->grip[h] ? GRIP_OFF : GRIP_ON);
    if (s->grip[0]) b |= PAD_LB;
    if (s->grip[1]) b |= PAD_RB;

    const int menu = (q->buttons & QB_MENU) != 0;
    if (menu && !s->menu_was) { s->menu_since = now_ms; s->start_sent = 0; }
    if (menu && now_ms - s->menu_since >= MENU_HOLD_MS) { b |= PAD_START; s->start_sent = 1; }
    if (!menu && s->menu_was && !s->start_sent) { s->back_on = 1; s->back_since = now_ms; s->back_reads = 0; }
    s->menu_was = menu;
    if (s->back_on) {
        b |= PAD_BACK;
        if (++s->back_reads >= BACK_TAP_READS && now_ms - s->back_since >= BACK_TAP_MS) s->back_on = 0;
    }

    float lx = q->lx, ly = q->ly, rx = q->rx, ry = q->ry;
    dead(&lx, &ly);
    dead(&rx, &ry);
    const int menus_open = s->grip[0] || s->grip[1];          /* the power and disguise menus are picked with a stick */
    if (o->rest_dpad && (q->buttons & QB_LREST)) {
        if (fabsf(rx) >= DPAD_REACH && fabsf(rx) > fabsf(ry)) b |= rx > 0 ? PAD_RIGHT : PAD_LEFT;
        else if (fabsf(ry) >= DPAD_REACH) b |= ry > 0 ? PAD_UP : PAD_DOWN;
        rx = ry = 0.0f;
    }
    if (in_play && !menus_open) {
        xrpad_turn_stick(&lx, &ly, (o->head_walk ? q->head_yaw : 0.0f) + o->view_off);
        if (!o->stick_pitch && !(q->lt > TRIGGER_HELD)) ry = 0.0f;
    }
    out->buttons = (unsigned short)b;
    out->lt = trig(q->lt);
    out->rt = trig(q->rt);
    out->lx = axis(lx); out->ly = axis(ly);
    out->rx = axis(rx); out->ry = axis(ry);
}
