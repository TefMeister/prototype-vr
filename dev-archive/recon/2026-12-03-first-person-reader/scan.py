import sys,re; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
from collections import defaultdict
img=Img()
lo,hi=int(sys.argv[1],16),int(sys.argv[2],16)
pat=re.compile(sys.argv[3])
a=lo
hits=[]
for ins in img.dis(lo,(hi-lo),False):
    if ins.address>=hi: break
    if pat.search(ins.mnemonic+' '+ins.op_str): print(hex(ins.address),ins.mnemonic,ins.op_str)
