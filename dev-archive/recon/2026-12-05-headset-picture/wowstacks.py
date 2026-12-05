"""Where is each thread of a 32-bit (WOW64) process? EIP plus return-address-looking values on its stack, by module.
usage: python wowstacks.py <pid> [words]"""
import ctypes, sys
from ctypes import wintypes as W
k = ctypes.WinDLL('kernel32', use_last_error=True)
ps = ctypes.WinDLL('psapi', use_last_error=True)
pid = int(sys.argv[1]); WORDS = int(sys.argv[2]) if len(sys.argv) > 2 else 400

PROCESS_ALL = 0x1F0FFF
hp = k.OpenProcess(PROCESS_ALL, False, pid)
assert hp, ctypes.get_last_error()

# modules (32-bit list)
mods = (ctypes.c_void_p * 1024)()
need = W.DWORD()
ps.EnumProcessModulesEx(hp, mods, ctypes.sizeof(mods), ctypes.byref(need), 0x01)
class MI(ctypes.Structure):
    _fields_ = [('base', ctypes.c_void_p), ('size', W.DWORD), ('entry', ctypes.c_void_p)]
table = []
for i in range(need.value // ctypes.sizeof(ctypes.c_void_p)):
    m = mods[i]
    if not m: continue
    name = ctypes.create_unicode_buffer(260)
    ps.GetModuleBaseNameW(hp, ctypes.c_void_p(m), name, 260)
    mi = MI(); ps.GetModuleInformation(hp, ctypes.c_void_p(m), ctypes.byref(mi), ctypes.sizeof(mi))
    table.append((m, m + mi.size, name.value))
def where(a):
    for lo, hi, n in table:
        if lo <= a < hi: return f'{n}@{lo:x}+{a-lo:x}'
    return None

class TE(ctypes.Structure):
    _fields_ = [('dwSize', W.DWORD), ('cntUsage', W.DWORD), ('th32ThreadID', W.DWORD), ('th32OwnerProcessID', W.DWORD),
                ('tpBasePri', W.LONG), ('tpDeltaPri', W.LONG), ('dwFlags', W.DWORD)]
class FSA(ctypes.Structure):
    _fields_ = [('a', W.DWORD * 7), ('RegisterArea', ctypes.c_ubyte * 80), ('b', W.DWORD)]
class WOW64_CONTEXT(ctypes.Structure):
    _fields_ = [('ContextFlags', W.DWORD), ('Dr', W.DWORD * 6), ('FloatSave', FSA),
                ('SegGs', W.DWORD), ('SegFs', W.DWORD), ('SegEs', W.DWORD), ('SegDs', W.DWORD),
                ('Edi', W.DWORD), ('Esi', W.DWORD), ('Ebx', W.DWORD), ('Edx', W.DWORD), ('Ecx', W.DWORD), ('Eax', W.DWORD),
                ('Ebp', W.DWORD), ('Eip', W.DWORD), ('SegCs', W.DWORD), ('EFlags', W.DWORD), ('Esp', W.DWORD), ('SegSs', W.DWORD),
                ('Ext', ctypes.c_ubyte * 512)]
snap = k.CreateToolhelp32Snapshot(0x4, 0)
te = TE(); te.dwSize = ctypes.sizeof(TE)
ok = k.Thread32First(snap, ctypes.byref(te))
tids = []
while ok:
    if te.th32OwnerProcessID == pid: tids.append(te.th32ThreadID)
    ok = k.Thread32Next(snap, ctypes.byref(te))
for tid in tids:
    ht = k.OpenThread(0x1FFFFF, False, tid)
    if not ht: continue
    k.SuspendThread(ht)
    ctx = WOW64_CONTEXT(); ctx.ContextFlags = 0x10001 | 0x10002   # CONTROL | INTEGER
    got = k.Wow64GetThreadContext(ht, ctypes.byref(ctx))
    buf = (W.DWORD * WORDS)(); rd = ctypes.c_size_t()
    if got: k.ReadProcessMemory(hp, ctypes.c_void_p(ctx.Esp), buf, ctypes.sizeof(buf), ctypes.byref(rd))
    k.ResumeThread(ht); k.CloseHandle(ht)
    if not got: continue
    frames = [where(ctx.Eip) or hex(ctx.Eip)]
    for v in buf[: rd.value // 4]:
        w = where(v)
        if w and not w.startswith(('ntdll.dll+', )) or (w and len(frames) < 3):
            if w != frames[-1]: frames.append(w)
        if len(frames) > 14: break
    print(f'tid {tid}: ' + ' <- '.join(frames))
