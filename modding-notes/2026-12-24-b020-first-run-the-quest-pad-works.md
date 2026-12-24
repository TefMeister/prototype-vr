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

## 5. b021, the same evening, real headset: the pause menu fixed, the hands not `[verified-live 2026-12-24, n=1]`

- **Pause menu: fixed.** View held 86 degrees off: down, down, then right and left (nothing moves), up: each did what it says; the log
  says "menu, paused or loading" there.
- **The hands: my idea is DISPROVED.** Between the scene camera and his skins Alex does not move at all: 0.000 m in 1,336 + 1,369 +
  836 + 1,488 skins, sprinting and walking. `hands.steady` therefore changes nothing. (Films and loads do show a difference, up to 15 m.)
- Running at a wall takes Alex UP it (17 m in 2.4 s): no crash, the arms are still bent to the controllers.
- **This run's pictures of the hands say NOTHING: the eye sat 1.22 m too high the whole time (section 6).** What was first written here
  (the hands leave the picture on a wall; no Alex to be seen from 1.6 m behind) is withdrawn. The two numbers above, the pause menu and
  `hands.lag`, do not depend on the eye's height.

(What was measured next, and the answer: section 8.)

## 6. The eye 1.22 m too high in 1 of 2 runs: the start was a made-up place (fixed in b022)

b021's log: "start position 0.000 -1.225 0.000 m", one frame later the head is at 0, and the offset stays +1.224 m to the end. Virtual
Desktop's first frame came with a place it called VALID but that was not the headset's (straight ahead, 1.225 m under it). The fix of
2026-12-05 waits for a valid place, so it does not help. b020's run was right (-0.001 m). This is Tefa's "the body is so low" again.
b022: a jump of over half a metre between two frames, faster than 5 m/s, is not a head: the start is taken again (place and heading in
the first ten seconds, later the place only). The chain test's stand-in headset now does the same trick; without the fix it fails.

Seen in the game: the made-up place came in 4 of the 5 runs of this day; b022, b023 and b024 each caught it 13 ms later, offset 0.000
after `[verified-live 2026-12-24, n=3]`.

## 7. Every quit ends in a crash inside Virtual Desktop's part `[measured 2026-12-24, n=5]`

(5 of 5 quits after the headset picture was on; the one quit from the main menu, before any headset session, left no dump.)

After the game's own quit: 0xC0000409 in `VirtualDesktop.LibOVRRT32_1.dll+0x1eabc` (its abort), called while Windows unloads the DLLs
(`dev-archive/tools/dumpwhere.py` reads the dump). Saves the same. The simulator's crash box after a quit is the same kind of thing: we
never end the headset session. The one crash "after 6.5 minutes" of 2026-12-05 has the same code and module; maybe it was a quit too
`[hypothesis]`. To do: end the session and the instance when the game shuts its picture down, before Windows unloads us.

## 8. The hands: two causes, both fixed (b023, b024) `[verified-live 2026-12-24, real headset, robot hands]`

**Cause 1, the eye was one picture ahead of his body.** `steps.py` (b022, walking 5.2 m/s, 140 pictures a second): the game moves Alex in
steps of about 12 cm, every second or third picture, and its own camera follows one picture LATER. Our eye went with him at once; his
drawn body did not. So in one picture of three the hands were a whole step nearer to the eye and the near plane cut them. `hands.lag`
could not see it: the transform is the same all through one picture, it is the DRAWN body that is one picture old. b023: the eye and the
goals take his place of one picture ago (`fp.delay`, 0 = as before). Walking, both hands whole: 6 of 6 pictures with it, 3 of 6 without.

**Cause 2, the arm too short.** The eye sits still above his hips, but the animation swings his shoulders: 0.4 m back in the fighting
stance, 0.5 to 0.6 m down when he climbs. The hand then stopped up to 0.64 m short of the controller, so nearer to the eye: cut or gone,
also while standing still. b024: the shoulder slides towards the controller by what is missing, the arm keeps its length
(`hands.slide`, at most 0.8 m; `hands.reach` tells how often and how far).

| b024, pictures with both hands whole | slide on | slide off |
| --- | --- | --- |
| standing | 3 of 3 | 0 of 3 (right hand cut) |
| sprinting, climbing over a car included | 12 of 12 | 7 of 12 (cut, or his jacket in front) |

Pictures: `dev-archive/recon/2026-12-24-b023` and `-b024`. Still to see: the open sleeve end (you look into the cuff: the near plane cuts
the forearm away), and his jacket, which came in front of the eye in some pictures with a fix off and in 1 of 12 of b023's sprint.

## 9. Behind another window the game throws the pad away `[verified-live 2026-12-24, n=2]`

`behind.py`, b023: my own small window in front, pretend A: he rises 0.00 m, twice; the game in front: 6.37 and 6.22 m. The game keeps
asking for the pad all the while (32,375 reads and counting), so it drops the answer itself. This also sent `to_play.sh` into the title's trailer twice
that evening; it now puts the game in front first (`infront.py set`). In the headset it means: a pop-up on the PC takes the controls away.

## Not established
- Why the game drops the pad behind a window: which check, where (PRO-007).
- The hands on a wall, gliding, in the big jump: no good pictures yet (PRO-002).
- A turned head (walking, and the pause menu): the real headset lay still. Offline checks only.
- The headset connected late (PRO-012): Virtual Desktop was up from the start in every run.
- Power, disguise and web menus: greyed out in this save.
- Anything a person would judge: comfort, reach, which buttons feel right.
