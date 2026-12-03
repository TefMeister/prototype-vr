import sys; from pe import Img
img=Img()
def th(a):
    for _ in range(5):
        i=img.dis(a,1,False)[0]
        if i.mnemonic=='jmp' and i.op_str.startswith('0x'): a=int(i.op_str,16)
        else: break
    return a
if __name__=='__main__':
    for x in sys.argv[1:]: print(x,'->',hex(th(int(x,16))))
