"""Find indirect calls/jmps through [reg+OFF] in .text (byte-pattern scan, then verify by disasm)."""
import sys, struct
sys.path.insert(0, '.')
from pe import Img
img = Img()
t0, t1 = img.sec_text
off = int(sys.argv[1], 16)
b = bytes(img.mem)
hits = []
# FF /2 (call) or FF /4 (jmp), modrm mod=10 (disp32) or mod=01 (disp8)
for op in (2, 4):
    for rm in range(8):
        if rm == 4:
            continue
        if off < 0x80:
            pat = bytes([0xFF, 0x40 | (op << 3) | rm, off])
        else:
            pat = bytes([0xFF, 0x80 | (op << 3) | rm]) + struct.pack('<I', off)
        i = b.find(pat, t0 - img.base, t1 - img.base)
        while i != -1:
            hits.append(img.base + i)
            i = b.find(pat, i + 1, t1 - img.base)
for h in sorted(hits):
    ins = img.dis(h, 1)
    if ins and ins[0].address == h:
        print(f"{h:08x} {ins[0].mnemonic} {ins[0].op_str}")
