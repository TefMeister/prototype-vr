"""headwalk.py [n] [turn seconds] -- PRO-005 / PRO-011: does the left stick walk where the VIEW looks? (2026-12-24)
n times: the right stick turns the view, then the left stick forward for 0.8 s; prints the direction Alex went against the view's
heading (the game camera's heading with the mod's held angle taken out). Pass: within 25 degrees where nothing is in his way
(a short way gone = a wall or a car). With a REAL headset the connector's `head` command does nothing (the headset wins): turn the head
in the simulator, or use this."""
import math, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
def vec(t, w): m = re.search(w + r" (\S+) (\S+) (\S+)", t or ""); return [float(x) for x in m.groups()] if m else None
def deg(x, z): return math.degrees(math.atan2(x, z))
def wrap(a): return (a + 180) % 360 - 180
n = int(sys.argv[1]) if len(sys.argv) > 1 else 6; tsec = float(sys.argv[2]) if len(sys.argv) > 2 else 0.5
pid = next(p for p, exe in games() if "prototype" in exe.lower())
with Bridge(pid) as b:
    for i in range(n):
        for step, rest in (("rs:1,0:%g" % tsec, 0.5),):
            s, line = quest(step); b.call(line); time.sleep(s + rest)
        v = b.get("alex", "camera", "pad"); p0 = vec(v["alex"], "pos"); c = vec(v["camera"], "fwd"); held = float(re.search(r"held (\S+) deg", v["pad"])[1])
        game = deg(c[0], c[2]); s, line = quest("ls:0,1:0.8"); b.call(line); time.sleep(0.75)
        p1 = vec(b.get("alex")["alex"], "pos"); time.sleep(0.5)
        dx, dz = p1[0] - p0[0], p1[2] - p0[2]; far = math.hypot(dx, dz); went = deg(dx, dz)
        print("%d: went %.1f m toward %6.1f | view + held %6.1f (off %6.1f) | view - held %6.1f (off %6.1f) | game camera %6.1f, held %6.1f" % (
            i, far, went, wrap(game + held), wrap(went - game - held), wrap(game - held), wrap(went - game + held), game, held))
