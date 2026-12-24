"""armsrun.py [step] [seconds] [name] -- PRO-002: do the arms stay on the controllers while Alex moves? (2026-12-24)
Holds a pretend Quest step (default rt+ls:0,1 = sprint forward) and takes a picture every ~0.35 s; prints Alex's speed, whether both arms
were bent every time his skin was made, and how far each wrist goal wandered in his model space. Writes arms-<name or step>.jpg, a sheet of up
to 12 pictures, and prints hands.lag (b021: how far Alex moved between the camera and his skins)."""
import io, math, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
from PIL import Image
step = sys.argv[1] if len(sys.argv) > 1 else "rt+ls:0,1"; secs = float(sys.argv[2]) if len(sys.argv) > 2 else 2.0
name = sys.argv[3] if len(sys.argv) > 3 else re.sub(r"[^a-z0-9]+", "-", step)
pid = next(p for p, exe in games() if "prototype" in exe.lower())
def read(b):
    v = b.get("alex", "hands"); p = [float(x) for x in re.search(r"pos (\S+) (\S+) (\S+)", v["alex"]).groups()]; h = v["hands"]
    n = lambda q: int(re.search(q, h)[1]); g = [[float(x) for x in re.search(s + r" (?:tracked|-) (\S+) (\S+) (\S+)", h).groups()] for s in ("L", "R")]
    return time.time(), p, n(r"skins seen (\d+)"), n(r"arms bent (\d+)"), g, h.count("tracked")
with Bridge(pid) as b:
    b.get("hands.reach"); b.get("hands.lag"); s, line = quest(step + ":%g" % secs); rows = [read(b)]; b.call(line); ims = []; t0 = time.time()
    while time.time() - t0 < secs:
        rows.append(read(b)); ims.append(Image.open(io.BytesIO(b.shot_png(0.5))).convert("RGB")); time.sleep(0.2)
    rows.append(read(b)); lag = b.get("hands.lag").get("hands.lag", "not in this build"); reach = b.get("hands.reach").get("hands.reach", "not in this build"); head = b.get("head")["head"]
far = sum(math.dist(a[1], c[1]) for a, c in zip(rows, rows[1:])); up = max(r[1][1] for r in rows) - min(r[1][1] for r in rows)
print("%s: %.1f m in %.1f s (%.1f m/s), height range %.1f m | skins +%d, arms bent +%d | tracked hands %s" % (step, far, rows[-1][0] - rows[0][0],
      far / (rows[-1][0] - rows[0][0]), up, rows[-1][2] - rows[0][2], rows[-1][3] - rows[0][3], sorted({r[5] for r in rows})))
for i, s in enumerate("LR"):
    print("  %s goal wandered %s m (side, up, ahead)" % (s, ["%.2f" % (max(r[4][i][k] for r in rows) - min(r[4][i][k] for r in rows)) for k in range(3)]))
print("  hands.lag", lag); print("  hands.reach", reach); print("  head", head); ims = ims[:12]; c = Image.new("RGB", (1920, 360 * ((len(ims) + 2) // 3)))
for i, p in enumerate(ims): c.paste(p, (640 * (i % 3), 360 * (i // 3)))
c.save("arms-%s.jpg" % name, quality=80)
