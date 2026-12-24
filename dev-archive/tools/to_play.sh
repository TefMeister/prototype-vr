#!/bin/bash
# to_play.sh -- start Prototype and load save 01 with pretend Quest buttons only (2026-12-24): no real mouse or keyboard. The
# game throws presses away while another window is in front (F-279), so its window is put in front first. "title" as the first word: the
# game is running already, at the title or in its trailer. Pictures of each stage go to the current folder (p1..p4); about 100 s. The robot's hands and VR Bench are apart.
D="$(cd "$(dirname "$0")" && pwd)"; P() { python "$D/pt.py" "$@"; }
if [ "$1" != title ]; then
tasklist | grep -qi prototypef && { echo "already running"; exit 1; }
# one game at a time on this PC: no start without the slot (2026-12-24: a refused lock was run past, over another window's game)
C="$HOME/github-backups/_lanes-next-wt/plugins/lanes/tools/clash.py"
[ -f "$C" ] && { python "$C" take live prototype-vr || { echo "NOT STARTED: the game slot is taken"; exit 1; }; }
cmd //c start "" "steam://rungameid/10150"
for i in $(seq 1 40); do P get:pad >/dev/null 2>&1 && break; sleep 1; done
for i in $(seq 1 30); do P get:pad 2>/dev/null | grep -qE "read [1-9][0-9]{3,} times" && break; sleep 1; done   # past the logos
sleep 22
fi
python "$D/infront.py" set; P shot:p1 start wait:1 a wait:3 a wait:4 shot:p2 ls:0,-1:0.08 wait:0.8 a wait:2.5 ls:0,1:0.08 wait:0.8 shot:p3 a wait:1.5 a wait:14 a wait:6 a wait:3 a wait:6 shot:p4 get:alex,fp.on
