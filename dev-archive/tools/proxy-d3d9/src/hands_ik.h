/* hands_ik.h - Alex's arms follow two wrist goals, written into his pose right before the engine skins him
 * (see hands_ik.c and engine-research/inbox/2026-12-03-reader-hands-skin-hook-arm-ik.md). */
#ifndef HANDS_IK_H
#define HANDS_IK_H
#include <windows.h>

typedef struct { float m[4][4]; } Mat4;   /* row vectors: rows 0-2 = axes, row 3 = position (metres) */

typedef struct {
    int valid;
    Mat4 wrist;       /* wanted Wrist joint matrix in Alex's MODEL space (only its position unless use_rot) */
    float pole[3];    /* model-space point the elbow bends towards (unless pole_auto)                      */
    int pole_auto;    /* 1 = towards the animated elbow, a little lower                                     */
    int use_rot;      /* 1 = the wrist takes wrist's rotation; 0 = it rides along with the forearm           */
} HandGoal;

/* Set by hands.c; NULL = not used. note_skin: some body is being skinned. rebase: Alex is being skinned now; move the goals from
 * where he stood when the camera was made to where he stands now (thread-safe, called on the engine's skin threads). */
extern void (*g_hands_note_skin)(void);
extern void (*g_hands_rebase)(HandGoal g[2]);
void hands_rebase_goals(HandGoal g[2], const Mat4 *was, const Mat4 *inv_now);   /* hands.c, apart for the test */

#define HANDS_SHORT_M 0.02f    /* a hand further than this from its controller counts as "stopped short" */
typedef struct { long n, n_short; float miss, lo[3], hi[3]; } HandReach;
extern HandReach g_hands_reach;

extern volatile LONG g_hands_applied, g_hands_alex_skins;   /* counters for the connector */
#define HANDS_SEEN_MAX 16
extern volatile LONG g_hands_skin_calls;                     /* every call of the hooked skin start */
extern void *volatile g_hands_seen_pose[HANDS_SEEN_MAX];     /* the first distinct poses it saw...   */
extern volatile LONG g_hands_seen_joints[HANDS_SEEN_MAX];    /* ...and their skeletons' joint counts */
extern volatile LONG g_hands_skin_tid, g_hands_skin_tid_other;  /* the skin hook's thread, and any second one */
void *hands_alex_pose(void);
extern int g_hide_head;                                      /* PRO-003: 0 off, 1 head, 2 head and neck */

void hands_rigid_inverse(Mat4 *out, const Mat4 *M);
/* the controller's grip frame (rows +X, +Y, forward, point; model space) -> the Wrist joint matrix for that hand */
void hands_wrist_from_grip(Mat4 *out, const Mat4 *K, int right, float back_m, float palm_m);
int hands_apply_to_pose(void *pose, const HandGoal *left, const HandGoal *right, const int jL[4], const int jR[4]);
void hands_set_goals(void *alexPose, const HandGoal *left, const HandGoal *right);   /* NULL pose = off */
int hands_install(void);                                   /* the skin hook; 1 = patched */

#endif
