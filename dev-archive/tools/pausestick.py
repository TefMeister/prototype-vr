"""pausestick.py [min held] -- does the held view turn the stick in the PAUSE MENU? (2026-12-24, b020)
Runs sideways until the view is held at least that many degrees off the game camera, pauses (Quest menu held), pushes each stick
direction once and saves a picture after each; leaves the pause with X. Read the pictures: which way did the highlight go?"""
import io, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
from PIL import Image
want = float(sys.argv[1]) if len(sys.argv) > 1 else 80
pid = next(p for p, exe in games() if "prototype" in exe.lower())
def do(b, step, rest=0.7): s, line = quest(step); b.call(line); time.sleep(s + rest)
def held(b): return float(re.search(r"held (\S+) deg", b.get("pad")["pad"])[1])
with Bridge(pid) as b:
    for i in range(12):
        if abs(held(b)) >= want: break
        do(b, "ls:1,0:1.0", 0.2)
    print("held", held(b)); do(b, "menu:0.9", 1.5); print("held while paused", held(b))
    im = []
    for name, step in (("start", None), ("down", "ls:0,-1:0.08"), ("down", "ls:0,-1:0.08"), ("right", "ls:1,0:0.08"), ("left", "ls:-1,0:0.08"), ("up", "ls:0,1:0.08")):
        if step: do(b, step)
        p = Image.open(io.BytesIO(b.shot_png(0.5))).convert("RGB").crop((30, 20, 135, 240)); im.append(p); print(name, "held", held(b))
    do(b, "x", 0.8)
c = Image.new("RGB", (110 * len(im), 220))
for i, p in enumerate(im): c.paste(p, (110 * i, 0))
c = c.resize((c.width * 2, c.height * 2)); c.save("41-pause-stick.jpg"); print(c.size)
