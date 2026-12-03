# 2026-12-03 reader (static, no launch): Alex's world transform, his head joint, and a hide switch

From the /lm reader for the first-person job. All addresses are VAs in `prototypeenginef.dll` (base 0x10000000).
Scripts and outputs: `dev-archive/recon/2026-12-03-first-person-reader/` (`fp_anchor.c` = a compile-checked C
reader for the proxy, not deployed, not run).

## 1. Alex's world transform: a five-step pointer chain `[inferred-static]`

| Step | Read | Evidence |
| --- | --- | --- |
| CameraManager* | `*(0x11263108)` | written by `0x1032f5a0` (new 0x7c), Init `0x10333720` gets it in ECX |
| ChaseCamera* | `CM + 0x1c` (vtable `0x10df29a4`) | Init stores it after `"ChaseCam"`; +0x20 VehicleCam, +0x28 AirCam, +0x30 FramerCam, +0x38 DramaticCam |
| avatar handle | `u32 at ChaseCam + 0x20` | `Camera::SetAvatar` `0x1084d930` (`mov [ecx+0x20], arg`); Lua `cm_SetCameraAvatar` → `0x1032f780` → vtable+0x1c |
| GameObject* | `t = *(0x1128348c)`; entry `t + 8*(h & 0xffff)`; valid if `u16 [entry+4] == h >> 16`; ptr = `[entry]` | same decode in ChaseCamera update `0x10343590` and FPSCamera update `0x109155a0` |
| world 4x4 | `*(GO + 0x1c)` = `Attribute<math::Matrix>` for key "transform" (`0x11283510`); the matrix is at **+4** | set in `0x107e1a00` via dynamic_cast; FPSCamera reads `[GO+0x1c]+4` |

- Layout: row vectors, **row 3 = position** (FPSCamera reads elements 12..14), **y up**, metres.
- Facing: **forward = −row 2** `[inferred-static]` (FPSCamera looks along `pos − row2`) and **the model faces −Z**
  `[measured from file]` (alex skeleton: eyes z = −0.11, toes −0.08, heels +0.04).
- FPSCamera without an "EYEPOINT" attribute puts the eye at position + 2.0 m in y (`0x10d95578`).

## 2. The head joint `[measured from file]` + `[inferred-static]`

- `art.rcf` → `\art\alex\alex.p3d.rz` (name→entry is by **offset order**, not crc32). Titanium chunks: skeleton
  `0x23000`, joint `0x23001` (pstring name, u32 parent, 16-float local rest matrix).
- Alex's three skeletons (`alex_reg_body/arms/left_arm_skeleton`, 67 joints) agree: **Neck 36, Head 37 (y 1.68),
  Eye_R 41, Eye_L 42 (y 1.735/1.738, z −0.09/−0.11), Wrist_L 19, Wrist_R 47**, Character_Root 2. Disguises will use
  other skeletons, so look joints up by name.
- In memory: attribute **"pose"** (key global `0x112834c8`) → `pure3d::Pose*` at attribute+4. `Pose+0xc` Skeleton*.
  **`*(Pose+0x34)` = model-space joint matrices, 64 bytes each** (`0x10708710`: A[i] = local[i] × A[parent]);
  `*(Pose+0x38)` = skinning matrices (inverse bind × A, `0x10708770`). ChaseCamera itself reads
  `[Pose+0x34] + 64*idx + 0x30` for "Character_Root" (`0x1034145f`).
- Name lookup: `Skeleton::FindJoint` `0x106dda60` (thiscall, arg = 8-byte name, returns 0xffff if missing); names
  at `Skeleton+0x4c`, count at `Skeleton+8`; name hash = `0x1063a460(str, 0, 0)` cdecl, u64 in edx:eax.
- **World eye = A[j].row3 × transform** `[hypothesis]`: one live check (standing, head − position ≈ 1.7 m up).

## 3. Hiding Alex's body `[inferred-static]`

- No "fade the player when the camera is close" code was found. What exists is the camera's occluder fade
  (`0x10353a60`), which sends the message **`engine::SetCameraFade`** (vtable `0x10df3f14`, id 7, one float) with
  alpha **0** or **0.25** to objects between camera and avatar and **1.0** to restore (`0x10354510`); also sent to
  held objects at 0.35 (key "cameraFadeWhenHeld") and by Lua **`ai_HideAgent(goh, alpha)`** (`0x103744c0`).
- So: `GameObject::SendMessage` `0x107e0810` (thiscall, ret 4) with `{0x10df3f14, 7, (u16)7, 0, alpha}` on Alex
  should fade/hide him `[hypothesis]`. Unknown: whether it also hides his shadow and arms (it fades the whole object).
  Head-only option for later: scale the Head joint in the pose (the engine has `ScaleJointForConsume`) `[hypothesis]`.

## Risks

- A separate render thread (`engine::RenderTask`, `RenderThreadCallbackAdapter`) may make the pose one frame off
  the drawn mesh, or racy, when read from the ViewPass hook `[hypothesis]`.
- In vehicles/helicopters the ChaseCamera is not the game camera; its avatar is still Alex `[hypothesis]`.
