"""scanuse.py <start> <end> <regex> : linear-sweep disasm of a range, print matching instructions"""
import sys, re
sys.path.insert(0, '../2026-12-03-first-person-reader')
from pe import Img
img = Img()
s, e = int(sys.argv[1], 16), int(sys.argv[2], 16)
rx = re.compile(sys.argv[3])
md = img.md
o = s
data = bytes(img.mem[s - img.base:e - img.base])
off = 0
while off < len(data):
    got = False
    for ins in md.disasm(data[off:], s + off):
        got = True
        t = '%s %s' % (ins.mnemonic, ins.op_str)
        if rx.search(t): print('%08x  %s' % (ins.address, t))
        off = ins.address + ins.size - s
    if not got: off += 1
