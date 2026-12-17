"""who.py <va>...: enclosing function start, its vtable slots (RTTI name), its callers; depth 2."""
import sys; sys.path.insert(0,'.')
from pe import Img
import numpy as np
img=Img(); t0,t1=img.sec_text
b=np.frombuffer(bytes(img.mem[t0-img.base:t1-img.base]),dtype=np.uint8); n=len(b)
r=b[1:n-3].astype(np.int64)|(b[2:n-2].astype(np.int64)<<8)|(b[3:n-1].astype(np.int64)<<16)|(b[4:n].astype(np.int64)<<24)
r=np.where(r>=2**31,r-2**32,r); idx=np.arange(n-4); tgt=t0+idx+5+r; op=b[:n-4]
callm=(op==0xE8)|(op==0xE9)
rd=getattr(img,'sec_rdata',None)
def fstart(va):
    # scan back for CC/90 padding run before a non-pad byte, max 0x4000
    o=va-img.base; m=img.mem
    while o>0:
        if m[o-1]==0xCC and m[o-2]==0xCC: return img.base+o
        if m[o-1]==0xC3 and m[o-2] in (0xCC,) : return img.base+o
        o-=1
def rtti(vt):
    try:
        col=img.u32(vt-4); td=img.u32(col+12); return img.cstr(td+8)
    except Exception: return '?'
def vtstart(p):
    v=p
    while True:
        prev=img.u32(v-4)
        if not (t0<=prev<t1): return v
        v-=4
def vslots(f):
    out=[]
    if rd:
        for p in img.xrefs_imm(f,*rd):
            s=vtstart(p); out.append(f"{hex(s)}[{(p-s)//4}] {rtti(s)}")
    return out
def callers(f):
    return [t0+int(i) for i in np.nonzero(callm&(tgt==f))[0]]
def show(va,depth,ind=''):
    f=fstart(va)
    print(f"{ind}{hex(va)} in fn {hex(f)} vt:{vslots(f)} callers:{len(callers(f))}")
    if depth>0:
        for c in callers(f)[:8]: show(c,depth-1,ind+'  ')
def main():
  d=int(sys.argv[1]) if sys.argv[1].isdigit() else 2
  for a in sys.argv[1:]:
    if a.isdigit(): continue
    show(int(a,16),d)
if __name__=='__main__': main()
