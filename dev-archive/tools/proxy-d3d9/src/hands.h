/* hands.h - the controllers -> Alex's wrist goals, once a frame (see hands.c). */
#ifndef HANDS_H
#define HANDS_H

extern int g_hands_on, g_hands_valid[2];
extern float g_hands_goal[2][3];
extern int g_hands_twist;                 /* 1 = the hand turns with the controller */
extern float g_hands_back, g_hands_palm;  /* grip point -> wrist joint, metres */
extern long g_hands_cam_tid;              /* the camera hook's thread id */

void hands_frame(const float C[16]);   /* from the scene-camera hook, after firstperson_update; C = camera->world */

#endif
