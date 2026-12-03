/* headpose_xr_hands.h - the two controllers' grip poses (see headpose_xr_hands.c). */
#ifndef HEADPOSE_XR_HANDS_H
#define HEADPOSE_XR_HANDS_H
#include <openxr/openxr.h>
#include "headpose_math.h"

int xrh_setup(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrSession sess);  /* after the spaces, before begin */
void xrh_locate(XrSpace local, XrTime t);       /* each headset frame, after the head (same thread)             */
int xrh_latest(HeadPose out[2], int valid[2]);  /* any thread: the newest pair, camera axes from the recentre    */

#endif
