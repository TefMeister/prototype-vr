"""steps.py [step] [seconds] -- does Alex move every picture, or in steps? (2026-12-24, PRO-019) Polls his place, the camera's and the
picture count as fast as the connector answers while a pretend Quest step is held; prints, per picture, how far each moved."""
import math, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
step = sys.argv[1] if len(sys.argv) > 1 else "ls:0,1"; secs = float(sys.argv[2]) if len(sys.argv) > 2 else 1.5
pid = next(p for p, exe in games() if "prototype" in exe.lower())
def v3(t): return [float(x) for x in re.search(r"pos (\S+) (\S+) (\S+)", t).groups()]
with Bridge(pid) as b:
    s, line = quest(step + ":%g" % secs); b.call(line); t0 = time.perf_counter(); rows = []
    while time.perf_counter() - t0 < secs:
        g = b.get("xr.copies", "alex", "camera"); rows.append((time.perf_counter() - t0, int(g["xr.copies"]), v3(g["alex"]), v3(g["camera"])))
per = {}
for t, n, a, c in rows: per.setdefault(n, []).append((t, a, c))
print("%d answers, %d pictures seen, in-picture changes of Alex: %d" % (len(rows), len(per), sum(any(math.dist(x[1], y[1]) > 1e-4 for x, y in zip(v, v[1:])) for v in per.values())))
ks = sorted(per); out = []
for k, l in zip(ks, ks[1:]):
    (t0_, a0, c0), (t1, a1, c1) = per[k][-1], per[l][-1]; out.append((l - k, (t1 - t0_) * 1000, math.dist(a0, a1), math.dist(c0, c1)))
mid = out[len(out) // 3: len(out) // 3 + 36]
print("pictures  ms   Alex cm  camera cm"); [print("  +%d   %5.1f   %6.1f   %6.1f" % (n, ms, a * 100, c * 100)) for n, ms, a, c in mid]
ones = [o for o in out if o[0] == 1]; still = sum(o[2] < 0.001 for o in ones)
print("single pictures: %d, Alex still in %d, camera still in %d" % (len(ones), still, sum(o[3] < 0.001 for o in ones)))
