"""Tiny static helpers for prototypeenginef.dll (32-bit). Read-only."""
import pefile, struct, re, capstone, bisect

DLL = r"D:/SteamLibrary/steamapps/common/Prototype/prototypeenginef.dll"

class Img:
    def __init__(self, path=DLL):
        self.pe = pefile.PE(path, fast_load=True)
        self.pe.parse_data_directories(directories=[1])  # imports
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        size = self.pe.OPTIONAL_HEADER.SizeOfImage
        self.mem = bytearray(size)
        self.mem[:0x1000] = self.pe.__data__[:0x1000]
        for s in self.pe.sections:
            d = s.get_data()
            self.mem[s.VirtualAddress:s.VirtualAddress + len(d)] = d
            nm = s.Name.rstrip(b'\0').decode()
            setattr(self, 'sec_' + nm.strip('.'), (self.base + s.VirtualAddress, self.base + s.VirtualAddress + s.Misc_VirtualSize))
        self.imports = {}
        for e in getattr(self.pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for i in e.imports:
                self.imports[i.address] = (e.dll.decode(), i.name.decode() if i.name else f"ord{i.ordinal}")
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True

    def u32(self, va):
        return struct.unpack_from('<I', self.mem, va - self.base)[0]

    def f32(self, va):
        return struct.unpack_from('<f', self.mem, va - self.base)[0]

    def valid(self, va):
        return self.base <= va < self.base + len(self.mem)

    def cstr(self, va):
        o = va - self.base
        e = self.mem.index(0, o)
        return self.mem[o:e].decode('latin1')

    def dis(self, va, n=80, stop_ret=True):
        out = []
        o = va - self.base
        for ins in self.md.disasm(bytes(self.mem[o:o + n * 15]), va):
            out.append(ins)
            if len(out) >= n or (stop_ret and ins.mnemonic in ('ret', 'retn') ):
                break
        return out

    def find_all(self, pat, start=None, end=None):
        b = bytes(self.mem)
        s = 0 if start is None else start - self.base
        e = len(b) if end is None else end - self.base
        i = b.find(pat, s, e)
        while i != -1:
            yield self.base + i
            i = b.find(pat, i + 1, e)

    def xrefs_imm(self, va, start=None, end=None):
        """raw 4-byte occurrences of va (in code: operand, in data: pointer)."""
        return list(self.find_all(struct.pack('<I', va), start, end))

    # ---- RTTI ----
    def rtti(self):
        """return dict name -> list of vtable VAs (MSVC x86 COL: sig,off,cdoff,pTD,pCHD)."""
        tds = {}
        for m in re.finditer(rb'\.\?AV[^\x00]{1,300}?@@\x00', bytes(self.mem)):
            td = self.base + m.start() - 8
            tds[td] = m.group()[:-1].decode('latin1')
        res = {}
        rd0, rd1 = self.sec_rdata
        b = bytes(self.mem)
        n = (rd1 - rd0) // 4
        vals = struct.unpack_from('<%dI' % n, b, rd0 - self.base)
        ptrmap = {}
        for i, v in enumerate(vals):
            if rd0 <= v < rd1:
                ptrmap.setdefault(v, []).append(rd0 + 4 * i)
        for i in range(n - 5):
            sig, o, cd, ptd, pch = vals[i:i + 5]
            if sig == 0 and ptd in tds and rd0 <= pch < rd1:
                col = rd0 + 4 * i
                for r in ptrmap.get(col, []):
                    res.setdefault(tds[ptd], []).append((r + 4, o))
        return res, tds
