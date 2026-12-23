import pefile,struct,re
from capstone import *
pe=pefile.PE("D:/SteamLibrary/steamapps/common/Prototype/prototypeenginef.dll",fast_load=True)
img=bytes(pe.get_memory_mapped_image()); B=0x10000000; N=0x1000+0xd8e364
def rel(t):
    out=[]
    for op in (b'\xe8',b'\xe9'):
        i=0x1000
        while True:
            i=img.find(op,i,N)
            if i<0: break
            if i+5+struct.unpack_from('<i',img,i+1)[0]+B==t: out.append((op.hex(),hex(B+i)))
            i+=1
    # jcc rel32
    for m in re.finditer(rb'\x0f[\x80-\x8f]',img[0x1000:N]):
        i=0x1000+m.start()
        if i+6<=N and i+6+struct.unpack_from('<i',img,i+2)[0]+B==t: out.append(('jcc',hex(B+i)))
    return out
for t in (0x10a9acec,0x10a9acf2,0x10a9ace6):
    print(hex(t),rel(t),[hex(B+m.start()) for m in re.finditer(re.escape(struct.pack('<I',t)),img)])
for s in (b'IG_',b'VID_',b'XInput',b'xinput',b'DirectInput',b'GamepadManager',b'Gamepad'):
    print(s,[(hex(B+m.start()),img[max(0,m.start()-8):m.start()+40]) for m in list(re.finditer(re.escape(s),img))[:6]])
