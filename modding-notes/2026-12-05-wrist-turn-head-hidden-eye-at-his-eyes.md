# 2026-12-05 (Build PC, driven by Claude, Tefa: "work on the prototype first person camera and hand control")

*Flat, the OpenXR Simulator as the headset, VR Bench's layer as the two controllers, pictures and settings through the
built-in connector. Builds b008-b010. Every "seen" below is `[verified-live 2026-12-05, n=1]`.*

## 1. The hand turns with the controller (PRO-002, b008)

- Alex's rest hand measured in each Wrist joint's own axes (`dev-archive/recon/2026-12-05-wrist-alignment/`): left
  fingers +X, index side +Y, palm faces -Z; right mirrored (fingers -X, index -Y, palm +Z).
- `hands_wrist_from_grip` (hands_ik.c) turns the OpenXR grip frame (forward along the straight index finger, +X right
  on both hands, +Y up) into that wrist frame, and moves the goal from the grip point 8 cm back along the fingers and
  2 cm out of the palm (`hands.back`, `hands.palm`, live). The forearm twist joint takes half the roll.
- Offline: `test/hands_twist_selftest.c` (straight-ahead controller = hand ahead, thumb up, palm in; 45 deg roll = that
  hand 45, forearm half, other hand untouched; a mirrored grip fails, as it must) `[verified-numerically 2026-12-05]`.
- Seen: hand turn on = fingers ahead, palms facing each other; off (`hands.twist 0`, b007's way) = palms up. Left
  controller rolled 45 deg: only the left hand rolled, palm towards the view.

## 2. The game's own moves with the arms overwritten

- Attack (one click): the hands stay on the controllers, the attack's arm swing is not shown. The view swings with the
  fight (the chase camera turns), which will need the decoupled-turn treatment for comfort.
- Running: NOT tested. The hold command was given a wrong option and never held W (found later the same day, on Mad
  Max), so the "running" pictures were Alex standing.
- Climbing: not tried (no wall at the save spot; needs a walk).

## 3. Threads (the reader's tearing question)

The `hands` read-out: the camera hook and the skin hook share one thread, AND the skin hook also runs on a second
thread (two runs, two different id pairs). So some of Alex's skins are skinned off the camera thread: a hand could be
a frame behind now and then. Not seen in stills; watch for it in the headset.

## 4. Head hidden (PRO-003, b009)

Only the skinning matrices change (the pose's A stays, so the skin match keeps working): the head joints 37-42 (and in
mode 2 the neck, 36) are squashed into the head (neck) joint. `fp.hidehead` 0/1/2 live; 2 is the default (1 left a
larger hood ring). Seen: off = his hooded head fills the view looking down; on = gone.

## 5. The eye was a metre too high (PRO-001, b010)

Memory read of his pose: the root joints sit at 0 and the head 0.55 m up, so his pose (and his world position) is
measured from his HIPS (Character_Root), not his feet. The eye-joint mode (0.65 m above his position) was right all
along; "Alex + 1.74 m" put the eye about 1 m above his head (the from-above pictures of 12-03 and this morning).
b010: the steady eye = his position + 0.671 m up + 0.114 m forward (his standing eye spot in alex.p3d), fixed to his
body so animation cannot bob it; mode 2 (his animated eye joints) kept for comparison.
Seen: level view at eye height, soldiers at normal size, nothing of Alex in the way; looking down 50 deg: both
forearms ahead, palms facing, his foot below, no hood.

## Driving notes

- The simulator's window took the front at launch again; Windows then refused the game the front. A real click on a
  free part of the game window fixed it (the cursor put back). A Claude terminal window covered part of the game, so
  the first click landed there (a click only, nothing typed).
- Quits through `quit_to_desktop.json` closed cleanly three times, no crash box this time.
