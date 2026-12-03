"""Dump D3D9 shader constant tables (CTAB) found in any file: python ctab.py <file> [--decompress-rz]
Prints, per shader blob: shader type/version + each constant name -> register set, index, count."""
import sys, struct, collections

RS = {0: 'b', 1: 'i', 2: 'c', 3: 's'}

def cstr(d, o):
    e = d.index(b'\0', o)
    return d[o:e].decode('latin1')

def dump(d, label='', quiet=False):
    out = []
    i = d.find(b'CTAB')
    while i != -1:
        t = i + 4
        try:
            size, creator, version, n, cinfo, flags, target = struct.unpack_from('<7I', d, t)
            ver = hex(version)
            consts = []
            for k in range(n):
                name, rset, ridx, rcnt, _res, tinfo, dval = struct.unpack_from('<IHHHHII', d, t + cinfo + 20 * k)
                consts.append((cstr(d, t + name), RS.get(rset, rset), ridx, rcnt))
            tgt = cstr(d, t + target)
            out.append((i, tgt, consts))
        except Exception as e:
            pass
        i = d.find(b'CTAB', i + 4)
    return out

if __name__ == '__main__':
    d = open(sys.argv[1], 'rb').read()
    res = dump(d)
    agg = collections.Counter()
    for off, tgt, consts in res:
        print(f"@{off:#x} {tgt}: " + ', '.join(f"{n}={s}{r}+{c}" for n, s, r, c in consts))
        for n, s, r, c in consts:
            agg[(tgt[:2], n, f"{s}{r}+{c}")] += 1
    print('\n== aggregate (shader kind, name, reg) : count')
    for k, v in sorted(agg.items(), key=lambda kv: -kv[1])[:80]:
        print(v, k)
