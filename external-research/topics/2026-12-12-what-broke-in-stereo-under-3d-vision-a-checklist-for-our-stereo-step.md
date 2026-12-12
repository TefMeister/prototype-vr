# What broke in stereo when Prototype ran under 3D Vision: a short checklist for our stereo step

**For:** the step after the flat picture: real two-eye stereo in the headset (board: "flat picture for now, stereo
next"). Answers the "next step" of the 2026-09-17 topic (read the HeliX page's file list and notes).

## What it is

Prototype ran under NVIDIA's 3D Vision driver, which makes stereo by shifting every vertex sideways per eye after the
game's own camera maths, much like the clip-space shear our dossier already plans on the camera's projection (§6)
`[inferred-static]`. Chiz's HeliX fix for Prototype (2012-03-01, v1.1) and the reader comments under it say what
that kind of stereo left wrong in this game `[reported]`:

1. **2D screen elements at screen depth**: crosshair, target boxes, enemy icons, the HUD, health bars, and the map
   (added in v1.1). The fix pushes them into depth; v1.1 can also make the HUD and target boxes half transparent.
2. **Thermal ("infected") vision and the enemy sensor stayed broken**: the post says that picture is drawn in 2D with
   no depth information, so it can only be approximated. Expect a double image there.
3. **Trees and some ground pieces at the wrong depth or flat-coloured** (comments of 2012-11-03), traced to one of the
   fix's own replaced vertex shaders (hash `CC445FB6`); removing it fixed the trees. So the trees' shader is one the
   game draws in a way that stereo tools have to handle specially.
4. **"Alex has no face and several textures are missing in 3D"** (2021-06-05) was a driver-profile problem on newer
   drivers, not the engine: putting the exe in Prototype 2's profile fixed it (2022-04-27). TriDef (another stereo
   driver) showed none of it. Nothing to carry over, but a reminder that missing pieces can come from the tool.

No comment reports shadows, water, reflections or bloom breaking in stereo. That is a weak sign they behave
`[reported, absence of complaint, not a test]`.

## Why it matters here

- It gives the stereo step a ready list of what to look at first, with the two eyes side by side on the simulator:
  the HUD and lock-on boxes, thermal and infected vision, trees, then everything else.
- Thermal / infected vision drawn in 2D is the one known item that may need its own answer (drawn once and shown to
  both eyes at a set distance, or switched off in VR) `[hypothesis]`.
- The board already records shadows following the moved head and the flat HUD staying put `[verified-live 2026-09-30]`,
  which fits this list.

## Next step it unlocks

When the stereo build first runs: a still-camera pass on the simulator with the eyes apart, checking items 1 to 3 in
order, then a first look in the headset. Record each in the dossier's pass inventory (§8).

## Sources

- Chiz, "Prototype" 3D Vision fix and its reader comments, Helix Mod blog (2012-03-01, comments to 2022) —
  https://helixmod.blogspot.com/2012/03/prototype.html
