/*
 * The stick and buttons; see input.h.
 *
 * The script (autotest.txt beside EBOOT.PBP) drives the app one frame at a time:
 *
 *   wait N                       nothing for N frames
 *   stick X Y                    the stick is at X, Y from now on
 *   glide X Y N                  the stick moves there over N frames
 *   circle CX CY R TURNS N       the stick goes round (CX, CY) at R, N frames a turn
 *   noise A [B]                  from now on the stick flickers by up to A across (B down)
 *   tap BUTTON                   pressed for 2 frames, let go for 2
 *   hold BUTTON N                held for N frames
 *   shot NAME                    one quiet frame, then shots/NAME.bmp of it
 *   plugin off | on | nosettings | bad | old     how the plugin answers (as if it were running;
 *                                old: version 0.1.0's, which cannot read the settings)
 *   quit
 *
 * BUTTON is cross, circle, triangle, square, up, down, left, right, l, r, start or select.
 */
#include <pspkernel.h>
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "input.h"
#include "../common/cal_core.h"
#include "../common/cal_link.h"

#define DPAD (PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)

enum { OP_NONE, OP_WAIT, OP_GLIDE, OP_CIRCLE, OP_HOLD, OP_TAP };

static cal_pad g_pad __attribute__((aligned(16)));
static unsigned int g_prev;
static int g_repeat;

static struct {
    int on, quit;
    char text[16384];
    int pos, len;
    int op, left, total, frame;
    int x, y, x0, y0, x1, y1, cx, cy, r, per_turn, noise, noise_y, tick;
    unsigned int button;
    char shot[64];
    int has_shot;
    int plugin, plugin_state, plugin_version;
} s;

static unsigned int button_named(const char *name)
{
    static const struct {
        const char *name;
        unsigned int bit;
    } all[] = {
        {"cross", PSP_CTRL_CROSS}, {"circle", PSP_CTRL_CIRCLE}, {"triangle", PSP_CTRL_TRIANGLE},
        {"square", PSP_CTRL_SQUARE}, {"up", PSP_CTRL_UP}, {"down", PSP_CTRL_DOWN},
        {"left", PSP_CTRL_LEFT}, {"right", PSP_CTRL_RIGHT}, {"l", PSP_CTRL_LTRIGGER},
        {"r", PSP_CTRL_RTRIGGER}, {"start", PSP_CTRL_START}, {"select", PSP_CTRL_SELECT},
    };
    unsigned int i;

    for (i = 0; i < sizeof(all) / sizeof(all[0]); i++)
        if (strcmp(name, all[i].name) == 0)
            return all[i].bit;
    return 0;
}

void input_init(const char *app_dir)
{
    char path[256];
    SceUID fd;

    memset(&s, 0, sizeof(s));
    s.x = s.y = 128;
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    snprintf(path, sizeof(path), "%s/autotest.txt", app_dir);
    fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return;
    s.len = sceIoRead(fd, s.text, sizeof(s.text) - 1);
    sceIoClose(fd);
    if (s.len < 0)
        s.len = 0;
    s.text[s.len] = 0;
    s.on = 1;
}

int input_scripted(void)
{
    return s.on;
}

/* Runs the script's next line. */
static void next_line(void)
{
    char line[160], word[32], arg[64];
    int n = 0, a = 0, b = 0, c = 0, d = 0, e = 0;

    while (s.pos < s.len && s.text[s.pos] != '\n' && n < (int)sizeof(line) - 1)
        line[n++] = s.text[s.pos++];
    line[n] = 0;
    while (s.pos < s.len && s.text[s.pos] != '\n')
        s.pos++;
    if (s.pos < s.len)
        s.pos++;
    if (sscanf(line, "%31s", word) != 1 || word[0] == '#')
        return;

    if (strcmp(word, "wait") == 0 && sscanf(line, "%*s %d", &a) == 1) {
        s.op = OP_WAIT;
        s.left = a;
    } else if (strcmp(word, "stick") == 0 && sscanf(line, "%*s %d %d", &a, &b) == 2) {
        s.x = a;
        s.y = b;
    } else if (strcmp(word, "glide") == 0 && sscanf(line, "%*s %d %d %d", &a, &b, &c) == 3) {
        s.op = OP_GLIDE;
        s.x0 = s.x;
        s.y0 = s.y;
        s.x1 = a;
        s.y1 = b;
        s.total = s.left = c;
        s.frame = 0;
    } else if (strcmp(word, "circle") == 0 && sscanf(line, "%*s %d %d %d %d %d", &a, &b, &c, &d, &e) == 5) {
        s.op = OP_CIRCLE;
        s.cx = a;
        s.cy = b;
        s.r = c;
        s.per_turn = e;
        s.total = s.left = d * e;
        s.frame = 0;
    } else if (strcmp(word, "noise") == 0 && sscanf(line, "%*s %d", &a) == 1) {
        s.noise = a;
        s.noise_y = sscanf(line, "%*s %*d %d", &b) == 1 ? b : a;
    } else if (strcmp(word, "tap") == 0 && sscanf(line, "%*s %31s", arg) == 1) {
        s.op = OP_TAP;
        s.button = button_named(arg);
        s.left = 4;
        s.frame = 0;
    } else if (strcmp(word, "hold") == 0 && sscanf(line, "%*s %31s %d", arg, &a) == 2) {
        s.op = OP_HOLD;
        s.button = button_named(arg);
        s.left = a;
    } else if (strcmp(word, "shot") == 0 && sscanf(line, "%*s %63s", arg) == 1) {
        strcpy(s.shot, arg);
        s.has_shot = 1;
        s.op = OP_WAIT;
        s.left = 1;
    } else if (strcmp(word, "plugin") == 0 && sscanf(line, "%*s %31s", arg) == 1) {
        s.plugin = strcmp(arg, "off") != 0;
        s.plugin_state = CAL_ST_ANALOG;
        if (strcmp(arg, "on") == 0)
            s.plugin_state |= CAL_ST_ACTIVE | CAL_ST_COMBO | (CAL_OK << 4);
        else if (strcmp(arg, "nosettings") == 0)
            s.plugin_state |= CAL_MISSING << 4;
        else if (strcmp(arg, "bad") == 0 || strcmp(arg, "old") == 0)
            s.plugin_state |= CAL_BAD << 4;
        s.plugin_version = strcmp(arg, "old") == 0 ? 0x01 : CAL_PLUGIN_VERSION;
    } else if (strcmp(word, "quit") == 0) {
        s.quit = 1;
    }
}

static int clamp255(int v)
{
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

static void poll_script(input_state *in)
{
    unsigned int buttons = 0;
    int x, y;

    while (s.op == OP_NONE && !s.quit) {
        if (s.pos >= s.len) {
            s.quit = 1;
            break;
        }
        next_line();
        if (s.op != OP_NONE && s.left <= 0)
            s.op = OP_NONE;
    }
    switch (s.op) {
    case OP_GLIDE:
        s.frame++;
        s.x = s.x0 + (s.x1 - s.x0) * s.frame / s.total;
        s.y = s.y0 + (s.y1 - s.y0) * s.frame / s.total;
        break;
    case OP_CIRCLE: {
        float a = 6.2831853f * s.frame / s.per_turn;
        s.frame++;
        s.x = clamp255(s.cx + (int)lroundf(s.r * cosf(a)));
        s.y = clamp255(s.cy + (int)lroundf(s.r * sinf(a)));
        break;
    }
    case OP_HOLD:
        buttons = s.button;
        break;
    case OP_TAP:
        if (s.frame++ < 2)
            buttons = s.button;
        break;
    default:
        break;
    }
    if (s.op != OP_NONE && --s.left <= 0)
        s.op = OP_NONE;

    s.tick++;
    x = s.x;
    y = s.y;
    if (s.noise || s.noise_y) {
        x += ((s.tick % 3) - 1) * s.noise;
        y += ((s.tick / 3) % 2) * s.noise_y;
    }
    in->x = clamp255(x);
    in->y = clamp255(y);
    in->buttons = buttons;
    in->pressed = buttons & ~g_prev;
    g_prev = buttons;
    in->time = (unsigned int)s.tick;
    in->plugin = s.plugin;
    in->plugin_version = s.plugin ? s.plugin_version : 0;
    in->plugin_state = s.plugin ? s.plugin_state : 0;
}

static void poll_pad(input_state *in)
{
    unsigned int buttons;

    memset(&g_pad, 0, sizeof(g_pad));
    g_pad.reserved[0] = CAL_ASK_0;
    g_pad.reserved[1] = CAL_ASK_1;
    g_pad.reserved[2] = CAL_ASK_2;
    g_pad.reserved[3] = CAL_ASK_3;
    if (sceCtrlPeekBufferPositive((SceCtrlData *)&g_pad, 1) <= 0) {
        g_pad.x = g_pad.y = 128;
        g_pad.buttons = 0;
    }
    buttons = g_pad.buttons & 0xFFFF;
    in->x = g_pad.x;
    in->y = g_pad.y;
    in->time = g_pad.time;
    in->buttons = buttons;
    in->pressed = buttons & ~g_prev;
    /* The D-pad repeats while it is held. */
    if ((buttons & DPAD) && (buttons & DPAD) == (g_prev & DPAD)) {
        if (++g_repeat > 24 && g_repeat % 5 == 0)
            in->pressed |= buttons & DPAD;
    } else {
        g_repeat = 0;
    }
    g_prev = buttons;
    in->plugin = g_pad.reserved[0] == CAL_ANSWER_0 && g_pad.reserved[1] == CAL_ANSWER_1;
    in->plugin_version = in->plugin ? g_pad.reserved[2] : 0;
    in->plugin_state = in->plugin ? g_pad.reserved[3] : 0;
}

void input_poll(input_state *in)
{
    if (s.on)
        poll_script(in);
    else
        poll_pad(in);
}

const char *input_shot(void)
{
    if (!s.has_shot)
        return NULL;
    s.has_shot = 0;
    return s.shot;
}

int input_quit(void)
{
    return s.quit;
}
