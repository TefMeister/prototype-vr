import sys, json
sys.path.insert(0, '.')
from pe import Img
img = Img()
res, tds = img.rtti()
out = {k: [(hex(v), o) for v, o in vs] for k, vs in res.items()}
json.dump(out, open('rtti.json', 'w'), indent=0)
print(len(tds), 'type descriptors,', len(res), 'with vtables')
