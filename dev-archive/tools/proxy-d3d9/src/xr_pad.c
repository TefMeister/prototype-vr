/* xr_pad.c - the Quest controllers reach Prototype as an Xbox pad (PRO-005, 2026-12-23; first run in the game 2026-12-24: works).
 *
 * How the engine reads a pad [inferred-static 2026-12-23]: core::ControllerSystemXInput's update (0x10649ec0) walks
 * its four slots on EVERY update; each slot (0x10649d90) asks XInputGetCapabilities first and calls XInputGetState
 * only when that says yes. A pad may appear at any time. Both are imported by number (xinput1_3 ordinals 4 and 2).
 * That is why the pad was read 0 times on 2026-12-03: nobody answered the first question.
 *
 * So two import-table entries of the engine are pointed here. Ours call what was there before (0ut-0f-f0cus, whose
 * connector pad merges with a real pad), then lay the Quest controllers over it: buttons are added, the further
 * pressed trigger wins, a Quest stick that is pushed wins. A sample older than SAMPLE_STALE_MS counts as nothing
 * pressed, so losing the headset can never leave a button held. */
#include "xr_pad.h"
#include <string.h>
#include <stdlib.h>

void log_msg(const char *fmt, ...);     /* proxy.c */

/* ---- Settings ------------------------------------------------------------------------------------------------- */
#define SAMPLE_STALE_MS   250u     /* controllers not read for this long: everything let go                         */
#define SCENE_STALE_MS    250u     /* the scene camera not seen for this long: a title or loading screen            */
#define BODY_STALE_MS     250u     /* no body skinned for this long while the camera runs: the pause menu             */
#define TURN_TAIL_MS      150u     /* the game's camera eases out after the stick is let go; that is still the player */
#define TURN_DEAD         4915     /* right stick past this (15%) = the player is turning                           */
#define ORD_GET_STATE     2        /* xinput1_x export numbers                                                      */
#define ORD_GET_CAPS      4
#define PAD_ALL_BUTTONS   0xF3FF

typedef struct { DWORD packet; PadState pad; } XState;                                    /* = XINPUT_STATE          */
typedef struct { BYTE type, subtype; WORD flags; PadState pad; WORD motor[2]; } XCaps;    /* = XINPUT_CAPABILITIES   */
typedef char pad_size_check[sizeof(PadState) == 12 && sizeof(XState) == 16 && sizeof(XCaps) == 20 ? 1 : -1];
typedef DWORD (WINAPI *GetStateFn)(DWORD, void *);
typedef DWORD (WINAPI *GetCapsFn)(DWORD, DWORD, void *);

int g_xrpad_on = 1, g_xrpad_head_walk = 1, g_xrpad_stick_pitch, g_xrpad_rest_dpad = 1, g_view_hold = 1;
volatile LONG g_xrpad_reads, g_xrpad_caps, g_xrpad_last;

static GetStateFn g_prev_state;
static GetCapsFn g_prev_caps;
static SRWLOCK g_lock = SRWLOCK_INIT;
static QuestSample g_sample, g_test;
static DWORD g_sample_ms, g_test_until;
static volatile LONG g_ever;               /* the Quest controllers have been read once: the pad stays plugged in */
static volatile LONG g_scene_ms, g_scene_seen, g_body_ms, g_body_seen, g_turn_ms, g_turn_seen, g_used;
static volatile float g_view_off;

/* ---- headset side ---------------------------------------------------------------------------------------------- */
void xrpad_publish(const QuestSample *q) {
    AcquireSRWLockExclusive(&g_lock);
    g_sample = *q;
    g_sample_ms = GetTickCount();
    ReleaseSRWLockExclusive(&g_lock);
    if (!InterlockedExchange(&g_ever, 1)) log_msg("PAD: the controllers are read; they count as an Xbox pad from now on");
}

void xrpad_test_sample(const QuestSample *q, unsigned ms) {
    AcquireSRWLockExclusive(&g_lock);
    if (q) g_test = *q;
    g_test_until = q ? (GetTickCount() + ms) | 1u : 0;           /* never 0 while on */
    ReleaseSRWLockExclusive(&g_lock);
    if (q) InterlockedExchange(&g_ever, 1);
}

/* The sample to use now; everything let go when there is none. */
static void current(QuestSample *q) {
    DWORD now = GetTickCount();
    AcquireSRWLockExclusive(&g_lock);
    if (g_test_until && (LONG)(g_test_until - now) > 0) {
        *q = g_test;
    } else {
        g_test_until = 0;
        if (g_ever && now - g_sample_ms < SAMPLE_STALE_MS) *q = g_sample;
        else memset(q, 0, sizeof *q);
    }
    ReleaseSRWLockExclusive(&g_lock);
}

void xrpad_config(const char *ini) {
    static const struct { const char *key; int *at; } keys[] = {
        { "Pad", &g_xrpad_on }, { "HeadWalk", &g_xrpad_head_walk }, { "StickPitch", &g_xrpad_stick_pitch },
        { "RestDpad", &g_xrpad_rest_dpad }, { "HoldView", &g_view_hold } };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++)
        *keys[i].at = GetPrivateProfileIntA("vr", keys[i].key, *keys[i].at, ini) != 0;
    log_msg("PAD: Quest controllers as an Xbox pad %s; walk where the head looks %d, stick up/down to the game %d, thumb "
            "rest = D-pad %d, the game's own camera turns held off %d", g_xrpad_on ? "ON" : "off", g_xrpad_head_walk,
            g_xrpad_stick_pitch, g_xrpad_rest_dpad, g_view_hold);
}

/* ---- game side -------------------------------------------------------------------------------------------------- */
static int fresh(volatile LONG *seen, volatile LONG *ms, DWORD limit) {
    return *seen && GetTickCount() - (DWORD)*ms < limit;
}
void xrpad_note_scene(void) { InterlockedExchange(&g_scene_ms, (LONG)GetTickCount()); InterlockedExchange(&g_scene_seen, 1); }
void xrpad_note_body(void)  { InterlockedExchange(&g_body_ms, (LONG)GetTickCount()); InterlockedExchange(&g_body_seen, 1); }
/* The pause menu keeps the scene camera running but skins nobody (measured 2026-12-24, b020: 0 skins in 2 s against 1,000), and
 * there a turned stick picks the wrong row (the view held 84 deg off: right went up, left went down). Until a body has been seen
 * at all (the skin hook did not go in), the camera alone decides, as before. */
static int in_play_now(void) {
    return fresh(&g_scene_seen, &g_scene_ms, SCENE_STALE_MS) && (!g_body_seen || fresh(&g_body_seen, &g_body_ms, BODY_STALE_MS));
}
int  xrpad_player_turning(void) { return fresh(&g_turn_seen, &g_turn_ms, TURN_TAIL_MS); }
int  xrpad_pad_in_use(void) { return g_used != 0; }
void xrpad_set_view_off(float rad) { g_view_off = rad; }

static void lay_over(PadState *pad, const PadState *q) {
    pad->buttons |= q->buttons;
    if (q->lt > pad->lt) pad->lt = q->lt;
    if (q->rt > pad->rt) pad->rt = q->rt;
    if (q->lx || q->ly) { pad->lx = q->lx; pad->ly = q->ly; }
    if (q->rx || q->ry) { pad->rx = q->rx; pad->ry = q->ry; }
}

static short to_short(float v) { return (short)(v <= -32768.0f ? -32768 : v >= 32767.0f ? 32767 : v); }

static DWORD WINAPI hook_get_state(DWORD user, void *out) {
    static XrPadMap map;                       /* the engine reads the pads on one thread */
    static PadState last;
    static DWORD changes;
    DWORD r = g_prev_state ? g_prev_state(user, out) : ERROR_DEVICE_NOT_CONNECTED;
    if (user != 0 || !out) return r;
    XState *s = (XState *)out;
    InterlockedIncrement(&g_xrpad_reads);
    if (r != 0) {
        if (!g_ever || !g_xrpad_on) return r;
        memset(s, 0, sizeof *s);
        r = 0;
    }
    const int in_play = in_play_now();
    const float off = g_view_off;
    if (in_play && off != 0.0f && (s->pad.lx || s->pad.ly) && !(s->pad.buttons & (PAD_LB | PAD_RB))) {
        float x = s->pad.lx, y = s->pad.ly;    /* a real pad walks by the view too, not by the swung game camera */
        xrpad_turn_stick(&x, &y, off);
        s->pad.lx = to_short(x);
        s->pad.ly = to_short(y);
    }
    if (g_ever && g_xrpad_on) {
        QuestSample q;
        PadState p;
        XrPadOpts o = { g_xrpad_head_walk, g_xrpad_stick_pitch, g_xrpad_rest_dpad, off };
        current(&q);
        xrpad_map(&map, &q, &o, in_play, GetTickCount(), &p);
        if (p.buttons != (unsigned short)g_xrpad_last) {
            log_msg("PAD: Quest 0x%02X -> pad 0x%04X (%s)", q.buttons, p.buttons, in_play ? "in play" : "menu, paused or loading");
            InterlockedExchange(&g_xrpad_last, p.buttons);
        }
        lay_over(&s->pad, &p);
    }
    if (s->pad.rx > TURN_DEAD || s->pad.rx < -TURN_DEAD) {
        InterlockedExchange(&g_turn_ms, (LONG)GetTickCount());
        InterlockedExchange(&g_turn_seen, 1);
    }
    if (s->pad.buttons || s->pad.lt || s->pad.rt || abs(s->pad.lx) > TURN_DEAD || abs(s->pad.ly) > TURN_DEAD ||
        abs(s->pad.rx) > TURN_DEAD || abs(s->pad.ry) > TURN_DEAD) g_used = 1;
    if (memcmp(&last, &s->pad, sizeof last)) { last = s->pad; changes++; }
    s->packet += changes;
    return r;
}

static DWORD WINAPI hook_get_caps(DWORD user, DWORD flags, void *out) {
    DWORD r = g_prev_caps ? g_prev_caps(user, flags, out) : ERROR_DEVICE_NOT_CONNECTED;
    if (user == 0) InterlockedIncrement(&g_xrpad_caps);
    if (r == 0 || user != 0 || !out || !g_ever || !g_xrpad_on) return r;
    XCaps *c = (XCaps *)out;
    memset(c, 0, sizeof *c);
    c->type = c->subtype = 1;                  /* a gamepad; the engine looks its button table up by the subtype */
    c->pad.buttons = PAD_ALL_BUTTONS;
    c->pad.lt = c->pad.rt = 255;
    c->pad.lx = c->pad.ly = c->pad.rx = c->pad.ry = (short)0xFFC0;
    c->motor[0] = c->motor[1] = 0xFFFF;
    return 0;
}

/* ---- the import table ------------------------------------------------------------------------------------------- */
static int put(IMAGE_THUNK_DATA *at, void *ours, void **was) {
    DWORD old;
    if ((void *)(ULONG_PTR)at->u1.Function == ours) return 1;
    if (!VirtualProtect(&at->u1.Function, sizeof at->u1.Function, PAGE_READWRITE, &old)) return 0;
    *was = (void *)(ULONG_PTR)at->u1.Function;
    at->u1.Function = (ULONG_PTR)ours;
    VirtualProtect(&at->u1.Function, sizeof at->u1.Function, old, &old);
    return 1;
}

int xrpad_install(HMODULE module) {
    BYTE *base = (BYTE *)module;
    int n = 0;
    if (!base) { log_msg("PAD: the engine is not loaded - no Quest pad"); return 0; }
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (rva) for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + rva); d->Name; ++d) {
        if (_strnicmp((const char *)(base + d->Name), "xinput", 6) || !d->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA *name = (IMAGE_THUNK_DATA *)(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA *at = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; name->u1.AddressOfData; ++name, ++at) {
            int by_number = IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal) != 0;
            unsigned ord = by_number ? (unsigned)IMAGE_ORDINAL(name->u1.Ordinal) : 0;
            const char *txt = by_number ? "" : (const char *)((IMAGE_IMPORT_BY_NAME *)(base + name->u1.AddressOfData))->Name;
            if (ord == ORD_GET_STATE || !strcmp(txt, "XInputGetState")) n += put(at, (void *)hook_get_state, (void **)&g_prev_state);
            else if (ord == ORD_GET_CAPS || !strcmp(txt, "XInputGetCapabilities")) n += put(at, (void *)hook_get_caps, (void **)&g_prev_caps);
        }
    }
    log_msg("PAD: %d of 2 pad functions of the engine go through us%s", n, n == 2 ? "" : " - the Quest pad will NOT work");
    return n;
}
