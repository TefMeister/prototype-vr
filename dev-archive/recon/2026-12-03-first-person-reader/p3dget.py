"""p3dget.py <archive.rcf> <name-substring> <outdir>
Find entries whose name contains the substring; map name->entry by trying crc32 variants, else by offset order; write decompressed."""
import rcf, struct, zlib, sys, binascii, os

f, ents, names = rcf.load(sys.argv[1])
BS = chr(92)
byhash = {e[0]: e for e in ents}

def variants(n):
    a = n.lstrip(BS)
    for x in (n, a):
        for y in (x, x.lower(), x.upper()):
            yield y
            yield y.replace(BS, '/')

def find(n):
    for v in variants(n):
        h = binascii.crc32(v.encode()) & 0xffffffff
        if h in byhash:
            return byhash[h], 'crc:' + v
    return None, None

def unrz(raw):
    for skip in (0, 4, 8, 12, 16):
        try:
            return zlib.decompress(raw[skip:])
        except Exception:
            pass
    return None

if __name__ == '__main__':
    os.makedirs(sys.argv[3], exist_ok=True)
    bo = sorted(ents, key=lambda e: e[1])
    for i, n in enumerate(names):
        if sys.argv[2].lower() not in n.lower():
            continue
        e, how = find(n)
        if e is None:
            e, how = bo[i], 'offset-order'
        f.seek(e[1]); raw = f.read(e[2])
        d = unrz(raw)
        print(n, how, e, raw[:16], 'decomp', None if d is None else len(d))
        if d:
            open(os.path.join(sys.argv[3], os.path.basename(n.replace(BS, '/'))[:-3]), 'wb').write(d)
