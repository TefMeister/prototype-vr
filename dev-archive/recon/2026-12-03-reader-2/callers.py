"""callers.py <va> ... : direct E8/E9 callers of each function, also through one level of jmp thunks."""
import sys, struct
sys.path.insert(0, '../2026-12-03-first-person-reader')
from pe import Img
img = Img()
tb = bytes(img.mem); t0, t1 = img.sec_text
def direct(target):
    out = []
    for i in range(t0 - img.base, t1 - img.base - 5):
        if tb[i] in (0xe8, 0xe9) and i + 5 + struct.unpack_from('<i', tb, i + 1)[0] == target - img.base:
            out.append((tb[i], i + img.base))
    return out
for a in sys.argv[1:]:
    t = int(a, 16)
    res = []
    for op, s in direct(t):
        if op == 0xe9 and s < 0x10100000:   # thunk
            res += [('via thunk %x' % s, hex(c)) for _, c in direct(s)]
        else:
            res.append(('call' if op == 0xe8 else 'jmp', hex(s)))
    print(a, res[:30])
