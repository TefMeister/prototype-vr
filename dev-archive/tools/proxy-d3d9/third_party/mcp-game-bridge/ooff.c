/* ooff.c - see ooff.h. Nothing in here knows any one game. */
#define COBJMACROS
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "ooff.h"

/* ---- settings ------------------------------------------------------------------------------------------------ */
#define RAW_STALE_MS        250u        /* an in-flight fake WM_INPUT older than this is presumed lost: post again */
#define RAW_NEVER_SEEN_MAX  40          /* that many lost posts and none ever reached the window: use messages */
#define RAW_RING            64          /* pending raw records: slot 0 the coalesced mouse, 1.. the keyboard events */
#define FAKE_RAW_BASE       0x7E480000u /* our WM_INPUT lParam values: FAKE_RAW_BASE | slot */
#define LOG_LINE_MAX        512

/* ---- the real functions (never the hooked ones: our own module may be the hooked one in a test) --------------- */
typedef HWND (WINAPI *HwndFn)(void);
typedef SHORT (WINAPI *KeyFn)(int);
typedef BOOL (WINAPI *KbdStateFn)(PBYTE);
typedef UINT (WINAPI *RawDataFn)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
typedef BOOL (WINAPI *RegRawFn)(PCRAWINPUTDEVICE, UINT, UINT);
typedef UINT (WINAPI *GetRegRawFn)(PRAWINPUTDEVICE, PUINT, UINT);
typedef BOOL (WINAPI *CursorPosFn)(LPPOINT);
typedef BOOL (WINAPI *SetCursorFn)(int, int);
typedef BOOL (WINAPI *ClipFn)(const RECT *);
typedef DWORD (WINAPI *XGetStateFn)(DWORD, void *);
typedef DWORD (WINAPI *XGetCapsFn)(DWORD, DWORD, void *);

static HwndFn r_getfg, r_getactive, r_getfocus;
static KeyFn r_async, r_keystate;
static KbdStateFn r_kbdstate;
static RawDataFn r_rawdata;
static RegRawFn r_regraw;
static GetRegRawFn r_getregraw;
static CursorPosFn r_getpos;
static SetCursorFn r_setpos;
static ClipFn r_clip;
static XGetStateFn r_xget;
static XGetCapsFn r_xcaps;

/* ---- state ---------------------------------------------------------------------------------------------------- */
static ooff_config g_cfg;
static HWND g_hwnd;
static WNDPROC g_orig_proc;
static volatile LONG g_installed, g_keep = 1, g_force_front = -1;
static volatile LONG g_vx, g_vy;                        /* the virtual cursor, screen pixels */
static volatile LONG g_dx, g_dy, g_move_posted;         /* pending relative move (message mode) */
static volatile BYTE g_down[256];
static volatile LONG g_raw_mouse_reg, g_raw_kbd_reg;    /* the game registered raw mouse / keyboard */
static volatile LONG g_raw_dead;                        /* fake WM_INPUT never arrives: messages from now on */
static volatile LONG g_raw_posted, g_raw_post_tick, g_raw_seen_ever, g_raw_lost_run, g_raw_answered;
static RAWINPUT g_raw[RAW_RING];
static volatile LONG g_raw_kbd_next = 1;
static CRITICAL_SECTION g_raw_lock;
static ooff_pad_state g_pad;
static volatile LONG g_pad_packet, g_pad_live;
static ooff_stats g_st;
static void (*g_log)(const char *);

static void olog(const char *fmt, ...) {
    if (!g_log) return;
    char line[LOG_LINE_MAX];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(line, sizeof line - 1, fmt, a);
    va_end(a);
    line[sizeof line - 1] = 0;
    g_log(line);
}

static int really_in_front(void) {
    if (g_force_front >= 0) return g_force_front;
    return g_hwnd && r_getfg && r_getfg() == g_hwnd;
}
int ooff_in_front(void) { return really_in_front(); }
static int pretending(void) { return g_keep && !really_in_front(); }   /* the game must think it is in front */

/* ---- import-table patching ----------------------------------------------------------------------------------- */
static void *patch_import(HMODULE mod, const char *dll, int dll_is_prefix, const char *name, void *ours) {
    BYTE *base = (BYTE *)mod;
    if (!base) return NULL;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd.VirtualAddress) return NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dd.VirtualAddress); d->Name; ++d) {
        const char *have = (const char *)(base + d->Name);
        if (dll_is_prefix ? _strnicmp(have, dll, strlen(dll)) != 0 : lstrcmpiA(have, dll) != 0) continue;
        IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA *iat = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        if (!d->OriginalFirstThunk) continue;
        for (; names->u1.AddressOfData; ++names, ++iat) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) {
                /* some games import XInput by number, not by name (Prototype, 2026-12-03: xinput1_3 ordinals 2, 3, 4);
                 * the number is the same in every xinput1_x, so look the name up in the loaded dll */
                HMODULE from = GetModuleHandleA(have);
                FARPROC want = from ? GetProcAddress(from, name) : NULL;
                FARPROC got = from ? GetProcAddress(from, (LPCSTR)(ULONG_PTR)IMAGE_ORDINAL(names->u1.Ordinal)) : NULL;
                if (!want || want != got) continue;
            } else if (strcmp((const char *)((IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData))->Name, name)) continue;
            DWORD old;
            if (!VirtualProtect(&iat->u1.Function, sizeof iat->u1.Function, PAGE_READWRITE, &old)) return NULL;
            void *was = (void *)(ULONG_PTR)iat->u1.Function;
            iat->u1.Function = (ULONG_PTR)ours;
            VirtualProtect(&iat->u1.Function, sizeof iat->u1.Function, old, &old);
            return was;
        }
    }
    return NULL;
}

/* ---- hooks: focus ------------------------------------------------------------------------------------------- */
static HWND WINAPI h_getfg(void) {
    HWND r = r_getfg();
    if (g_keep && g_hwnd && r != g_hwnd) { InterlockedIncrement(&g_st.foreground_faked); return g_hwnd; }
    return r;
}
static HWND WINAPI h_getactive(void) {
    HWND r = r_getactive();
    if (g_keep && g_hwnd && r != g_hwnd && pretending()) { InterlockedIncrement(&g_st.foreground_faked); return g_hwnd; }
    return r;
}
static HWND WINAPI h_getfocus(void) {
    HWND r = r_getfocus();
    if (g_keep && g_hwnd && r != g_hwnd && pretending()) { InterlockedIncrement(&g_st.foreground_faked); return g_hwnd; }
    return r;
}

/* ---- hooks: keys --------------------------------------------------------------------------------------------- */
static SHORT WINAPI h_async(int vk) {
    SHORT r = r_async(vk);
    if (vk >= 0 && vk < 256 && g_down[vk]) { r |= (SHORT)0x8000; InterlockedIncrement(&g_st.held_reported); }
    return r;
}
static SHORT WINAPI h_keystate(int vk) {
    SHORT r = r_keystate(vk);
    if (vk >= 0 && vk < 256 && g_down[vk]) { r |= (SHORT)0x8000; InterlockedIncrement(&g_st.held_reported); }
    return r;
}
static BOOL WINAPI h_kbdstate(PBYTE st) {
    BOOL r = r_kbdstate(st);
    if (r && st) for (int i = 0; i < 256; ++i) if (g_down[i]) st[i] |= 0x80;
    return r;
}

/* ---- hooks: cursor ------------------------------------------------------------------------------------------- */
static BOOL WINAPI h_getpos(LPPOINT p) {
    int ours = InterlockedExchange(&g_move_posted, 0);
    if (!ours && !pretending()) return r_getpos(p);
    if (!p) return FALSE;
    LONG dx = InterlockedExchange(&g_dx, 0), dy = InterlockedExchange(&g_dy, 0);
    p->x = InterlockedExchangeAdd(&g_vx, dx) + dx;      /* absolute readers see it move; re-centring games put it back */
    p->y = InterlockedExchangeAdd(&g_vy, dy) + dy;
    return TRUE;
}
static BOOL WINAPI h_setpos(int x, int y) {
    if (pretending()) {
        InterlockedExchange(&g_vx, x);                  /* the game told us where its cursor should be */
        InterlockedExchange(&g_vy, y);
        InterlockedIncrement(&g_st.cursor_kept);
        return TRUE;
    }
    return r_setpos(x, y);
}
static BOOL WINAPI h_clip(const RECT *r) {
    if (r && pretending()) { InterlockedIncrement(&g_st.cursor_kept); return TRUE; }
    return r_clip(r);
}

/* ---- hooks: raw input ---------------------------------------------------------------------------------------- */
static void note_raw_registration(const RAWINPUTDEVICE *d, UINT n) {
    for (UINT i = 0; i < n; ++i) {
        if (d[i].usUsagePage != 1) continue;
        if (d[i].dwFlags & RIDEV_REMOVE) continue;
        if (d[i].usUsage == 2) InterlockedExchange(&g_raw_mouse_reg, 1);
        if (d[i].usUsage == 6) InterlockedExchange(&g_raw_kbd_reg, 1);
    }
}
static BOOL WINAPI h_regraw(PCRAWINPUTDEVICE d, UINT n, UINT size) {
    BOOL r = r_regraw(d, n, size);
    if (r && d) { note_raw_registration(d, n); olog("ooff: the game registered raw input (mouse %ld, keyboard %ld)", g_raw_mouse_reg, g_raw_kbd_reg); }
    return r;
}
static UINT WINAPI h_rawdata(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT header) {
    ULONG_PTR v = (ULONG_PTR)h;
    if ((v & 0xFFFF0000u) != FAKE_RAW_BASE) return r_rawdata(h, cmd, data, size, header);
    UINT slot = (UINT)(v & 0xFFFFu);
    if (!size || cmd != RID_INPUT || slot >= RAW_RING) return (UINT)-1;
    if (!data) { *size = sizeof(RAWINPUT); return 0; }      /* size query first, as the games do */
    if (*size < sizeof(RAWINPUT)) return (UINT)-1;
    EnterCriticalSection(&g_raw_lock);
    memcpy(data, &g_raw[slot], sizeof(RAWINPUT));
    if (slot == 0) {                                        /* the mouse record is consumed: next move starts clean */
        g_raw[0].data.mouse.lLastX = g_raw[0].data.mouse.lLastY = 0;
        g_raw[0].data.mouse.usButtonFlags = 0;
        g_raw[0].data.mouse.usButtonData = 0;
        InterlockedExchange(&g_raw_posted, 0);
        InterlockedExchange(&g_raw_answered, 1);
    }
    LeaveCriticalSection(&g_raw_lock);
    InterlockedIncrement(&g_st.raw_answered);
    return sizeof(RAWINPUT);
}

/* ---- hooks: the pad ------------------------------------------------------------------------------------------ */
typedef struct { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY; } xpad;
typedef struct { DWORD dwPacketNumber; xpad Gamepad; } xstate;
static DWORD WINAPI h_xget(DWORD user, void *out) {
    DWORD r = r_xget(user, out);
    InterlockedIncrement(&g_st.pad_reads);
    /* 2026-12-05: with xinput on, the virtual pad is plugged in from the start, not only after the first pad
       command: Prototype looks for a pad once and never again (it read the pad 0 times, 2026-12-03) */
    if (!(g_pad_live || g_cfg.xinput) || user != 0 || !out) return r;
    xstate *s = (xstate *)out;
    if (r != 0) { memset(s, 0, sizeof *s); r = 0; }        /* no real pad: the virtual one is the pad */
    s->Gamepad.wButtons |= g_pad.buttons;
    if (g_pad.left_trigger) s->Gamepad.bLeftTrigger = g_pad.left_trigger;
    if (g_pad.right_trigger) s->Gamepad.bRightTrigger = g_pad.right_trigger;
    if (g_pad.lx || g_pad.ly) { s->Gamepad.sThumbLX = g_pad.lx; s->Gamepad.sThumbLY = g_pad.ly; }
    if (g_pad.rx || g_pad.ry) { s->Gamepad.sThumbRX = g_pad.rx; s->Gamepad.sThumbRY = g_pad.ry; }
    s->dwPacketNumber += (DWORD)g_pad_packet;
    return r;
}

/* XInputGetCapabilities: a game that asks whether pad 0 is there is told a standard gamepad is (2026-12-05;
   Prototype asked, got 'not connected' and never read the pad). A real pad's own answer is kept. */
typedef struct { BYTE Type, SubType; WORD Flags; xpad Gamepad; struct { WORD l, r; } Vibration; } xcaps;
static DWORD WINAPI h_xcaps(DWORD user, DWORD flags, void *out) {
    DWORD r = r_xcaps ? r_xcaps(user, flags, out) : 1167u;   /* ERROR_DEVICE_NOT_CONNECTED */
    if (r == 0 || user != 0 || !out || !(g_pad_live || g_cfg.xinput)) return r;
    xcaps *c = (xcaps *)out;
    memset(c, 0, sizeof *c);
    c->Type = 1; c->SubType = 1;                              /* XINPUT_DEVTYPE_GAMEPAD, _SUBTYPE_GAMEPAD */
    c->Gamepad.wButtons = 0xF3FF; c->Gamepad.bLeftTrigger = c->Gamepad.bRightTrigger = 255;
    c->Gamepad.sThumbLX = c->Gamepad.sThumbLY = c->Gamepad.sThumbRX = c->Gamepad.sThumbRY = (SHORT)0xFFC0;
    c->Vibration.l = c->Vibration.r = 0xFFFF;
    return 0;
}

/* ---- the window ---------------------------------------------------------------------------------------------- */
static LRESULT CALLBACK sub_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_INPUT && (((ULONG_PTR)l) & 0xFFFF0000u) == FAKE_RAW_BASE) {
        InterlockedIncrement(&g_st.raw_seen);
        InterlockedExchange(&g_raw_seen_ever, 1);
        InterlockedExchange(&g_raw_lost_run, 0);
        if ((l & 0xFFFF) == 0) {
            InterlockedExchange(&g_raw_answered, 0);
            InterlockedExchange(&g_raw_posted, 0);          /* the next move may post again, read or not */
            LRESULT r = CallWindowProcA(g_orig_proc, h, msg, w, l);
            if (!InterlockedExchange(&g_raw_answered, 0)) { /* menu, console, inactive: the game skipped it */
                EnterCriticalSection(&g_raw_lock);           /* drop it, or it lands later as one jump */
                g_raw[0].data.mouse.lLastX = g_raw[0].data.mouse.lLastY = 0;
                g_raw[0].data.mouse.usButtonFlags = 0;
                LeaveCriticalSection(&g_raw_lock);
                InterlockedIncrement(&g_st.raw_skipped);
            }
            return r;
        }
        return CallWindowProcA(g_orig_proc, h, msg, w, l);
    }
    if (g_keep) {
        if (msg == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE) {
            InterlockedIncrement(&g_st.deactivations_hidden);
            if (r_clip) r_clip(NULL);                       /* hand the desktop cursor back */
            return 0;
        }
        if ((msg == WM_ACTIVATEAPP && w == FALSE) || msg == WM_KILLFOCUS) {
            InterlockedIncrement(&g_st.deactivations_hidden);
            return 0;
        }
    }
    return CallWindowProcA(g_orig_proc, h, msg, w, l);
}

/* ---- install ------------------------------------------------------------------------------------------------- */
void ooff_default_config(ooff_config *c) {
    memset(c, 0, sizeof *c);
    c->keep_active = c->fake_foreground = c->held_keys = c->cursor = c->raw_input = c->xinput = 1;
}

static BOOL CALLBACK find_cb(HWND h, LPARAM l) {
    HWND *best = (HWND *)l;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    RECT r, b;
    GetWindowRect(h, &r);
    if (*best) {
        GetWindowRect(*best, &b);
        if ((r.right - r.left) * (LONG)(r.bottom - r.top) <= (b.right - b.left) * (LONG)(b.bottom - b.top)) return TRUE;
    }
    *best = h;
    return TRUE;
}
HWND ooff_find_window(void) {
    HWND best = NULL;
    EnumWindows(find_cb, (LPARAM)&best);
    return best;
}

#define REAL(var, type, name) var = (type)(void *)GetProcAddress(u32, name)
static int hook_one(HMODULE mod) {
    int n = 0;
    void *o;
#define HOOK(dll, prefix, name, ours, real) \
    if ((o = patch_import(mod, dll, prefix, name, (void *)ours)) != NULL) { if (!real) real = o; ++n; }
    if (g_cfg.fake_foreground) {
        HOOK("user32.dll", 0, "GetForegroundWindow", h_getfg, *(void **)&r_getfg);
        HOOK("user32.dll", 0, "GetActiveWindow", h_getactive, *(void **)&r_getactive);
        HOOK("user32.dll", 0, "GetFocus", h_getfocus, *(void **)&r_getfocus);
    }
    if (g_cfg.held_keys) {
        HOOK("user32.dll", 0, "GetAsyncKeyState", h_async, *(void **)&r_async);
        HOOK("user32.dll", 0, "GetKeyState", h_keystate, *(void **)&r_keystate);
        HOOK("user32.dll", 0, "GetKeyboardState", h_kbdstate, *(void **)&r_kbdstate);
    }
    if (g_cfg.cursor) {
        HOOK("user32.dll", 0, "GetCursorPos", h_getpos, *(void **)&r_getpos);
        HOOK("user32.dll", 0, "SetCursorPos", h_setpos, *(void **)&r_setpos);
        HOOK("user32.dll", 0, "ClipCursor", h_clip, *(void **)&r_clip);
    }
    if (g_cfg.raw_input) {
        HOOK("user32.dll", 0, "GetRawInputData", h_rawdata, *(void **)&r_rawdata);
        HOOK("user32.dll", 0, "RegisterRawInputDevices", h_regraw, *(void **)&r_regraw);
    }
    if (g_cfg.xinput) {
        HOOK("xinput", 1, "XInputGetState", h_xget, *(void **)&r_xget);
        HOOK("xinput", 1, "XInputGetCapabilities", h_xcaps, *(void **)&r_xcaps);
    }
#undef HOOK
    return n;
}

int ooff_install(HWND hwnd, const ooff_config *cfg) {
    if (InterlockedExchange(&g_installed, 1)) return 0;
    if (cfg) g_cfg = *cfg; else ooff_default_config(&g_cfg);
    g_keep = g_cfg.keep_active;
    InitializeCriticalSection(&g_raw_lock);
    memset(g_raw, 0, sizeof g_raw);
    g_raw[0].header.dwType = RIM_TYPEMOUSE;
    g_raw[0].header.dwSize = sizeof(RAWINPUT);
    g_raw[0].data.mouse.usFlags = MOUSE_MOVE_RELATIVE;
    HMODULE u32 = GetModuleHandleA("user32.dll");
    REAL(r_getfg, HwndFn, "GetForegroundWindow");
    REAL(r_getactive, HwndFn, "GetActiveWindow");
    REAL(r_getfocus, HwndFn, "GetFocus");
    REAL(r_async, KeyFn, "GetAsyncKeyState");
    REAL(r_keystate, KeyFn, "GetKeyState");
    REAL(r_kbdstate, KbdStateFn, "GetKeyboardState");
    REAL(r_rawdata, RawDataFn, "GetRawInputData");
    REAL(r_regraw, RegRawFn, "RegisterRawInputDevices");
    REAL(r_getregraw, GetRegRawFn, "GetRegisteredRawInputDevices");
    REAL(r_getpos, CursorPosFn, "GetCursorPos");
    REAL(r_setpos, SetCursorFn, "SetCursorPos");
    REAL(r_clip, ClipFn, "ClipCursor");
    g_hwnd = hwnd ? hwnd : ooff_find_window();
    HMODULE mod = g_cfg.hook_module ? GetModuleHandleA(g_cfg.hook_module) : GetModuleHandleA(NULL);
    int n = hook_one(mod);
    if (r_getregraw) {                                      /* registrations made before we arrived */
        RAWINPUTDEVICE devs[16];
        UINT cnt = 16;
        UINT got = r_getregraw(devs, &cnt, sizeof(RAWINPUTDEVICE));
        if (got != (UINT)-1) note_raw_registration(devs, got);
    }
    if (g_hwnd) {
        g_orig_proc = (WNDPROC)SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)sub_proc);
        if (g_orig_proc) ++n;
        RECT rc;
        if (GetClientRect(g_hwnd, &rc)) {
            POINT c = { (rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2 };
            ClientToScreen(g_hwnd, &c);
            g_vx = c.x; g_vy = c.y;
        }
    }
    olog("ooff %s: window 0x%p %s, %d hooks on %s, raw mouse %ld / keyboard %ld registered by the game, mouse mode %s",
         OOFF_VERSION, (void *)g_hwnd, g_orig_proc ? "subclassed" : "NOT subclassed", n,
         g_cfg.hook_module ? g_cfg.hook_module : "the exe", g_raw_mouse_reg, g_raw_kbd_reg,
         g_cfg.mouse_mode == 1 ? "messages" : g_cfg.mouse_mode == 2 ? "raw" : "auto");
    return n;
}
int ooff_hook_module(const char *name) { return g_installed ? hook_one(GetModuleHandleA(name)) : 0; }
int ooff_installed(void) { return g_installed != 0; }
HWND ooff_window(void) { return g_hwnd; }
void ooff_set_keep_active(int on) { InterlockedExchange(&g_keep, on != 0); }
void ooff_test_force_in_front(int v) { InterlockedExchange(&g_force_front, v); }
void ooff_set_log(void (*fn)(const char *)) { g_log = fn; }

/* ---- feeding ------------------------------------------------------------------------------------------------- */
static int raw_mouse_mode(void) {
    if (g_raw_dead) return 0;
    if (g_cfg.mouse_mode == 1) return 0;
    if (g_cfg.mouse_mode == 2) return 1;
    return g_raw_mouse_reg != 0;
}
static int is_extended(UINT vk) {
    switch (vk) {
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_INSERT: case VK_DELETE: case VK_HOME:
    case VK_END: case VK_PRIOR: case VK_NEXT: case VK_RCONTROL: case VK_RMENU: case VK_DIVIDE: case VK_NUMLOCK:
        return 1;
    default: return 0;
    }
}
static void post_raw_key(UINT vk, int down) {
    EnterCriticalSection(&g_raw_lock);
    LONG slot = g_raw_kbd_next;
    g_raw_kbd_next = (slot + 1 >= RAW_RING) ? 1 : slot + 1;
    RAWINPUT *r = &g_raw[slot];
    memset(r, 0, sizeof *r);
    r->header.dwType = RIM_TYPEKEYBOARD;
    r->header.dwSize = sizeof(RAWINPUT);
    r->data.keyboard.MakeCode = (USHORT)MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    r->data.keyboard.Flags = (USHORT)((down ? RI_KEY_MAKE : RI_KEY_BREAK) | (is_extended(vk) ? RI_KEY_E0 : 0));
    r->data.keyboard.VKey = (USHORT)vk;
    r->data.keyboard.Message = down ? WM_KEYDOWN : WM_KEYUP;
    LeaveCriticalSection(&g_raw_lock);
    PostMessageA(g_hwnd, WM_INPUT, RIM_INPUT, (LPARAM)(FAKE_RAW_BASE | (ULONG_PTR)slot));
    InterlockedIncrement(&g_st.raw_posted);
}
void ooff_key(UINT vk, int down) {
    if (!g_hwnd || vk >= 256) return;
    g_down[vk] = down ? 1 : 0;                              /* before the message: a per-frame poll reads it */
    if (g_raw_kbd_reg && g_cfg.raw_input && !g_raw_dead) { post_raw_key(vk, down); InterlockedIncrement(&g_st.keys_posted); return; }
    LPARAM l = 1 | ((LPARAM)MapVirtualKeyA(vk, MAPVK_VK_TO_VSC) << 16) | ((LPARAM)is_extended(vk) << 24);
    if (!down) l |= (LPARAM)3u << 30;
    UINT msg = (vk == VK_MENU || vk == VK_F10) ? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (down ? WM_KEYDOWN : WM_KEYUP);
    PostMessageA(g_hwnd, msg, vk, l);
    InterlockedIncrement(&g_st.keys_posted);
}
void ooff_tap(UINT vk) { ooff_key(vk, 1); ooff_key(vk, 0); }

void ooff_text(const char *utf8) {
    if (!g_hwnd || !utf8) return;
    WCHAR w[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, 256);
    for (int i = 0; i + 1 < n; ++i) {
        if (g_cfg.text_mode != 1) {
            SHORT vs = VkKeyScanW(w[i]);
            if (vs != -1) {
                UINT vk = (UINT)(vs & 0xFF), mods = (UINT)((vs >> 8) & 0xFF);
                if (mods & 1) ooff_key(VK_SHIFT, 1);
                if (mods & 2) ooff_key(VK_CONTROL, 1);
                if (mods & 4) ooff_key(VK_MENU, 1);
                ooff_key(vk, 1);
                ooff_key(vk, 0);
                if (mods & 4) ooff_key(VK_MENU, 0);
                if (mods & 2) ooff_key(VK_CONTROL, 0);
                if (mods & 1) ooff_key(VK_SHIFT, 0);
            }
        }
        if (g_cfg.text_mode != 0) { PostMessageW(g_hwnd, WM_CHAR, w[i], 1); InterlockedIncrement(&g_st.chars_posted); }
    }
}

static LPARAM client_lparam(void) {
    POINT p = { g_vx, g_vy };
    ScreenToClient(g_hwnd, &p);
    return MAKELPARAM((WORD)(SHORT)p.x, (WORD)(SHORT)p.y);
}
static void post_raw_mouse(void) {
    DWORD now = GetTickCount();
    if (InterlockedExchange(&g_raw_posted, 1)) {            /* one in flight: post again only once it is stale */
        if (now - (DWORD)g_raw_post_tick < RAW_STALE_MS) return;
        InterlockedIncrement(&g_st.raw_reposted);
        if (InterlockedIncrement(&g_raw_lost_run) >= RAW_NEVER_SEEN_MAX && !g_raw_seen_ever) {
            InterlockedExchange(&g_raw_dead, 1);            /* Windows drops them: messages from now on */
            InterlockedExchange(&g_raw_posted, 0);
            olog("ooff: %d fake WM_INPUT never reached the window; mouse moves go as WM_MOUSEMOVE from now on",
                 RAW_NEVER_SEEN_MAX);
            return;
        }
    }
    InterlockedExchange(&g_raw_post_tick, (LONG)now);
    PostMessageA(g_hwnd, WM_INPUT, RIM_INPUT, (LPARAM)FAKE_RAW_BASE);
    InterlockedIncrement(&g_st.raw_posted);
}
void ooff_mouse_move(LONG dx, LONG dy) {
    if (!g_hwnd || (!dx && !dy)) return;
    InterlockedIncrement(&g_st.moves_posted);
    if (raw_mouse_mode()) {
        EnterCriticalSection(&g_raw_lock);
        g_raw[0].data.mouse.lLastX += dx;
        g_raw[0].data.mouse.lLastY += dy;
        LeaveCriticalSection(&g_raw_lock);
        post_raw_mouse();
        return;
    }
    InterlockedExchangeAdd(&g_dx, dx);
    InterlockedExchangeAdd(&g_dy, dy);
    InterlockedExchange(&g_move_posted, 1);
    PostMessageA(g_hwnd, WM_MOUSEMOVE, 0, client_lparam());
}
void ooff_mouse_button(int button, int down) {
    static const UINT vk[3] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON };
    static const UINT dn[3] = { WM_LBUTTONDOWN, WM_RBUTTONDOWN, WM_MBUTTONDOWN };
    static const UINT up[3] = { WM_LBUTTONUP, WM_RBUTTONUP, WM_MBUTTONUP };
    static const WPARAM mk[3] = { MK_LBUTTON, MK_RBUTTON, MK_MBUTTON };
    static const USHORT rdn[3] = { RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_DOWN };
    static const USHORT rup[3] = { RI_MOUSE_LEFT_BUTTON_UP, RI_MOUSE_RIGHT_BUTTON_UP, RI_MOUSE_MIDDLE_BUTTON_UP };
    if (!g_hwnd || button < 0 || button > 2) return;
    g_down[vk[button]] = down ? 1 : 0;
    InterlockedIncrement(&g_st.buttons_posted);
    if (raw_mouse_mode()) {
        EnterCriticalSection(&g_raw_lock);
        g_raw[0].data.mouse.usButtonFlags |= down ? rdn[button] : rup[button];
        LeaveCriticalSection(&g_raw_lock);
        post_raw_mouse();
    }
    PostMessageA(g_hwnd, down ? dn[button] : up[button], down ? mk[button] : 0, client_lparam());
}
void ooff_mouse_wheel(int notches) {
    if (!g_hwnd || !notches) return;
    if (raw_mouse_mode()) {
        EnterCriticalSection(&g_raw_lock);
        g_raw[0].data.mouse.usButtonFlags |= RI_MOUSE_WHEEL;
        g_raw[0].data.mouse.usButtonData = (USHORT)(SHORT)(notches * WHEEL_DELTA);
        LeaveCriticalSection(&g_raw_lock);
        post_raw_mouse();
        return;
    }
    PostMessageA(g_hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(SHORT)(notches * WHEEL_DELTA)), MAKELPARAM(g_vx, g_vy));
}
void ooff_pad(const ooff_pad_state *st) {
    if (st) g_pad = *st; else memset(&g_pad, 0, sizeof g_pad);
    InterlockedIncrement(&g_pad_packet);
    InterlockedExchange(&g_pad_live, st != NULL || g_pad_live);
}
void ooff_release_all(void) {
    for (UINT vk = 1; vk < 256; ++vk) if (g_down[vk]) {
        if (vk == VK_LBUTTON) ooff_mouse_button(0, 0);
        else if (vk == VK_RBUTTON) ooff_mouse_button(1, 0);
        else if (vk == VK_MBUTTON) ooff_mouse_button(2, 0);
        else ooff_key(vk, 0);
    }
    ooff_pad(NULL);
}

/* ---- reading back -------------------------------------------------------------------------------------------- */
void ooff_get_stats(ooff_stats *out, int reset) {
    LONG *src = (LONG *)&g_st, *dst = (LONG *)out;
    for (size_t i = 0; i < sizeof g_st / sizeof(LONG); ++i) dst[i] = reset ? InterlockedExchange(&src[i], 0) : src[i];
}
void ooff_summary(void) {
    if (!g_installed) return;
    ooff_stats s;
    ooff_get_stats(&s, 1);
    olog("ooff per s: in front %d, raw mouse %d; deactivations hidden %ld, foreground faked %ld, keys %ld, chars %ld, "
         "moves %ld, buttons %ld, raw posted %ld seen %ld answered %ld skipped %ld re-posted %ld, held keys reported %ld, "
         "desktop cursor left alone %ld, pad reads %ld", really_in_front(), raw_mouse_mode(),
         s.deactivations_hidden, s.foreground_faked, s.keys_posted, s.chars_posted, s.moves_posted, s.buttons_posted,
         s.raw_posted, s.raw_seen, s.raw_answered, s.raw_skipped, s.raw_reposted, s.held_reported, s.cursor_kept,
         s.pad_reads);
}
