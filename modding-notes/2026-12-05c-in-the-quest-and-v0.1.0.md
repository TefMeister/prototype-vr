# 2026-12-05 (evening, Build PC) - Prototype in the Quest, and v0.1.0 published

Tefa: "can you see about prototype and getting the game into the headset". Driven by Claude, Tefa in the Quest 3 for
the last run.

## 1. Build 12 was saved without the headset files

`builds.py snap --source` made b012 from a folder holding only `d3d9.dll`, so the build counted `openxr_loader.dll`
and `prototype_vr.ini` as removed, and `restore 12 --yes` took both out of the game folder. First run: "no [vr]
RuntimeJson" and "loader not found (error 126)" in the log. Put back from b011 and saved as b013 (b012's dll + b011's
loader and ini). Tool fault on `claude-memory/FAULTS.md`.

## 2. The freeze

- Pretend headset, b013: the same load that froze on b011 went through, two device Resets logged and done, picture on
  `[verified-live 2026-12-05, n=1]`. Not proof that b012's "copy only on scene frames" fixed it.
- Quest, b015, first try: the headset had dropped, VD answered `xrGetSystem` with -35 (form factor unavailable), the
  headset thread gave up, and three seconds later the game froze again: no log line for 3.5 min. Stacks
  (`dev-archive/recon/2026-12-05-headset-picture/frozen_after_vd_no_headset_stacks.txt`): the main thread is waiting
  inside `DiscordHook.dll` (called from `prototypef.exe`), a second Discord thread too, render threads in the driver.
  The first freeze (b011) also ran through Discord's hook. `[measured 2026-12-05, n=2 freezes]`; cause
  `[hypothesis]`: the Discord overlay.
- Tefa turned the Discord overlay off: `DiscordHook.dll` no longer in the game, the load went through, 6+ min of play
  with no freeze `[verified-live 2026-12-05, n=1]`. One run; the README tells players to turn the overlay off.

## 3. In the headset

- Simulator (b013): picture in both eyes, a 30 deg head turn reached the game (head forward -0.5, 0, 0.866)
  `[verified-live 2026-12-05, n=1]`.
- Quest 3 via Virtual Desktop (b015, the ini on VD's 32-bit json, which is also this PC's active 32-bit runtime):
  session running, picture sent ~70/s at 90 Hz. Tefa: "it works, i can look around and play with the controller";
  "i tried to use motion controllers, but the body is so low and far behind that i could barely see it"
  `[verified-live 2026-12-05, n=1]`.
- Why the body looked low: the recentre ran on the first frame, which had a heading but no position (VD), so p0 was
  (0,0,0) and the head offset read +1.06 m up (+0.2 m back) all run: the eye 1.06 m above Alex's `[measured]`. Likely
  also Tefa's earlier "everyone looks too small" `[hypothesis]`.
- After ~6.5 min the game crashed inside `VirtualDesktop.LibOVRRT32_1.dll` (0xC0000409, a fail-fast) `[measured, n=1]`;
  what set it off is not known (Tefa asked).

## 4. b016: the start position waits for a real one

`hx_head_from_xr` takes the heading at the recentre but holds the start position until the first frame that has one
(returns 2 then; the log says so). Offline test 4b: fails 3 checks on the old code, passes on the new; whole suite
passes `[verified-numerically 2026-12-05]`. Installed, not run in the game.

## 5. Published

Prototype VR 0.1.0 = b015 (`d3d9.dll` `7e64251f4a11`, loader, ini with RuntimeJson empty = the active runtime, the
three switch files), GitHub pre-release v0.1.0 on this repo, the first headset build under the 2026-11-12 rule. Package
kept beside the others in the releases folder.

## Also

- Title screen with a pad plugged in: an intro video first, then PRESS START BUTTON, no keyboard warning (KNOWN.md).
