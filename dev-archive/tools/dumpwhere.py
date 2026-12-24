"""dumpwhere.py FILE.dmp ... -- where did it crash? The exception code, the module and offset of the address, and the modules named on
the crashing thread's stack (a scan, so old leftovers can appear). Reads the minidump itself; needs nothing installed. (2026-12-24)"""
import struct, sys
for path in sys.argv[1:]:
    d = open(path, "rb").read(); n, rva = struct.unpack_from("<II", d, 8); S = {}
    for i in range(n): t, size, r = struct.unpack_from("<III", d, rva + 12 * i); S[t] = (size, r)
    mods = []; r = S[4][1]; cnt = struct.unpack_from("<I", d, r)[0]
    for i in range(cnt):
        base, size, _, _, name = struct.unpack_from("<QIIII", d, r + 4 + 108 * i); l = struct.unpack_from("<I", d, name)[0]
        mods.append((base, size, d[name + 4:name + 4 + l].decode("utf-16-le", "replace").split("\\")[-1]))
    def where(a):
        m = next((m for m in mods if m[0] <= a < m[0] + m[1]), None); return "%s+0x%x" % (m[2], a - m[0]) if m else None
    tid, _, code, flags, rec, addr, npar, _ = struct.unpack_from("<IIIIQQII", d, S[6][1]); par = struct.unpack_from("<%dQ" % min(npar, 4), d, S[6][1] + 40)
    print(path.split("\\")[-1].split("/")[-1], "code 0x%08X at %s params %s" % (code, where(addr) or hex(addr), [hex(p) for p in par]))
    r = S[3][1]; cnt = struct.unpack_from("<I", d, r)[0]
    for i in range(cnt):
        t = struct.unpack_from("<IIIIQQIIII", d, r + 4 + 48 * i)
        if t[0] == tid:
            size, at = t[6], t[7]; seen = []
            for k in range(0, min(size, 6000) - 3, 4):
                w = where(struct.unpack_from("<I", d, at + k)[0])
                if w and (not seen or seen[-1].split("+")[0] != w.split("+")[0]): seen.append(w)
            print("   stack:", "  ".join(seen[:16]))
