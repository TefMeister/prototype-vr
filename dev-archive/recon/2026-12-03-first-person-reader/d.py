"""d.py <va> [n] : linear disasm until n insns or int3 pad after ret; resolves call thunks, marks string imms"""
import sys,re; from pe import Img
img=Img()
from th import th
def run(va,n=400):
    o=[]; last=None
    for ins in img.dis(va,n,False):
        if ins.mnemonic=='int3' and last in ('ret',): break
        s=f"{ins.address:08x}  {ins.mnemonic:6} {ins.op_str}"
        if ins.mnemonic in ('call','jmp') and ins.op_str.startswith('0x'):
            t=th(int(ins.op_str,16))
            if t!=int(ins.op_str,16): s+=f"   -> {t:08x}"
        for m in re.findall(r'0x1[0-9a-f]{7}', ins.op_str):
            v=int(m,16)
            if img.sec_rdata[0]<=v<img.sec_rdata[1]:
                try:
                    st=img.cstr(v)
                    if 3<len(st)<100 and st.isprintable(): s+=f"  ; '{st}'"
                except Exception: pass
        o.append(s); last=ins.mnemonic
    return o
if __name__=='__main__':
    print('\n'.join(run(int(sys.argv[1],16), int(sys.argv[2]) if len(sys.argv)>2 else 400)))
