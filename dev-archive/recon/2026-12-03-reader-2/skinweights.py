"""skinweights.py <alex.p3d> : for every Alex skin (chunk 0x10001), decode vertex positions, blend indices (through the
skin's matrix palette 0x1000d) and weights, then report which joints each skin's vertices hang on, and how many vertices
are moved ONLY by Neck/Head and the Head's children. Two vertex formats exist in this file:
  new: 0x10020 prim group with 0x10014 declarations + 0x10012 vertex streams (stream 2 stride 56: pos f3 @0, normal f3
       @12, tangent f4 @24, weights f3 @40 (4th = 1 - sum), u8x4 palette indices @52)  [decoded here; layout inferred]
  old: 0x10005 positions, 0x1000b u8x4 palette indices, 0x1000c 3 weights, 0x1000d palette."""
import struct, sys
from collections import Counter, defaultdict
sys.path.insert(0, '../2026-12-03-first-person-reader')
from p3dwalk import walk

b = open(sys.argv[1], 'rb').read()
out = []; walk(b, 12, len(b), 0, out)

def pstr(o):
    n = b[o]; return b[o + 1:o + 1 + n].split(b'\0')[0].decode('latin1')

# skeleton names for alex_reg_body
names = {}
cur = None; J = []
for d, cid, o, hs, ts in out:
    if cid == 0x23000:
        cur = pstr(o + 12); names[cur] = []
    elif cid == 0x23001 and cur:
        nm = pstr(o + 12); p = o + 13 + b[o + 12]
        names[cur].append((nm, struct.unpack_from('<I', b, p)[0]))

skins = []
for i, (d, cid, o, hs, ts) in enumerate(out):
    if d == 0 and cid == 0x10001:
        nm = pstr(o + 12)
        p = o + 13 + b[o + 12] + 4
        sk = pstr(p)
        kids = []
        for d2, c2, o2, h2, t2 in out[i + 1:]:
            if d2 == 0: break
            kids.append((d2, c2, o2, h2, t2))
        skins.append((nm, sk, kids))

HEADSET = {'Neck', 'Head', 'Jaw', 'Brow', 'EyeLid', 'Eye_R', 'Eye_L'}
HEADONLY = {'Head', 'Jaw', 'Brow', 'EyeLid', 'Eye_R', 'Eye_L'}
for nm, sk, kids in skins:
    if not nm.lower().startswith('alex'): continue
    jn = [n for n, _ in names.get(sk, [])]
    verts = []   # (pos, [(joint, w)])
    groups = []
    g = None
    for d2, c2, o2, h2, t2 in kids:
        if c2 == 0x10020:
            g = {'pal': None, 'streams': {}, 'old': {}}; groups.append(g)
        elif g is None: continue
        elif c2 == 0x1000d:
            n = struct.unpack_from('<I', b, o2 + 12)[0]; g['pal'] = struct.unpack_from('<%dI' % n, b, o2 + 16)
        elif c2 == 0x10012:
            ver, sid, size = struct.unpack_from('<HHII', b, o2 + 12)[0:1] + struct.unpack_from('<II', b, o2 + 16)
            g['streams'][sid] = b[o2 + 24:o2 + 24 + size]
        elif c2 in (0x10005, 0x1000b, 0x1000c):
            g['old'][c2] = (o2, h2)
    for g in groups:
        pal = g['pal']
        if 2 in g['streams']:
            s = g['streams'][2]; n = len(s) // 56
            for v in range(n):
                pos = struct.unpack_from('<3f', s, 56 * v)
                w = list(struct.unpack_from('<3f', s, 56 * v + 40)); w.append(1 - sum(w))
                ix = s[56 * v + 52:56 * v + 56]
                verts.append((pos, [(jn[pal[ix[k]]], w[k]) for k in range(4) if w[k] > 1e-4]))
        elif g['old']:
            o5, _ = g['old'][0x10005]; ob, _ = g['old'][0x1000b]; oc, _ = g['old'][0x1000c]
            n = struct.unpack_from('<I', b, o5 + 12)[0]
            for v in range(n):
                pos = struct.unpack_from('<3f', b, o5 + 16 + 12 * v)
                ix = b[ob + 16 + 4 * v: ob + 20 + 4 * v][::-1]  # old format: bytes stored high-to-low (checked: gives a left-right symmetric vest)
                w = list(struct.unpack_from('<3f', b, oc + 16 + 12 * v)); w.append(1 - sum(w))
                verts.append((pos, [(jn[pal[ix[k]]], w[k]) for k in range(4) if w[k] > 1e-4]))
    dom = Counter(max(jw, key=lambda t: t[1])[0] for _, jw in verts)
    anyh = [v for v in verts if any(j in HEADSET for j, _ in v[1])]
    onlyh = [v for v in verts if all(j in HEADSET for j, _ in v[1])]
    onlyhead = [v for v in verts if all(j in HEADONLY for j, _ in v[1])]
    ys = [p[1] for p, _ in verts]
    print('== %s  (skeleton %s) %d verts, y %.3f..%.3f, palette %s' % (nm, sk, len(verts), min(ys), max(ys),
          [jn[i] for g in groups for i in (g['pal'] or [])]))
    print('   dominant joint counts:', dict(dom.most_common(12)))
    print('   verts touching Neck/Head/children: %d; moved ONLY by them: %d; ONLY by Head+children: %d' % (len(anyh), len(onlyh), len(onlyhead)))
    if anyh:
        ya = [p[1] for p, _ in anyh]; print('   head-touching y range %.3f..%.3f' % (min(ya), max(ya)))
        mixed = Counter(j for _, jw in anyh for j, _ in jw if j not in HEADSET)
        print('   other joints mixed into head-touching verts:', dict(mixed))
    # vertices above the neck joint (y > 1.60) not touching head joints
    hi = [v for v in verts if v[0][1] > 1.60 and not any(j in HEADSET for j, _ in v[1])]
    print('   verts above y 1.60 NOT on Neck/Head: %d %s' % (len(hi), dict(Counter(max(jw, key=lambda t: t[1])[0] for _, jw in hi))))
