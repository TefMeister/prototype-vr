import sys; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
img=Img(); t0,t1=img.sec_text
def rtti(vt):
    col=img.u32(vt-4)
    try:
        td=img.u32(col+12); return img.cstr(td+8)
    except Exception as e: return '?'
def vtstart(p):
    v=p
    while True:
        prev=img.u32(v-4)
        if not (t0<=prev<t1): return v
        v-=4
for f in [int(x,16) for x in sys.argv[1:]]:
    for p in img.xrefs_imm(f, *img.sec_rdata):
        s=vtstart(p); print(hex(f),'in vtable',hex(s),'slot',(p-s)//4, rtti(s))
