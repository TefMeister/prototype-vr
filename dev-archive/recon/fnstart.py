import sys; sys.path.insert(0,'.')
from pe import Img
img=Img()
def fnstart(a):
    # walk back to int3/nop padding boundary
    o=a-img.base
    while o>0:
        if img.mem[o-1]==0xcc and img.mem[o-2]==0xcc: return img.base+o
        o-=1
    return None
