/* fp_anchor.c - (written by the reader 2026-12-03, taken into the build the same day by the live session) read Alex's world transform and his eye point
 * every frame from inside the d3d9 proxy, and (optionally) hide his body with the engine's own fade message.
 *
 * Chain (all static reading of prototypeenginef.dll, base 0x10000000; see the inbox note of the same day):
 *   CameraManager*   = *(void**)0x11263108                        (created in 0x1032f5a0, size 0x7c)
 *   ChaseCamera*     = *(CameraManager + 0x1c)   vtable 0x10df29a4 (+0x20 VehicleCam, +0x28 AirCam)
 *   avatar handle    = *(u32*)(ChaseCamera + 0x20)                 (engine::camera::Camera::SetAvatar 0x1084d930)
 *   GameObject*      = table[h & 0xffff].ptr if table[..].gen == h >> 16; table = *(void**)0x1128348c, 8-byte entries
 *   transform        = *(GameObject + 0x1c) -> Attribute<math::Matrix>, the 4x4 at +4 (row vectors, translation row 3)
 *   pose             = attribute "pose" (key global 0x112834c8), pure3d::Pose* at attribute +4
 *   model-space joints = *(Pose + 0x34), 64 bytes per joint (A[i] = local[i] x A[parent]); Skeleton* = *(Pose + 0xc)
 *   joint names      = Skeleton + 0x4c: numJoints (at Skeleton + 8) x 8-byte name hashes; hash fn 0x1063a460 (cdecl)
 *   world joint      = A[j] x transform  [hypothesis: one live check]
 * Alex's skeletons (alex_reg_body/arms/left_arm) all have Head = 37, Neck = 36, Eye_R = 41, Eye_L = 42,
 * Wrist_L = 19, Wrist_R = 47 [measured from art.rcf alex.p3d]. Model faces -Z, y up, metres. */
#include <windows.h>
#include <string.h>
#include "fp_anchor.h"

#define VA_CAMERA_MANAGER_PTR  0x11263108u
#define VA_GOH_TABLE_PTR       0x1128348cu
#define VA_KEY_POSE            0x112834c8u   /* 8-byte name key "pose"      */
#define VA_NAME_HASH           0x1063a460u   /* u64 __cdecl hash(const char*, 0, 0) */
#define VA_GO_SEND_MESSAGE     0x107e0810u   /* bool __thiscall GameObject::SendMessage(Message*) ret 4 */
#define VT_CHASE_CAMERA        0x10df29a4u
#define VT_SET_CAMERA_FADE     0x10df3f14u   /* engine::SetCameraFade message vtable */
#define OFF_CM_CHASECAM        0x1c
#define OFF_CAM_AVATAR         0x20
#define OFF_GO_ATTRS_BEGIN     0x08
#define OFF_GO_ATTRS_END       0x0c
#define OFF_GO_TRANSFORM_ATTR  0x1c
#define OFF_ATTR_VALUE         0x04
#define OFF_POSE_SKELETON      0x0c
#define OFF_POSE_MODEL_MATS    0x34
#define OFF_SKEL_NUMJOINTS     0x08
#define OFF_SKEL_NAMES         0x4c
#define MSG_SET_CAMERA_FADE_ID 7

static int readable(const void *p, size_t n) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || !VirtualQuery(p, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return 0;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
    return (const char *)p + n <= (const char *)mbi.BaseAddress + mbi.RegionSize;
}
#define RD32(p) (*(const unsigned *)(p))

/* Alex's GameObject*, or NULL. */
int fp_engine_at_static_base(void) {
    static int ok = -1;
    if (ok < 0) ok = GetModuleHandleA("prototypeenginef.dll") == (HMODULE)0x10000000;   /* every address here is static */
    return ok;
}

void *fp_player_object(void) {
    if (!fp_engine_at_static_base()) return NULL;
    const char *cm = (const char *)RD32(VA_CAMERA_MANAGER_PTR);
    if (!readable(cm, 0x40)) return NULL;
    const char *chase = (const char *)RD32(cm + OFF_CM_CHASECAM);
    if (!readable(chase, 0x24) || RD32(chase) != VT_CHASE_CAMERA) return NULL;
    unsigned h = RD32(chase + OFF_CAM_AVATAR);
    if ((h & 0xffff) == 0xffff) return NULL;
    const char *tab = (const char *)RD32(VA_GOH_TABLE_PTR);
    const char *e = tab + 8 * (h & 0xffff);
    if (!readable(e, 8) || *(const unsigned short *)(e + 4) != (unsigned short)(h >> 16)) return NULL;
    return (void *)RD32(e);
}

/* The object's 4x4 world transform (row vectors; row 3 = position; forward = -row 2 [hypothesis]). */
const float *fp_object_transform(const void *go) {
    if (!fp_engine_at_static_base()) return NULL;
    if (!readable(go, 0x48)) return NULL;
    const char *attr = (const char *)RD32((const char *)go + OFF_GO_TRANSFORM_ATTR);
    return readable(attr, 4 + 64) ? (const float *)(attr + OFF_ATTR_VALUE) : NULL;
}

static const void *find_attr(const void *go, unsigned key_va) {
    const char *b = (const char *)RD32((const char *)go + OFF_GO_ATTRS_BEGIN);
    const char *e = (const char *)RD32((const char *)go + OFF_GO_ATTRS_END);
    if (!readable(b, e > b ? (size_t)(e - b) : 1)) return NULL;
    for (; b < e; b += 16)
        if (!memcmp(b, (const void *)key_va, 8)) return (const void *)RD32(b + 8);
    return NULL;   /* the engine also searches a second list at GameObject+0x18 (FindAttribute 0x107e0c00) */
}

/* Index of a named joint in the object's skeleton, or -1. Caches per skeleton pointer. */
int fp_joint_index(const void *go, const char *name) {
    typedef unsigned long long (__cdecl *HashFn)(const char *, int, int);
    const char *attr = find_attr(go, VA_KEY_POSE);
    if (!readable(attr, 8)) return -1;
    const char *pose = (const char *)RD32(attr + OFF_ATTR_VALUE);
    if (!readable(pose, 0x40)) return -1;
    const char *skel = (const char *)RD32(pose + OFF_POSE_SKELETON);
    if (!readable(skel, 0x50)) return -1;
    unsigned n = RD32(skel + OFF_SKEL_NUMJOINTS);
    const char *names = (const char *)RD32(skel + OFF_SKEL_NAMES);
    if (n == 0 || n > 512 || !readable(names, 8 * n)) return -1;
    unsigned long long key = ((HashFn)VA_NAME_HASH)(name, 0, 0);
    for (unsigned i = 0; i < n; i++)
        if (!memcmp(names + 8 * i, &key, 8)) return (int)i;
    return -1;
}

/* World position of joint j: A[j].row3 x transform. Returns 1 on success. */
int fp_joint_world(const void *go, int j, float out[3]) {
    const float *T = fp_object_transform(go);
    const char *attr = find_attr(go, VA_KEY_POSE);
    if (!T || j < 0 || !readable(attr, 8)) return 0;
    const char *pose = (const char *)RD32(attr + OFF_ATTR_VALUE);
    if (!readable(pose, 0x40)) return 0;
    const float *A = (const float *)RD32(pose + OFF_POSE_MODEL_MATS);
    if (!readable(A + 16 * j, 64)) return 0;
    const float *p = A + 16 * j + 12;
    for (int c = 0; c < 3; c++)
        out[c] = p[0] * T[0 + c] + p[1] * T[4 + c] + p[2] * T[8 + c] + T[12 + c];
    return 1;
}

/* The object's pure3d::Pose* (attribute "pose"), or NULL. */
void *fp_player_pose(const void *go) {
    if (!go || !fp_engine_at_static_base()) return NULL;
    const char *attr = find_attr(go, VA_KEY_POSE);
    if (!readable(attr, 8)) return NULL;
    void *pose = (void *)RD32(attr + OFF_ATTR_VALUE);
    return readable(pose, 0x50) ? pose : NULL;
}

/* Fade the whole object: alpha 0 = hidden, 1 = normal (the camera's own occluder fade uses 0, 0.25 and 1.0).
 * [hypothesis] Calls engine code: do it from the game thread or once on a key, not every frame from the render hook. */
int fp_set_fade(void *go, float alpha) {
    struct { unsigned vt, id; unsigned short id16, pad; float alpha; } msg =
        { VT_SET_CAMERA_FADE, MSG_SET_CAMERA_FADE_ID, MSG_SET_CAMERA_FADE_ID, 0, alpha };
    typedef char (__fastcall *SendFn)(void *self, void *edx, void *msg);   /* thiscall via fastcall shim */
    return go ? ((SendFn)VA_GO_SEND_MESSAGE)(go, NULL, &msg) : 0;
}
