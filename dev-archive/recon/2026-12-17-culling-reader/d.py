"""Disassemble: python d.py <va> [n]   (read-only, static)"""
import sys; sys.path.insert(0,'.')
from pe import Img
img=Img()
va=int(sys.argv[1],16); n=int(sys.argv[2]) if len(sys.argv)>2 else 120
stop = len(sys.argv)<=3
for i in img.dis(va,n,stop_ret=stop):
    print(f"{i.address:08x}  {i.bytes.hex():<16} {i.mnemonic} {i.op_str}")
