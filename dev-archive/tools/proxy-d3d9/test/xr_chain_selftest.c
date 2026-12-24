/* xr_chain_selftest.c - the whole way from a pressed Quest button to what the engine reads (2026-12-23). No game, no
 * headset: the SHIPPED headset thread runs against fake_xr_loader.dll, and the pad is read through this program's own
 * by-number xinput1_3 import, as the engine does it.
 *   1. the headset is not connected at first: the mod keeps asking and starts by itself when it is;
 *   2. the A button and the left stick arrive on the pad; in play the stick walks where the head looks;
 *   2b. a made-up place in the first frames is not kept as the start;
 *   3. the headset goes away: everything is let go.
 * -DPLANT_NEVER_THERE=1: the headset never comes, the test must FAIL. Exit 0 = all passed. Needs, beside the exe:
 * fake_xr_loader.dll. Writes its ini, switch file and jitter recording beside itself too, nowhere else. */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../src/headpose_xr.h"
#include "../src/xr_pad.h"
#include "../src/hands_ik.h"
#include <math.h>

__declspec(dllimport) DWORD WINAPI XInputGetState(DWORD, void *);
typedef struct { DWORD packet; PadState pad; } St;

void log_msg(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("  log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
static int fails, checks;
static void check(int ok, const char *what) { checks++; printf("%s  %s\n", ok ? "ok   " : "FAIL ", what); if (!ok) fails++; }

static HeadPose pose;
static int poses;
static void run(DWORD ms) { DWORD t = GetTickCount(); while (GetTickCount() - t < ms) { poses += headpose_xr_poll(&pose); Sleep(5); } }

int main(void) {
    char dir[MAX_PATH], p[MAX_PATH + 40], lib[MAX_PATH + 40], sw[MAX_PATH + 40];
    GetModuleFileNameA(NULL, dir, MAX_PATH);
    *strrchr(dir, '\\') = 0;
    SetEnvironmentVariableA("LOCALAPPDATA", dir);        /* the jitter recorder writes here, not among the real ones */
    sprintf(p, "%s\\prototype_vr.ini", dir);
    sprintf(lib, "%s\\fake_xr_loader.dll", dir);
    sprintf(sw, "%s\\prototype_headset.txt", dir);
    WritePrivateProfileStringA("vr", "LoaderPath", lib, p);
    WritePrivateProfileStringA("vr", "RuntimeJson", "none", p);
    WritePrivateProfileStringA("vr", "Picture", "0", p);
    HMODULE f = LoadLibraryA(lib);
    if (!f) { printf("FAIL  no fake_xr_loader.dll\n"); return 2; }
#define G(type, name) volatile type *name = (volatile type *)(void *)GetProcAddress(f, #name)
    G(LONG, fake_not_there); G(LONG, fake_asked); G(LONG, fake_frames); G(LONG, fake_press_a); G(LONG, fake_lost);
    G(float, fake_head_right_deg); G(float, fake_left_stick_y); G(float, fake_head_up_m);
    (void)fake_not_there;
#ifdef PLANT_NEVER_THERE
    *fake_not_there = 1000000;
#endif
    check(xrpad_install(GetModuleHandleA(NULL)) == 1, "the by-number pad import is ours");
    CloseHandle(CreateFileA(sw, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));

    for (int i = 0; i < 100 && !poses; i++) run(50);
    check(*fake_asked == 3, "not there twice: asked a third time, and not again once it was there");
    check(poses > 0 && *fake_frames > 0, "the headset came later and the head pose arrived by itself");
    run(150);
    check(fabs(pose.y_m) < 0.01, "the first frames' made-up place is not kept as the start (was 1.22 m too high)");
    for (int i = 0; i < 20; i++) { *fake_head_up_m = 0.03f * (i + 1); run(20); }
    run(150);
    check(fabs(pose.y_m - 0.6) < 0.01, "standing up 60 cm at a person's speed is real movement");
    *fake_head_up_m = 0.0f;
    run(100);
    St s;
    memset(&s, 0, sizeof s);
    XInputGetState(0, &s);
    unsigned short others = s.pad.buttons;               /* a real pad plugged into this PC may be resting on something */
    *fake_press_a = 1;
    *fake_left_stick_y = 1.0f;
    *fake_head_right_deg = 90.0f;
    run(150);
    check(pose.rot[6] > 0.99, "the head is turned 90 deg right");
    check(XInputGetState(0, &s) == 0 && (s.pad.buttons & 0x1000), "Quest A is pressed on the pad");
    check(s.pad.ly > 32000 && s.pad.lx < 700 && s.pad.lx > -700, "in a menu the stick is as pushed");
    xrpad_note_scene();
    XInputGetState(0, &s);
    check(s.pad.lx > 32000 && s.pad.ly < 700 && s.pad.ly > -700, "in play it walks where the head looks: to the right");
    xrpad_note_body();
    XInputGetState(0, &s);
    check(s.pad.lx > 32000, "bodies are skinned: still in play");
    for (int i = 0; i < 40; i++) { run(10); xrpad_note_scene(); }          /* the pause menu: the camera runs on, nobody is skinned */
    XInputGetState(0, &s);
    check(s.pad.ly > 32000 && s.pad.lx < 700 && s.pad.lx > -700, "paused: the stick is as pushed again");
    xrpad_note_body();
    XInputGetState(0, &s);
    check(s.pad.lx > 32000, "out of the pause: by the head again");
    { HandGoal g[2]; Mat4 was, now, inv; memset(g, 0, sizeof g); memset(&was, 0, sizeof was); memset(&now, 0, sizeof now);
      for (int k = 0; k < 4; k++) was.m[k][k] = 1.0f;
      was.m[3][0] = 100.0f; was.m[3][2] = 50.0f;                            /* he stood here, facing along the axes ... */
      now.m[0][2] = -1.0f; now.m[1][1] = 1.0f; now.m[2][0] = 1.0f; now.m[3][0] = 100.2f; now.m[3][2] = 50.3f; now.m[3][3] = 1.0f;
      g[0].valid = 1; for (int k = 0; k < 4; k++) g[0].wrist.m[k][k] = 1.0f;
      g[0].wrist.m[3][0] = 0.3f; g[0].wrist.m[3][1] = 1.2f; g[0].wrist.m[3][2] = -0.4f;
      hands_rigid_inverse(&inv, &now);                                      /* ... and is now 0.36 m on and turned 90 deg */
      hands_rebase_goals(g, &was, &inv);
      float w[3], a[3]; const float *p = g[0].wrist.m[3];
      for (int c = 0; c < 3; c++) { w[c] = p[0] * now.m[0][c] + p[1] * now.m[1][c] + p[2] * now.m[2][c] + now.m[3][c];
                                    a[c] = g[0].wrist.m[0][0] * now.m[0][c] + g[0].wrist.m[0][1] * now.m[1][c] + g[0].wrist.m[0][2] * now.m[2][c]; }
      check(fabsf(w[0] - 100.3f) < 1e-3f && fabsf(w[1] - 1.2f) < 1e-3f && fabsf(w[2] - 49.6f) < 1e-3f, "Alex moved on and turned: the hand stays at its place in the world");
      check(fabsf(a[0] - 1.0f) < 1e-4f && fabsf(a[1]) < 1e-4f && fabsf(a[2]) < 1e-4f, "... and keeps its turn in the world"); }
    *fake_lost = 1;
    run(400);
    check(XInputGetState(0, &s) == 0 && s.pad.buttons == (others & ~0x1000) && s.pad.lx < 8000 && s.pad.ly < 8000,
          "the headset stops: A and the stick are let go");
    DeleteFileA(sw);
    printf("xr chain: %d checks, %d failed\nRESULT: %s\n", checks, fails, fails ? "FAIL" : "PASS");
    fflush(stdout);
    ExitProcess(fails ? 1 : 0);                          /* the headset thread is left to process exit, as in the game */
}
