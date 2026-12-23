/* xr_pad_selftest.c - the Quest controllers as an Xbox pad (PRO-005, 2026-12-23). No game, no headset.
 *
 * Part 1, the map (xr_pad_map.c): every button lands where Tefa asked, a menu tap is one BACK and never START, a hold
 * is START and never BACK, grips do not flicker, the stick walks by the head only in play, the right stick's up / down
 * stays out of play except for menus and targets, the thumb rest gives the D-pad.
 * Part 2, the shipped hooks (xr_pad.c) reached the way the game reaches them: this program imports xinput1_3 by NUMBER
 * (2 and 4) like the engine, installs the hooks into its own import table, and calls through it.
 * -DPLANT_SWAP=1 plants the plain A/B/X/Y map (Quest B = pad B): it must FAIL. Exit 0 = all passed. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/xr_pad.h"

void log_msg(const char *fmt, ...) { (void)fmt; }
__declspec(dllimport) DWORD WINAPI XInputGetState(DWORD, void *);
__declspec(dllimport) DWORD WINAPI XInputGetCapabilities(DWORD, DWORD, void *);

static int fails, checks;
static void check(int ok, const char *what) { checks++; if (!ok) { fails++; printf("FAIL  %s\n", what); } }

static const XrPadOpts DEF = { 1, 0, 1, 0.0f };
static PadState one(const QuestSample *q, const XrPadOpts *o, int in_play) {
    XrPadMap m;
    PadState p;
    memset(&m, 0, sizeof m);
    xrpad_map(&m, q, o, in_play, 1000, &p);
#ifdef PLANT_SWAP
    if (q->buttons & QB_B) p.buttons = (unsigned short)((p.buttons & ~PAD_X) | PAD_B);
#endif
    return p;
}
static QuestSample qs(unsigned b) { QuestSample q; memset(&q, 0, sizeof q); q.buttons = b; return q; }
static int near_s(short a, double b) { return fabs(a - b * 32767.0) < 40.0; }

static void map_tests(void) {
    static const struct { unsigned q; unsigned short p; const char *what; } T[] = {
        { QB_A, 0x1000, "Quest A = pad A" }, { QB_B, 0x4000, "Quest B = pad X" }, { QB_X, 0x2000, "Quest X = pad B" },
        { QB_Y, 0x8000, "Quest Y = pad Y" }, { QB_LSTICK, 0x0040, "left stick click" }, { QB_RSTICK, 0x0080, "right stick click" } };
    for (int i = 0; i < 6; i++) { QuestSample q = qs(T[i].q); check(one(&q, &DEF, 1).buttons == T[i].p, T[i].what); }
    QuestSample q = qs(0);
    q.lt = 0.5f; q.rt = 2.0f;
    PadState p = one(&q, &DEF, 1);
    check(p.lt == 128 && p.rt == 255 && !p.buttons, "triggers pass, over-full is full");
    q = qs(0); q.lg = 0.9f; check(one(&q, &DEF, 1).buttons == 0x0100, "left grip = LB");
    q = qs(0); q.rg = 0.9f; check(one(&q, &DEF, 1).buttons == 0x0200, "right grip = RB");
    q = qs(0); q.lg = 0.45f; check(one(&q, &DEF, 1).buttons == 0, "a grip at 45% is not a press");

    /* a held grip that sags to 45% stays held, and lets go at 35% */
    XrPadMap m;
    memset(&m, 0, sizeof m);
    float sag[] = { 0.9f, 0.45f, 0.42f, 0.35f, 0.45f };
    unsigned short want[] = { 0x100, 0x100, 0x100, 0, 0 };
    for (int i = 0; i < 5; i++) { q = qs(0); q.lg = sag[i]; xrpad_map(&m, &q, &DEF, 1, i * 16, &p); check(p.buttons == want[i], "the grip does not flicker"); }

    /* menu: tap (also across the wrap of the millisecond counter), long hold, two taps */
    for (int wrap = 0; wrap < 2; wrap++) {
        unsigned t0 = wrap ? 0xFFFFFFF0u : 5000u;
        int back = 0, start = 0, presses = 0, was = 0;
        memset(&m, 0, sizeof m);
        for (unsigned t = 0; t < 1500; t += 16) {
            q = qs(t < 200 || (t >= 700 && t < 800) ? QB_MENU : 0);
            xrpad_map(&m, &q, &DEF, 1, t0 + t, &p);
            int b = (p.buttons & 0x20) != 0;
            back += b; start += (p.buttons & 0x10) != 0; presses += b && !was; was = b;
        }
        check(presses == 2 && !start && back >= 12, "two menu taps = two BACK presses of 100 ms, no START");
        memset(&m, 0, sizeof m);
        back = start = 0;
        int first = -1;
        for (unsigned t = 0; t < 1500; t += 16) {
            q = qs(t < 1000 ? QB_MENU : 0);
            xrpad_map(&m, &q, &DEF, 1, t0 + t, &p);
            if (p.buttons & 0x10) { start++; if (first < 0) first = (int)t; }
            back += (p.buttons & 0x20) != 0;
        }
        check(start && !back && first >= 600 && first < 640, "menu held: START from 0.6 s, no BACK after it");
    }
    memset(&m, 0, sizeof m);                         /* 5 frames a second: the tap still reaches three reads */
    int reads = 0;
    for (unsigned t = 0; t < 2000; t += 200) { q = qs(t == 0 ? QB_MENU : 0); xrpad_map(&m, &q, &DEF, 1, t, &p); reads += (p.buttons & 0x20) != 0; }
    check(reads == 3, "a slow frame rate cannot swallow the BACK tap");

    /* sticks */
    q = qs(0); q.lx = 0.10f; q.ly = 0.10f; p = one(&q, &DEF, 1);
    check(!p.lx && !p.ly, "a resting stick is still");
    q = qs(0); q.ly = 1.0f; q.head_yaw = 1.5707963f; p = one(&q, &DEF, 1);
    check(near_s(p.lx, 1) && near_s(p.ly, 0), "head turned right 90: forward on the stick walks right");
    q.head_yaw = -0.5235988f; p = one(&q, &DEF, 1);
    check(near_s(p.lx, -0.5) && near_s(p.ly, 0.8660254), "head 30 left: forward goes 30 left");
    p = one(&q, &DEF, 0);
    check(near_s(p.lx, 0) && near_s(p.ly, 1), "in a menu the head does not turn the stick");
    q.lg = 1.0f; p = one(&q, &DEF, 1);
    check(near_s(p.lx, 0) && near_s(p.ly, 1), "with the power menu open neither");
    q.lg = 0.0f;
    XrPadOpts o = DEF; o.head_walk = 0; o.view_off = 1.5707963f; p = one(&q, &o, 1);
    check(near_s(p.lx, 1) && near_s(p.ly, 0), "the view held 90 right of the game camera: forward still goes along the view");
    q = qs(0); q.rx = 0.5f; q.ry = 0.8f; p = one(&q, &DEF, 1);
    check(near_s(p.rx, 0.5) && !p.ry, "in play the right stick only turns");
    check(near_s(one(&q, &DEF, 0).ry, 0.8), "in a menu its up / down passes");
    q.lt = 1.0f; check(near_s(one(&q, &DEF, 1).ry, 0.8), "while targeting it passes");
    q.lt = 0.0f; q.rg = 1.0f; check(near_s(one(&q, &DEF, 1).ry, 0.8), "with the disguise menu open it passes");
    q.rg = 0.0f; o = DEF; o.stick_pitch = 1; check(near_s(one(&q, &o, 1).ry, 0.8), "StickPitch=1 passes it");

    /* the thumb rest */
    static const struct { float x, y; unsigned short p; } D[] = { { 0, 1, 1 }, { 0, -1, 2 }, { -1, 0, 4 }, { 1, 0, 8 }, { 0.5f, 0.2f, 0 }, { 0.7f, 0.9f, 1 } };
    for (int i = 0; i < 6; i++) {
        q = qs(QB_LREST); q.rx = D[i].x; q.ry = D[i].y; p = one(&q, &DEF, 1);
        check(p.buttons == D[i].p && !p.rx && !p.ry, "thumb rest + right stick = D-pad, and no turn");
    }
    o = DEF; o.rest_dpad = 0; q = qs(QB_LREST); q.rx = 1; p = one(&q, &o, 1);
    check(!p.buttons && near_s(p.rx, 1), "RestDpad=0: the stick turns");
    q = qs(0); q.lx = q.ly = NAN; q.lt = NAN; p = one(&q, &DEF, 1);
    check(!p.lx && !p.ly && !p.lt, "a broken reading is a still stick");
}

typedef struct { DWORD packet; PadState pad; } St;
typedef struct { BYTE type, sub; WORD flags; PadState pad; WORD m[2]; } Cp;

static void hook_tests(void) {
    St s;
    Cp c;
    DWORD real_state = XInputGetState(0, &s), real_caps = XInputGetCapabilities(0, 0, &c), third = XInputGetState(3, &s);
    PadState real = { 0 };
    if (!real_state) { XInputGetState(0, &s); real = s.pad; }
    check(xrpad_install(GetModuleHandleA(NULL)) == 2, "both by-number imports are ours");
    check(xrpad_install(GetModuleHandleA(NULL)) == 2, "a second install changes nothing");
    check(XInputGetState(0, &s) == real_state && XInputGetCapabilities(0, 0, &c) == real_caps, "no Quest yet: the real answer");
    check(!xrpad_pad_in_use() || !real_state, "nothing used yet");

    QuestSample q = qs(QB_A | QB_B);
    q.rx = 0.9f; q.rt = 1.0f; q.ly = 1.0f; q.head_yaw = 1.5707963f;
    xrpad_publish(&q);
    memset(&c, 0xCC, sizeof c);
    check(XInputGetCapabilities(0, 0, &c) == 0 && (real_caps == 0 || (c.type == 1 && c.sub == 1)), "the engine's first question: a gamepad is there");
    memset(&s, 0xCC, sizeof s);
    check(XInputGetState(0, &s) == 0, "and its state is read");
    check((s.pad.buttons & 0x5000) == 0x5000 && s.pad.rt == 255 && s.pad.rx > 29000, "A, attack, sprint and the turn arrive");
    check(s.pad.ly > 32000, "no scene camera yet: a menu, the stick is not turned by the head");
    check(xrpad_player_turning() && xrpad_pad_in_use(), "the player is turning, a pad is in use");
    xrpad_note_scene();
    xrpad_publish(&q);
    XInputGetState(0, &s);
    check(s.pad.lx > 32000 && s.pad.ly < 100, "in play the stick walks where the head looks");
    DWORD pk = s.packet;
    XInputGetState(0, &s);
    check(real_state == 0 || s.packet == pk, "nothing changed: same packet number");
    g_xrpad_on = 0;
    XInputGetState(0, &s);
    check(XInputGetState(0, &s) == real_state, "pad.on 0: the real answer again");
    g_xrpad_on = 1;
    check(XInputGetState(3, &s) == third, "the other slots are left alone");
    Sleep(320);                                      /* the headset stops: nothing may stay pressed */
    check(XInputGetState(0, &s) == 0 && s.pad.buttons == real.buttons && s.pad.rt == real.rt, "headset gone: everything let go, still plugged in");
    check(!xrpad_player_turning(), "and nobody is turning");
    q = qs(QB_Y);
    xrpad_test_sample(&q, 120);
    XInputGetState(0, &s);
    check((s.pad.buttons & 0x8000) != 0, "the connector's pretend sample presses");
    Sleep(180);
    XInputGetState(0, &s);
    check(!(s.pad.buttons & 0x8000) || (real.buttons & 0x8000), "and lets go by itself");
}

int main(void) {
    map_tests();
    hook_tests();
    printf("xr pad: %d checks, %d failed\nRESULT: %s\n", checks, fails, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
