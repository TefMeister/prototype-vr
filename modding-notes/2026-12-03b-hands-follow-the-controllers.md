# 2026-12-03 (Build PC, driven by Claude, Tefa's "please do hands next"): Alex's arms follow the controllers

*Same day as `2026-12-03-fullauto-first-person-and-the-connector.md`. Flat, the OpenXR Simulator as the headset and
VR Bench's layer as the two controllers (`vrbench.py start <exe>`, poses written to its input file).*

## Built

- `headpose_xr_hands.c`: both grip poses through OpenXR actions (the shape of Hard Reset's hxr.c), located in LOCAL
  each headset frame and mapped by `hx_pose_from_xr` with the SAME recentre as the head. Log:
  "controllers ON (grip poses, 5 of 5 controller families accepted)".
- `hands.c`: once a frame from the scene-camera hook, each controller -> the first-person eye point + its offset (the
  chase camera's axes) -> the world through the camera's camera->world -> Alex's model space through his inverse
  world transform -> a wrist goal. Switch `prototype_hands.txt` (needs first person and the headset).
- `hands_ik.c`: the hands reader's two-bone IK, in the skin hook (the call at `0x107211c0` in SkinState::Advance):
  overwrite A for Shoulder / Elbow / Forarm / Wrist, rebuild the children (fingers) from L, write S = invBind x A.
  Changes from the reader's copy: the elbow bends towards the animated elbow (0.25 m lower); the wrist rides with
  the forearm (the controller's own twist is not used yet).

## Seen live (Build PC, n=1 each)

1. **b006: nothing bent.** Both controllers tracked and the wrist goals landed right (left hand +x, chest height, in
   front), but the skin hook (133,172 calls) never saw Alex's attribute Pose. **His skins carry their own Poses**
   `[verified-live 2026-12-03]`: 16 distinct poses seen, 15 with the 67-joint skeleton, 1 with 61.
2. A diagnostic step matched by skeleton alone: arms bent. But **every human shares the 67-joint skeleton**, so
   that would also bend the soldiers and civilians.
3. **b007: a skin is Alex's when it has his skeleton AND its root (1) and head (37) joints sit within 2 mm of where
   his own Pose has them.** Bent on every frame for his skins only (10,804 in the first minute); the infected man next
   to him moved normally. Pretend head down 40 deg: **both of Alex's hands in view, reaching where the controllers
   are**; left controller moved out to the left -> his left hand went left while the right stayed; right controller
   raised and pushed forward -> his right arm rose into the middle of the view `[verified-live 2026-12-03, n=1 each]`.

## Not yet

- The controller's twist on the wrist (needs the grip-to-wrist alignment; the rest wrist frames are in the reader's
  `alex_arm_bones.txt`); the grip point sits a few cm in front of a real wrist.
- Comfort and scale in a real headset; what the game's own animations (attacks, running, climbing) do with the arms
  overwritten; whether the skin hook runs on the render thread beside the camera hook (the reader's tearing
  question; log the thread ids).
- Driving: the game only takes keys in front. The simulator's window takes the front when the headset link starts,
  so the launch route lost its place three times; once Windows refused the game the front altogether (Tefa clicked
  the game window).
