# 2026-12-05: how Alex's hand sits in his Wrist joint's axes (for PRO-002, the wrist turning with the controller)

`handframe.py <rest.bin>` (rest.bin from the hands reader's `dump_rest.py` on `art.rcf` -> `\art\alex\alex.p3d`) prints
every finger joint of each hand in that hand's Wrist joint axes. Result (`alex_hand_in_wrist_axes.txt`) `[measured]`:

- LEFT wrist (19): fingers along +X (finger bases 0.08-0.10 m out), index side +Y, thumb base just above the wrist,
  the fingers curl towards -Z, so the palm faces -Z.
- RIGHT wrist (47): the mirror: fingers -X, index side -Y, palm faces +Z.

Used by `hands_wrist_from_grip` in `tools/proxy-d3d9/src/hands_ik.c` to turn the OpenXR grip frame (forward along the
straight index finger, +X right on both hands, +Y up) into the wrist joint's frame.
