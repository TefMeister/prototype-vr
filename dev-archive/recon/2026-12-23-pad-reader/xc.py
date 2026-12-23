import sys; sys.path.insert(0,'.')
import runpy
sys.argv=['who.py']
g=runpy.run_path('who.py'); callers=g['callers']; fstart=g['fstart']; img=g['img']; vslots=g['vslots']
for t in (0x10a9acea,0x10a9acf0,0x10a9ace4):
    print(hex(t),[ (hex(c),hex(fstart(c)),vslots(fstart(c))) for c in callers(t)])
