import sys,re; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
img=Img(); t0,t1=img.sec_text
def near_str(site):
    out=[]
    for ins in img.dis(site-24, 14, False):
        for m in re.findall(r'0x1[0-9a-f]{7}', ins.op_str):
            v=int(m,16)
            if img.sec_rdata[0]<=v<img.sec_rdata[1]:
                try:
                    s=img.cstr(v)
                    if 2<len(s)<80 and s.isprintable(): out.append(s)
                except Exception: pass
    return out
for g in [int(x,16) for x in sys.argv[1:]]:
    refs=img.xrefs_imm(g,t0,t1)
    res=set()
    for r in refs[:60]:
        for s in near_str(r): res.add(s)
    print(hex(g), len(refs), sorted(res)[:8])
