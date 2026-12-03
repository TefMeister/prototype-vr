"""skel.py <file.p3d> [skeleton-name-substring]
Titanium p3d skeletons: chunk 0x23000 (pstring name, ...), children 0x23001 joints
(pstring name, u32 parent index, 16 floats local rest matrix, row vectors: translation in row 3).
Prints each joint with its index, parent and model-space rest position (world = local x parentWorld)."""
import struct, sys
import numpy as np
from p3dwalk import walk

def pstr(b, o):
    n = b[o]
    return b[o + 1:o + 1 + n].split(b'\0')[0].decode('latin1'), o + 1 + n

b = open(sys.argv[1], 'rb').read()
want = sys.argv[2] if len(sys.argv) > 2 else ''
out = []
walk(b, 12, len(b), 0, out)
cur = None
for d, cid, o, hs, ts in out:
    if cid == 0x23000:
        name, _ = pstr(b, o + 12)
        cur = name if want in name else None
        if cur:
            print('SKELETON', name)
            joints = []
    elif cid == 0x23001 and cur:
        name, p = pstr(b, o + 12)
        parent, = struct.unpack_from('<I', b, p)
        m = np.array(struct.unpack_from('<16f', b, p + 4)).reshape(4, 4)
        w = m if not joints else m @ joints[parent][2]
        joints.append((name, parent, w))
        i = len(joints) - 1
        print('  %3d %-28s parent %3d  model-space pos (%.3f, %.3f, %.3f)' % (i, name, parent, *w[3, :3]))
