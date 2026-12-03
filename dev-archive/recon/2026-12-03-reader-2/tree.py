"""tree.py <p3d> <chunkid-hex> : print the subtree (ids, sizes, leading name pstring) of every top chunk with that id."""
import sys, struct
sys.path.insert(0, '../2026-12-03-first-person-reader')
from p3dwalk import walk
b = open(sys.argv[1], 'rb').read()
want = int(sys.argv[2], 16)
out = []; walk(b, 12, len(b), 0, out)
def nm(o):
    n = b[o+12]
    s = b[o+13:o+13+n].split(b'\0')[0]
    return s.decode('latin1') if s and all(32 <= c < 127 for c in s) else ''
show = False
for d, cid, o, hs, ts in out:
    if d == 0: show = (cid == want)
    if show:
        print('  ' * d + '%x hs=%d ts=%d %s  hdr=%s' % (cid, hs, ts, nm(o), b[o+12:o+min(hs, 12+48)].hex()))
