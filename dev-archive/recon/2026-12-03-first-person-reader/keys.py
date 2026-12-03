"""map attribute-key globals -> names: pattern push 0/1; push str; mov ecx, key; call 0x1002355b"""
import re,struct,json; from pe import Img
img=Img(); b=bytes(img.mem)
keys={}
for m in re.finditer(rb'\x6a[\x00\x01]\x68(....)\xb9(....)\xe8', b, re.S):
    s,k=struct.unpack('<II',m.group(1)+m.group(2))
    try: nm=img.cstr(s)
    except Exception: continue
    if not nm.isprintable() or len(nm)<2: continue
    keys[hex(k)]=nm
json.dump(keys,open('keys.json','w'),indent=0)
print(len(keys))
