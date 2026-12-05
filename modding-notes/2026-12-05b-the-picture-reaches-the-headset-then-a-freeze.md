# 2026-12-05 evening (Build PC, Claude; Tefa: "see if you can get Prototype running in the headset as well")

## 1. Why Tefa saw black in the Quest

Tefa put the headset on (b010, Virtual Desktop) and saw black. The mod had never sent the game's picture: the headset
thread ended every frame with no layers. Head tracking and hands worked (the game camera turned with Tefa's head)
`[verified-live 2026-12-05, n=1]`. Every "seen" check of 12-03 and 12-05 morning was the flat window, never the eyes.
Also: `prototype_vr.ini` pointed at the desk simulator; it now carries both lines, one commented out (Virtual Desktop's
`virtualdesktop-openxr-32.json` for the headset, the simulator for desk tests).

## 2. b011: the game's picture in the headset (mono)

`src/xr_picture.c`: at the device Present (the connector's hook) the back buffer goes through a resolve target to
system memory (D3D9, not 9Ex, cannot share a texture with our D3D11 device), into a three-slot CPU buffer; the headset
thread uploads the newest into a swapchain and submits a PROJECTION layer, both eyes the same picture, posed at the raw
head pose the frame was drawn with, with the camera's own FOV read each frame (+0x14 / +0x18). `[vr] Picture=1`.
Simulator: the picture reaches both eyes, FOV 80 x 50.5 deg, about 70 new pictures a second against ~100 copies
`[verified-live 2026-12-05, n=1]`.

**The game camera is pitched under the head**: with the head level the camera's forward had y = -0.21 (12 deg down),
because the head pose is applied ON the chase camera. `level_under_head` (headpose.c, `xr.level` 1) takes the camera's
pitch and roll out (rot' = rot * L * R_C^T, the eye spot untouched). Not yet seen running (the next run froze, below).
The chase camera's own left/right drift is still there (the decoupled-turn row).

## 3. The freeze

Second run (b011 with the level): the headset session started at the title (earlier runs: only in play), 63 pictures
were copied, then none, though the menus still drew; Continue -> the load never finished, Windows: not responding.
Thread read-out (`dev-archive/recon/2026-12-05-headset-picture/`, `wowstacks.py`, a 32-bit thread reader made for
this): the window thread is inside the game's device **Reset** (our `hooked_reset` -> the Discord overlay's hook ->
d3d9), waiting; two game render threads wait in the NVIDIA driver inside d3d9 calls. None of our picture code is on a
stuck stack, but it runs beside them, so it is not cleared `[hypothesis]`. The game was left frozen: the window
close was ignored and a forced end is not ours to do.

Next: log each Reset and its result; copy only on frames that drew the scene camera (not menus or loading); a run
with `[vr] Picture=0` through the same load to tell whether the copy is the cause; the Discord overlay off as a
second check.
