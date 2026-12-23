/* xr_buttons_selftest.c - the controllers' button bindings against a strict stand-in runtime (PRO-005, 2026-12-23).
 * No game, no headset, no OpenXR loader: xrh_setup and xrh_locate get their functions from here.
 *
 * The stand-in refuses a whole controller family when ONE path is not in that family's list in the OpenXR 1.0
 * specification (section 6.4), when an action name or shown name is used twice or badly spelled, or when a path does
 * not fit the action's kind. Checks: every family keeps every button we list; a runtime without the thumb rest keeps
 * the rest of Touch; a runtime that refuses all buttons keeps the hands; each control read arrives in the right place.
 * Exit 0 = all passed. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <openxr/openxr.h>
#include "../src/headpose_xr_hands.h"
#include "../src/headpose_xr_math.h"
#include "../src/xr_pad.h"

void log_msg(const char *fmt, ...) { (void)fmt; }
void jl_hand_q(char h, int ok, float a, float b, float c, float d, float e, float f, float g)
{ (void)h; (void)ok; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; }
static QuestSample got;
static int published;
void xrpad_publish(const QuestSample *q) { got = *q; published++; }

static int fails, checks;
static void check(int ok, const char *what) { checks++; if (!ok) { fails++; printf("FAIL  %s\n", what); } }

/* the specification's inputs per family; "l:" / "r:" = that hand only */
static const char *const SPEC[5][16] = {
    { "select/click", "menu/click", "grip/pose", 0 },
    { "l:x/click", "l:y/click", "l:menu/click", "r:a/click", "r:b/click", "squeeze/value", "trigger/value", "thumbstick/click",
      "thumbstick", "thumbrest/touch", "grip/pose", 0 },
    { "a/click", "b/click", "squeeze/value", "trigger/click", "trigger/value", "thumbstick/click", "thumbstick", "grip/pose", 0 },
    { "squeeze/click", "menu/click", "trigger/click", "trigger/value", "trackpad", "trackpad/click", "grip/pose", 0 },
    { "menu/click", "squeeze/click", "trigger/value", "thumbstick/click", "thumbstick", "trackpad", "trackpad/click", "grip/pose", 0 } };
static const char *const PROFILES[5] = { "/interaction_profiles/khr/simple_controller", "/interaction_profiles/oculus/touch_controller",
    "/interaction_profiles/valve/index_controller", "/interaction_profiles/htc/vive_controller", "/interaction_profiles/microsoft/motion_controller" };

static char paths[256][96];
static int npaths;
static struct { char name[64], shown[128]; XrActionType type; char path[96]; } act[64];
static int nact, bad_name, no_rest, no_buttons;
static int accepted[5];

static XRAPI_ATTR XrResult XRAPI_CALL f_path(XrInstance i, const char *s, XrPath *p) {
    (void)i;
    for (int k = 0; k < npaths; k++) if (!strcmp(paths[k], s)) { *p = (XrPath)(k + 1); return XR_SUCCESS; }
    strcpy(paths[npaths], s);
    *p = (XrPath)(++npaths);
    return XR_SUCCESS;
}
static XRAPI_ATTR XrResult XRAPI_CALL f_set(XrInstance i, const XrActionSetCreateInfo *c, XrActionSet *s) { (void)i; (void)c; *s = (XrActionSet)1; return XR_SUCCESS; }
static XRAPI_ATTR XrResult XRAPI_CALL f_action(XrActionSet s, const XrActionCreateInfo *c, XrAction *a) {
    (void)s;
    for (const char *p = c->actionName; *p; p++) if (!strchr("abcdefghijklmnopqrstuvwxyz0123456789-_.", *p)) bad_name++;
    for (int k = 0; k < nact; k++) if (!strcmp(act[k].name, c->actionName) || !strcmp(act[k].shown, c->localizedActionName)) bad_name++;
    strcpy(act[nact].name, c->actionName);
    strcpy(act[nact].shown, c->localizedActionName);
    act[nact].type = c->actionType;
    act[nact].path[0] = 0;
    *a = (XrAction)(uintptr_t)(++nact);
    return XR_SUCCESS;
}
static int fits(XrActionType t, const char *in) {
    const char *end = strrchr(in, '/');
    if (t == XR_ACTION_TYPE_POSE_INPUT) return end && !strcmp(end, "/pose");
    if (t == XR_ACTION_TYPE_VECTOR2F_INPUT) return !strcmp(in, "thumbstick") || !strcmp(in, "trackpad");
    if (t == XR_ACTION_TYPE_FLOAT_INPUT) return end && (!strcmp(end, "/value") || !strcmp(end, "/click"));
    return end && (!strcmp(end, "/click") || !strcmp(end, "/touch"));
}
static XRAPI_ATTR XrResult XRAPI_CALL f_suggest(XrInstance i, const XrInteractionProfileSuggestedBinding *b) {
    (void)i;
    int fam = -1;
    for (int k = 0; k < 5; k++) if (!strcmp(PROFILES[k], paths[b->interactionProfile - 1])) fam = k;
    if (fam < 0) return XR_ERROR_PATH_UNSUPPORTED;
    for (uint32_t k = 0; k < b->countSuggestedBindings; k++) {
        const char *p = paths[b->suggestedBindings[k].binding - 1];
        int a = (int)(uintptr_t)b->suggestedBindings[k].action - 1, left = !strncmp(p, "/user/hand/left/input/", 22), ok = 0;
        const char *in = left ? p + 22 : !strncmp(p, "/user/hand/right/input/", 23) ? p + 23 : "";
        for (int e = 0; SPEC[fam][e]; e++) {
            const char *s = SPEC[fam][e];
            if (s[1] == ':') { if ((s[0] == 'l') != left) continue; s += 2; }
            ok |= !strcmp(s, in);
        }
        if (!ok || a < 0 || a >= nact || !fits(act[a].type, in)) { if (!no_buttons) printf("  refused: family %d, %s\n", fam, p); return XR_ERROR_PATH_UNSUPPORTED; }
        if ((no_rest && strstr(p, "thumbrest")) || (no_buttons && !strstr(p, "/pose"))) return XR_ERROR_PATH_UNSUPPORTED;
    }
    accepted[fam] = (int)b->countSuggestedBindings;
    if (fam == 1) for (uint32_t k = 0; k < b->countSuggestedBindings; k++)
        strcpy(act[(int)(uintptr_t)b->suggestedBindings[k].action - 1].path, paths[b->suggestedBindings[k].binding - 1]);
    return XR_SUCCESS;
}
static XRAPI_ATTR XrResult XRAPI_CALL f_attach(XrSession s, const XrSessionActionSetsAttachInfo *a) { (void)s; (void)a; return XR_SUCCESS; }
static XRAPI_ATTR XrResult XRAPI_CALL f_space(XrSession s, const XrActionSpaceCreateInfo *c, XrSpace *o) { (void)s; (void)c; *o = (XrSpace)1; return XR_SUCCESS; }
static XrResult sync_answer = XR_SUCCESS;
static XRAPI_ATTR XrResult XRAPI_CALL f_sync(XrSession s, const XrActionsSyncInfo *i) { (void)s; (void)i; return sync_answer; }
static XRAPI_ATTR XrResult XRAPI_CALL f_locate(XrSpace a, XrSpace b, XrTime t, XrSpaceLocation *l) { (void)a; (void)b; (void)t; l->locationFlags = 0; return XR_SUCCESS; }

/* the pretend player: one path is pushed, everything else rests */
static const char *pushed = "";
static int active = 1;
static const char *path_of(const XrActionStateGetInfo *g) { return act[(int)(uintptr_t)g->action - 1].path; }
static XRAPI_ATTR XrResult XRAPI_CALL f_bool(XrSession s, const XrActionStateGetInfo *g, XrActionStateBoolean *o)
{ (void)s; o->isActive = active; o->currentState = !strcmp(path_of(g), pushed); return XR_SUCCESS; }
static XRAPI_ATTR XrResult XRAPI_CALL f_float(XrSession s, const XrActionStateGetInfo *g, XrActionStateFloat *o)
{ (void)s; o->isActive = active; o->currentState = !strcmp(path_of(g), pushed) ? 0.75f : 0.0f; return XR_SUCCESS; }
static XRAPI_ATTR XrResult XRAPI_CALL f_vec(XrSession s, const XrActionStateGetInfo *g, XrActionStateVector2f *o)
{ (void)s; int on = !strcmp(path_of(g), pushed); o->isActive = active; o->currentState.x = on ? 0.25f : 0; o->currentState.y = on ? -0.5f : 0; return XR_SUCCESS; }

static XRAPI_ATTR XrResult XRAPI_CALL gipa(XrInstance i, const char *n, PFN_xrVoidFunction *f) {
    static const struct { const char *n; void *f; } T[] = {
        { "xrStringToPath", (void *)f_path }, { "xrCreateActionSet", (void *)f_set }, { "xrCreateAction", (void *)f_action },
        { "xrSuggestInteractionProfileBindings", (void *)f_suggest }, { "xrAttachSessionActionSets", (void *)f_attach },
        { "xrCreateActionSpace", (void *)f_space }, { "xrSyncActions", (void *)f_sync }, { "xrLocateSpace", (void *)f_locate },
        { "xrGetActionStateBoolean", (void *)f_bool }, { "xrGetActionStateFloat", (void *)f_float }, { "xrGetActionStateVector2f", (void *)f_vec } };
    (void)i;
    for (size_t k = 0; k < sizeof T / sizeof T[0]; k++) if (!strcmp(T[k].n, n)) { *f = (PFN_xrVoidFunction)T[k].f; return XR_SUCCESS; }
    *f = NULL;
    return XR_ERROR_FUNCTION_UNSUPPORTED;
}
static int setup(void) { nact = npaths = bad_name = 0; memset(accepted, 0, sizeof accepted); return xrh_setup(gipa, (XrInstance)1, (XrSession)1); }

int main(void) {
    no_rest = 1;
    check(setup() && accepted[1] == 15 && accepted[2] == 14, "a runtime without the thumb rest keeps every other Touch button");
    no_rest = 0; no_buttons = 1;
    check(setup() && accepted[0] == 2 && accepted[1] == 2 && accepted[4] == 2, "a runtime that refuses the buttons keeps the hands");
    no_buttons = 0;
    check(setup(), "set up");
    static const int want[5] = { 5, 16, 14, 9, 11 };
    for (int k = 0; k < 5; k++) { char w[80]; _snprintf(w, sizeof w, "family %d keeps all its %d bindings (got %d)", k, want[k], accepted[k]); check(accepted[k] == want[k], w); }
    check(!bad_name, "every action has its own well-spelled name");

    static const struct { const char *p; unsigned b; int f; } R[] = {     /* f: 1-4 triggers and grips, 5-6 sticks */
        { "/user/hand/right/input/a/click", QB_A, 0 }, { "/user/hand/right/input/b/click", QB_B, 0 },
        { "/user/hand/left/input/x/click", QB_X, 0 }, { "/user/hand/left/input/y/click", QB_Y, 0 },
        { "/user/hand/left/input/menu/click", QB_MENU, 0 }, { "/user/hand/left/input/thumbstick/click", QB_LSTICK, 0 },
        { "/user/hand/right/input/thumbstick/click", QB_RSTICK, 0 }, { "/user/hand/left/input/thumbrest/touch", QB_LREST, 0 },
        { "/user/hand/left/input/trigger/value", 0, 1 }, { "/user/hand/right/input/trigger/value", 0, 2 },
        { "/user/hand/left/input/squeeze/value", 0, 3 }, { "/user/hand/right/input/squeeze/value", 0, 4 },
        { "/user/hand/left/input/thumbstick", 0, 5 }, { "/user/hand/right/input/thumbstick", 0, 6 } };
    for (size_t k = 0; k < sizeof R / sizeof R[0]; k++) {
        pushed = R[k].p;
        xrh_locate((XrSpace)1, 1, 0.5f);
        QuestSample w;
        memset(&w, 0, sizeof w);
        w.buttons = R[k].b;
        w.head_yaw = 0.5f;
        if (R[k].f == 1) w.lt = 0.75f;
        if (R[k].f == 2) w.rt = 0.75f;
        if (R[k].f == 3) w.lg = 0.75f;
        if (R[k].f == 4) w.rg = 0.75f;
        if (R[k].f == 5) { w.lx = 0.25f; w.ly = -0.5f; }
        if (R[k].f == 6) { w.rx = 0.25f; w.ry = -0.5f; }
        check(!memcmp(&w, &got, sizeof w), R[k].p);
    }
    active = 0;
    pushed = "/user/hand/right/input/a/click";
    xrh_locate((XrSpace)1, 1, 0.0f);
    check(!got.buttons, "a controller that is asleep presses nothing");
    active = 1;
    int n = published;
    sync_answer = XR_ERROR_SESSION_LOST;
    xrh_locate((XrSpace)1, 1, 0.0f);
    check(published == n, "no sync, no sample (xr_pad.c lets go by itself)");
    printf("xr buttons: %d checks, %d failed\nRESULT: %s\n", checks, fails, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
