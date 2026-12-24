"""holdview.py [seconds] [step ...] -- PRO-011: does the view stay put while Alex fights? (2026-12-24)
Presses the given pretend Quest steps (pt.py's words; default: b, attack) again and again for the seconds, reads the game camera's
heading, the held angle and Alex every ~40 ms, and prints how far each turned. Twice: xr.holdview 1, then 0; leaves it on 1.
The view's heading = the game camera's heading as the mod hands it on. A turn in one reading over 30 degrees is a cut, counted apart."""
import math, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest

def yaw(text):
    m = re.search(r"fwd (\S+) (\S+) (\S+)", text or ""); return math.degrees(math.atan2(float(m[1]), float(m[3]))) if m else None
def turn(a, b): return (b - a + 180) % 360 - 180

def one(b, secs, steps):
    rows, t0, nxt, i = [], time.time(), 0.3, 0
    while time.time() - t0 < secs:
        t = time.time() - t0
        if t >= nxt: s, line = quest(steps[i % len(steps)]); b.call(line); i += 1; nxt = t + s + 0.35
        v = b.get("camera", "pad", "alex"); held = re.search(r"view held (\S+) deg", v.get("pad", ""))
        rows.append((t, yaw(v.get("camera")), float(held[1]) if held else 0.0, yaw(v.get("alex"))))
        time.sleep(0.02)
    out = {}
    for name, k in (("game camera heading", 1), ("held angle", 2), ("Alex's own heading", 3)):
        vals = [r[k] for r in rows if r[k] is not None]; d = [turn(p, q) for p, q in zip(vals, vals[1:])]
        run, lo, hi = 0.0, 0.0, 0.0
        for x in d:
            if abs(x) > 30: continue
            run += x; lo, hi = min(lo, run), max(hi, run)
        out[name] = (hi - lo, sum(abs(x) > 30 for x in d), max([abs(x) for x in d if abs(x) <= 30] or [0]))
    sums = []                                  # what the eyes get = the game's heading with the held angle taken out (either sign: the smaller)
    for sign in (1, -1):
        v0, lo, hi, run, prev = None, 0.0, 0.0, 0.0, None
        for r in rows:
            if r[1] is None: continue
            now = r[1] + sign * r[2]
            if prev is not None: run += turn(prev, now); lo, hi = min(lo, run), max(hi, run)
            prev = now
        sums.append(hi - lo)
    out["THE VIEW (eyes)"] = (min(sums), 0, 0)
    print("  %d readings, %d presses" % (len(rows), i))
    for n, (r, cuts, step) in out.items(): print("  %-22s range %6.1f deg, biggest step %5.1f, cuts %d" % (n, r, step, cuts))

if __name__ == "__main__":
    secs = float(sys.argv[1]) if len(sys.argv) > 1 else 6; steps = sys.argv[2:] or ["b:0.12"]
    pid = next(p for p, exe in games() if "prototype" in exe.lower())
    with Bridge(pid) as b:
        for on in (1, 0):
            b.set("xr.holdview", on); time.sleep(0.4); print("xr.holdview", on); one(b, secs, steps)
        b.set("xr.holdview", 1)
