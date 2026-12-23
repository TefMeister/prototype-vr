import pefile,struct
pe=pefile.PE("D:/SteamLibrary/steamapps/common/Prototype/prototypeenginef.dll",fast_load=True)
img=bytes(pe.get_memory_mapped_image()); B=0x10000000
u=lambda a:struct.unpack_from('<I',img,a-B)[0]
def cs(a):
    if not (B<a<B+len(img)): return None
    e=img.find(b'\0',a-B); s=img[a-B:e]
    return s.decode('latin1') if len(s)<60 else None
print('controller type table @0x110bd170')
for k in range(6):
    row=[u(0x110bd17c+28*k+4*j-12) for j in range(7)]
    print(k,[hex(x) for x in row],[cs(x) for x in row])
base=0x10e47048
print(img[base-B-0x400:base-B+0x500].replace(b'\0\0',b'').decode('latin1')[:1800])
