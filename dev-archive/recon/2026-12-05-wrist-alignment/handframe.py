"""handframe.py <rest.bin> : Alex's hand in each Wrist joint's own axes - finger and thumb directions, palm normal."""
import struct, sys
import numpy as np
b = open(sys.argv[1], 'rb').read()
n = struct.unpack_from('<I', b, 0)[0]
par, Lm = [], []
for i in range(n):
    o = 4 + i * 68
    par.append(struct.unpack_from('<I', b, o)[0])
    Lm.append(np.array(struct.unpack_from('<16f', b, o + 4)).reshape(4, 4))
A = [None] * n
for i in range(n):
    A[i] = Lm[i] if (i == 0 or par[i] >= n or par[i] == i) else Lm[i] @ A[par[i]]
np.set_printoptions(precision=3, suppress=True)
for side, wr, base in (('L', 19, 20), ('R', 47, 48)):
    W = A[wr]
    Winv = np.linalg.inv(W)
    print(side, 'wrist', wr, 'model rows\n', W)
    kids = [i for i in range(n) if par[i] == wr]
    print(' children', kids)
    for k in range(base, base + 15):
        p = np.append(A[k][3, :3], 1) @ Winv
        print('  joint %2d parent %2d  pos in wrist axes %s' % (k, par[k], p[:3]))
    # finger direction = mean of index/middle/ring/pinky bases (first 12 joints, every 3rd) ; thumb = base+12
    fb = [np.append(A[base + 3 * f][3, :3], 1) @ Winv for f in range(4)]
    fdir = np.mean([x[:3] for x in fb], axis=0); fdir /= np.linalg.norm(fdir)
    side_v = fb[0][:3] - fb[3][:3]; side_v -= fdir * side_v.dot(fdir); side_v /= np.linalg.norm(side_v)
    th = (np.append(A[base + 12][3, :3], 1) @ Winv)[:3]
    # fingertips (third joint of each finger) to see which way fingers curl = palm side
    tip = np.mean([(np.append(A[base + 3 * f + 2][3, :3], 1) @ Winv)[:3] for f in range(4)], axis=0)
    print(' finger dir', fdir, ' index-minus-pinky', side_v, ' thumb base', th, ' mean 3rd knuckle', tip)
