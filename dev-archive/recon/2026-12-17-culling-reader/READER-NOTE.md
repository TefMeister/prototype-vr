# 2026-12-17 reader: every path that culls by the camera (why the world vanishes on a head turn)

Static only (prototypeenginef.dll on disk, capstone), no game run. Scripts: `dev-archive/recon/2026-12-17-culling-reader/`
(`d.py` disassemble, `xr.py` call refs, `who.py` enclosing function + vtable + callers, `calls.py`, `strs.py`,
`prologues.py` prints every address below with its first 8 bytes and call count).

## ⭐ The main one: the scene's own visibility query does NOT go through SphereVisible, and ignores View+0x2c

- `pure3d::ViewPass::Render` `0x10768670`, straight after our hooked `0x107545a0` returns (`0x10768738`): if
  ViewPass+0xdc (the "Prototype Visibility" pass) and the per-frame flag byte `0x11282abc` == 0, it calls
  **`0x10754d50(request, 1)`**; then always `0x10754e60(request)` (waits on the query via `0x10728350`, copies the
  visible bitsets, clears `0x11282abc`) `[inferred-static 2026-12-17]`.
- `0x10754d50` (thiscall, `ret 8`, prologue `83 EC 6C 53 8B 5C 24 74`, 2 callers): camera = request+8, or request+4
  when +8 is null; builds 6 WORLD planes by calling `0x106dcc00` with flags 0x10,0x20,8,4,1,2; reads cam+0xc0..0xc8
  (camera position) and globals `0x11282aa8/aac`; hands all to `0x10728e30` (async world query, `ret 0x28`, queues a
  job), stores the query id in `0x111b8ec4`, sets `0x11282abc = 1` `[inferred-static]`.
- The other caller: `ProtoShadowPass::Render` `0x10768280` → `0x10767fb0` → `0x10767e90` → `0x10754d50(request, 0)`
  at `0x10767f02` (guarded by its own +0x1b0). Whichever pass runs first that frame starts the query; if it is the
  shadow pass, our View hook has not even run yet `[inferred-static]`; pass order not read.
- **`Camera::GetWorldPlane` `0x106dcc00`** (thiscall(cam; int flag, Plane* out), `ret 8`, prologue
  `8B 54 24 08 8B 44 24 04`, 13 call sites in 3 functions: 0x10754d50, 0x10726e50, 0x1040dcc0): `0x106dca40` gives the camera-space plane
  (flag 1 near: (0,0,-1,near) cam+0x20; 2 far: cam+0x24; 4/8 top/bottom from cam+0x40..0x4c; 0x10/0x20 left/right
  from cam+0x30..0x3c; cam+0x10 = ortho flag), then `0x107d8e10(&cam+0x90)` moves it to world with cam+0x90
  (rotation + translation row cam+0xc0) `[inferred-static]`. **Nothing here reads the View**, so the planes are the
  BODY camera's, before or after our slot write alike.
- Draw kernel for the plane set: `0x10727020` (sync) — AABB p/n-vertex vs each plane plus a size threshold; it is fed
  planes, it reads no camera `[inferred-static]`.
- **SetupCamera `0x1073a490` builds no planes** (calls: SetPerspective, matrix multiply cam+0x90 × View+0x2c, invert,
  SetViewMatrix); the View holds no frustum cache `[inferred-static]`.

## The cached piece: side-plane normals in the Camera

- cam+0x30..0x4c = four camera-space side normals (x,z / y,z pairs), written only by `0x106dc940` (prologue
  `83 EC 1C 80 79 10 00 0F`, 9 call sites, all in the FOV setters `0x106dd160..0x106dd350`) from hFOV cam+0x14 and
  vFOV cam+0x18 (sin/cos of half angle). Read by `0x106dca40` (the query planes) AND by SphereVisible's core
  `0x106dcc20`. The picture's projection (SetupCamera → SetPerspective) uses cam+0x14/0x1c/0x20/0x24 and the lens
  shift, NOT these normals `[inferred-static]` → writing wider normals widens all culling without changing the
  picture `[hypothesis]`; but they are rewritten whenever the FOV is set (the chase camera may do so every frame).

## Other camera-pose readers

- `0x10726e50` (thiscall(cam, bool), `ret 8`, prologue `83 EC 6C 56 8B 74 24 74`, 4 callers): same 6 planes from
  `0x106dcc00` + cam+0xc0 → `0x107795f0` → sync kernel `0x10727020`. Callers: ViewPass vtable slot 12 `0x10768840`
  (camera request+8 else +4), lighting/ambient scene code `0x10756390`/`0x10757000` (asserts name
  lightingscene.cpp / ambientscene.cpp; reached from Shadow/Select/Debug passes), `0x10713970` `[inferred-static]`.
- `0x1040dcc0` (game side, via thunk `0x1004c6a4`, prologue `83 EC 24 53 55 56 57 8B`): keeps its own copy of the 6
  world planes, rebuilt only when the camera's matrix entries cam+0x70/+0x78 move past a threshold; feeds
  `0x10728e30`. Caller `0x1041dc20` references "DisableAmbientManager" → ambient people/traffic spawning
  `[hypothesis on the name]`. A head-only turn never refreshes it.
- **`Camera::PointVisible` `0x106dd380`** (thiscall(cam; Vec3*), `ret 4`, prologue `83 EC 0C 56 8B F1 8B 4C`, 8
  callers, NOT hooked): world point × cam+0x50 → clip code `0x106dcdb0` (cam+0x20/0x24 near/far, cam+0x28/0x2c
  extents, cam+0x10). All 8 callers are game logic reached through thunks (one near "smarthint_woi_target_seen") —
  on-screen checks, not drawing `[inferred-static, weak naming]`.
- `0x106dd430` (12 callers) = screen point → world ray from cam+0x90 (aim / pick), not culling `[inferred-static]`.
- No separate "behind the camera" dot test found; the near plane (flag 1, normal = camera forward) does that job
  inside the plane set, so a head turned past ~90° loses everything `[inferred-static]`.

## Fix route `[hypothesis]`

Hook `0x106dcc00` for the scene camera: call `0x106dca40(flag, out)` (ecx = cam) then `0x107d8e10` (ecx = out,
arg = &M) with **M = cam+0x90 × View+0x2c** (= H·C, exactly SetupCamera's camera→world), else fall through. This
covers the scene query, the lighting scene and the ambient manager in one place. Use last frame's slot when the
shadow pass starts the query before our View hook. If the headset FOV is wider than the game's hFOV, also widen
cam+0x30..0x4c (or the game FOV), or the edges still pop. Native alternative: request+8 is an optional separate
culling camera (`0x10754d50` and `0x10768840` prefer it) — a second pure3d::Camera posed H·C could go there.
