/* headpose_xr_buttons.h - the controllers' buttons, triggers, grips and sticks through OpenXR (see the .c file).
 * Headset thread only. */
#ifndef HEADPOSE_XR_BUTTONS_H
#define HEADPOSE_XR_BUTTONS_H
#include <openxr/openxr.h>

enum { XRB_SIMPLE = 0, XRB_TOUCH, XRB_INDEX, XRB_VIVE, XRB_WMR, XRB_FAMILIES };   /* the order of the profile list */
#define XRB_MAX_BINDINGS 16

int xrb_create(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrActionSet set);   /* before the set is attached; 1 = ok */

/* Adds this controller family's button bindings to out (room for XRB_MAX_BINDINGS); returns how many. with_rest 0
 * leaves the thumb rest out: a runtime that does not know one path refuses the whole family. */
int xrb_bindings(int family, int with_rest, XrActionSuggestedBinding *out);

void xrb_read(XrSession sess, float head_yaw);      /* after xrSyncActions: read everything and hand it to xr_pad.c */

#endif
