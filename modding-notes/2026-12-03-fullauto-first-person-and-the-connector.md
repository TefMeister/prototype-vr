# 2026-12-03 (Build PC, /fullauto game 1 of 2, driven by Claude): first person, the live connector, the Build PC set up

*The first Prototype session on the Build PC (every earlier one ran on the old dev PC). Tefa's priority, relayed during
the run: "please focus on getting first person view and movable hands in prototype".*

## Set up on this PC (it had the game, nothing else)

- **Window:** Steam launch options `windowed width=1280 height=720` (Steam closed, `localconfig.vdf` backed up, edited,
  Steam restarted). **New here:** the screen runs at 200% scaling, so Windows doubled the 1280x720 window to 2560x1440
  and our tools' pictures came out a quarter wrong. Fixed with the Windows "high DPI aware" flag on `prototypef.exe`
  (HKCU AppCompatFlags Layers `~ HIGHDPIAWARE`, as XIII and Fallout NV have here) `[verified-live 2026-12-03, n=5 launches]`.
- **First job order:** runs untouched to the main menu `[verified-live 2026-12-03]`, runs with our `d3d9.dll`
  (its log written) `[verified-live 2026-12-03]`, windowed 1280x720 (measured as windowed).
- **Music off:** pause -> OPTIONS (opens on AUDIO) -> MUSIC Left x14 -> Esc -> SAVE; stored in `Documents\Prototype\profile.bin`.
- **No blur or screen-effect switch in the menus:** VIDEO has only resolution, anti-aliasing, vsync, shadows and
  overall quality. The effects need another route (board row).
- **No save existed:** a new game on EASY in a new slot; Alex starts on Day 18 (the opening street, with enemies).
- **Menu-o-matiC routes now carry this PC end to end:** `launch_to_main_menu` (new; plus a 1 s pause after the
  autosave warning, which lost its Enter on this faster PC), `new_game_from_main_menu` (new), `continue_from_main_menu`
  (new), `quit_to_desktop` (old, works here). A full launch -> in-game run takes about 90 s with no pictures.

## The headset feed, first time in the game (board row of 2026-10-12)

`prototype_headset.txt` on, the 32-bit OpenXR Simulator: all six steps pass, session running at 90 fps, recentred
`[verified-live 2026-12-03, n=1]`. Pretend head yaw 30 = the view turned **left** 30 deg (about 220 px at 640 wide, the
predicted amount for an 80 deg lens) and held; pitch 20 looks up; roll tilts the picture; the HUD stays put
`[verified-live 2026-12-03, n=1 each]`. Which way the tilt should go is for a real headset. With the head turned 10 deg
the lock-on reticle (Tab) shows on a target `[verified-live, n=1]`; the compare with the marker fix off was not finished.

## The live connector (MCP Game Bridge³) is in Prototype

`src/proto_bridge.c`: the bridge's pipe, pictures taken inside the game (they work behind other windows), the add-on's
log, read-outs `camera` (the scene camera's position, forward, up), `head`, `alex` (his position, forward, eye joints),
the `head` command (a head pose by hand), `fp.*` (below) and a `fade` test. Pictures, log, memory reads and vars work
`[verified-live 2026-12-03]`. **Input behind other windows does NOT work yet:** Prototype reads the keyboard through
DirectInput (loaded by name at run time; 0ut-0f-f0cus cannot feed it), and imports XInput by **number**, which
0ut-0f-f0cus skipped. Our copy now patches imports made by number (the hook takes), but the game reads the virtual pad 0
times: it most likely asks XInputGetCapabilities first and hears "no pad".

## First person (PRO-001)

1. **A fixed point first:** a chase camera orbits Alex at a steady distance, so a point fixed in the camera's axes lands
   near him. Found by the connector's `head` command: forward 3.85 m, up 0.40 m; looking down then shows Alex's legs, and
   after a mouse turn the eye is still in his hood `[verified-live 2026-12-03, n=1]`. Pretend headset yaw 40 turned the
   view about the eye with no body in the way.
2. **The reader found Alex in memory** (inbox `2026-12-03-reader-first-person-alex-head-chain.md`): CameraManager
   `*(0x11263108)` -> ChaseCamera `+0x1c` (vtable 0x10df29a4) -> avatar handle `+0x20` -> handle table `*(0x1128348c)` ->
   GameObject -> world 4x4 at `*(GO+0x1c)+4`. **Every step checked live** through the connector's memory reads: Alex at
   (-117.26, 22.0, 343.71), 3.9 m in front of the camera `[verified-live 2026-12-03, n=2 launches]`. That showed the fixed
   point sat about 0.5 m above his feet: chest height. Seen from inside, the body is see-through, so it had looked right.
3. **Now (build b005):** the eye = Alex's position + 1.74 m up his own up axis (his eyes' rest height in alex.p3d), every
   frame, any head pose on top. Measured: 3.79 m ahead of and 1.63 m above the chase camera's line; the view stands at
   a man's height; the pretend headset looking down 55 deg shows the ground and the top of his hood right below
   `[verified-live 2026-12-03, n=1]`. `prototype_firstperson.txt` switches it; `fp.anchor` 0/1/2 and nudges
   `fp.forward/up/side` change live.
4. **Not working yet:** the eye-JOINT mode (2) reads 0.69 m above his root (waist height): `A[j] x transform` misses a
   step (a root offset or a different pose). The engine's own `SetCameraFade` on Alex answered 1 but changed nothing
   visible, sent once (PRO-003, hiding his head).

## Hands (PRO-002)

Not started in the game. A second reader is reading where the arm joints are finished each frame, to put a two-bone IK
on Alex's arms (its note lands in `engine-research/inbox/`).

## Faults met

- Every quit with the headset feed run ends in the OpenXR Simulator's own fail-fast (`openxr_simulator-32.dll+0x81355`,
  0xC0000409, the known simulator quit fault, also Hard Reset and Silent Hill 2). Nothing lost.
- BeG0nE: the first headset run reads "jitter, the pose itself stepped": expected, the pretend head was moved in jumps.
- Lanes' live checker reports "COLLECTOR FAIL / no Collector card" on runs the Collector did record (FAULTS.md).
