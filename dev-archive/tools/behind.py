"""behind.py -- does a Quest press reach the game while another window is in front? (F-279, 2026-12-24) Opens a small window of its own,
puts it in front, presses the pretend A (jump) and watches Alex's height; the window closes itself. Run it in PLAY, not paused."""
import ctypes, os, re, sys, time, tkinter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import Bridge, games, quest
u = ctypes.windll.user32
def front():
    p = ctypes.c_ulong(); u.GetWindowThreadProcessId(u.GetForegroundWindow(), ctypes.byref(p)); return p.value
pid = next(p for p, exe in games() if "prototype" in exe.lower())
r = tkinter.Tk(); r.title("behind.py test"); r.geometry("320x120+40+40"); r.attributes("-topmost", True); r.update(); r.focus_force(); r.update()
# Windows lets only the program in front hand the front over: join its input queue for a moment (no key or mouse is sent)
me = ctypes.windll.kernel32.GetCurrentThreadId(); other = u.GetWindowThreadProcessId(u.GetForegroundWindow(), None)
u.AttachThreadInput(me, other, True); h = u.GetParent(r.winfo_id()) or r.winfo_id(); u.BringWindowToTop(h); u.SetForegroundWindow(h); u.AttachThreadInput(me, other, False)
r.update(); time.sleep(0.6); r.update()
f = front(); print("in front:", "the game" if f == pid else "my test window" if f == os.getpid() else "another program")
if f == pid: r.destroy(); sys.exit("no test: the game stayed in front")
with Bridge(pid) as b:
    def y(): return float(re.search(r"pos \S+ (\S+)", b.get("alex")["alex"]).group(1))
    y0 = y(); time.sleep(0.5); idle = abs(y() - y0); b.call(quest("a:0.25")[1]); top = y0; t = time.time()
    while time.time() - t < 2.0: top = max(top, y()); r.update(); time.sleep(0.02)
    print("before the press he moved %.2f m up or down; after it he rose %.2f m; still in front: %s" % (idle, top - y0, "game" if front() == pid else "not the game"))
r.destroy()
