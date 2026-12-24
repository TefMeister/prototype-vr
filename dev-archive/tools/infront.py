"""infront.py [set] -- is Prototype's window in front? "set" puts it there without a key or a mouse move (2026-12-24)."""
import ctypes, os, sys, time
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
    me = ctypes.windll.kernel32.GetCurrentThreadId()
    for i in range(6):                                       # refused now and then: ask again
        if who(u.GetForegroundWindow()) == pid: break
        o = u.GetWindowThreadProcessId(u.GetForegroundWindow(), None)
        u.AttachThreadInput(me, o, True); u.BringWindowToTop(h); u.SetForegroundWindow(h); u.AttachThreadInput(me, o, False)
        time.sleep(0.5)
f = u.GetForegroundWindow(); c = ctypes.create_unicode_buffer(80); u.GetClassNameW(f, c, 80)
print("game in front:", who(f) == pid, "| minimised:", bool(u.IsIconic(h)), "| in front now: a", c.value or "nothing", "window")
sys.exit(who(f) != pid)
