#!/bin/bash
# quit_game.sh -- leave Prototype from PLAY by its own menu with pretend Quest buttons (2026-12-24). "paused" as the first word: the pause
# menu is open already, with LOGS highlighted. Looks at nothing: made for save 01 (QUIT TO MAIN MENU / QUIT TO DESKTOP, no checkpoint row).
D="$(cd "$(dirname "$0")" && pwd)"; d="rest+rs:0,-1:0.08"
[ "$1" = paused ] || python "$D/pt.py" menu:0.9 wait:1.5 >/dev/null
python "$D/pt.py" $d wait:0.5 $d wait:0.5 $d wait:0.5 $d wait:0.6 a wait:1.5 $d wait:0.7 a wait:1.5 $d wait:0.6 a:0.1 >/dev/null 2>&1
for i in $(seq 1 25); do tasklist | grep -qi prototypef || { echo "game closed"; exit 0; }; sleep 1; done; echo "STILL RUNNING: look at it"; exit 1
