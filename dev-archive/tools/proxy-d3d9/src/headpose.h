/* headpose.h - per-frame head pose for Prototype through View+0x2c (see headpose.c). */
#ifndef HEADPOSE_H
#define HEADPOSE_H

#include <stdint.h>
#include <stddef.h>
#include "headpose_math.h"

/* Hook pure3d's View/Camera setup. Call once the engine DLL is loaded (from CreateDevice). */
void headpose_install(void);

/* The same on any function with the expected prologue; calls returning to `render_return` get the pose.
 * Used by test/headpose_hook_selftest.c on a stand-in function. Returns 1 if the jump was written. */
int headpose_install_at(void *target, uintptr_t render_return);

/* Set the head pose from code (a headset feed, or the test) and start writing it. */
void headpose_set_pose(const HeadPose *h);

/* For the live connector (proto_bridge.c): the scene camera's camera->world as last seen (row-vector 4x4; 0 = none
 * seen yet), and one line on the pose going into the View now. */
int headpose_scene_camera(float out[16]);
void headpose_describe(char *out, size_t room);

double headpose_view_off_deg(void);   /* how far the view is held away from the game camera's heading, degrees */

extern int g_xr_level;   /* 1 = the game camera's pitch and roll are taken out under the headset */
extern float g_xr_scale; /* world scale: tracked movement is divided by it ([vr] WorldScale, xr.scale; 1 = one to one) */

/* A tracked pose (head or controller, tracking axes) -> camera axes: movement / world scale, then this frame's
 * levelling. Game thread, inside the scene-camera hook (hands.c uses it for the controllers). */
void headpose_tracked_to_cam(HeadPose *h);

#endif
