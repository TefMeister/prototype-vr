# 2026-12-17 (Build PC, /fullauto, driven by Claude, pretend headset) - the world stays put, the eye at his shoulders, a world-scale setting

Tefa, 2026-12-17: "prototype really needs a setting for the world scale and camera lowered to Alex shoulders, plus the
world dissapears around me with just head movement". Headset work waits a few days, so everything here was proved in
the OpenXR Simulator (32-bit) and offline. Builds b017, b018, b019 (b019 = b018 with the ini back on Virtual Desktop).

## 1. Why the world disappeared

Two causes, the second the real one.

- **Culling used a different head pose than the picture** (b017). Our SphereVisible/WorldToScreen hooks rebuilt the
  pose without the levelling (`xr.level`: only the head tilts, the game camera's pitch is taken out), so they looked
  along the chase camera's own pitch (about 12 deg down in play, `camera` var). Now the camera hook publishes the
  exact pose it wrote into the View and the culling hooks read that one `[compile-verified]`, offline test 5.
- **The world's culling never asked SphereVisible** (b018). The reader traced it
  (`engine-research/inbox/2026-12-17-reader-culling-paths.md`, scripts in `dev-archive/recon/2026-12-17-culling-reader/`):
  the scene visibility query (0x10754d50, from ViewPass::Render and the shadow pass), the lighting/ambient scenes
  (0x10726e50) and the ambient spawner (0x1040dcc0) build six world planes with **Camera::GetWorldPlane 0x106dcc00**,
  which turns a camera-space plane (0x106dca40) into the world with the game camera's cam+0x90 (0x107d8e10). It never
  reads View+0x2c, so the world was culled to where the body camera looked `[inferred-static 2026-12-17]`, checked by
  disassembly in this session. The hook does the same two calls with H x C, the head-posed camera->world that
  View::SetupCamera draws with (offline test 6: equals C x slot).

Live, pretend headset, head turned 180 deg (`dev-archive/recon/2026-12-17-culling-follows-the-head/`):
- b017: a tree, the road and bare hills where Manhattan's buildings stand (1).
- b018: park trees, a building, cars, people (2); numpad . (hooks off) at the same spot: all gone (3); on again: back (4).
- head 90 left, 30 up: trees and sky drawn (6).
`[verified-live 2026-12-17, n=1]`. Not yet in the Quest.

Left as is: the ambient people/traffic spawner keeps its own copy of the planes and refreshes it only when the game
camera moves past a threshold `[inferred-static]`, so who gets spawned still follows the body camera. The headset
shows the game's picture at the game's own 80 deg width, so no wider culling is needed for the edges.

## 2. The eye at his shoulders

`[vr] EyeHeight` in prototype_vr.ini (metres above his world position, which is his hips): default **0.45 = his
shoulders** (rest Shoulder_L/R 1.517 m minus Character_Root 1.067 m), 0.67 = his eyes (the old default). Live:
`fp.eyeheight`. Seen: his hands low in view, people man-sized (5) `[verified-live 2026-12-17, n=1]`. With b016's start
position fix (the Quest run of 2026-12-05 had the eye 1.06 m too high), this should end "the body so low and far behind".

## 3. World scale, and leaning goes level

`[vr] WorldScale` (live `xr.scale`, 0.25-4): tracked head and hand movement is divided by it. 1 = one to one; 1.5 = the
world feels bigger. The headset shows one flat picture (mono), so the size cues are eye height (section 2) and how far
the view moves when the head moves; this setting is the second.

Found on the way: the levelling turned only the head's rotation. The head's MOVEMENT and the controllers were left in
the chase camera's tilted axes, so leaning forward went down into the street and the hands sat turned by the camera's
pitch. Now head movement and the controllers (position and turn) go through the same levelling and the world scale
(`headpose_tracked_to_cam`). Offline: `test/headpose_level_selftest.c`, 110 checks pass; the old behaviour planted
fails 40 `[verified-numerically 2026-12-17]`.

## Also

- Every quit after the simulator ran ended in the simulator's own crash on the way out (both runs), as KNOWN.md says.
- The title said PRESS START BUTTON with no pad found; the load list now has two saves (KNOWN.md updated).
- Collector: the second run, started with steam:// directly, got no Collector card (F-472, Lanes).
- BeG0nE: the head only stepped, so the jitter report has nothing to say.
