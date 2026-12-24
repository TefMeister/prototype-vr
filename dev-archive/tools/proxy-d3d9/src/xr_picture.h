/* xr_picture.h - the game's own picture into the headset (2026-12-05). See xr_picture.c. */
#ifndef XR_PICTURE_H
#define XR_PICTURE_H

/* Game thread, scene camera hook: the head pose (LOCAL space, raw from the runtime) and the field of view (radians,
 * full angles) this frame is being drawn with. */
void xrpic_note_frame(const float q[4], const float p[3], float hfov_rad, float vfov_rad);

/* Game thread, the device's Present and Reset (proto_bridge.c's hooks). dev is an IDirect3DDevice9*. */
void xrpic_present(void *dev);
void xrpic_reset(void);

/* Headset thread. */
#ifdef XR_PICTURE_XR_SIDE
void xrpic_setup(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrSession sess, ID3D11Device *dev,
                 ID3D11DeviceContext *ctx, XrSpace local, int enabled);
/* 1 = *out is a projection layer showing the newest game picture (both eyes the same picture, for now). */
int xrpic_layer(const XrCompositionLayerBaseHeader **out);
#endif

/* Read-outs for the connector. */
extern volatile long g_xrpic_presents;      /* pictures presented so far, menus included: the clock for "last picture" */
extern volatile long g_xrpic_on, g_xrpic_copies, g_xrpic_uploads, g_xrpic_layers, g_xrpic_skipped, g_xrpic_resets;
extern int g_xrpic_w, g_xrpic_h, g_xrpic_format;

#endif
