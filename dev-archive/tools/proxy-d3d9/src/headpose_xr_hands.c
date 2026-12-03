/* headpose_xr_hands.c - the two controllers' grip poses, read on the headset thread (2026-12-03, Build PC; Tefa:
 * "movable hands"). Same shape as Hard Reset's hxr.c (proven live there): one action set, a grip pose action per
 * hand, bound for the common controller families, two action spaces located in LOCAL every headset frame. Each
 * controller then goes through hx_pose_from_xr, so it lands in the camera's axes with the SAME recentre as the head.
 * VR Bench's layer (or a real headset) supplies the poses; the OpenXR Simulator alone gives fixed default ones. */
#include <windows.h>
#include <string.h>
#include <openxr/openxr.h>
#include "headpose_xr_hands.h"
#include "headpose_xr_math.h"
#include "jitterlog.h"           /* declarations only; the recorder lives in headpose_xr.c */

void log_msg(const char *fmt, ...);     /* proxy.c */

#define XRH(name) static PFN_##name p_##name
XRH(xrStringToPath); XRH(xrCreateActionSet); XRH(xrCreateAction); XRH(xrSuggestInteractionProfileBindings);
XRH(xrAttachSessionActionSets); XRH(xrCreateActionSpace); XRH(xrSyncActions); XRH(xrLocateSpace);

static XrInstance g_inst;
static XrSession g_sess;
static XrActionSet g_set;
static XrAction g_grip[2];
static XrSpace g_space[2];
static int g_on;
static volatile LONG g_seq;
static HeadPose g_pub[2];
static int g_valid[2];

static int load(PFN_xrGetInstanceProcAddr gipa, const char *name, PFN_xrVoidFunction *out) {
    return XR_SUCCEEDED(gipa(g_inst, name, out)) && *out;
}
#define XRHLOAD(gipa, name) load(gipa, #name, (PFN_xrVoidFunction *)&p_##name)

static XrPath path(const char *s) { XrPath p = XR_NULL_PATH; p_xrStringToPath(g_inst, s, &p); return p; }

int xrh_setup(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrSession sess) {
    static const char *const profiles[] = {
        "/interaction_profiles/khr/simple_controller", "/interaction_profiles/oculus/touch_controller",
        "/interaction_profiles/valve/index_controller", "/interaction_profiles/htc/vive_controller",
        "/interaction_profiles/microsoft/motion_controller" };
    static const char *const names[2] = { "left_grip", "right_grip" }, *const shown[2] = { "Left hand", "Right hand" };
    g_inst = inst;
    g_sess = sess;
    if (!(XRHLOAD(gipa, xrStringToPath) && XRHLOAD(gipa, xrCreateActionSet) && XRHLOAD(gipa, xrCreateAction) &&
          XRHLOAD(gipa, xrSuggestInteractionProfileBindings) && XRHLOAD(gipa, xrAttachSessionActionSets) &&
          XRHLOAD(gipa, xrCreateActionSpace) && XRHLOAD(gipa, xrSyncActions) && XRHLOAD(gipa, xrLocateSpace))) {
        log_msg("XR: hands: the runtime lacks the action functions - controllers OFF");
        return 0;
    }
    XrActionSetCreateInfo asi = { XR_TYPE_ACTION_SET_CREATE_INFO };
    strcpy(asi.actionSetName, "hands");
    strcpy(asi.localizedActionSetName, "Hands");
    if (XR_FAILED(p_xrCreateActionSet(inst, &asi, &g_set))) { log_msg("XR: hands: no action set - controllers OFF"); return 0; }
    for (int h = 0; h < 2; ++h) {
        XrActionCreateInfo ai = { XR_TYPE_ACTION_CREATE_INFO };
        ai.actionType = XR_ACTION_TYPE_POSE_INPUT;
        strcpy(ai.actionName, names[h]);
        strcpy(ai.localizedActionName, shown[h]);
        if (XR_FAILED(p_xrCreateAction(g_set, &ai, &g_grip[h]))) { log_msg("XR: hands: no grip action - controllers OFF"); return 0; }
    }
    int bound = 0;
    for (size_t i = 0; i < sizeof profiles / sizeof profiles[0]; ++i) {
        XrActionSuggestedBinding b[2] = { { g_grip[0], path("/user/hand/left/input/grip/pose") },
                                          { g_grip[1], path("/user/hand/right/input/grip/pose") } };
        XrInteractionProfileSuggestedBinding sb = { XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING };
        sb.interactionProfile = path(profiles[i]);
        sb.countSuggestedBindings = 2;
        sb.suggestedBindings = b;
        bound += XR_SUCCEEDED(p_xrSuggestInteractionProfileBindings(inst, &sb));
    }
    XrSessionActionSetsAttachInfo at = { XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO };
    at.countActionSets = 1;
    at.actionSets = &g_set;
    if (XR_FAILED(p_xrAttachSessionActionSets(sess, &at))) { log_msg("XR: hands: action set not attached - controllers OFF"); return 0; }
    for (int h = 0; h < 2; ++h) {
        XrActionSpaceCreateInfo si = { XR_TYPE_ACTION_SPACE_CREATE_INFO };
        si.action = g_grip[h];
        si.poseInActionSpace.orientation.w = 1.0f;
        if (XR_FAILED(p_xrCreateActionSpace(sess, &si, &g_space[h]))) { log_msg("XR: hands: no hand space - controllers OFF"); return 0; }
    }
    g_on = 1;
    log_msg("XR: hands: controllers ON (grip poses, %d of %d controller families accepted)", bound,
            (int)(sizeof profiles / sizeof profiles[0]));
    return 1;
}

void xrh_locate(XrSpace local, XrTime t) {
    if (!g_on) return;
    XrActiveActionSet active = { g_set, XR_NULL_PATH };
    XrActionsSyncInfo si = { XR_TYPE_ACTIONS_SYNC_INFO };
    si.countActiveActionSets = 1;
    si.activeActionSets = &active;
    if (XR_FAILED(p_xrSyncActions(g_sess, &si))) return;      /* not focused yet: nothing to read */
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
    HeadPose hp[2];
    int ok[2];
    for (int h = 0; h < 2; ++h) {
        XrSpaceLocation loc = { XR_TYPE_SPACE_LOCATION };
        XrResult lr = p_xrLocateSpace(g_space[h], local, t, &loc);
        ok[h] = XR_SUCCEEDED(lr) && (loc.locationFlags & need) == need;
        jl_hand_q(h ? 'R' : 'L', ok[h], loc.pose.orientation.x, loc.pose.orientation.y, loc.pose.orientation.z,
                  loc.pose.orientation.w, loc.pose.position.x, loc.pose.position.y, loc.pose.position.z);
        if (!ok[h]) continue;
        float q[4] = { loc.pose.orientation.x, loc.pose.orientation.y, loc.pose.orientation.z, loc.pose.orientation.w };
        float p[3] = { loc.pose.position.x, loc.pose.position.y, loc.pose.position.z };
        hx_pose_from_xr(q, p, &hp[h]);
    }
    InterlockedIncrement(&g_seq);
    MemoryBarrier();
    for (int h = 0; h < 2; ++h) { g_valid[h] = ok[h]; if (ok[h]) g_pub[h] = hp[h]; }
    MemoryBarrier();
    InterlockedIncrement(&g_seq);
}

int xrh_latest(HeadPose out[2], int valid[2]) {
    for (int tries = 0; tries < 8; ++tries) {
        LONG s0 = g_seq;
        if (s0 & 1) { YieldProcessor(); continue; }
        MemoryBarrier();
        out[0] = g_pub[0]; out[1] = g_pub[1]; valid[0] = g_valid[0]; valid[1] = g_valid[1];
        MemoryBarrier();
        if (g_seq == s0) return valid[0] || valid[1];
    }
    return 0;
}
