/* hands.h - the controllers -> Alex's wrist goals, once a frame (see hands.c). */
#ifndef HANDS_H
#define HANDS_H
#include <stddef.h>

extern int g_hands_on, g_hands_valid[2];
extern float g_hands_goal[2][3];
extern int g_hands_twist;                 /* 1 = the hand turns with the controller */
extern float g_hands_back, g_hands_palm;  /* grip point -> wrist joint, metres */
extern long g_hands_cam_tid;              /* the camera hook's thread id */

extern int g_hands_steady;                /* 1 = the goals are moved along with Alex between the camera and his skins */

/* How far Alex moved between the camera hook (which places the eye) and his skins being made: metres, "<now> max <since asked>". */
void hands_describe_lag(char *out, size_t room);

void hands_frame(const float C[16]);   /* from the scene-camera hook, after firstperson_update; C = camera->world */

#endif
