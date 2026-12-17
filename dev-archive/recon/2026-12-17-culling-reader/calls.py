"""calls.py fn [maxins]: list calls made by a function (until first ret beyond max) plus [reg+0x90..0xcc] reads."""
import sys,re; sys.path.insert(0,'.')
from pe import Img
img=Img(); va=int(sys.argv[1],16); n=int(sys.argv[2]) if len(sys.argv)>2 else 600
for i in img.dis(va,n,stop_ret=False):
    if i.mnemonic=='call' or re.search(r'\+ 0x(9[0-9a-f]|b[0-9a-f]|c[0-9a-c]|5[0-9a-f]|e8|ec)\]',i.op_str):
        print(f"{i.address:08x} {i.mnemonic} {i.op_str}")
    if i.mnemonic=='int3': break
