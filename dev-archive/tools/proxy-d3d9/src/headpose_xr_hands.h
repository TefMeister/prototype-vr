/* headpose_xr_hands.h - the two controllers' grip poses (see headpose_xr_hands.c). */
#ifndef HEADPOSE_XR_HANDS_H
#define HEADPOSE_XR_HANDS_H
#include <openxr/openxr.h>
#include "headpose_math.h"

int xrh_setup(PFN_xrGetInstanceProcAddr gipa, XrInstance inst, XrSession sess);  /* after the spaces, before begin */
void xrh_locate(XrSpace local, XrTime t, float head_yaw);  /* each headset frame, after the head (same thread);
                                                 * head_yaw = its turn from the recentre, for the left stick */
int xrh_latest(HeadPose out[2], int valid[2]);  /* any thread: the newest pair, camera axes from the recentre    */

#endif
