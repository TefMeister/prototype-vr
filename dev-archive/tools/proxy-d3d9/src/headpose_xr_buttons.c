/* headpose_xr_buttons.c - the controllers' buttons, triggers, grips and sticks (PRO-005, 2026-12-23, /pd).
 * The actions live in the same action set as the grip poses (headpose_xr_hands.c), because a session takes its action
 * sets once. The bindings per controller family are The Darkness's (its SDK patches 11 and 17, worn there), one
 * action per control instead of one per pair. */
#include <windows.h>
#include <string.h>
#include "headpose_xr_buttons.h"
#include "xr_pad.h"

void log_msg(const char *fmt, ...);     /* proxy.c */

#define XRB(name) static PFN_##name p_##name
XRB(xrStringToPath); XRB(xrCreateAction); XRB(xrGetActionStateBoolean); XRB(xrGetActionStateFloat); XRB(xrGetActionStateVector2f);

enum { AC_A, AC_B, AC_X, AC_Y, AC_MENU, AC_LSTICK, AC_RSTICK, AC_LREST, AC_BUTTONS,           /* booleans, in QB_* bit order */
       AC_LT = AC_BUTTONS, AC_RT, AC_LG, AC_RG, AC_LMOVE, AC_RMOVE, AC_COUNT };
static const struct { const char *name, *shown; XrActionType type; } ACTIONS[AC_COUNT] = {
    { "a_button", "A", XR_ACTION_TYPE_BOOLEAN_INPUT }, { "b_button", "B", XR_ACTION_TYPE_BOOLEAN_INPUT },
    { "x_button", "X", XR_ACTION_TYPE_BOOLEAN_INPUT }, { "y_button", "Y", XR_ACTION_TYPE_BOOLEAN_INPUT },
    { "menu_button", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT },
    { "left_stick_click", "Left stick click", XR_ACTION_TYPE_BOOLEAN_INPUT },
    { "right_stick_click", "Right stick click", XR_ACTION_TYPE_BOOLEAN_INPUT },
    { "left_thumb_rest", "Left thumb rest", XR_ACTION_TYPE_BOOLEAN_INPUT },
    { "left_trigger", "Left trigger", XR_ACTION_TYPE_FLOAT_INPUT }, { "right_trigger", "Right trigger", XR_ACTION_TYPE_FLOAT_INPUT },
    { "left_squeeze", "Left grip", XR_ACTION_TYPE_FLOAT_INPUT }, { "right_squeeze", "Right grip", XR_ACTION_TYPE_FLOAT_INPUT },
    { "left_stick", "Left stick", XR_ACTION_TYPE_VECTOR2F_INPUT }, { "right_stick", "Right stick", XR_ACTION_TYPE_VECTOR2F_INPUT } };

#define L "/user/hand/left/input/"
#define R "/user/hand/right/input/"
typedef struct { int action; const char *path; } Bind;
static const Bind B_SIMPLE[] = { { AC_LT, L "select/click" }, { AC_RT, R "select/click" }, { AC_MENU, L "menu/click" } };
static const Bind B_TOUCH[] = {
    { AC_A, R "a/click" }, { AC_B, R "b/click" }, { AC_X, L "x/click" }, { AC_Y, L "y/click" }, { AC_MENU, L "menu/click" },
    { AC_LSTICK, L "thumbstick/click" }, { AC_RSTICK, R "thumbstick/click" }, { AC_LT, L "trigger/value" },
    { AC_RT, R "trigger/value" }, { AC_LG, L "squeeze/value" }, { AC_RG, R "squeeze/value" }, { AC_LMOVE, L "thumbstick" },
    { AC_RMOVE, R "thumbstick" }, { AC_LREST, L "thumbrest/touch" } };
static const Bind B_INDEX[] = {          /* a and b on both hands: the left pair stands in for X and Y; no menu button */
    { AC_A, R "a/click" }, { AC_B, R "b/click" }, { AC_X, L "a/click" }, { AC_Y, L "b/click" },
    { AC_LSTICK, L "thumbstick/click" }, { AC_RSTICK, R "thumbstick/click" }, { AC_LT, L "trigger/value" },
    { AC_RT, R "trigger/value" }, { AC_LG, L "squeeze/value" }, { AC_RG, R "squeeze/value" }, { AC_LMOVE, L "thumbstick" },
    { AC_RMOVE, R "thumbstick" } };
static const Bind B_VIVE[] = {           /* trigger, grip (a click) and menu; the trackpad is the stick */
    { AC_MENU, L "menu/click" }, { AC_LT, L "trigger/value" }, { AC_RT, R "trigger/value" }, { AC_LG, L "squeeze/click" },
    { AC_RG, R "squeeze/click" }, { AC_LMOVE, L "trackpad" }, { AC_RMOVE, R "trackpad" } };
static const Bind B_WMR[] = {
    { AC_MENU, L "menu/click" }, { AC_LSTICK, L "thumbstick/click" }, { AC_RSTICK, R "thumbstick/click" },
    { AC_LT, L "trigger/value" }, { AC_RT, R "trigger/value" }, { AC_LG, L "squeeze/click" }, { AC_RG, R "squeeze/click" },
    { AC_LMOVE, L "thumbstick" }, { AC_RMOVE, R "thumbstick" } };
#undef L
#undef R
#define SET(b) { b, (int)(sizeof b / sizeof b[0]) }
static const struct { const Bind *b; int n; } SETS[XRB_FAMILIES] = { SET(B_SIMPLE), SET(B_TOUCH), SET(B_INDEX), SET(B_VIVE), SET(B_WMR) };
typedef char bindings_fit[sizeof B_TOUCH / sizeof B_TOUCH[0] <= XRB_MAX_BINDINGS ? 1 : -1];

static XrInstance g_inst;
static XrAction g_act[AC_COUNT];
static int g_on;

int xrb_create(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrActionSet set) {
#define XRBLOAD(name) (XR_SUCCEEDED(gipa(inst, #name, (PFN_xrVoidFunction *)&p_##name)) && p_##name)
    g_inst = inst;
    if (!(XRBLOAD(xrStringToPath) && XRBLOAD(xrCreateAction) && XRBLOAD(xrGetActionStateBoolean) &&
          XRBLOAD(xrGetActionStateFloat) && XRBLOAD(xrGetActionStateVector2f))) {
        log_msg("PAD: the runtime lacks the button functions - no Quest pad");
        return 0;
    }
    for (int i = 0; i < AC_COUNT; i++) {
        XrActionCreateInfo ai = { XR_TYPE_ACTION_CREATE_INFO };
        ai.actionType = ACTIONS[i].type;
        strcpy(ai.actionName, ACTIONS[i].name);
        strcpy(ai.localizedActionName, ACTIONS[i].shown);
        XrResult r = p_xrCreateAction(set, &ai, &g_act[i]);
        if (XR_FAILED(r)) { log_msg("PAD: action %s refused (XrResult %d) - no Quest pad", ACTIONS[i].name, (int)r); return 0; }
    }
    g_on = 1;
    return 1;
}

int xrb_bindings(int family, int with_rest, XrActionSuggestedBinding *out) {
    int n = 0;
    if (!g_on || family < 0 || family >= XRB_FAMILIES) return 0;
    for (int i = 0; i < SETS[family].n; i++) {
        const Bind *b = &SETS[family].b[i];
        if (b->action == AC_LREST && !with_rest) continue;
        out[n].action = g_act[b->action];
        if (XR_SUCCEEDED(p_xrStringToPath(g_inst, b->path, &out[n].binding))) n++;
    }
    return n;
}

static float read_float(XrSession s, int a) {
    XrActionStateGetInfo gi = { XR_TYPE_ACTION_STATE_GET_INFO };
    XrActionStateFloat st = { XR_TYPE_ACTION_STATE_FLOAT };
    gi.action = g_act[a];
    return XR_SUCCEEDED(p_xrGetActionStateFloat(s, &gi, &st)) && st.isActive ? st.currentState : 0.0f;
}
static void read_stick(XrSession s, int a, float *x, float *y) {
    XrActionStateGetInfo gi = { XR_TYPE_ACTION_STATE_GET_INFO };
    XrActionStateVector2f st = { XR_TYPE_ACTION_STATE_VECTOR2F };
    gi.action = g_act[a];
    if (XR_SUCCEEDED(p_xrGetActionStateVector2f(s, &gi, &st)) && st.isActive) { *x = st.currentState.x; *y = st.currentState.y; }
}

void xrb_read(XrSession sess, float head_yaw) {
    QuestSample q;
    if (!g_on) return;
    memset(&q, 0, sizeof q);
    for (int i = 0; i < AC_BUTTONS; i++) {
        XrActionStateGetInfo gi = { XR_TYPE_ACTION_STATE_GET_INFO };
        XrActionStateBoolean st = { XR_TYPE_ACTION_STATE_BOOLEAN };
        gi.action = g_act[i];
        if (XR_SUCCEEDED(p_xrGetActionStateBoolean(sess, &gi, &st)) && st.isActive && st.currentState) q.buttons |= 1u << i;
    }
    q.lt = read_float(sess, AC_LT);
    q.rt = read_float(sess, AC_RT);
    q.lg = read_float(sess, AC_LG);
    q.rg = read_float(sess, AC_RG);
    read_stick(sess, AC_LMOVE, &q.lx, &q.ly);
    read_stick(sess, AC_RMOVE, &q.rx, &q.ry);
    q.head_yaw = head_yaw;
    xrpad_publish(&q);
}
