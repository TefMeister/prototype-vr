#pragma once
/* 0ut-0f-f0cus (ooff) - keeps a game playing, and listening, while another window is in front.
 *
 * A game that is not the foreground window usually pauses, drops its tick, or stops reading the mouse and keys. This
 * file makes the game believe it is still in front, and feeds it keys, mouse, text and a game pad from code, without
 * the real keyboard, mouse or focus. Nothing in here knows any one game: every trick works through Windows itself.
 *
 *   1. keep_active     the game's window never hears that it lost focus (WM_ACTIVATE, WM_ACTIVATEAPP, WM_KILLFOCUS)
 *   2. fake_foreground GetForegroundWindow / GetActiveWindow / GetFocus answer "the game" to the game
 *   3. held_keys       GetAsyncKeyState / GetKeyState / GetKeyboardState report the keys WE hold down
 *   4. cursor          GetCursorPos serves a virtual cursor fed by our moves; SetCursorPos / ClipCursor leave the real
 *                      desktop cursor alone while the game is not in front (the game's own SetCursorPos re-centres
 *                      the virtual cursor, so both "read and re-centre" and "read absolute" games work)
 *   5. raw_input       games that read the mouse or keyboard through raw input get our events as fake WM_INPUT
 *                      messages that GetRawInputData answers (chosen by itself when the game registers raw devices)
 *   6. xinput          XInputGetState adds a virtual pad we set from code
 *
 * The hooks are import-table patches on ONE module (the exe by default), so the game's other DLLs, and ours, keep an
 * honest view of Windows. Install from any thread once the game's window exists; feed from any thread.
 * Generalised from the Hard Reset VR add-on (hr_focus.c, 2026-10-17), where it was proven live.
 *
 * Build: compile ooff.c into your DLL (32- or 64-bit, llvm-mingw or MSVC), link user32. Optional: xinput1_4 is loaded
 * by name only when the game imports it, so no extra library is needed. */
#include <windows.h>

#define OOFF_VERSION "0.1.0"

typedef struct ooff_config {
    int keep_active;        /* 1: swallow deactivation messages (default 1) */
    int fake_foreground;    /* 1: GetForegroundWindow and friends answer the game's window (default 1) */
    int held_keys;          /* 1: GetAsyncKeyState / GetKeyState / GetKeyboardState report our keys (default 1) */
    int cursor;             /* 1: virtual cursor, desktop cursor left alone (default 1) */
    int raw_input;          /* 1: serve fake raw input when the game registered raw devices (default 1) */
    int xinput;             /* 1: virtual pad on XInputGetState (default 1) */
    int mouse_mode;         /* 0 auto (raw if the game registered a raw mouse, else messages), 1 messages, 2 raw */
    int text_mode;          /* how ooff_text types: 0 key down/up (default), 1 WM_CHAR only, 2 both */
    const char *hook_module;/* module whose imports are patched; NULL = the exe */
} ooff_config;

typedef struct ooff_pad_state {
    WORD buttons;           /* XINPUT_GAMEPAD_* bits */
    BYTE left_trigger, right_trigger;
    SHORT lx, ly, rx, ry;
} ooff_pad_state;

typedef struct ooff_stats {
    LONG deactivations_hidden, keys_posted, moves_posted, buttons_posted, chars_posted;
    LONG raw_posted, raw_seen, raw_answered, raw_skipped, raw_reposted, cursor_kept, held_reported, foreground_faked;
    LONG pad_reads;
} ooff_stats;

void ooff_default_config(ooff_config *c);

/* the game's main window in this process: visible, unowned, largest; NULL if none yet */
HWND ooff_find_window(void);

/* install on `hwnd` (NULL = ooff_find_window()). Returns the number of hooks that took (0 = nothing installed).
 * Safe to call twice: the second call is ignored. */
int ooff_install(HWND hwnd, const ooff_config *cfg);
int ooff_installed(void);
HWND ooff_window(void);

/* also patch the imports of another module (an engine DLL that reads input itself); returns hooks that took */
int ooff_hook_module(const char *module_name);

void ooff_set_keep_active(int on);
int ooff_in_front(void);                /* is the game really the foreground window right now */

/* ---- feeding the game (any thread) ---- */
void ooff_key(UINT vk, int down);       /* a virtual key held or released; the game sees it until released */
void ooff_tap(UINT vk);                 /* down then up */
void ooff_text(const char *utf8);       /* types text, one WM_KEYDOWN/UP (or WM_CHAR) per character, no gaps */
void ooff_mouse_move(LONG dx, LONG dy); /* relative move, pixels; coalesced until the game reads it */
void ooff_mouse_button(int button, int down);   /* 0 left, 1 right, 2 middle */
void ooff_mouse_wheel(int notches);     /* + away from you */
void ooff_pad(const ooff_pad_state *st);/* the whole virtual pad; NULL = release everything */
void ooff_release_all(void);            /* every held key, button and pad input up */

/* ---- reading back ---- */
void ooff_get_stats(ooff_stats *out, int reset);
void ooff_summary(void);                /* one log line per call, counters reset */
void ooff_set_log(void (*fn)(const char *line));   /* where log lines go; default: nowhere */

/* ---- for the self-test only: -1 real answer (default), 0 "another window is in front", 1 "the game is" ---- */
void ooff_test_force_in_front(int v);
