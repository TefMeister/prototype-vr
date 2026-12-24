"""lastinput.py [seconds] -- did a real key, click or mouse move reach this PC while watching? (2026-12-24)"""
import ctypes, sys, time
class L(ctypes.Structure): _fields_ = [("n", ctypes.c_uint), ("t", ctypes.c_uint)]
def last(): l = L(8, 0); ctypes.windll.user32.GetLastInputInfo(ctypes.byref(l)); return l.t
class P(ctypes.Structure): _fields_ = [("x", ctypes.c_long), ("y", ctypes.c_long)]
def mouse(): p = P(); ctypes.windll.user32.GetCursorPos(ctypes.byref(p)); return p.x, p.y
a, m, n, t = last(), mouse(), 0, time.time()
while time.time() - t < float(sys.argv[1] if len(sys.argv) > 1 else 5):
    b = last(); n += b != a; a = b; time.sleep(0.02)
print("inputs seen: %d, mouse moved: %s, last one %.0f s ago" % (n, mouse() != m, (ctypes.windll.kernel32.GetTickCount() - a) / 1000))
