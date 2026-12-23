import pefile,struct,re
from capstone import *
pe=pefile.PE("D:/SteamLibrary/steamapps/common/Prototype/prototypeenginef.dll",fast_load=True)
img=pe.get_memory_mapped_image(); B=0x10000000
T0,T1=0x1000,0x1000+0xd8e364
text=img[T0:T1]
names={0x11332378:'XInputGetState(2)',0x1133237c:'XInputGetCapabilities(4)',0x11332380:'XInputSetState(3)'}
for a,n in names.items():
    for m in re.finditer(re.escape(struct.pack('<I',a)),text):
        va=B+T0+m.start(); print(n,'ref at',hex(va),text[m.start()-2:m.start()+4].hex())
