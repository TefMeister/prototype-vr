"""dump_rest.py <alex.p3d> <out.bin> : alex_reg_body_skeleton as u32 n, then n x (u32 parent, 16 f32 local)."""
import struct, sys
sys.path.insert(0, '../2026-12-03-first-person-reader')
from p3dwalk import walk
b = open(sys.argv[1], 'rb').read(); out = []; walk(b, 12, len(b), 0, out)
cur = None; J = []
for d, cid, o, hs, ts in out:
    if cid == 0x23000:
        n = b[o + 12]; cur = b[o + 13:o + 13 + n].split(b'\0')[0].decode()
    elif cid == 0x23001 and cur == 'alex_reg_body_skeleton':
        n = b[o + 12]; p = o + 13 + n
        J.append(b[p:p + 4 + 64])
open(sys.argv[2], 'wb').write(struct.pack('<I', len(J)) + b''.join(J))
print(len(J))
