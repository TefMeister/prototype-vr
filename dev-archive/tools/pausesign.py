"""pausesign.py -- which of the mod's own counters stand still in the pause menu? (2026-12-24) Two seconds in play, two paused, two in play."""
import os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
pid = next(p for p, exe in games() if "prototype" in exe.lower())
def snap(b):
    h, d, c = (b.get(n)[n] for n in ("hands", "head", "camera"))
    pic = b.get("xr.copies", "pad"); g = lambda p, t: int(re.search(p, t)[1])
    return {"Alex skins": g(r"skins seen (\d+)", h), "skin calls": g(r"skin calls (\d+)", h), "head writes": g(r"(\d+) writes", d),
            "pictures": int(pic["xr.copies"]), "pad reads": g(r"read (\d+) times", pic["pad"])}, c
def two(b, name):
    a, c0 = snap(b); time.sleep(2); z, c1 = snap(b)
    print("%-8s" % name, "  ".join("%s +%d" % (k, z[k] - a[k]) for k in a), "| camera", "still" if c0 == c1 else "moves")
with Bridge(pid) as b:
    two(b, "play"); s, l = quest("menu:0.9"); b.call(l); time.sleep(2.2); two(b, "PAUSED"); s, l = quest("x"); b.call(l); time.sleep(1.2); two(b, "play")
