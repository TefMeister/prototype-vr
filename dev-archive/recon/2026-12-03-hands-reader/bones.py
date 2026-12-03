"""bones.py <alex.p3d> : per skeleton, arm-chain indices, rest model-space positions, bone lengths (metres),
and the rest local rotation of each arm joint. Uses the first reader's p3dwalk.py."""
import struct, sys
import numpy as np
sys.path.insert(0, '../2026-12-03-first-person-reader')
from p3dwalk import walk

def pstr(b, o):
    n = b[o]
    return b[o + 1:o + 1 + n].split(b'\0')[0].decode('latin1'), o + 1 + n

b = open(sys.argv[1], 'rb').read()
out = []
walk(b, 12, len(b), 0, out)
skels = []
for d, cid, o, hs, ts in out:
    if cid == 0x23000:
        skels.append([pstr(b, o + 12)[0], []])
    elif cid == 0x23001 and skels:
        name, p = pstr(b, o + 12)
        parent, = struct.unpack_from('<I', b, p)
        m = np.array(struct.unpack_from('<16f', b, p + 4)).reshape(4, 4)
        J = skels[-1][1]
        w = m if not J else m @ J[parent][2]
        J.append((name, parent, w, m))
CH = ['Clavicle', 'Shoulder', 'Elbow', 'Forarm', 'Wrist']
for sname, J in skels:
    idx = {n: i for i, (n, *_ ) in enumerate(J)}
    print('SKELETON %s (%d joints)' % (sname, len(J)))
    for side in 'LR':
        names = ['%s_%s' % (c, side) for c in CH]
        if not all(n in idx for n in names):
            print('  side', side, 'missing'); continue
        P = [J[idx[n]][2][3, :3] for n in names]
        s = '  %s: ' % side + ', '.join('%s=%d' % (n, idx[n]) for n in names)
        print(s)
        print('     clav->shoulder %.4f  upper arm (shoulder->elbow) %.4f  elbow->forarm %.4f  forarm->wrist %.4f  forearm (elbow->wrist) %.4f  shoulder->wrist straight-line %.4f' % (
            np.linalg.norm(P[1]-P[0]), np.linalg.norm(P[2]-P[1]), np.linalg.norm(P[3]-P[2]), np.linalg.norm(P[4]-P[3]),
            np.linalg.norm(P[4]-P[2]), np.linalg.norm(P[4]-P[1])))
        for n in names[1:]:
            i = idx[n]; m = J[i][3]
            print('     %-11s parent %-11s local T (%.4f %.4f %.4f)  local rot rows %s' % (n, J[J[i][1]][0], *m[3, :3],
                  np.array2string(m[:3, :3], precision=3, suppress_small=True).replace('\n', '')))
        kids = [J[k][0] + '=%d' % k for k in range(len(J)) if J[k][1] == idx['Wrist_' + side]]
        print('     children of Wrist_%s: %s' % (side, ' '.join(kids)))

print('\nMODEL-SPACE REST FRAMES (alex_reg_body_skeleton; rows = joint x, y, z axes in model space; row 3 = position)')
for sname, J in skels:
    if sname != 'alex_reg_body_skeleton': continue
    idx = {n: i for i, (n, *_ ) in enumerate(J)}
    for n in ['Shoulder_L', 'Elbow_L', 'Wrist_L', 'Shoulder_R', 'Elbow_R', 'Wrist_R']:
        w = J[idx[n]][2]
        print('  %-10s' % n, np.array2string(w, precision=3, suppress_small=True).replace('\n', ''))
