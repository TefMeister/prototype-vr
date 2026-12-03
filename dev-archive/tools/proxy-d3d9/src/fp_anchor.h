/* fp_anchor.h - Alex in memory: his GameObject, world transform, joints, and the engine's fade (see fp_anchor.c). */
#ifndef FP_ANCHOR_H
#define FP_ANCHOR_H

int fp_engine_at_static_base(void);                        /* 1 = the engine sits at 0x10000000 (every address is static) */
void *fp_player_object(void);                              /* Alex's GameObject*, or NULL */
const float *fp_object_transform(const void *go);          /* his world 4x4 (row vectors, position in row 3), or NULL */
int fp_joint_index(const void *go, const char *name);      /* a joint by name ("Eye_L"), or -1 */
int fp_joint_world(const void *go, int j, float out[3]);   /* a joint's world position; 1 = ok */
void *fp_player_pose(const void *go);                       /* his pure3d::Pose* (attribute "pose"), or NULL */
int fp_set_fade(void *go, float alpha);                    /* the engine's own SetCameraFade message [hypothesis] */

#endif
