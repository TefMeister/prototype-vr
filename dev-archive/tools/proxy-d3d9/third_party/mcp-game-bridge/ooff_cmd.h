#pragma once
/* ooff_cmd - the one text grammar every front end (the stand-alone DLL's pipe, MCP Game Bridge, a script) uses to
 * feed a game through 0ut-0f-f0cus. One command per line, words separated by spaces:
 *
 *   key <vk> <0|1>            hold (1) or release (0) a virtual key: a number, a hex 0x.., a letter, or a name
 *                             (enter, esc, space, tab, shift, ctrl, alt, up, down, left, right, f1..f24, num0..num9, ...)
 *   tap <vk>                  down then up
 *   text <words...>           type text (the rest of the line, spaces kept)
 *   move <dx> <dy>            relative mouse move in pixels
 *   button <0|1|2> <0|1>      left / right / middle, down or up
 *   click [0|1|2]             down then up (left by default)
 *   wheel <notches>
 *   pad <buttons-hex> <lt> <rt> <lx> <ly> <rx> <ry>     the whole virtual pad; "pad off" releases it
 *   release                   everything up
 *   keep <0|1>                focus lie on / off
 *   infront                   -> "1" or "0": is the game really in front
 *   stats                     -> one line of counters
 *   version                   -> ooff version
 *
 * Returns 0 and writes a reply (may be empty) into `reply`; returns -1 with the error text in `reply`. */
#include <stddef.h>

int ooff_command(const char *line, char *reply, size_t room);

/* a key by name or number; 0 when unknown */
unsigned ooff_vk_from_name(const char *name);
