"""Minimal read-only reader for Prototype 'ATG CORE CEMENT LIBRARY' .rcf archives.
python rcf.py <archive> list | get <substring> <outdir>"""
import sys, struct, zlib, os, binascii

def load(path):
    f = open(path, 'rb')
    h = f.read(0x3c)
    ver, doff, dsz, noff, nsz, _z, nfiles = struct.unpack_from('<7I', h, 0x20)
    f.seek(doff)
    d = f.read(dsz)
    ents = [struct.unpack_from('<3I', d, 12 * i) for i in range(nfiles)]
    f.seek(noff)
    nb = f.read(nsz)
    names = []
    o = 8
    while len(names) < nfiles and o < len(nb):
        ts, align, z, ln = struct.unpack_from('<4I', nb, o)
        o += 16
        names.append(nb[o:o + ln - 1].decode('latin1'))
        o += ln + 3
    return f, ents, names

def rcf_hash_candidates(name):
    yield binascii.crc32(name.encode()) & 0xffffffff
    yield binascii.crc32(name.lower().encode()) & 0xffffffff

def mapping(ents, names):
    byhash = {e[0]: e for e in ents}
    m = {}
    for n in names:
        for hv in rcf_hash_candidates(n):
            if hv in byhash:
                m[n] = byhash[hv]
                break
    return m

def unrz(data):
    """.rz: try raw zlib after small header variants."""
    for skip in (0, 4, 8, 12, 16):
        try:
            return zlib.decompress(data[skip:])
        except Exception:
            pass
    # chunked: RZ header then [u32 csize][u32 usize][zlib]...
    return None

if __name__ == '__main__':
    f, ents, names = load(sys.argv[1])
    m = mapping(ents, names)
    print(f"{len(ents)} entries, {len(names)} names, {len(m)} mapped by crc32", file=sys.stderr)
    if sys.argv[2] == 'list':
        for n in names:
            e = m.get(n)
            print(n, hex(e[1]) if e else '?', e[2] if e else '?')
    elif sys.argv[2] == 'get':
        os.makedirs(sys.argv[4], exist_ok=True)
        for n, e in m.items():
            if sys.argv[3] in n:
                f.seek(e[1]); raw = f.read(e[2])
                out = os.path.join(sys.argv[4], os.path.basename(n.replace('\\', '/')))
                open(out, 'wb').write(raw)
                print('wrote', out, len(raw), raw[:16])
