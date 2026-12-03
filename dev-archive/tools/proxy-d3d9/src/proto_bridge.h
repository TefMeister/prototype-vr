/* proto_bridge.h - Prototype's end of MCP Game Bridge³ (see proto_bridge.c). */
#ifndef PROTO_BRIDGE_H
#define PROTO_BRIDGE_H
#include <windows.h>

void proto_bridge_install(void *device, HWND wnd);   /* at CreateDevice: Present/Reset hooks, 0ut-0f-f0cus, the pipe */
void proto_bridge_log(const char *line);             /* mirror of every log line, for the bridge's `log` */

#endif
