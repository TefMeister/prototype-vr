/* hands.h - the controllers -> Alex's wrist goals, once a frame (see hands.c). */
#ifndef HANDS_H
#define HANDS_H

extern int g_hands_on, g_hands_valid[2];
extern float g_hands_goal[2][3];

void hands_frame(const float C[16]);   /* from the scene-camera hook, after firstperson_update; C = camera->world */

#endif
