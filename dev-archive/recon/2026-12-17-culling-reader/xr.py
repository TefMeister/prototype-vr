"""Call/jmp xrefs + raw pointer refs: python xr.py <va>..."""
import sys; sys.path.insert(0,'.')
from pe import Img
import numpy as np
img=Img(); t0,t1=img.sec_text; b=np.frombuffer(bytes(img.mem[t0-img.base:t1-img.base]),dtype=np.uint8)
n=len(b)
r=b[1:n-3].astype(np.int64)|(b[2:n-2].astype(np.int64)<<8)|(b[3:n-1].astype(np.int64)<<16)|(b[4:n].astype(np.int64)<<24)
r=np.where(r>=2**31,r-2**32,r); idx=np.arange(n-4); tgt5=t0+idx+5+r; op=b[:n-4]
for T in [int(x,16) for x in sys.argv[1:]]:
    a=[hex(t0+i) for i in np.nonzero((tgt5==T)&((op==0xE8)|(op==0xE9)))[0]]
    raw=[hex(x) for x in img.xrefs_imm(T)]
    print(hex(T),'n_rel=%d'%len(a),a[:60],'abs:',raw[:20])
