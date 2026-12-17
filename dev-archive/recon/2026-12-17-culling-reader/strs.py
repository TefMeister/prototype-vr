"""strs.py lo hi: printable strings referenced by imm32 operands in code range."""
import sys; sys.path.insert(0,'.')
from pe import Img
img=Img(); lo,hi=int(sys.argv[1],16),int(sys.argv[2],16)
o=lo-img.base
for ins in img.md.disasm(bytes(img.mem[o:hi-img.base]),lo):
    for tok in ins.op_str.replace('[',' ').replace(']',' ').replace(',',' ').split():
        if tok.startswith('0x') and len(tok)>=9:
            v=int(tok,16)
            if img.valid(v):
                try:
                    s=img.cstr(v)
                    if len(s)>=4 and all(32<=ord(c)<127 for c in s): print(hex(ins.address),repr(s[:70]))
                except Exception: pass
