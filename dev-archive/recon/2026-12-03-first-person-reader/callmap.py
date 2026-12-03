import sys; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
import numpy as np
img=Img(); t0,t1=img.sec_text
b=np.frombuffer(bytes(img.mem[t0-img.base:t1-img.base]),dtype=np.uint8); n=len(b)
r=b[1:n-3].astype(np.int64)|(b[2:n-2].astype(np.int64)<<8)|(b[3:n-1].astype(np.int64)<<16)|(b[4:n].astype(np.int64)<<24)
r=np.where(r>=2**31,r-2**32,r); idx=np.arange(n-4); tgt=t0+idx+5+r
m=(b[:n-4]==0xE8)
lo,hi=int(sys.argv[1],16),int(sys.argv[2],16)
clo,chi=int(sys.argv[3],16),int(sys.argv[4],16)
sel=m&(tgt>=lo)&(tgt<hi)&((t0+idx)>=clo)&((t0+idx)<chi)
from collections import defaultdict
d=defaultdict(list)
for i in np.nonzero(sel)[0]: d[int(tgt[i])].append(hex(t0+int(i)))
for k in sorted(d): print(hex(k),len(d[k]),d[k][:6])
