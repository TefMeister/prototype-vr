/* firstperson.h - the first-person eye point (see firstperson.c). */
#ifndef FIRSTPERSON_H
#define FIRSTPERSON_H
#include <stddef.h>
#include "headpose_math.h"

extern float g_fp_up, g_fp_forward, g_fp_side;   /* nudges on top of the anchor, metres, camera axes (connector) */
extern float g_fp_eye_height;                    /* mode ROOT: eye height above his hips, metres (0.45 = shoulders) */
extern int g_fp_on, g_fp_anchor, g_fp_used;       /* switch; anchor 0 fixed / 1 Alex + eye height / 2 eye joints; used */

/* Alex's world transform as his body is DRAWN in the picture being made (see firstperson.c); NULL = unreadable. The eye and the hands
 * must both use this one. Copied: valid until the next call. C = the camera->world of this picture (for the readout), or NULL. */
const float *firstperson_alex(const void *go, const float *C);
extern int g_fp_delay;                     /* pictures his drawn body is behind his place in the game: 1 (0 = as before b023) */
void firstperson_describe_sync(char *out, size_t room);

int firstperson_on(void);                  /* is prototype_firstperson.txt there (polled every half second) */
void firstperson_update(const float C[16]);  /* once a frame: the eye point in the axes of camera->world C */
void firstperson_apply(HeadPose *h);       /* move the head pose to the eye point */
void firstperson_eye_cam(float out[3]);    /* the eye point (anchor + nudges), camera axes, metres */

#endif
