import sys,re; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
img=Img(); t0,t1=img.sec_text
for g in [int(x,16) for x in sys.argv[1:]]:
    found=[]
    for r in img.xrefs_imm(g,t0,t1):
        # look at instruction containing r
        for ins in img.dis(r-12, 8, False):
            if ins.address<=r<ins.address+ins.size and ins.mnemonic=='mov' and ins.op_str.startswith('ecx, 0x'):
                # previous few instrs
                prev=list(img.dis(r-20,10,False))
                for p in prev:
                    if p.address<ins.address and p.mnemonic=='push' and p.op_str.startswith('0x'):
                        v=int(p.op_str,16)
                        try:
                            s=img.cstr(v)
                            if s.isprintable() and len(s)>2: found.append(s)
                        except Exception: pass
    print(hex(g), sorted(set(found)))
