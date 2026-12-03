"""One linear sweep of .text: record direct call edges and virtual-call offsets.
Output: index.pkl = {'calls': {target: [sites]}, 'vcalls': {off: [sites]}}"""
import sys, pickle, re, capstone
sys.path.insert(0, '.')
from pe import Img
img = Img()
t0, t1 = img.sec_text
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.skipdata = True
calls, vcalls = {}, {}
rx_mem = re.compile(r'dword ptr \[(e[a-z]{2}) \+ (0x[0-9a-f]+)\]$')
recent = {}  # reg -> (off, addr)
code = bytes(img.mem[t0 - img.base:t1 - img.base])
n = 0
for addr, size, mn, ops in md.disasm_lite(code, t0):
    n += 1
    if mn == 'call':
        if ops.startswith('0x'):
            calls.setdefault(int(ops, 16), []).append(addr)
        else:
            m = rx_mem.search(ops)
            if m:
                vcalls.setdefault(int(m.group(2), 16), []).append(addr)
            elif ops in recent and addr - recent[ops][1] < 40:
                vcalls.setdefault(recent[ops][0], []).append(addr)
        recent.clear()
    elif mn == 'mov':
        parts = ops.split(', ', 1)
        if len(parts) == 2:
            m = rx_mem.search(parts[1])
            if m and not parts[0].startswith('dword'):
                recent[parts[0]] = (int(m.group(2), 16), addr)
            else:
                recent.pop(parts[0], None)
    elif mn in ('ret', 'jmp'):
        recent.clear()
pickle.dump({'calls': calls, 'vcalls': vcalls}, open('index.pkl', 'wb'))
print(n, 'insns', len(calls), 'call targets')
