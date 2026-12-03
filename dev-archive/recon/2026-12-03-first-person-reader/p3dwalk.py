"""p3dwalk.py <file.p3d> [ids|skel]
Pure3D chunk walker. Chunk: u32 id, u32 header size (incl. 12), u32 total size. Prints chunk tree (ids)
or skeletons with joint names, parents and rest translations (skel)."""
import struct, sys
from collections import Counter

def pstr(b, o):
    n = b[o]
    return b[o + 1:o + 1 + n].split(b'\0')[0].decode('latin1'), o + 1 + n

def walk(b, o, end, depth, out):
    while o + 12 <= end:
        cid, hs, ts = struct.unpack_from('<3I', b, o)
        if ts < 12 or o + ts > end or hs > ts:
            break
        out.append((depth, cid, o, hs, ts))
        if hs < ts:
            walk(b, o + hs, o + ts, depth + 1, out)
        o += ts

def main():
    b = open(sys.argv[1], 'rb').read()
    mode = sys.argv[2] if len(sys.argv) > 2 else 'ids'
    out = []
    walk(b, 12, len(b), 0, out)
    if mode == 'ids':
        c = Counter((d, hex(cid)) for d, cid, *_ in out)
        for k, v in sorted(c.items()):
            print(k, v)
        return
    if mode == 'skel':
        for d, cid, o, hs, ts in out:
            if cid == 0x4500:  # skeleton
                p = o + 12
                ver = struct.unpack_from('<I', b, p)[0]
                name, p2 = pstr(b, p)
                print('SKELETON', repr(name), 'at', hex(o), 'hs', hs, 'ts', ts)
            if cid == 0x4501:  # joint
                p = o + 12
                name, p = pstr(b, p)
                parent, = struct.unpack_from('<I', b, p)
                # dof, free, primary, secondary, twist -> 5 ints, then 16 floats
                m = struct.unpack_from('<16f', b, p + 4 + 20)
                print('  joint', repr(name), 'parent', parent, 't=(%.3f %.3f %.3f)' % m[12:15])

if __name__ == '__main__':
    main()
