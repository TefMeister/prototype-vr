#pragma once
/* Picture capture for Direct3D 9 hosts. From your Present hook, before the real Present:
 *     bridge_frame_mark();
 *     bridge_d3d9_shot(device, 0);        // does nothing unless a `shot` is waiting
 * and in your Reset hook, before the real Reset:
 *     bridge_d3d9_reset();                // drops the cached surfaces */
#include <windows.h>
#include <d3d9.h>

int bridge_d3d9_shot(IDirect3DDevice9 *dev, unsigned flags);   /* 1 = a picture was handed to the bridge */
void bridge_d3d9_reset(void);
