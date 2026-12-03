/* ooff_cmd.c - see ooff_cmd.h. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ooff.h"
#include "ooff_cmd.h"

#define OOFF_FKEY_COUNT 24   /* Windows defines F1 to F24 */

static const struct { const char *name; unsigned vk; } NAMES[] = {
    { "enter", VK_RETURN }, { "return", VK_RETURN }, { "esc", VK_ESCAPE }, { "escape", VK_ESCAPE }, { "space", VK_SPACE },
    { "tab", VK_TAB }, { "backspace", VK_BACK }, { "back", VK_BACK }, { "delete", VK_DELETE }, { "del", VK_DELETE },
    { "insert", VK_INSERT }, { "home", VK_HOME }, { "end", VK_END }, { "pageup", VK_PRIOR }, { "pagedown", VK_NEXT },
    { "shift", VK_SHIFT }, { "lshift", VK_LSHIFT }, { "rshift", VK_RSHIFT }, { "ctrl", VK_CONTROL }, { "control", VK_CONTROL },
    { "lctrl", VK_LCONTROL }, { "rctrl", VK_RCONTROL }, { "alt", VK_MENU }, { "lalt", VK_LMENU }, { "ralt", VK_RMENU },
    { "up", VK_UP }, { "down", VK_DOWN }, { "left", VK_LEFT }, { "right", VK_RIGHT }, { "capslock", VK_CAPITAL },
    { "tilde", VK_OEM_3 }, { "grave", VK_OEM_3 }, { "oem3", VK_OEM_3 }, { "minus", VK_OEM_MINUS }, { "plus", VK_OEM_PLUS },
    { "comma", VK_OEM_COMMA }, { "period", VK_OEM_PERIOD }, { "slash", VK_OEM_2 }, { "backslash", VK_OEM_5 },
    { "lbracket", VK_OEM_4 }, { "rbracket", VK_OEM_6 }, { "quote", VK_OEM_7 }, { "semicolon", VK_OEM_1 },
    { "numlock", VK_NUMLOCK }, { "numplus", VK_ADD }, { "numminus", VK_SUBTRACT }, { "nummul", VK_MULTIPLY },
    { "numdiv", VK_DIVIDE }, { "numdot", VK_DECIMAL }, { "pause", VK_PAUSE }, { "printscreen", VK_SNAPSHOT },
    { "lwin", VK_LWIN }, { "rwin", VK_RWIN }, { "apps", VK_APPS },
    { "lbutton", VK_LBUTTON }, { "rbutton", VK_RBUTTON }, { "mbutton", VK_MBUTTON },
};

unsigned ooff_vk_from_name(const char *s) {
    if (!s || !*s) return 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return (unsigned)strtoul(s, NULL, 16) & 0xFF;
    if (strlen(s) == 1) {
        char c = s[0];
        if (c >= 'a' && c <= 'z') return (unsigned)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return (unsigned)c;
        SHORT vs = VkKeyScanA(c);
        return vs == -1 ? 0 : (unsigned)(vs & 0xFF);
    }
    if (s[0] >= '0' && s[0] <= '9') return (unsigned)strtoul(s, NULL, 10) & 0xFF;
    if ((s[0] == 'f' || s[0] == 'F') && s[1] >= '1' && s[1] <= '9') {
        unsigned n = (unsigned)strtoul(s + 1, NULL, 10);
        if (n >= 1 && n <= OOFF_FKEY_COUNT) return VK_F1 + n - 1;
    }
    if (_strnicmp(s, "num", 3) == 0 && s[3] >= '0' && s[3] <= '9' && !s[4]) return VK_NUMPAD0 + (unsigned)(s[3] - '0');
    for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; ++i) if (_stricmp(NAMES[i].name, s) == 0) return NAMES[i].vk;
    return 0;
}

static int split(char *s, char **argv, int max) {
    int n = 0;
    while (*s && n < max) {
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') *s++ = 0;
        if (!*s) break;
        argv[n++] = s;
        while (*s && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n') ++s;
    }
    return n;
}
static int fail(char *reply, size_t room, const char *msg) { _snprintf(reply, room, "%s", msg); return -1; }

int ooff_command(const char *line, char *reply, size_t room) {
    char buf[1024], *argv[12];
    if (!line || !reply || room < 2) return -1;
    reply[0] = 0;
    _snprintf(buf, sizeof buf - 1, "%s", line);
    buf[sizeof buf - 1] = 0;
    const char *rest = NULL;                        /* for text: the line after the first word, spaces kept */
    {
        const char *p = line;
        while (*p == ' ') ++p;
        while (*p && *p != ' ') ++p;
        while (*p == ' ') ++p;
        rest = p;
    }
    int argc = split(buf, argv, 12);
    if (argc == 0) return fail(reply, room, "empty command");
    const char *c = argv[0];
    if (!_stricmp(c, "version")) { _snprintf(reply, room, "%s", OOFF_VERSION); return 0; }
    if (!_stricmp(c, "infront")) { _snprintf(reply, room, "%d", ooff_in_front()); return 0; }
    if (!_stricmp(c, "keep")) { if (argc < 2) return fail(reply, room, "keep <0|1>"); ooff_set_keep_active(atoi(argv[1])); return 0; }
    if (!_stricmp(c, "release")) { ooff_release_all(); return 0; }
    if (!_stricmp(c, "key")) {
        if (argc < 3) return fail(reply, room, "key <vk> <0|1>");
        unsigned vk = ooff_vk_from_name(argv[1]);
        if (!vk) return fail(reply, room, "unknown key");
        ooff_key(vk, atoi(argv[2]));
        return 0;
    }
    if (!_stricmp(c, "tap")) {
        if (argc < 2) return fail(reply, room, "tap <vk>");
        unsigned vk = ooff_vk_from_name(argv[1]);
        if (!vk) return fail(reply, room, "unknown key");
        ooff_tap(vk);
        return 0;
    }
    if (!_stricmp(c, "text")) {
        if (!*rest) return fail(reply, room, "text <words>");
        char t[900];
        _snprintf(t, sizeof t - 1, "%s", rest);
        t[sizeof t - 1] = 0;
        size_t L = strlen(t);
        while (L && (t[L - 1] == '\n' || t[L - 1] == '\r')) t[--L] = 0;
        ooff_text(t);
        return 0;
    }
    if (!_stricmp(c, "move")) { if (argc < 3) return fail(reply, room, "move <dx> <dy>"); ooff_mouse_move(atol(argv[1]), atol(argv[2])); return 0; }
    if (!_stricmp(c, "button")) { if (argc < 3) return fail(reply, room, "button <0|1|2> <0|1>"); ooff_mouse_button(atoi(argv[1]), atoi(argv[2])); return 0; }
    if (!_stricmp(c, "click")) { int b = argc > 1 ? atoi(argv[1]) : 0; ooff_mouse_button(b, 1); ooff_mouse_button(b, 0); return 0; }
    if (!_stricmp(c, "wheel")) { if (argc < 2) return fail(reply, room, "wheel <notches>"); ooff_mouse_wheel(atoi(argv[1])); return 0; }
    if (!_stricmp(c, "pad")) {
        if (argc >= 2 && !_stricmp(argv[1], "off")) { ooff_pad(NULL); return 0; }
        if (argc < 8) return fail(reply, room, "pad <buttons-hex> <lt> <rt> <lx> <ly> <rx> <ry> | pad off");
        ooff_pad_state p;
        p.buttons = (WORD)strtoul(argv[1], NULL, 16);
        p.left_trigger = (BYTE)atoi(argv[2]);
        p.right_trigger = (BYTE)atoi(argv[3]);
        p.lx = (SHORT)atoi(argv[4]); p.ly = (SHORT)atoi(argv[5]); p.rx = (SHORT)atoi(argv[6]); p.ry = (SHORT)atoi(argv[7]);
        ooff_pad(&p);
        return 0;
    }
    if (!_stricmp(c, "stats")) {
        ooff_stats s;
        ooff_get_stats(&s, 0);
        _snprintf(reply, room, "infront=%d deactivations_hidden=%ld foreground_faked=%ld keys=%ld chars=%ld moves=%ld "
                  "buttons=%ld raw_posted=%ld raw_seen=%ld raw_answered=%ld raw_skipped=%ld raw_reposted=%ld held=%ld "
                  "cursor_kept=%ld pad_reads=%ld", ooff_in_front(), s.deactivations_hidden, s.foreground_faked,
                  s.keys_posted, s.chars_posted, s.moves_posted, s.buttons_posted, s.raw_posted, s.raw_seen,
                  s.raw_answered, s.raw_skipped, s.raw_reposted, s.held_reported, s.cursor_kept, s.pad_reads);
        return 0;
    }
    return fail(reply, room, "unknown command");
}
