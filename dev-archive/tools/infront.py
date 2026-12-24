"""infront.py [set] -- is Prototype's window in front? "set" puts it there without a key or a mouse move (2026-12-24)."""
import ctypes, os, sys
from ctypes import wintypes as w
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt import games
u = ctypes.windll.user32
pid = next(p for p, exe in games() if "prototype" in exe.lower()); found = []
def who(h):
    p = w.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p)); return p.value
@ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
def each(h, _):
    if who(h) == pid and u.IsWindowVisible(h): found.append(h)
    return True
u.EnumWindows(each, 0); h = found[0]
if "set" in sys.argv:
    me = ctypes.windll.kernel32.GetCurrentThreadId(); o = u.GetWindowThreadProcessId(u.GetForegroundWindow(), None)
    u.AttachThreadInput(me, o, True); u.BringWindowToTop(h); u.SetForegroundWindow(h); u.AttachThreadInput(me, o, False)
print("game in front:", who(u.GetForegroundWindow()) == pid, "| minimised:", bool(u.IsIconic(h)))
