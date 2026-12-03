# 2026-12-03 reader (static, no launch): where to bend Alex's arms for motion-controller hands

From the /lm reader for the hands job. VAs in `prototypeenginef.dll` (base 0x10000000). Scripts, the C file and its
offline test: `dev-archive/recon/2026-12-03-hands-reader/` (`hands_ik.c` compile-checked for i686, NOT run in game,
NOT in the proxy build). To re-run the test, extract alex.p3d with the first reader's `p3dget.py`, then
`dump_rest.py` and `test_hands.exe <bin>` (extracts deleted from the repo on purpose).

## The hook and the write (lead finding)

- **Hook: the call at `0x107211c0`** (`E8 2B FB FF FF`, `call 0x10720cf0`) inside `SkinState::Advance` `0x10721160`.
  `0x10720cf0` starts the CPU skinning of one skin (`skin.cpp` win32, async task by default: byte `0x11137804` = 1);
  the skinner reads `*(*(SkinState+0x70)+0x38)` = the Pose's skinning matrices, assert "Bad Skin bone matrices ptr"
  `[inferred-static]`. Patch the rel32 to a `__fastcall(SkinState*)` stub that, when `*(SkinState+0x70)` is Alex's
  Pose, writes the arms, then calls `0x10720cf0`. This is after all animation, IK and look-at of the frame and before
  the mesh is skinned, whatever thread it runs on `[inferred-static]`.
- **The exact write** (Pose layout `[inferred-static]`, PoseData at Pose+0x10, `posedata.cpp`):
  1. overwrite model-space `A = *(Pose+0x34)` for Shoulder, Elbow, Forarm, Wrist (64 B each, row vectors);
  2. recompute every child of a moved joint: `A[c] = L[c] x A[parent]`, `L = *(Pose+0x30)`, parents u16 at
     `*(Skeleton+0x40)` (Skeleton = `*(Pose+0xc)`);
  3. rewrite **`S[i] = invBind[i] x A[i]`** for every moved joint, `S = *(Pose+0x38)`, `invBind = *(Skeleton+0x3c)`.
  **Writing A alone does nothing visible**: the skinner reads only S, and the engine's evaluate (`0x10708330`) builds A
  and S together from L, so it never derives S from an A we changed. `hands_apply_to_pose()` does exactly this. It
  can safely run again on each of Alex's 11 skins (shown offline, `[measured]`).
- Thread `[hypothesis]`: an `engine::RenderThread` exists (`0x10861050`); `ProtoLitRootPass::Render` `0x1076afb0`
  waits for all skin tasks (`0x1071f7f0`) before drawing, so skinning is started inside the frame's render passes,
  on the same side as `ViewPass::Render` `0x10768670`. If game update runs alongside it, a frame can tear. Live
  check: log `GetCurrentThreadId()` in this hook and in the headpose hook.

## Alternative on the game thread (the engine's own way)

The engine's IK user `0x10909990` writes quaternions (x,y,z,w; 16 B/joint, **parent space**) into
`*(Pose+0x18)[joint]`, then `or byte [Pose+0x40], 3` and calls `0x106dd6e0` (Pose evaluate: rebuild L, then A and S,
then `++Pose+0x4c`), at `0x1090a2f0` `[inferred-static]`. Quaternion from a matrix: `0x107cdb10`
(thiscall quat*, (Matrix*), ret 4). This only works if nothing animates the pose after us in that frame.

## Engine IK (cheaper route?) `[inferred-static]`

- A two-bone solver exists: **`0x1094a2c0`** (cdecl, 9 args: Pose*, root, mid, end joint, target*, ...; adds 0x10 and
  jumps to `0x10949930`). It returns quaternions for the caller to write and does not write the pose itself.
  Callers: `0x10909f7b`, `0x10072af5`. What args 6 to 9 mean is not worked out `[hypothesis]`.
- Higher-level parts are animation-track driven (`CharacterIKTrack`, `CharacterEnableLimbIKTrack`,
  `SupportingLimb*` "PlayerLimbGround", `choreo::IKDriver`, `JointLookAtTrack`); none takes an arbitrary point per
  hand. Recommendation: our own IK (`hands_ik.c`), with `0x1094a2c0` as a fallback to look at.

## Arm chain and bone lengths `[measured]` (art.rcf `\art\alex\alex.p3d`, all three Alex skeletons agree)

| | Clavicle | Shoulder (upper arm) | Elbow | Forarm (twist) | Wrist | fingers | helper |
| --- | --- | --- | --- | --- | --- | --- | --- |
| L | 15 | 16 | 17 | 18 | 19 | 20-34 | L_Wrist_Grapple 65 (child of 17) |
| R | 43 | 44 | 45 | 46 | 47 | 48-62 | R_Wrist_Grapple 66 (child of 47) |

- Clavicle to shoulder 0.1886, **upper arm 0.2942**, elbow to forarm 0.1544, forarm to wrist 0.1421, so the
  **forearm is 0.2965** (in a straight line). Full reach from the shoulder is 0.59 m; the rest pose has the arms down.
- Bones run along the joint's local **+X on the left, −X on the right**. The rest frames in model space are in
  `alex_arm_bones.txt`; use them to line the controller axes up with the wrist.
- Offline test on the rest skeleton `[measured]`: the wrist lands on its target, both bone lengths are kept, finger
  offsets are unchanged (error under 1e-7), the right arm is untouched, and a second apply changes nothing.

## Open

The invBind is assumed to be the inverse of the rest A (not read from memory). Twist is all at the wrist (Forarm
follows the elbow), so a large forearm roll may pinch. Alex's world transform is assumed to have scale 1.
