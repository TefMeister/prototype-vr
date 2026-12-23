# 2026-12-23: how Prototype reads a gamepad (static, no launch)

All addresses are VAs in `prototypeenginef.dll` (base 0x10000000). Everything here is `[inferred-static 2026-12-23]`
unless a line says otherwise. Scripts: `xi.py` (who uses the three XInput import slots), `xc.py` (callers of the jump
stubs), `xd.py` (every other reference), `xt.py` (the controller-type and input-name tables). They need `pefile` and
`capstone`; run them from `../2026-12-17-culling-reader/`, whose `d.py` and `who.py` they lean on. The path of the DLL
is at the top of each.

## The imports

`xinput1_3.dll`, by NUMBER: 2 = XInputGetState, 3 = XInputSetState, 4 = XInputGetCapabilities.

| Slot | Jump stub | What |
| --- | --- | --- |
| 0x11332378 | 0x10a9acea | GetState |
| 0x1133237c | 0x10a9acf0 | GetCapabilities |
| 0x11332380 | 0x10a9ace4 | SetState (rumble) |

⚠️ `xi.py` prints the address of the operand, two bytes past each stub's start; searching for callers of THAT finds none.

## The reading loop: `core::ControllerSystemXInput`

- Update **0x10649ec0** (each frame through 0x10643a20 -> 0x10649f50; its argument is the focus flag, system +0x100 /
  +0x101) loops over four slots 0x38 bytes apart and calls **0x10649d90** for each.
- 0x10649d90 asks **XInputGetCapabilities(user, 0) first, every time**, and calls XInputGetState only when that
  succeeded. Newly there -> connect 0x10649ba0 (looks its button table up by SubType: 1 = gamepad, anything else falls
  back to type 0); newly gone -> disconnect 0x10649d70.
- So **a pad may appear or vanish at any time**. The older line "Prototype looks for a pad once and never again" is
  wrong `[disproved 2026-12-23, by reading]`: the 0 pad reads of 2026-12-03 came from the unanswered first question.

## What each pad button does

The pad table (0x110bcfc0, 20 inputs) and the action table (from 0x111d1e94) give a pad input and a keyboard key the
same action number `[measured from file]`; the keys' meanings are the game's own bindings page (dossier section 10).

| Pad | Key | In the game |
| --- | --- | --- |
| A | Space | jump |
| X | left mouse | attack / throw |
| B | E | grab |
| Y | right mouse | special attack |
| LB | R | power menu |
| RB | F | disguise powers |
| RT | Shift | sprint |
| LT | (action 8, no key shown) | targeting `[hypothesis]`; the Tab key is another action (0xd) |
| right stick click | X | default camera |
| Start / Back | Esc / ` | pause / web of intrigue |
| D-pad left, right / up, down | the pairs 4, 2 / 1, 3 | the last four powers |
