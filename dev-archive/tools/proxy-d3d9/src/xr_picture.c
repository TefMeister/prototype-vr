/* xr_picture.c - the game's own picture into the headset (2026-12-05, Tefa: "see if you can get Prototype running
 * in the headset"). Until now the headset thread sent EMPTY frames: the head and hands worked, the goggles were black.
 *
 * Step 1 (this file): the same picture to both eyes, as a PROJECTION layer posed where the head was when the game drew
 * it, with the game's own field of view. So the world sits at the right size and stays put while the head moves (the
 * runtime turns the picture to the newest head pose); no depth yet, and the edges beyond the game's 80 deg are black.
 *
 *   game thread, scene camera hook  xrpic_note_frame: the raw headset pose and the camera's FOV this frame is drawn with
 *   game thread, the device Present xrpic_present: back buffer -> our resolve target -> system memory (the connector's
 *                                   own picture route, bridge_d3d9.c) -> the BACK slot of a three-slot CPU buffer,
 *                                   alpha forced to 255; then BACK and READY swap under a lock
 *   headset thread, every frame     xrpic_layer: a new READY swaps into FRONT -> UpdateSubresource into the swapchain
 *                                   image -> a projection layer, both views that picture with its pose and FOV
 *
 * D3D9 (not 9Ex) cannot share a texture with our D3D11 device, hence the trip through system memory (about 3.7 MB a
 * frame at 1280x720). The game's D3DPOOL_DEFAULT surface is dropped on Reset, as the device demands.
 * Switch: [vr] Picture=1 (default) in prototype_vr.ini; 0 = the old empty frames. */
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <d3d11.h>
#include <stdio.h>
#include <string.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#define XR_PICTURE_XR_SIDE
#include "xr_picture.h"

void log_msg(const char *fmt, ...);     /* proxy.c */

/* ---- Settings ------------------------------------------------------------------------------------- */
#define PIC_DEFAULT_HFOV   1.396263f    /* 80.00 deg: the game's camera (engine dossier) */
#define PIC_DEFAULT_VFOV   0.881917f    /* 50.53 deg */
#define PIC_FOV_MIN        0.2f         /* a FOV read from the camera outside this range is not believed */
#define PIC_FOV_MAX        3.0f
#define PIC_MAX_W          8192
#define PIC_MAX_H          8192
#define PIC_LOG_MS         5000u
#define PIC_OPAQUE         0xFF000000u

/* ---- Shared between the two threads --------------------------------------------------------------- */
typedef struct {
    unsigned char *px;          /* w*h*4, BGRA (D3D9's X8R8G8B8 / A8R8G8B8 in memory) */
    int w, h;
    float q[4], p[3], hfov, vfov;
} Slot;

static CRITICAL_SECTION g_cs;
static volatile LONG g_cs_ready;
static Slot g_slot[3];
static Slot *g_back = &g_slot[0], *g_ready = &g_slot[1], *g_front = &g_slot[2];
static int g_new;                       /* READY holds a picture the headset has not taken yet (under g_cs) */
static volatile LONG g_session_on;      /* the headset thread is submitting: the game side copies only then */

volatile long g_xrpic_on, g_xrpic_copies, g_xrpic_uploads, g_xrpic_layers;
int g_xrpic_w, g_xrpic_h, g_xrpic_format;

static void cs_init(void) {
    if (InterlockedCompareExchange(&g_cs_ready, 1, 0) == 0) InitializeCriticalSection(&g_cs);
}

/* ---- Game thread: the pose of the frame being drawn ----------------------------------------------- */
static float g_fq[4] = { 0, 0, 0, 1 }, g_fp[3], g_fh = PIC_DEFAULT_HFOV, g_fv = PIC_DEFAULT_VFOV;
static int g_have_pose;
static int g_scene_this_frame;          /* the scene camera was set since the last Present (2026-12-05 freeze) */
volatile long g_xrpic_skipped, g_xrpic_resets, g_xrpic_presents;

void xrpic_note_frame(const float q[4], const float p[3], float hfov_rad, float vfov_rad) {
    memcpy(g_fq, q, sizeof g_fq);
    memcpy(g_fp, p, sizeof g_fp);
    g_fh = (hfov_rad > PIC_FOV_MIN && hfov_rad < PIC_FOV_MAX) ? hfov_rad : PIC_DEFAULT_HFOV;
    g_fv = (vfov_rad > PIC_FOV_MIN && vfov_rad < PIC_FOV_MAX) ? vfov_rad : PIC_DEFAULT_VFOV;
    g_have_pose = 1;
    g_scene_this_frame = 1;
}

/* ---- Game thread: Present -------------------------------------------------------------------------- */
static IDirect3DSurface9 *g_resolve, *g_sys;
static UINT g_sw, g_sh;
static D3DFORMAT g_sf;

static void drop(IDirect3DSurface9 **s) { if (*s) { IDirect3DSurface9_Release(*s); *s = NULL; } }

void xrpic_reset(void) { drop(&g_resolve); drop(&g_sys); g_scene_this_frame = 0; g_xrpic_resets++; }

static int slot_size(Slot *s, int w, int h) {
    if (s->px && s->w == w && s->h == h) return 1;
    free(s->px);
    s->px = (unsigned char *)malloc((size_t)w * h * 4);
    s->w = s->px ? w : 0;
    s->h = s->px ? h : 0;
    return s->px != NULL;
}

void xrpic_present(void *device) {
    static int said_format;
    IDirect3DDevice9 *dev = (IDirect3DDevice9 *)device;
    IDirect3DSurface9 *bb = NULL;
    D3DSURFACE_DESC d;
    D3DLOCKED_RECT lr;
    InterlockedIncrement(&g_xrpic_presents);
    if (!g_session_on || !g_have_pose || !dev) return;
    if (!g_scene_this_frame) { g_xrpic_skipped++; return; }   /* menus, films, loading: no copy, the last picture stays */
    g_scene_this_frame = 0;
    cs_init();
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
    IDirect3DSurface9_GetDesc(bb, &d);
    if (d.Format != D3DFMT_X8R8G8B8 && d.Format != D3DFMT_A8R8G8B8) {
        if (!said_format) { said_format = 1; log_msg("XRPIC: the back buffer is format %d, not X8R8G8B8/A8R8G8B8: no picture", (int)d.Format); }
        goto out;
    }
    if (d.Width > PIC_MAX_W || d.Height > PIC_MAX_H) goto out;
    if (d.Width != g_sw || d.Height != g_sh || d.Format != g_sf) {
        xrpic_reset();
        g_sw = d.Width; g_sh = d.Height; g_sf = d.Format;
        log_msg("XRPIC: copying the game's %ux%u picture for the headset", d.Width, d.Height);
    }
    if (!g_sys && FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &g_sys, NULL))) goto out;
    if (!g_resolve && FAILED(IDirect3DDevice9_CreateRenderTarget(dev, d.Width, d.Height, d.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &g_resolve, NULL))) goto out;
    if (FAILED(IDirect3DDevice9_StretchRect(dev, bb, NULL, g_resolve, NULL, D3DTEXF_NONE))) goto out;
    if (FAILED(IDirect3DDevice9_GetRenderTargetData(dev, g_resolve, g_sys))) goto out;
    if (FAILED(IDirect3DSurface9_LockRect(g_sys, &lr, NULL, D3DLOCK_READONLY))) goto out;
    if (slot_size(g_back, (int)d.Width, (int)d.Height)) {
        for (UINT y = 0; y < d.Height; y++) {
            const UINT32 *src = (const UINT32 *)((const unsigned char *)lr.pBits + (size_t)y * lr.Pitch);
            UINT32 *dst = (UINT32 *)(g_back->px + (size_t)y * d.Width * 4);
            for (UINT x = 0; x < d.Width; x++) dst[x] = src[x] | PIC_OPAQUE;
        }
        memcpy(g_back->q, g_fq, sizeof g_fq);
        memcpy(g_back->p, g_fp, sizeof g_fp);
        g_back->hfov = g_fh;
        g_back->vfov = g_fv;
        EnterCriticalSection(&g_cs);
        { Slot *t = g_back; g_back = g_ready; g_ready = t; }
        g_new = 1;
        LeaveCriticalSection(&g_cs);
        g_xrpic_copies++;
    }
    IDirect3DSurface9_UnlockRect(g_sys);
out:
    IDirect3DSurface9_Release(bb);
}

/* ---- Headset thread -------------------------------------------------------------------------------- */
static PFN_xrEnumerateSwapchainFormats p_xrEnumerateSwapchainFormats;
static PFN_xrCreateSwapchain p_xrCreateSwapchain;
static PFN_xrDestroySwapchain p_xrDestroySwapchain;
static PFN_xrEnumerateSwapchainImages p_xrEnumerateSwapchainImages;
static PFN_xrAcquireSwapchainImage p_xrAcquireSwapchainImage;
static PFN_xrWaitSwapchainImage p_xrWaitSwapchainImage;
static PFN_xrReleaseSwapchainImage p_xrReleaseSwapchainImage;

static XrSession g_s;
static ID3D11DeviceContext *g_ctx;
static XrSpace g_space;
static int64_t g_fmt;
static int g_swizzle;                   /* the swapchain is RGBA: swap B and R on the way */
static XrSwapchain g_sc;
static int g_scw, g_sch;
static XrSwapchainImageD3D11KHR g_img[8];
static uint32_t g_nimg;
static int g_have_image;
static XrCompositionLayerProjection g_layer;
static XrCompositionLayerProjectionView g_views[2];

static int load(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, const char *name, PFN_xrVoidFunction *out) {
    return XR_SUCCEEDED(gipa(inst, name, out)) && *out;
}
#define PICLOAD(name) load(gipa, inst, #name, (PFN_xrVoidFunction *)&p_##name)

void xrpic_setup(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrSession sess, ID3D11Device *dev,
                 ID3D11DeviceContext *ctx, XrSpace local, int enabled) {
    static const struct { int64_t f; int swz; const char *name; } want[] = {
        { DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, 0, "B8G8R8A8_UNORM_SRGB" },
        { DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, 1, "R8G8B8A8_UNORM_SRGB" },
        { DXGI_FORMAT_B8G8R8A8_UNORM, 0, "B8G8R8A8_UNORM (colours will look washed out)" },
        { DXGI_FORMAT_R8G8B8A8_UNORM, 1, "R8G8B8A8_UNORM (colours will look washed out)" },
    };
    int64_t fmts[64];
    uint32_t n = 0;
    (void)dev;
    cs_init();
    if (!enabled) { log_msg("XRPIC: [vr] Picture=0: empty frames, as before"); return; }
    if (!(PICLOAD(xrEnumerateSwapchainFormats) && PICLOAD(xrCreateSwapchain) && PICLOAD(xrDestroySwapchain) &&
          PICLOAD(xrEnumerateSwapchainImages) && PICLOAD(xrAcquireSwapchainImage) && PICLOAD(xrWaitSwapchainImage) &&
          PICLOAD(xrReleaseSwapchainImage))) { log_msg("XRPIC: a swapchain function is missing: no picture"); return; }
    if (XR_FAILED(p_xrEnumerateSwapchainFormats(sess, 64, &n, fmts))) { log_msg("XRPIC: no swapchain formats: no picture"); return; }
    for (size_t k = 0; k < sizeof want / sizeof want[0] && !g_fmt; k++)
        for (uint32_t i = 0; i < n; i++)
            if (fmts[i] == want[k].f) { g_fmt = want[k].f; g_swizzle = want[k].swz; log_msg("XRPIC: swapchain format %s", want[k].name); break; }
    if (!g_fmt) { log_msg("XRPIC: none of the four 8-bit colour formats is offered (%u formats): no picture", n); return; }
    g_s = sess; g_ctx = ctx; g_space = local;
    g_xrpic_format = (int)g_fmt;
    InterlockedExchange(&g_xrpic_on, 1);
    InterlockedExchange(&g_session_on, 1);
}

static int make_swapchain(int w, int h) {
    XrSwapchainCreateInfo ci = { XR_TYPE_SWAPCHAIN_CREATE_INFO };
    if (g_sc) { p_xrDestroySwapchain(g_sc); g_sc = XR_NULL_HANDLE; g_have_image = 0; }
    ci.usageFlags = XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    ci.format = g_fmt;
    ci.sampleCount = 1; ci.width = (uint32_t)w; ci.height = (uint32_t)h;
    ci.faceCount = 1; ci.arraySize = 1; ci.mipCount = 1;
    XrResult r = p_xrCreateSwapchain(g_s, &ci, &g_sc);
    if (XR_FAILED(r)) { log_msg("XRPIC: xrCreateSwapchain %dx%d failed (XrResult %d)", w, h, (int)r); g_sc = XR_NULL_HANDLE; return 0; }
    for (uint32_t i = 0; i < 8; i++) { g_img[i].type = XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR; g_img[i].next = NULL; }
    if (XR_FAILED(p_xrEnumerateSwapchainImages(g_sc, 8, &g_nimg, (XrSwapchainImageBaseHeader *)g_img)) || !g_nimg) {
        log_msg("XRPIC: no swapchain images"); p_xrDestroySwapchain(g_sc); g_sc = XR_NULL_HANDLE; return 0;
    }
    g_scw = w; g_sch = h;
    g_xrpic_w = w; g_xrpic_h = h;
    log_msg("XRPIC: swapchain %dx%d, %u images: the game's picture goes to the headset", w, h, g_nimg);
    return 1;
}

static void upload(const Slot *s) {
    XrSwapchainImageAcquireInfo ai = { XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO };
    XrSwapchainImageWaitInfo wi = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO };
    XrSwapchainImageReleaseInfo ri = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
    uint32_t idx = 0;
    if ((s->w != g_scw || s->h != g_sch || !g_sc) && !make_swapchain(s->w, s->h)) return;
    if (g_swizzle) {
        UINT32 *px = (UINT32 *)s->px;
        for (size_t i = 0, n = (size_t)s->w * s->h; i < n; i++) {
            UINT32 v = px[i];
            px[i] = (v & 0xFF00FF00u) | ((v & 0xFFu) << 16) | ((v >> 16) & 0xFFu);
        }
    }
    if (XR_FAILED(p_xrAcquireSwapchainImage(g_sc, &ai, &idx)) || idx >= g_nimg) return;
    wi.timeout = XR_INFINITE_DURATION;
    if (XR_SUCCEEDED(p_xrWaitSwapchainImage(g_sc, &wi))) {
        ID3D11DeviceContext_UpdateSubresource(g_ctx, (ID3D11Resource *)g_img[idx].texture, 0, NULL, s->px, (UINT)s->w * 4, 0);
        g_have_image = 1;
        g_xrpic_uploads++;
    }
    p_xrReleaseSwapchainImage(g_sc, &ri);
    for (int v = 0; v < 2; v++) {
        XrCompositionLayerProjectionView *pv = &g_views[v];
        memset(pv, 0, sizeof *pv);
        pv->type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
        pv->pose.orientation.x = s->q[0]; pv->pose.orientation.y = s->q[1];
        pv->pose.orientation.z = s->q[2]; pv->pose.orientation.w = s->q[3];
        pv->pose.position.x = s->p[0]; pv->pose.position.y = s->p[1]; pv->pose.position.z = s->p[2];
        pv->fov.angleLeft = -0.5f * s->hfov; pv->fov.angleRight = 0.5f * s->hfov;
        pv->fov.angleUp = 0.5f * s->vfov;    pv->fov.angleDown = -0.5f * s->vfov;
        pv->subImage.swapchain = g_sc;
        pv->subImage.imageRect.extent.width = s->w;
        pv->subImage.imageRect.extent.height = s->h;
    }
}

int xrpic_layer(const XrCompositionLayerBaseHeader **out) {
    static DWORD last_log;
    int got = 0;
    if (!g_xrpic_on) return 0;
    EnterCriticalSection(&g_cs);
    if (g_new) { Slot *t = g_front; g_front = g_ready; g_ready = t; g_new = 0; got = 1; }
    LeaveCriticalSection(&g_cs);
    if (got && g_front->px) upload(g_front);
    if (GetTickCount() - last_log >= PIC_LOG_MS) {
        last_log = GetTickCount();
        log_msg("XRPIC: game pictures copied %ld (skipped, no scene %ld; device resets %ld), sent to the headset %ld, "
                "frames with the picture %ld (%dx%d)", g_xrpic_copies, g_xrpic_skipped, g_xrpic_resets, g_xrpic_uploads,
                g_xrpic_layers, g_scw, g_sch);
    }
    if (!g_have_image) return 0;
    memset(&g_layer, 0, sizeof g_layer);
    g_layer.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION;
    g_layer.space = g_space;
    g_layer.viewCount = 2;
    g_layer.views = g_views;
    *out = (const XrCompositionLayerBaseHeader *)&g_layer;
    g_xrpic_layers++;
    return 1;
}
