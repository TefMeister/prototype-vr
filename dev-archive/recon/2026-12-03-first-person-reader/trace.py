import sys,re; sys.path.insert(0,'../reader-2026-09-29')
from pe import Img
img=Img(); t0,t1=img.sec_text
names={}
def tname(g):
    if g in names: return names[g]
    r=None
    for x in img.xrefs_imm(g,t0,t1):
        for ins in img.dis(x-12,8,False):
            if ins.address<=x<ins.address+ins.size and ins.mnemonic=='mov' and ins.op_str.startswith('ecx, 0x'):
                for p in img.dis(x-20,10,False):
                    if p.address<ins.address and p.mnemonic=='push' and p.op_str.startswith('0x'):
                        try:
                            s=img.cstr(int(p.op_str,16))
                            if s.isprintable() and len(s)>2: r=s
                        except Exception: pass
    names[g]=r; return r
start=int(sys.argv[1],16); n=int(sys.argv[2])
for ins in img.dis(start,n,False):
    s=f"{ins.address:08x} {ins.mnemonic} {ins.op_str}"
    keep = ins.mnemonic in ('call','ret') or (ins.mnemonic=='push') or ('esp +' in ins.op_str and ins.mnemonic=='mov' and ('0x' in ins.op_str.split(',')[1] or 'b' in ins.op_str.split(',')[1][:3]))
    for m in re.findall(r'0x11[0-9a-f]{6}', ins.op_str):
        t=tname(int(m,16))
        if t: s+=f"   <{t}>"; keep=True
    if keep: print(s)
    if ins.mnemonic=='ret': break
