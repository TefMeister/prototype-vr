import sys,re,json; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
img=Img(); res,tds=img.rtti()
rx=re.compile(sys.argv[1])
for k,vs in res.items():
    if rx.search(k): print(k,[(hex(v),o) for v,o in vs])
