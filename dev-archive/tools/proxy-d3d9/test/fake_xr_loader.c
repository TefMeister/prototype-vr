/* fake_xr_loader.c - a stand-in for openxr_loader.dll, for xr_chain_selftest.c only (2026-12-23). Never shipped.
 * It behaves like a runtime whose headset is not connected at first: xrGetSystem says "not available" as often as
 * fake_not_there asks, then the session starts and frames run with the head, buttons and sticks the test sets. */
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <string.h>
#include <math.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#define SHOWN __declspec(dllexport)
SHOWN volatile LONG fake_not_there = 2, fake_asked, fake_frames, fake_press_a, fake_lost;
SHOWN volatile float fake_head_right_deg, fake_left_stick_y, fake_head_up_m;
SHOWN volatile LONG fake_made_up_frames = 3;       /* the first frames carry a made-up place, as Virtual Desktop's did 2026-12-24 */

static char paths[256][96], act_name[64][64];
static int npaths, nact, ready_sent;

#define FN(name) static XRAPI_ATTR XrResult XRAPI_CALL f_##name
FN(xrCreateInstance)(const XrInstanceCreateInfo *c, XrInstance *i) { (void)c; *i = (XrInstance)1; return XR_SUCCESS; }
FN(xrGetSystem)(XrInstance i, const XrSystemGetInfo *g, XrSystemId *s) {
    (void)i; (void)g;
    if (InterlockedIncrement(&fake_asked) <= fake_not_there) return XR_ERROR_FORM_FACTOR_UNAVAILABLE;
    *s = 1;
    return XR_SUCCESS;
}
FN(xrGetD3D11GraphicsRequirementsKHR)(XrInstance i, XrSystemId s, XrGraphicsRequirementsD3D11KHR *r) {
    (void)i; (void)s;
    memset(&r->adapterLuid, 0, sizeof r->adapterLuid);          /* no match: the first adapter */
    r->minFeatureLevel = D3D_FEATURE_LEVEL_11_0;
    return XR_SUCCESS;
}
FN(xrCreateSession)(XrInstance i, const XrSessionCreateInfo *c, XrSession *s) { (void)i; (void)c; *s = (XrSession)1; return XR_SUCCESS; }
FN(xrCreateReferenceSpace)(XrSession s, const XrReferenceSpaceCreateInfo *c, XrSpace *o)
{ (void)s; *o = (XrSpace)(uintptr_t)(c->referenceSpaceType == XR_REFERENCE_SPACE_TYPE_VIEW ? 2 : 1); return XR_SUCCESS; }
FN(xrPollEvent)(XrInstance i, XrEventDataBuffer *b) {
    (void)i;
    if (ready_sent) return XR_EVENT_UNAVAILABLE;
    XrEventDataSessionStateChanged *e = (XrEventDataSessionStateChanged *)b;
    e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->state = XR_SESSION_STATE_READY;
    ready_sent = 1;
    return XR_SUCCESS;
}
FN(xrBeginSession)(XrSession s, const XrSessionBeginInfo *b) { (void)s; (void)b; return XR_SUCCESS; }
FN(xrEndSession)(XrSession s) { (void)s; return XR_SUCCESS; }
FN(xrWaitFrame)(XrSession s, const XrFrameWaitInfo *w, XrFrameState *f) {
    (void)s; (void)w;
    Sleep(5);
    f->predictedDisplayTime = 1;
    f->shouldRender = XR_FALSE;
    InterlockedIncrement(&fake_frames);
    return XR_SUCCESS;
}
FN(xrBeginFrame)(XrSession s, const XrFrameBeginInfo *b) { (void)s; (void)b; return XR_SUCCESS; }
FN(xrEndFrame)(XrSession s, const XrFrameEndInfo *e) { (void)s; (void)e; return XR_SUCCESS; }
FN(xrLocateSpace)(XrSpace a, XrSpace b, XrTime t, XrSpaceLocation *l) {
    (void)b; (void)t;
    l->locationFlags = 0;
    if ((uintptr_t)a != 2) return XR_SUCCESS;                   /* a grip: this player has no hands in view */
    double half = -fake_head_right_deg / 57.29577951 / 2;       /* OpenXR: turning right is negative about +y */
    memset(&l->pose, 0, sizeof l->pose);
    l->pose.orientation.y = (float)sin(half);
    l->pose.orientation.w = (float)cos(half);
    l->pose.position.y = fake_frames <= fake_made_up_frames ? -1.225f : fake_head_up_m;
    l->locationFlags = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
    return XR_SUCCESS;
}
FN(xrStringToPath)(XrInstance i, const char *s, XrPath *p) {
    (void)i;
    for (int k = 0; k < npaths; k++) if (!strcmp(paths[k], s)) { *p = (XrPath)(k + 1); return XR_SUCCESS; }
    strcpy(paths[npaths], s);
    *p = (XrPath)(++npaths);
    return XR_SUCCESS;
}
FN(xrCreateActionSet)(XrInstance i, const XrActionSetCreateInfo *c, XrActionSet *s) { (void)i; (void)c; *s = (XrActionSet)1; return XR_SUCCESS; }
FN(xrCreateAction)(XrActionSet s, const XrActionCreateInfo *c, XrAction *a) { (void)s; strcpy(act_name[nact], c->actionName); *a = (XrAction)(uintptr_t)(++nact); return XR_SUCCESS; }
FN(xrSuggestInteractionProfileBindings)(XrInstance i, const XrInteractionProfileSuggestedBinding *b) { (void)i; (void)b; return XR_SUCCESS; }
FN(xrAttachSessionActionSets)(XrSession s, const XrSessionActionSetsAttachInfo *a) { (void)s; (void)a; return XR_SUCCESS; }
FN(xrCreateActionSpace)(XrSession s, const XrActionSpaceCreateInfo *c, XrSpace *o) { (void)s; (void)c; *o = (XrSpace)3; return XR_SUCCESS; }
FN(xrSyncActions)(XrSession s, const XrActionsSyncInfo *i) { (void)s; (void)i; return fake_lost ? XR_ERROR_SESSION_LOST : XR_SUCCESS; }
static const char *name_of(const XrActionStateGetInfo *g) { return act_name[(uintptr_t)g->action - 1]; }
FN(xrGetActionStateBoolean)(XrSession s, const XrActionStateGetInfo *g, XrActionStateBoolean *o)
{ (void)s; o->isActive = XR_TRUE; o->currentState = fake_press_a && !strcmp(name_of(g), "a_button"); return XR_SUCCESS; }
FN(xrGetActionStateFloat)(XrSession s, const XrActionStateGetInfo *g, XrActionStateFloat *o)
{ (void)s; (void)g; o->isActive = XR_TRUE; o->currentState = 0; return XR_SUCCESS; }
FN(xrGetActionStateVector2f)(XrSession s, const XrActionStateGetInfo *g, XrActionStateVector2f *o)
{ (void)s; o->isActive = XR_TRUE; o->currentState.x = 0; o->currentState.y = !strcmp(name_of(g), "left_stick") ? fake_left_stick_y : 0; return XR_SUCCESS; }

SHOWN XRAPI_ATTR XrResult XRAPI_CALL xrGetInstanceProcAddr(XrInstance i, const char *n, PFN_xrVoidFunction *f) {
#define E(x) { #x, (void *)f_##x }
    static const struct { const char *n; void *f; } T[] = {
        E(xrCreateInstance), E(xrGetSystem), E(xrGetD3D11GraphicsRequirementsKHR), E(xrCreateSession), E(xrCreateReferenceSpace),
        E(xrPollEvent), E(xrBeginSession), E(xrEndSession), E(xrWaitFrame), E(xrBeginFrame), E(xrEndFrame), E(xrLocateSpace),
        E(xrStringToPath), E(xrCreateActionSet), E(xrCreateAction), E(xrSuggestInteractionProfileBindings),
        E(xrAttachSessionActionSets), E(xrCreateActionSpace), E(xrSyncActions), E(xrGetActionStateBoolean),
        E(xrGetActionStateFloat), E(xrGetActionStateVector2f) };
    (void)i;
    for (size_t k = 0; k < sizeof T / sizeof T[0]; k++) if (!strcmp(T[k].n, n)) { *f = (PFN_xrVoidFunction)T[k].f; return XR_SUCCESS; }
    *f = NULL;
    return XR_ERROR_FUNCTION_UNSUPPORTED;
}
