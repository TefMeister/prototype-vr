"""Print first 8 bytes and call-site counts of every function named in the 2026-12-17 culling note."""
import sys; sys.path.insert(0,'.')
from who import img, callers
F={0x106dcc00:'Camera::GetWorldPlane(flag,out) thiscall ret8',0x106dca40:'Camera::GetCameraSpacePlane(flag,out) thiscall ret8',
0x106dc940:'Camera::UpdateSideNormals (cam+0x30..0x4c from FOV) thiscall ret',0x107d8e10:'Plane::Transform(matrix) thiscall ret4',
0x10754d50:'StartSceneVisibility(request,flag) thiscall ret8',0x10754e60:'FinishSceneVisibility(request) ret4',
0x10728e30:'World async visibility query (planes) ret0x28',0x10728350:'wait for query',0x10726e50:'sync visibility (cam,bool) thiscall ret8',
0x10727020:'AABB-vs-planes kernel',0x1040dcc0:'AmbientManager frustum cache',0x106dd380:'Camera::PointVisible(p) thiscall ret4',
0x106dcd70:'Camera::SphereVisible (hooked)',0x106dcf50:'Camera::WorldToScreen (hooked)',0x106dd430:'Camera screen->world ray'}
for a,n in F.items():
    print(hex(a), bytes(img.mem[a-img.base:a-img.base+8]).hex(' ').upper(), 'calls:',len(callers(a)), n)
