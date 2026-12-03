/* bridge_d3d9.c - copy the D3D9 back buffer to system memory and hand it to the bridge. */
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include "bridge.h"
#include "bridge_d3d9.h"

static IDirect3DSurface9 *g_sys, *g_resolve;    /* SYSTEMMEM copy; non-multisampled render target for MSAA back buffers */
static UINT g_w, g_h;
static D3DFORMAT g_fmt;
static int g_said_format;

static void drop(IDirect3DSurface9 **s) { if (*s) { IDirect3DSurface9_Release(*s); *s = NULL; } }

void bridge_d3d9_reset(void) {
    drop(&g_sys);
    drop(&g_resolve);
    g_w = g_h = 0;
}

int bridge_d3d9_shot(IDirect3DDevice9 *dev, unsigned flags) {
    if (!dev || !bridge_shot_wanted()) return 0;
    IDirect3DSurface9 *bb = NULL;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return 0;
    D3DSURFACE_DESC d;
    IDirect3DSurface9_GetDesc(bb, &d);
    int ok = 0;
    if (d.Format != D3DFMT_X8R8G8B8 && d.Format != D3DFMT_A8R8G8B8) {
        if (!g_said_format) { char l[96]; _snprintf(l, sizeof l, "bridge_d3d9: back buffer format %u is not 32-bit BGRA; no pictures", (unsigned)d.Format); bridge_log_line(l); g_said_format = 1; }
        goto out;
    }
    if (!g_sys || g_w != d.Width || g_h != d.Height || g_fmt != d.Format) {
        bridge_d3d9_reset();
        if (FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &g_sys, NULL))) goto out;
        g_w = d.Width; g_h = d.Height; g_fmt = d.Format;
    }
    IDirect3DSurface9 *src = bb;
    if (d.MultiSampleType != D3DMULTISAMPLE_NONE) {
        if (!g_resolve && FAILED(IDirect3DDevice9_CreateRenderTarget(dev, d.Width, d.Height, d.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &g_resolve, NULL))) goto out;
        if (FAILED(IDirect3DDevice9_StretchRect(dev, bb, NULL, g_resolve, NULL, D3DTEXF_NONE))) goto out;
        src = g_resolve;
    }
    if (FAILED(IDirect3DDevice9_GetRenderTargetData(dev, src, g_sys))) goto out;
    D3DLOCKED_RECT lr;
    if (SUCCEEDED(IDirect3DSurface9_LockRect(g_sys, &lr, NULL, D3DLOCK_READONLY))) {
        bridge_shot_submit(d.Width, d.Height, (unsigned)lr.Pitch, lr.pBits, flags);
        IDirect3DSurface9_UnlockRect(g_sys);
        ok = 1;
    }
out:
    IDirect3DSurface9_Release(bb);
    return ok;
}
