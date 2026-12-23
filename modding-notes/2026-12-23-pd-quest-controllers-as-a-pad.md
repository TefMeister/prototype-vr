# 2026-12-23 (/pd, Build PC): the Quest controllers as an Xbox pad, the view held against the game's camera, a late headset picked up

**The game was not launched. Nothing here has run in it.** Build b020 (`d3d9.dll` `5950fe732d13`) is installed and kept in
the build store; the installed b019 was first shown to be today's source (a rebuild gave the same hash).

## What was found

The game asks "is there a pad?" (XInputGetCapabilities) before every read, for four slots, on every update, so a pad may
appear at any time `[inferred-static 2026-12-23]`. The old belief that it looks once is wrong. The full reading, with the
table of what each pad button does: `dev-archive/recon/2026-12-23-pad-reader/`.

0ut-0f-f0cus has answered that question in every build since the evening of 2026-12-05 (its log line went from 3 hooks to
4) `[measured from the log]`, which probably also explains the title saying PRESS START BUTTON with no pad plugged in
`[hypothesis]`.

## What was built

1. **PRO-005, the Quest controllers as an Xbox pad** (The Darkness's b009 map, Tefa 2026-12-05).
   `headpose_xr_buttons.c` reads every button, trigger, grip and stick through OpenXR (five controller families);
   `xr_pad_map.c` turns them into a pad; `xr_pad.c` lays that over whatever pad the engine reads, through the engine's own
   two imports.

   | Quest | Does |
   | --- | --- |
   | A / B / X / Y | jump / attack / grab / special |
   | left / right trigger | target / sprint |
   | left / right grip | power menu / disguises |
   | left stick | walk, where the head looks |
   | right stick | turn; up and down is not passed on, except while a grip or the left trigger is held |
   | stick clicks | as on the pad (right = default camera) |
   | menu tapped / held 0.6 s | web of intrigue / pause |
   | left thumb on its rest + right stick | the D-pad (the last four powers) |

   Outside play (title, menus) the sticks pass as they are. Controllers not read for a quarter of a second = everything
   let go, so nothing can stay pressed.
2. **PRO-011, the view no longer swings with the fight.** `view_yaw.c` keeps the view's heading still when the game turns
   its own camera and lets only the right stick turn it. First person only, and only once a pad has been used that run
   (we do not see mouse turns). A jump of over 30 degrees or 8 m in one frame is taken as a cut. The walking direction,
   the lean and the hands use the same held heading.
3. **PRO-012, the headset may come late.** "No headset" used to end it for the whole run (seen again in the log of
   2026-12-21: XrResult -35). It now asks again every 3 seconds.

Settings in `prototype_vr.ini` `[vr]`: `Pad`, `HeadWalk`, `StickPitch`, `RestDpad`, `HoldView`. Live through the connector:
`pad`, `pad.on`, `pad.headwalk`, `pad.pitch`, `pad.restdpad`, `xr.holdview`, and the command `quest <ms> <buttons> ...`, which
presses pretend Quest buttons with no headset.

## How it was checked `[verified-numerically 2026-12-23]`

`test/run_tests.sh`, 16 tests, all pass, about 10 s; each planted mistake fails as it must:
- the map and the real hooks, called through a by-number import like the engine's (56 checks);
- the bindings against a strict stand-in runtime that refuses any path not in the OpenXR specification (25);
- the held view through the shipped levelling code: look, lean and walk at 4 headings, 3 tilts, 3 head turns (1,297);
- the whole chain: the shipped headset thread against a stand-in runtime that says "no headset" twice, then connects;
  Quest A and the stick arrive in what the import returns, and are let go when the headset goes (8).

The finished DLL also loads and forwards correctly in `test/wrap_selftest.c`.

## Not established

- That the game takes the pad: `pad` must show reads above 0 in the game. If it shows questions asked but 0 reads, the
  reading above is wrong, not a setting.
- That Virtual Desktop answers "yes" later in the same run (the rule allows it; its own behaviour was not read)
  `[hypothesis]`.
- That LT is targeting `[hypothesis]`: no key shares its action number.
- **The pause menu**: "in play" means the scene camera ran in the last quarter of a second. If the paused world is still
  drawn, the menu counts as play: the left stick is then turned by the head and the right stick's up / down is dropped
  `[hypothesis]`. Facing forward or using the D-pad avoids it; the cure would be a real "menu open" sign from the game.
- That 30 degrees / 8 m separates cuts from swings: chosen, not measured. If the view turns with an attack, read
  "view held ... deg" in `pad` during it: 0 means the swing was taken as a cut.
- The 150 ms after the stick is let go still counts as the player turning; a swing starting inside it goes through.

## The next run, one sitting, no headset needed at first

1. `quest 300 1 0 0 0 0 0 0 0 0` at the title, then in play: Alex jumps, and `pad` shows reads going up.
2. `quest 800 2 ...` in first person with the pretend headset on: Alex attacks and the view stays put; `set xr.holdview 0`
   and again: the view swings.
3. Start with the headset (or the simulator) off, connect it after the save has loaded: the picture comes up by itself.
