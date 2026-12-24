# 2026-12-24: b020's first run, on the real headset: the Quest pad works, the view holds; two faults, b021

*Build PC, game driven by Claude, nobody in the headset. Quest 3 awake on the desk through Virtual Desktop (its 32-bit
runtime), VR Bench's robot hands for the controllers' places, the buttons through the connector's `quest` command. Save 01, Day 18's
street, EASY, first person. Pictures, logs: `dev-archive/recon/2026-12-24-b020-first-run/`. New tools: `dev-archive/tools/pt.py` (a
whole session with pretend Quest buttons, no real mouse or keyboard), `holdview.py`, `headwalk.py`, `armsrun.py`, `pausestick.py`,
`pausesign.py`, `heldshot.py`.*

## 1. The Quest controllers are the game's pad (PRO-005) `[verified-live 2026-12-24, n=1]`

- The engine's reading was right: at the title it had asked for a pad 84 times and READ it 84 times (0 before b020). The game says it
  itself: "The default input device has been set to Xbox 360 Controller", and its hints now show pad buttons.
- From the title to the street and back to the desktop with Quest buttons only: menu held = Start, A = confirm, X = back, the stick
  moves the rows (0.08 s = one row; 0.2 s = two), menu held = pause, Quit to desktop.
- In play: A jumps (Alex 7 m up), B attacks, X grabs, Y special, left trigger opens the target picker (ring and arrow), right trigger
  + stick sprints (8.7 m/s against 5.4), grips = LB / RB, menu tap = Back, thumb rest + right stick = D-pad (moves the menu rows too).
  Power, disguise and web menus did not open: greyed out in the pause menu in this early save, so not judged.
- The left stick walks where the VIEW looks: 5 of 8 walks within 8 degrees, one of them with the view held 47 degrees off the game
  camera (by the game camera it would have been 88 off). The other three (16, 37, 43 degrees off) were short walks beside cars
  (0.8-2.3 m): something in his way, by the pictures `[inferred]`.
- A turned HEAD was not tested: the real headset lay still, and the connector's `head` command loses to it.

## 2. The view no longer swings with the fight (PRO-011) `[verified-live 2026-12-24, n=1]`

Seven seconds of running sideways and hitting: with `xr.holdview 1` the game's camera swung 87 degrees and the view 0.1; with 0 the
view swung the whole 102. No cuts taken for swings.

## 3. Fault: the stick was turned in the PAUSE MENU too (fixed in b021)

The scene camera keeps running while paused, so "in play" stayed true and the held view (and the head) turned the stick: held 84
degrees off, right moved the highlight UP and left moved it DOWN. "Down" still went down only on the last sliver of the push (the
game needs very little), which is why the first look seemed fine; past 90 degrees up and down would swap.
The sign: paused, NOBODY is skinned (0 in 2 s against 1,060 of Alex's alone in play). b021: in play = the camera runs AND a body was
skinned in the last 250 ms.

## 4. Fault: running, the hands do not stay with the eye (PRO-002)

Both arms are bent to the controllers at every skin, also sprinting (1,268 of 1,268), and the goals stand still within 1 cm; but in
the pictures the hands jump nearer and farther, are gone for a frame, or are cut by the near plane, all through a sprint and at the
start of a walk; at a steady walk they are still (`52-rt-ls-0-1.jpg`, `52-ls-0-1.jpg`). Once a coat flap covered the view.
Idea `[hypothesis]`: the eye is placed from Alex's transform when the scene camera runs, he is drawn from the one he has when his skins
are made. b021 measures it (`hands.lag`) and moves the goals along (`hands.steady`, live switch).

