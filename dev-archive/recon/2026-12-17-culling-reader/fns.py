"""fns.py lo hi: list function starts (after CC padding) in range with call-xref counts and first 8 bytes."""
import sys; sys.path.insert(0,'.')
from who import img, callers, vslots
lo,hi=int(sys.argv[1],16),int(sys.argv[2],16)
m=img.mem; o=lo-img.base
prev_pad=False
starts=[]
for a in range(lo,hi):
    x=m[a-img.base]
    if x!=0xCC and m[a-img.base-1]==0xCC and m[a-img.base-2]==0xCC: starts.append(a)
for s in starts:
    print(hex(s), len(callers(s)), bytes(m[s-img.base:s-img.base+8]).hex(' '), vslots(s)[:2])
