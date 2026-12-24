# Engine Dossier — Prototype (Titanium)

> One consolidated, living reference for this game's engine, filled in as the
> `PLAYBOOK.md` phases are worked. Chronological blow-by-blow belongs in the
> `dev-archive/` and `modding-notes/` folders; this file is the *distilled current
> truth*. Update it whenever a fact changes; correct false leads in place.

**Status (2026-12-24):** the Quest controllers play the game as an Xbox pad and the view holds in a fight (b020-b021), and both hands stay whole running and climbing (b024) (real headset, `[verified-live 2026-12-24]`). Before that: played in a real headset on 2026-12-05 (Quest 3, v0.1.0 published): head tracking, first person, arms on the controllers, one flat picture for both eyes. The camera, Alex's transform, his skeleton, the skin hook and the culling planes are known (the dated sections at the end); the pad reading is known, the Quest-as-a-pad build b020 has not run yet. Sections 4 to 12 were written before the first launch; where they disagree with a dated section, the dated one holds.

## 1. Identity
- Game / build / version: Prototype, Steam build. `prototypef.exe` is a small launcher stub; the game code is in `prototypeenginef.dll`. Both are linked 2025-08-14, so this is a recent rebuild, not the 2009 binary `[inferred-static 2026-09-13]`.
- Platform & store; unofficial port? (extra fragility/legal notes): Steam (PC). Official release, not a fan port.
- Legitimacy: owned copy confirmed.

## 2. Engine lineage
- Family / base engine and how it was modified: Radical Entertainment's Titanium engine `[reported]`. Scaleform GFx and Lua strings are present in the engine DLL `[inferred-static 2026-09-13]`.
- Middleware (animation, audio, physics, megatexture, CUDA, etc.): **Scaleform GFx** for UI — and unusually it is **exported** from the engine DLL rather than hidden: all 77 exports are GFx symbols (`scaleformp3d::FlashFileHandler`, `GImage`, `GFxLoader`, `GSysFile`, `GBufferedFile`) `[inferred-static 2026-09-14]`. ⭐ That means the HUD is a separate, identifiable layer — exactly what has to be pulled out of the eye view later. **Lua** is present as `engine::LuaGOH` (a game-object handle). Bink for video, plus `WINMM`/`DSOUND` for audio.
- Distinctive file formats / build tags / symbol naming: `.rcf` archives (12 of them, ~7.9 GB) and `.p3d` files (Radical's Pure3D format `[reported]`). ⭐ **The two small ones are now OPENED** `[inferred-static 2026-09-14]`: both are `ATG CORE CEMENT LIBRARY` containers (matching `cementfiles.p3d` in the install root). **`shaders.rcf` holds readable HLSL source** (see §6); **`scripts.rcf` holds `init.lua` and a `frevents.lua` as compiled Lua bytecode** (the `ESC Lua` header), not source — readable only via a bytecode decompiler, though the engine carries the VM (`engine::LuaGOH`). Two are small enough to be worth opening first `[inferred-static 2026-09-14]`:
  - **`shaders.rcf` — 10.5 KB.** Far too small to hold a game's shaders, so almost certainly a *list* or index rather than the shaders themselves. Cheap to check.
  - **`scripts.rcf` — 182 KB.** With Lua confirmed in the engine, the most likely home of the game's scripts.
  - Build identity: both binaries linked **2025-08-14**, a recent rebuild rather than the 2009 shipping binary. ⚠️ **Any public research, offsets or trainers for Prototype almost certainly target the old build and will not apply.** Structure carries over; addresses do not.

## 3. Binary & memory
- 32/64-bit, size, module base, ASLR behaviour (stable base? relocations?): **32-bit** `[inferred-static 2026-09-14]`.
  - `prototypef.exe` 2.5 MB — base `0x400000`, ASLR off, relocations stripped. Its `.text` is **7 KB**; the rest is `.rsrc` (2.2 MB) and the Steam DRM `.bind` section. A stub, nothing more.
  - `prototypeenginef.dll` 20.2 MB — base `0x10000000`, ASLR off, **relocations present**. `.text` is **14.2 MB**. Plain sections only: **no wrapper, no packer**.
  - ⭐ **The friendliest protection shape in the 2026-09-13 batch:** the Steam wrapper sits on a 7 KB stub that only starts the game, while **all 14 MB of real code is in a completely unprotected DLL**, readable statically today with no unpacking step and no running process. Dead Space 2's code is behind a wrapper; Prototype's is not.
  - ⚠️ ASLR is off but relocations are present, so Windows *may* still move the DLL. Confirm once rather than assume.
- Renderer API (D3D11/12, DXGI, GL, Vulkan) with evidence: **Direct3D 9, confirmed from the import table** (not just strings): `d3d9.dll → Direct3DCreate9` in `prototypeenginef.dll` `[inferred-static 2026-09-14]`. ⚠️ Note it does **not** import `d3dx9_*`, so unlike Hard Reset and Dead Space 2 there is no `D3DXGetShaderConstantTable` route to named shader constants here. A DirectX redistributable ships in `DirectX\\`.
- Developer console / cvar system present? how opened?: **A console subsystem exists as a class** — `engine::ConsoleManager`, `engine::ConsoleManagerPeer`, `ConsoleManager::Callback` with a callback list, and a `ConsoleAspectRatio` setting `[inferred-static 2026-09-14]`. ⚠️ **Whether a player can open it is a completely separate question and nothing found answers it** — no key binding, no cvar registry, no help text of the kind Hard Reset carries. Also present: `Proto_Profile_BodySurfCheatEnabled`, a cheat flag stored in the player profile.

## 4. DRM / anti-debug & injection foothold
- DRM (CEG/Denuvo/GOG/none); launch-time-debugger behaviour: The launcher stub carries the Steam DRM wrapper section (`.bind`); the engine DLL itself shows no protection `[inferred-static 2026-09-13]`. Not tested live.
- Injection vector: **`d3d9.dll` beside `prototypef.exe`**, available in principle — `prototypeenginef.dll` imports `d3d9.dll` -> `Direct3DCreate9` statically, and DLL search order is a property of the **process**, so the exe being a stub changes nothing `[inferred-static 2026-09-14]`. A proxy is built and deployed; **not yet run**.
- Attach workflow that works: not yet tested.
- Injection vector that works: **our `d3d9.dll` beside `prototypef.exe`** `[verified-live 2026-12-05, n=20]`, with our wrapper around the real one.

## 5. Threading & frame structure
- Immediate context only, or deferred contexts + command lists?:
- Which thread(s) do what; render-thread name(s):
- One-frame walkthrough (record → replay → present):

## 6. Camera & projection delivery (the crucial section)

# 🏆 ANSWERED 2026-09-14 `[verified-live 2026-09-14, n=1 session, ~500k uploads]`

Evidence: `dev-archive/recon/2026-09-14-camera-found/`; notes: `modding-notes/2026-09-14b-the-camera-is-found.md`.

```
c0, layout R (register i = row i), written as a dedicated "c0+4"
    [  1.191754    0.000000    0.000000    0.000000 ]
    [  0.000000    2.118673    0.000000    0.000000 ]
    [  0.000000    0.000000    1.000040    1.000000 ]
    [  0.000000    0.000000   -0.300012    0.000000 ]
```

| Property | Value |
| --- | --- |
| Register / width | **c0**, 4 registers (`c0+4`, 12,486 per 5 s) |
| Packing | **layout R** (w-from-z at index 11) |
| Handedness | **LEFT-handed**, `clip.w = +view.z` |
| Aspect | **exactly 1.7778 = 16/9**, matching the 1920x1080 mode |
| X axis | **not mirrored** (`xs` positive) - contrast Dead Space 2 |
| Near / far | **0.300000 / 7500** |
| FOV | **80.00 deg horizontal**, 50.53 vertical |

⭐ **80.00 deg, near 0.3, far 7500 - three round numbers.** Independent corroboration that the matrix
was read correctly, not merely found.

⭐ **The depth term fits the textbook LH form exactly** (`m[10] = 1.000040` gives a clean `zf = 7500`),
unlike Dead Space 2's non-standard one. Per-eye derivations can use the standard formulae here.

**Eight fields of view, all at exactly 16:9** - 80.00 (normal), 60.80, 44.24, 42.73, 35.67, 32.70,
20.51, 19.76 deg. One camera with a zoom ladder, not eight cameras.

## ⭐ 2026-09-29: BOTH ARE TRUE — the camera's own write is a projection, every object's draw is a fused WVP

The busiest upload, `c0+5` (start 0, five registers), is the **per-object fused world-view-projection**, rows = the object's axes, columns 2 and 3 = z and w, fifth register `(1,0,0,0)`; its rotation part changes when the camera turns and is identical while it is still `[verified-live 2026-09-29, n=1 session, 44 bursts]`. So the static reading (`p3dWorldViewProjectionMatrix : register(c0)`) was right for world draws, and the 2026-09-14 correction was right for the `c0+4` camera write only. Stereo: a clip-space shift still works on a fused matrix. Head tracking: must go in where the camera is built (CameraManager), not in a view register. The `c0+4` block's `[14]` term also moved with the turns (373 → 330 → 282), so "pure projection" there is `[hypothesis]` again. Note: `modding-notes/2026-09-29-c05-is-the-fused-camera-transform.md`.

## ⭐ 2026-09-29 (/lm reader, static) — HOW THE CAMERA REACHES THE GPU

*Folded from `inbox/2026-09-29-lm-reader-camera-manager.md`. Offsets are VAs in `prototypeenginef.dll` (base 0x10000000); everything below is `[inferred-static]` unless tagged.*

- **The real shaders:** `rt\startup_shaders.p3d.rz` in `art.rcf` (685 VS + 685 PS; `.rz` = 16-byte header + zlib). 632 VS put `p3dWorldViewProjectionMatrix` at c0-c3 and `p3dWorldMatrix` at c4-c7; 53 (sky, vehicles, water) swap them. **No gameplay VS takes a separate view or projection** `[measured 2026-09-29, n=685]`. ⚠️ So editing c0 blindly breaks sky/vehicles/water: parse each shader's CTAB and track its WVP register.
- **Uploads are dirty-window flushes:** the main path (`0x10629330`, flush `0x10629875`) keeps a shadow register file and uploads min..max changed registers before each draw. **`c0+5` = c0..c4 changed (WVP + the first row of World); `c0+4` = only the WVP changed** — which fits the live log, where c4 was always (1,0,0,0) `[verified-live 2026-09-29]`. The "pure projection" at c0 is most likely the WVP of draws whose world×view has no rotation `[hypothesis]`. Other sites: `0x106289e0` (second flush), `0x10621348` (direct c0 = obj×View×Proj), `0x106229f8` (bones, 3 regs/bone from c105).
- **pure3d::Camera** (vtable `0x10e54e94`): +0x14 hFOV rad, +0x18 vFOV, +0x1c aspect, +0x20 near, +0x24 far, +0x50 view (world→camera), +0x90 camera→world, +0xe8/+0xec lens shift X/Y (off-centre frustum). **`SetTransform` = `0x106dce40`** writes +0x90 and inverts into +0x50; all 28 callers use it. **`pure3d::View::SetupCamera` = `0x1073a490`** → `SetPerspective` `0x10615570` (builder `0x10620c90`, off-centre LH) and `SetViewMatrix` `0x10615390`.
- **dxContext** `*(0x1127f354)`: +0x15c View, +0x1a4 World, +0x1ec Projection, +0x234 WorldView, +0x30c WVP (lazy).
- **Game cameras:** `engine::camera::Camera` (vtable `0x10e70e00`, +0x14 → its pure3d::Camera); proto::CameraManager has no vtable (reached via Lua bindings near `0x10332380`; +0x1c ChaseCamera; ChaseCamera +0xc74/+0xc78 current/target FOV).
- **What it suggests:** head tracking = change cam+0x90 at/just before `SetupCamera` (or hook `SetTransform`); stereo = the engine's own lens shift plus an eye offset on cam+0x90, a native asymmetric frustum `[hypothesis]`, needs one live poke.
- Reader scripts (CTAB parser, .rcf reader, xref helpers): `staging/prototype-vr/reader-2026-09-29/`.
- **The rendered camera has no fixed global chain** (folded from `inbox/2026-09-29-lm-reader-scene-camera-chain.md`, `[inferred-static]`): it travels per frame in a render request. `pure3d::ViewPass::Render` `0x10768670` (vtable `0x10e5f6bc`) → `0x107545a0(View = ViewPass+0xbc, cam)` → `View::SetCamera` `0x1073a300` (View+0x18 = cam) → `SetupCamera` builds view = Invert(cam+0x90 × View+0x2c).
  - **Best test route:** a 5-byte detour at `0x107545a0` (prologue `8B 44 24 08 | 56 | 8B 74 24 08`), args `[esp+4]` View, `[esp+8]` Camera; filter on return address `0x10768738` and near 0.3 / far 7500. A pose written into cam+0x90 there takes effect the same frame.
  - **⭐ LIVE 2026-09-29: the slot WORKS.** Of three ViewPass→View chains (all the same camera), one is the on-screen scene; 1 m in its View+0x2c moved the picture as a real camera step (parallax, HUD unmoved) `[verified-live 2026-09-29, n=1]`. It applies in WORLD space after cam+0x90: a raw yaw orbits the world origin. **Use `slot = inv(C)·H·C`** (C = cam+0x90, H = head pose in camera space, row vectors): a 10° yaw then turns on the spot and 0.5 m moves sideways `[verified-live 2026-09-29, n=1 each]`. C changes as Alex moves, so this must be recomputed per frame in-process. Tool: `dev-archive/tools/proto_cam.py`; note `modding-notes/2026-09-29b-head-tracking-slot-works.md`.
  - **2026-09-30 (`/pd`): THE PER-FRAME WRITER IS BUILT, not yet run.** A 5-byte jump on `0x107545a0` (checked on
    disk: stdcall (View, Camera), `ret 8`, 3 callers; acts only on the one returning to `0x10768738`) writes
    `inv(C)·H·C` into View+0x2c for the scene camera, only after the first numpad head key; wrong first bytes are
    refused `[inferred-static 2026-09-30]`. Maths 6,002 checks and hook 10 checks, 0 failures
    `[verified-numerically 2026-09-30]`. Default writes all three Views (only one showed a change live); numpad 0
    narrows it. `dev-archive/tools/proxy-d3d9/src/headpose.c`; note
    `modding-notes/2026-09-30-pd-the-head-pose-writer-is-built.md`.
  - **⭐ 2026-09-30 (`/lm`, live): THE PER-FRAME WRITER WORKS.** Installed, it found the three scene Views and turned
    the picture 10° on the spot: the gate moved ~135 px against 134 predicted for 80° hFOV; the HUD stayed put; after a
    mouse turn and after walking forward the same turn still sat on top of the game camera
    `[verified-live 2026-09-30, n=1 each]`. **The on-screen View is the second one first seen** (pose on #1 or #3 alone
    = no change; #2 alone = same as all three) `[verified-live 2026-09-30, n=1]`. First build's pitch sign was flipped
    (numpad 8 looked down); fixed, then numpad 8 looks up `[verified-live 2026-09-30, n=1]`.
  - **The three ViewPasses** (reader, from the scheme builder `0x1071a000`, `[inferred-static 2026-09-30]`):
    "Prototype Visibility" (+0xdc = 1, frustum culling, parent of Fog and View Pass), **"View Pass"** (+0xdd = 1,
    +0xb4 = -1, all world drawing; = the live #2), "Prototype FB View Pass" (radial blur). Names at ViewPass+0x8.
    ⚠️ **Correction:** ViewPass+0xbc is a POINTER to a heap View, not an embedded one. The ViewPass is in ECX at the
    hook (every caller does `mov ecx, esi`), so a naked stub could pick "View Pass" by name without trial. The other
    two callers of 0x107545a0 are `pure3d::SelectPass` (picking, `0x107C0F48`) and `pure3d::DebugPass`
    (`0x107C4CE5`); the return-address filter skips both. Writing the pose into all three is safe: culling builds its
    planes from cam+0x90 (`0x106dcc00`), not View+0x2c. ⚠️ So culling follows the BODY camera: a head turned far
    may show pop-in at the screen edges `[hypothesis]`.
  - **HUD world markers ignore the head pose** — the objective arrow stayed at its screen spot while the scene turned
    `[verified-live 2026-09-30, n=2]`. Reader: the FEMarker placer `0x104d62a0` projects with the game camera's
    **cam+0x50** via `0x106dcf50` (WorldToScreen-like) and `0x106dcd70` (on-screen test), never View+0x2c
    `[inferred-static 2026-09-30]`. Fix route: hook those two and project `p·inv(C)·inv(H)·C` for the scene camera
    `[hypothesis]`; four more callers of `0x106dcf50` (probably reticle and name tags) are unidentified.
  - **⭐ FIXED LIVE 2026-09-30:** `src/headpose_markers.c` hooks both (6-byte patch over `83 EC 0C | 56 | 8B F1`,
    thiscall, `ret 8`) and hands them `p·inv(C)·inv(H)·C` for the scene camera; the arrow then sits over its target
    under a 10° head turn and jumps back when switched off (numpad `.`) `[verified-live 2026-09-30, n=1 toggle]`.
    Maths `[verified-numerically 2026-09-30, n=3000 + reader's n=5000]`. SphereVisible is general culling (16
    callers), so the scene's culling now follows the head too.
  - **2026-10-01 (`/pd`): the other callers of `Camera::WorldToScreen` `0x106dcf50`**, named by nearby code only
    `[inferred-static 2026-10-01, weak — no symbols]`: `0x102aa716` and `0x102ace05` in the lock-on targeting code
    (next to `proto::LockOnTargetingBehaviour`); `0x102ae546` in target selection (distance / arc /
    min-maxTargetCategory); `0x10112b7e` in combat code (throw, shield); `0x10918635` unidentified. So with the marker
    fix on, **lock-on and target choice also use the head-posed camera** — in VR that means "target what you look
    at", which may be wanted; one live check.
  - **Cleaner head-pose slot: View+0x2c**, a per-View 4×4 set to identity in the View constructor `0x1073a260`, multiplied with cam+0x90 in SetupCamera, never written by camera code — worth one memory poke (order and "nothing rewrites it" are `[hypothesis]`).
  - **Read-only memory walk:** scan for ViewPass vtable `0x10e5f6bc` → [+0xbc] View (vtable `0x10e5da10`) → [View+0x18] Camera (vtable `0x10e54e94`), pick near 0.3 / far 7500. ⚠️ Poking cam+0x90 from outside is overwritten by `SetTransform`; poke View+0x2c instead.
  - ViewPass+0xd0 picks one of a list of cameras (request+0x24, 12-byte entries): a native multi-camera mechanism, a possible stereo route `[hypothesis]`.
  - All engine cameras register in a slot table at `*(0x11283258)` (+0x10 array, +0x1c highest slot); each `engine::camera::Camera` has its pure3d::Camera at +0x14. Says nothing about which is rendered.

## ⚠️ CORRECTION to the static reading below: it is a PURE PROJECTION, not a fused WVP

The shipped shader source (below) declares `p3dWorldViewProjectionMatrix : register( c0 )`, and this
dossier concluded from it that the engine uses a **fused** world-view-projection - then reasoned that
head tracking must therefore go CPU-side.

**The runtime measurement refutes that for the gameplay path.** The matrix actually arriving at `c0`
has a **perfectly diagonal upper-left 2x2 with zero rotation terms**; a fused WVP would carry the
camera's rotation there. `[verified-live 2026-09-14]`

⭐ **Both observations are true and the error was generalising.** This dossier already recorded that
registers are assigned **per shader** and that 10.5 KB is a *sample* of utility shaders - and then
reasoned as though the sample's convention were the engine's. The sampled shader does use a fused WVP;
**the shaders that draw the game do not.**

- The "second independent reason" for promoting the `proto::CameraManager` row is **withdrawn**. That
  row stands on its original merit only.
- ⭐ **Better news, not worse:** a separate projection gives the same clean split as Dead Space 2 -
  **stereo shears the projection at c0, head tracking goes to whatever carries the view.**
- **Where the view lives is the open question.** `c0+5` is the most common upload of all (49,260 per
  5 s against the camera's 12,486) and its contents are unread. That is the next thing to look at.

⚠️ **The detector is NOISY on this engine** - dozens of junk matches where Dead Space 2 produced three.
What separated the camera was the aspect test, so the instrument now **computes the display aspect
itself and marks matching signatures** rather than asking a human to divide.

⚠️ The device is **not** a pure device (`BehaviorFlags=0x44`), so unlike Dead Space 2 a constant
read-back instrument *would* work here if one is ever needed.

⚠️ **n=1, one area (the tutorial). Nothing has been written.**

---

### The static reading that predicted it

⭐ **The game ships readable HLSL SOURCE** in `shaders.rcf`, which declares its constants by name and
register `[inferred-static 2026-09-14]` — the same class of find as Enslaved's shipped `.usf` files.
Notes: `modding-notes/2026-09-14-shader-source-ships-and-the-proxy-is-ported.md`.

```hlsl
const float4x4 p3dWorldViewProjectionMatrix : register( c0 );
...
p3dPositionWorldViewProjection = mul( world_view_proj_matrix, position );
```

- How the world transform reaches the GPU: as a **FUSED world-view-projection matrix**, one 4x4
  carrying all three — **unlike Dead Space 2**, whose projection arrives alone with the view elsewhere.
  ⭐ **Consequence:** per-eye stereo is still easy (the shift a second eye needs is a clip-space shear,
  `clip.x += dx * clip.w`, which pre-multiplies onto a fused matrix just as well). **Head tracking is
  harder** — there is no view register to rotate, so the rotation must be injected CPU-side in
  `proto::CameraManager` before the matrix is built. That makes the existing `CameraManager` `[PD]`
  row the most important on this project.
- Exact constant slot, name, layout: `p3dWorldViewProjectionMatrix` at `c0`, four registers, in the
  sampled shaders. ⚠️ **`c0` is NOT a universal convention here** — `p3dLight_ObjectSpaceLightBounds`
  sits at `c0` in one shader and `c4` in another, so registers are assigned **per shader**. The durable
  finding is the **naming convention and the fused shape**, not the number. ⚠️ And 10.5 KB is a handful
  of utility shaders (a Bink YUV player, a light-bounds helper, a basic transform), **not the game's
  set** — the bulk are elsewhere. This is a sample.
- Other declared constants: `p3dNaN` (`c1`/`c5`, used to cull a vertex), `p3dBuiltIn_Zero` (`c2`),
  `p3dBuiltIn_One` (`c3`), `p3dLight_ObjectSpaceLightBounds` (`c0`/`c4`), samplers `y_tex`/`cb_tex`/
  `cr_tex` (`s0`-`s2`).
- Handedness, row/column convention: **not yet established.** The source shows `mul(matrix, position)`,
  but the register packing the compiler chose is not readable from the source alone. The deployed
  instrument tests both packings and will answer it.
- **Instrument deployed** (`dev-archive/tools/proxy-d3d9/`), read-only, register-agnostic, ported from
  `dead-space-2-vr` complete with that project's all-17-exports and wrap-don't-patch lessons.
  `[compile-verified 2026-09-14]`; detector 15/15 and wrapper 16/16 `[verified-numerically 2026-09-14]`.
  **Not yet run against the game.**
- Where projection `P` / FOV comes from:
- The per-eye override maths (`K_eye = …`):

## 7. Constant-buffer fill mechanism
- Map/DISCARD ring / UpdateSubresource / D3D11.1 offset / **persistent map +
  memcpy** (trap):
- Can source contents be read cheaply (captured CPU pointer) or need staging
  read-back?:
- The chosen override patch point and why:

## 8. Pass inventory (by render target)
- Main scene (res/formats):
- Shadow passes (depth-only sizes):
- Post / AA chain (SMAA/TAA/motion vectors; downscale sizes):
- UI / HUD (how it's kept separate):

## 9. cvar / console cheat sheet
| command / cvar | effect | use |
|---|---|---|
| | | |

## 10. Autonomous harness recipe (this game)
- **Controls (default keyboard + mouse, read off the game's own page 2026-09-29):** W/S/A/D move, Space jump, Shift sprint, Ctrl walk, mouse look (SLOW-8, no invert), LMB attack/throw, RMB special, E grab, R power menu, 1-4 last powers, ` web of intrigue, F disguise powers, Tab target, X default camera, **F1-F11 are powers** (disguise, Alex form, claws, hammerfist, musclemass, whipfist, blade, thermal, infected vision, armor, shield). **The number pad is unbound**, so mod hotkeys go there. Route `launch_to_keybindings.json` re-reads the page in 65 s; the list is stored in the route's `controls`.
- Menus: `ai-game-control-profiles/routes/prototype/launch_to_gameplay.json` (closed game → Alex in the alley, ~62 s, n=4). Quit: `quit_to_desktop.json` (Esc, Down×5, Enter, Down×2, Enter, Down, Enter). **Restore Checkpoint** on the pause menu's QUIT page returns Alex to the start spot without a restart `[verified-live 2026-09-29]`. The mouse turns the camera (`move_o_matic.py turn`, 250 px ≈ a clear turn).
- **Windowed 1280×720: launch options `windowed width=1280 height=720`** (Steam → Properties → Launch Options) `[verified-live 2026-09-29, n=1]`. Found by trying spellings of the plain strings `windowed`/`width`/`height`/`borderless` in `prototypef.exe` (the exe is packed, so they have no static references). ⚠️ `windowed` must have NO dash: `-windowed` is ignored, and `-width 1280 -height 720` then switches the WHOLE DESKTOP to 1280×720 fullscreen (Tefa saw it; measured: screen 1280×720). `windowed` alone gives an 800×450 window. The window is borderless at the top-left (style 0x94080008), title `[PROTOTYPE…]`. No settings file or registry key holds display settings (`Documents\Prototype` has only `slot-A/B.bin`).
- **Music OFF** (2026-09-30): pause menu (Esc) → OPTIONS → AUDIO → MUSIC, left until the slider handle disappears (the leftmost lit step is NOT zero; one more Left is), then Esc → SAVE. Stored in `Documents\Prototype\profile.bin` (binary; backed up beside it as `profile.bin.backup-2026-09-30-before-music-mute`) `[verified-live 2026-09-30, n=1]`. ⚠️ The main menu remembers its last row: after a quit it opens on QUIT, so the launch route stops at its NEW checkpoint; press Up to CONTINUE, then `run --from 9`.
- Launch to a known scene (commands used):
- In-process input / camera drive method that worked:
- Frame-capture method; where images land:

## 11. Dead ends & false leads (save future time)
- **"The game looks for a pad once and never again"** `[disproved 2026-12-23, by reading]`: it asks before every read; the 0 reads of 2026-12-03 came from XInputGetCapabilities not being answered.
- **Writing a joint's model-space matrix alone shows nothing**: the skinner reads only the skinning matrices (see the arms section below).
- **Culling does not follow the View's extra slot**: the world query builds its planes from the camera alone (see the culling section below).

## 12. Open risks toward the North Star
- Nothing blocking seen yet. Because the real code sits in an unprotected DLL, static reading should be straightforward — and 2026-09-14 confirmed that from the PE headers rather than assuming it.
- ⭐ **`proto::CameraManager` is the best camera shape in the batch.** The binary is full of bound closures over it — `Closure1<CameraManager, void, float>`, `Closure2<CameraManager, bool, int, math::Vector>`, `Closure5<CameraManager, void, float, float, float, math::Vector, math::Vector>`, `Closure6<CameraManager, bool, int, LuaGOH, const char*, math::Vector, int, bool>` `[inferred-static 2026-09-14]`. A single named class owning the camera and taking `math::Vector` arguments means camera state most likely lives in **one object** rather than smeared across the renderer. It is the opposite of Dead Space 2's bone-bound camera picture.
- ⭐ **`engine::LuaGOH` appears inside `CameraManager` closures** — a game-object handle passed to a camera call is script-facing by construction, so **Lua can probably reach the camera** `[hypothesis]`.
- ⚠️ **Every claim above comes from names, not from disassembly.** Names prove a thing exists and prove nothing about what it does. No code was read; nothing was run.

## 2026-10-12 (`/pd`, dev PC, no launch): the headset feeds the head pose
- `prototype_headset.txt` next to the exe switches it on: our own thread runs OpenXR on its own D3D11 device (the
  game is D3D9) and publishes the head each frame; it goes into View+0x2c exactly like the numpad pose. Mirrored
  through z (OpenXR z back, this camera z forward); recentre on the first pose and numpad 5; tilt now possible
  (`HeadPose.rot`). 20,010 checks against the proven key route and a quaternion route `[verified-numerically 2026-10-12]`;
  the shipped code ran in a 32-bit program against the simulator: 2,270 poses, yaw +30 = forward 30 deg left
  `[measured 2026-10-12, n=1]`. Not run in the game. Note: `modding-notes/2026-10-12-pd-the-headset-feeds-the-head-pose.md`.

## 2026-12-03: Alex, his head and his arms in memory (drained from two reader notes 2026-12-23)
Full notes: `READER-NOTE.md` in `dev-archive/recon/2026-12-03-first-person-reader/` and `.../2026-12-03-hands-reader/`.
- **World transform**, every step checked live `[verified-live 2026-12-03, n=1]`: CameraManager `*(0x11263108)` -> +0x1c
  ChaseCamera -> +0x20 avatar handle -> table `*(0x1128348c)` entry `t + 8*(h & 0xffff)` (valid if u16 at +4 == h >> 16) ->
  GameObject -> `*(GO+0x1c)` +4 = 4x4, row vectors, row 3 position, y up, metres. The position is at his HIPS
  `[verified-live 2026-12-05, n=1]`; he faces minus row 2 `[inferred-static 2026-12-03]`.
- **Skeleton** (67 joints, shared by every human): Neck 36, Head 37, Eye_R 41, Eye_L 42; arms L 15-19, R 43-47
  (clavicle, shoulder, elbow, forearm twist, wrist) `[measured from file 2026-12-03]`. Upper arm 0.294 m, forearm 0.297 m.
  Disguises use other skeletons: find joints by name (`Skeleton::FindJoint` 0x106dda60).
- **Pose**: attribute "pose" (key 0x112834c8); +0xc Skeleton, +0x30 local, +0x34 model-space, +0x38 skinning matrices, 64
  bytes a joint `[inferred-static 2026-12-03]`.
- **Arms hook**: the call at 0x107211c0 in `SkinState::Advance`, after all animation and before skinning. Write model-space,
  recompute the children, then skinning = inverse bind x model-space. Works in the game `[verified-live 2026-12-03, n=1]`;
  it runs on a second thread too.
- **Hiding him**: message `engine::SetCameraFade` (vtable 0x10df3f14, id 7, one float) fades a whole object
  `[inferred-static 2026-12-03]`; we squash the head joints in the skinning matrices instead `[verified-live 2026-12-05, n=1]`.
- The engine's own two-bone solver is 0x1094a2c0 (nine arguments, the last four not worked out); not used.

## 2026-12-17: every path that culls by the camera (drained from a reader note 2026-12-23)
Full note: `dev-archive/recon/2026-12-17-culling-reader/READER-NOTE.md`.
- The world's visibility query (0x10754d50, started by the view pass or the shadow pass, whichever is first) builds six
  planes with **`Camera::GetWorldPlane` 0x106dcc00** from the game camera and never reads the View
  `[inferred-static 2026-12-17]`. Hooked with the head-posed camera: the world behind you is drawn again
  `[verified-live 2026-12-17, n=1]`. The same hook covers the lighting scene and the ambient people and traffic.
- `Camera::PointVisible` 0x106dd380 (8 callers, all game logic) is NOT hooked: on-screen checks still use the game camera
  `[inferred-static 2026-12-17]`.
- The camera's side normals (cam+0x30..0x4c, written by 0x106dc940 with the FOV) feed culling and not the picture: the place
  to widen culling for a headset wider than 80 degrees `[hypothesis]`.

## 2026-12-23 (`/pd`, no launch): the pad
- `core::ControllerSystemXInput` 0x10649ec0 asks XInputGetCapabilities, then XInputGetState, for four slots on every update;
  a pad may come and go at any time `[inferred-static 2026-12-23]`. Imports by number (2 state, 3 rumble, 4 capabilities).
- Confirmed in the running game 2026-12-24 (b020): asked and read on every update from the title on (84 of 84); the pad may appear at any
  time, and the game then switches its own hints to pad buttons `[verified-live 2026-12-24, n=2]`.
- **"Is the game paused?"**: the scene camera keeps being set in the pause menu, but nobody is skinned: 0 skins in 2 s against 1,060 of
  Alex's alone in play (264 pictures, about 4 per picture) `[measured 2026-12-24]`. The mod's "in play" = both alive in the last 250 ms.
- Alex's transform is the same at the scene camera and at his skins: 0.000 m apart in 5,000 skins, sprinting included
  `[measured 2026-12-24]`.
- **The game moves in steps, its picture is one behind:** walking 5.2 m/s at about 140 pictures a second, Alex's transform changes every
  second or third picture (about 12 cm), the game's camera one picture later, and his body is DRAWN where he was one picture ago. An eye
  placed on him must use his place of one picture ago `[measured 2026-12-24]`, by result `[verified-live 2026-12-24, n=1]`.
- His shoulders leave their rest place by up to 0.4 m back (fighting stance) and 0.6 m down (climbing); arm length 0.59 m `[measured 2026-12-24]`.
- **The game drops pad input while its window is not in front**, though it keeps calling XInputGetState `[verified-live 2026-12-24, n=2]`;
  where it decides that is not known yet.
- Pad button to action: A jump, X attack, B grab, Y special, LB power menu, RB disguises, RT sprint, right stick click default
  camera, Start pause, Back web of intrigue, D-pad the last four powers `[measured from file 2026-12-23]`; LT targeting
  `[hypothesis]`. Tables and method: `dev-archive/recon/2026-12-23-pad-reader/`.
- The keyboard is DirectInput, loaded at run time; nothing of ours feeds it yet (PRO-007).
