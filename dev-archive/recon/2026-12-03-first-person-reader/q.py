"""ad-hoc query runner: python q.py <cmd> args
cmds: vt <va> [n]          vtable entries
      dis <va> [n]         disasm to ret
      str <regex>          strings matching (ascii) + code xrefs (push/mov imm)
      xr <va>              raw imm occurrences in .text/.rdata/.data
      d3dcall <off>        call [reg+off] sites in .text
"""
import sys, re, struct
sys.path.insert(0, '.')
from pe import Img
img = Img()
t0, t1 = img.sec_text

def fmt(ins):
    return f"{ins.address:08x}  {ins.mnemonic:6} {ins.op_str}"

def vt(va, n=40):
    for i in range(n):
        f = img.u32(va + 4 * i)
        if not (t0 <= f < t1):
            break
        print(f"[{i:3}] +{4*i:#05x} {f:08x}")

def dis(va, n=200, stop=True):
    for ins in img.dis(va, n, stop):
        s = fmt(ins)
        # annotate imm pointers to strings
        for m in re.findall(r'0x1[0-9a-f]{7}', ins.op_str):
            v = int(m, 16)
            if img.sec_rdata[0] <= v < img.sec_data[1]:
                try:
                    st = img.cstr(v)
                    if 3 < len(st) < 120 and st.isprintable():
                        s += f"   ; '{st}'"
                except Exception:
                    pass
                if v in img.imports:
                    s += f"   ; {img.imports[v]}"
        print(s)

def strs(rx):
    b = bytes(img.mem)
    r = re.compile(rx.encode())
    for m in re.finditer(rb'[\x20-\x7e]{4,}', b):
        if r.search(m.group()):
            va = img.base + m.start()
            refs = img.xrefs_imm(va, t0, t1)
            print(f"{va:08x} {m.group().decode()!r} refs={[hex(x) for x in refs[:8]]}")

def xr(va):
    for nm in ('text', 'rdata', 'data'):
        s = getattr(img, 'sec_' + nm)
        print(nm, [hex(x) for x in img.xrefs_imm(va, *s)[:40]])

if __name__ == '__main__':
    c = sys.argv[1]
    a = [int(x, 16) if x.startswith('0x') else x for x in sys.argv[2:]]
    if c == 'vt': vt(*a[:1], *(int(x) for x in sys.argv[3:4]))
    elif c == 'dis': dis(a[0], int(sys.argv[3]) if len(sys.argv) > 3 else 200, len(sys.argv) < 5)
    elif c == 'str': strs(sys.argv[2])
    elif c == 'xr': xr(a[0])
