/* xr_pad_map.h - Quest controllers -> one Xbox pad state for Prototype (PRO-005, 2026-12-23). Pure C, no Windows.
 *
 * The map (Tefa 2026-12-05: The Darkness's b009 map, both games), and what each pad button does in Prototype
 * (the engine's own table at 0x111d1e94 gives pad button and keyboard key the same action number; the keys' meanings
 * are the game's own bindings page):
 *   Quest A = A  jump              Quest B = X  attack          Quest X = B  grab         Quest Y = Y  special attack
 *   left trigger = LT  target      right trigger = RT  sprint   left grip = LB  power menu  right grip = RB  disguises
 *   sticks and stick clicks as they are (right click = default camera)
 *   menu tapped = BACK  web of intrigue, menu held 0.6 s = START  pause
 *   left thumb on its rest + right stick = the D-pad  (the last four powers; The Darkness's 2026-11-14 layout)
 * In play only: the left stick walks where the head looks, and the right stick's up / down stays with us (only the
 * head tilts the view), except while a grip or the left trigger is held (menus and target picking use it). */
#ifndef XR_PAD_MAP_H
#define XR_PAD_MAP_H

enum { QB_A = 1, QB_B = 2, QB_X = 4, QB_Y = 8, QB_MENU = 16, QB_LSTICK = 32, QB_RSTICK = 64, QB_LREST = 128 };

enum { PAD_UP = 0x0001, PAD_DOWN = 0x0002, PAD_LEFT = 0x0004, PAD_RIGHT = 0x0008, PAD_START = 0x0010, PAD_BACK = 0x0020,
       PAD_LS = 0x0040, PAD_RS = 0x0080, PAD_LB = 0x0100, PAD_RB = 0x0200, PAD_A = 0x1000, PAD_B = 0x2000,
       PAD_X = 0x4000, PAD_Y = 0x8000 };

typedef struct {
    unsigned buttons;                       /* QB_* bits                                                     */
    float lt, rt, lg, rg;                   /* triggers and grips, 0..1                                      */
    float lx, ly, rx, ry;                   /* sticks, -1..1, up and right positive                          */
    float head_yaw;                         /* the head's turn from the recentre, radians, right positive    */
} QuestSample;

typedef struct { unsigned short buttons; unsigned char lt, rt; short lx, ly, rx, ry; } PadState;  /* = XINPUT_GAMEPAD */

typedef struct {
    int head_walk;                          /* 1 = the left stick walks where the head looks                 */
    int stick_pitch;                        /* 1 = the right stick's up / down reaches the game in play too  */
    int rest_dpad;                          /* 1 = left thumb rest + right stick = D-pad                     */
    float view_off;                         /* the view's turn away from the game camera, radians (view_yaw.c) */
} XrPadOpts;

typedef struct {
    int grip[2], menu_was, start_sent, back_on, back_reads;
    unsigned menu_since, back_since;
} XrPadMap;                                 /* zero it to start */

/* One read of the pad. now_ms may wrap. in_play = the scene camera is running (not the title or a loading screen). */
void xrpad_map(XrPadMap *s, const QuestSample *q, const XrPadOpts *o, int in_play, unsigned now_ms, PadState *out);

/* Turn a stick by an angle (radians, right positive): forward (0,1) turned by +90 deg becomes right (1,0). */
void xrpad_turn_stick(float *x, float *y, double turn);

#endif
