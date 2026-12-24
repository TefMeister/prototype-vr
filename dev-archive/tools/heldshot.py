"""heldshot.py NAME STEP [seconds before the picture] -- hold a pretend Quest step and take the picture WHILE it is held (pt.py's words)."""
import io, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
from PIL import Image
pid = next(p for p, exe in games() if "prototype" in exe.lower())
name, step = sys.argv[1:3]; when = float(sys.argv[3]) if len(sys.argv) > 3 else 0.7
with Bridge(pid) as b:
    s, line = quest(step); b.call(line); time.sleep(when)
    Image.open(io.BytesIO(b.shot_png(0.5))).convert("RGB").save(name + ".jpg", quality=80); time.sleep(max(0, s - when) + 0.4)
