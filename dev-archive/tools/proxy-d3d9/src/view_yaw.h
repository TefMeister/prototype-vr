/* view_yaw.h - the decoupled turn (2026-12-23): the game may swing its camera, the headset view does not follow.
 *
 * Prototype's chase camera turns by itself: an attack swings it round (seen 2026-12-05), and it drifts behind Alex
 * as he runs. In a headset that turns the whole world without the player asking. view_yaw_step keeps an angle OFF
 * so that (camera heading + OFF) stays put through the game's own turns, and moves only when the player turns with
 * the right stick. A cut (the camera jumps to another place or heading) is taken as it is: OFF goes back to 0. */
#ifndef VIEW_YAW_H
#define VIEW_YAW_H

typedef struct { int have; double yaw, pos[3], off; } ViewYaw;      /* zero it to start */

/* C = the scene camera's camera->world (row vectors: row 2 forward, row 3 position). turning = the player is turning
 * with the stick now. enabled 0 = follow the game's camera (OFF = 0). Returns OFF in radians, right positive. */
double view_yaw_step(ViewYaw *s, const float C[16], int turning, int enabled);

#endif
