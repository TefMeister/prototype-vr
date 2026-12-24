/* xr_pad.h - the Quest controllers reach Prototype as an Xbox pad (see xr_pad.c). */
#ifndef XR_PAD_H
#define XR_PAD_H
#include <windows.h>
#include "xr_pad_map.h"

/* Put our XInputGetState and XInputGetCapabilities into this module's import table (after 0ut-0f-f0cus, whose pad
 * then sits underneath). Returns how many of the two went in. */
int xrpad_install(HMODULE module);

void xrpad_config(const char *ini);            /* [vr] Pad, HeadWalk, StickPitch, RestDpad, HoldView in prototype_vr.ini */
void xrpad_publish(const QuestSample *q);      /* headset thread, every frame the controllers were read                 */
void xrpad_test_sample(const QuestSample *q, unsigned ms);   /* the connector's `quest` command: a pretend sample       */

/* Game side, from the scene-camera hook. */
void xrpad_note_scene(void);                   /* the scene camera ran: we are in play                                  */
void xrpad_note_body(void);                    /* a body was skinned: not paused (from the skin hook)                 */
int  xrpad_player_turning(void);               /* the right stick turns the camera now (or did a moment ago)            */
int  xrpad_pad_in_use(void);                   /* a pad (Quest, real or the connector's) has been used this run         */
void xrpad_set_view_off(float rad);            /* the view's turn away from the game camera (view_yaw.c)                */

extern int g_xrpad_on, g_xrpad_head_walk, g_xrpad_stick_pitch, g_xrpad_rest_dpad;   /* live through the connector       */
extern int g_view_hold;                        /* 1 = the game's own camera turns do not turn the view                  */
extern volatile LONG g_xrpad_reads, g_xrpad_caps, g_xrpad_last;   /* counters and the last buttons sent                 */

#endif
