"""pt.py -- drive Prototype with PRETEND QUEST CONTROLLERS through the mod's connector, and read what it says (2026-12-24, b020).

    python pt.py a wait:2 shot:title get:pad,head            steps in a row, one line printed for each
Steps:  a b x y menu lclick rclick rest      a press of 0.2 s   (menu:0.8 = held 0.8 s; the held menu button is the pause)
        lt rt lg rg                          a trigger or grip, 0.2 s (rt:2 = held 2 s)
        ls:X,Y[:SECONDS]  rs:X,Y[:SECONDS]   a stick (-1..1, up = +1), default 0.2 s (a menu row = 0.08); join with + to hold things together: rt+ls:0,1:3
        wait:S   shot:NAME (NAME.jpg into OUT, or the folder of out:DIR)   get:a,b,c   set:name=value   head:Y,P,X,Y,Z   head:off
        call:<any connector command>
        start      at the title: hold menu (= Start) until the title is gone, up to 6 times (it hears nothing while another window is in front: infront.py set)
Works with the game behind other windows; never touches the real mouse or keyboard. Needs the game running with the mod."""
import io, os, sys, time
sys.stdout.reconfigure(errors="replace")   # the game's title carries a letter this console cannot print
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
from bridge_client import Bridge, games

BITS = {"a": 1, "b": 2, "x": 4, "y": 8, "menu": 0x10, "lclick": 0x20, "rclick": 0x40, "rest": 0x80}
AXES = {"lt": 0, "rt": 1, "lg": 2, "rg": 3}


def quest(step):
    """'rt+ls:0,1:3' -> (ms, the connector's line)"""
    bits, ax, secs = 0, [0.0] * 8, None
    for part in step.split("+"):
        p = part.split(":")
        if p[0] in BITS: bits |= BITS[p[0]]; t = p[1:]
        elif p[0] in AXES: ax[AXES[p[0]]] = 1.0; t = p[1:]
        elif p[0] in ("ls", "rs"):
            x, y = (float(v) for v in p[1].split(",")); k = 4 if p[0] == "ls" else 6
            ax[k], ax[k + 1] = x, y; t = p[2:]
        else: raise SystemExit("unknown step: " + step)
        if t: secs = max(secs or 0, float(t[0]))
    secs = secs or 0.2
    return secs, "quest %d %x %s" % (secs * 1000, bits, " ".join("%g" % a for a in ax))


def main(steps):
    pid = next((p for p, exe in games() if "prototype" in exe.lower()), None)
    if pid is None: raise SystemExit("Prototype with the mod is not running")
    out = os.environ.get("OUT", ".")
    with Bridge(pid) as b:
        for s in steps:
            k, _, v = s.partition(":")
            stamp = time.strftime("%H:%M:%S")
            if k == "wait": time.sleep(float(v)); continue
            if k == "out": out = v; continue
            if k == "shot":
                from PIL import Image
                im = Image.open(io.BytesIO(b.shot_png(0.5))).convert("RGB"); f = os.path.join(out, v + ".jpg"); im.save(f, quality=80)
                px = list(im.resize((32, 18)).convert("L").tobytes()); print(stamp, "picture", v, im.size, "brightness %.0f" % (sum(px) / len(px))); continue
            if k == "start":
                from PIL import Image
                for i in range(6):
                    im = Image.open(io.BytesIO(b.shot_png(0.5))).convert("L"); logo = im.crop((170, 150, 470, 210)); white = sum(v > 190 for v in logo.tobytes())
                    print(stamp, "title" if white > 1500 else "title gone", white)
                    if white <= 1500 and i: break
                    b.call(quest("menu:0.9")[1]); time.sleep(3.0)
                continue
            if k == "get": [print(stamp, n, "=", x) for n, x in b.get(*v.split(",")).items()]; continue
            if k == "set": n, x = v.split("=", 1); print(stamp, "set", n, b.set(n, x)); continue
            if k == "head": line = "head " + v.replace(",", " ")
            elif k == "call": line = v
            else: secs, line = quest(s)
            r = b.call(line); r = getattr(r, "text", r)
            print(stamp, s, "->", str(r)[:200])
            if line.startswith("quest"): time.sleep(secs + 0.15)


if __name__ == "__main__":
    if len(sys.argv) < 2: print(__doc__)
    else: main(sys.argv[1:])
