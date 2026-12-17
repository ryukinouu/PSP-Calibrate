/*
 * PSP-Calibrate: corrects the analog stick in every game, for a stick that drifts.
 *
 * How: the plugin puts itself in the place of the firmware's stick reading functions (the
 * Peek and Read functions of the sceCtrl library, Positive and Negative) for programs, so each
 * reading a game asks for passes through it. It calls the firmware's own function first, then
 * corrects the stick in what that gave back: the rest point measured on this PSP becomes the
 * centre, a dead zone around it (as large each way as the stick needs) reads as centred, a
 * stick let go from a side where it stays off reads as let go, and the stick still reaches
 * full tilt (see ../common/cal_core.h). Buttons and the time of each reading are never changed. The settings
 * come from settings.txt beside the plugin, written by the calibration app on the PSP.
 *
 * It also brings Raven Suite's in-game menu to every game, on the PS (HOME) key (menu.c). While
 * the menu is open, the game reads no buttons and a stick at rest.
 *
 * Rules, in order of importance:
 *   1. Never stop a game or the PSP from starting. module_start always succeeds and is quick;
 *      it reads one small file and puts five hooks in, all or none, then starts the menu
 *      (two more hooks and a thread, all or none). Nothing waits on anything.
 *   2. When in doubt, change nothing. Without a settings file, with one that is not right,
 *      while a game reads the buttons only (digital sampling), or with L held as the game
 *      starts, every reading passes through exactly as the firmware gave it. With L held
 *      there is no menu either: the PSP's own HOME menu stays.
 *   3. Cheap. A correction is a few dozen integer operations per reading. The menu's thread
 *      looks at the buttons 50 times a second while the menu is closed, and draws only while
 *      it is open; it takes 16 KB of the game's memory for the graphics chip's lists. Nothing is
 *      written to the memory stick, ever.
 *
 * Kernel code (the firmware's PSP_MODULE_KERNEL), loaded by the custom firmware for games and
 * homebrew: in ARK-4's SEPLUGINS/PLUGINS.TXT as `game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on`.
 */
#include <pspkernel.h>
#include <pspsdk.h>
#include <pspctrl.h>
#include <string.h>
#include "sysctrl.h"
#include "../common/cal_core.h"
#include "../common/cal_link.h"
#include "menu.h"

PSP_MODULE_INFO("PSPCalibrate", PSP_MODULE_KERNEL, 0, 3);

/* The user-mode library sceCtrl of the module sceController_Service. Its numbers have stayed
   the same in every firmware (only the kernel's libraries had theirs changed). */
#define CTRL_MODULE         "sceController_Service"
#define CTRL_LIBRARY        "sceCtrl"
#define NID_SET_MODE        0x1F4011E6  /* sceCtrlSetSamplingMode */
#define NID_PEEK_POSITIVE   0x3A622550  /* sceCtrlPeekBufferPositive */
#define NID_PEEK_NEGATIVE   0xC152080A  /* sceCtrlPeekBufferNegative */
#define NID_READ_POSITIVE   0x1F803938  /* sceCtrlReadBufferPositive */
#define NID_READ_NEGATIVE   0x60B81F86  /* sceCtrlReadBufferNegative */

/* Where the settings are when the plugin is not told where it is, or has none beside it: its
   own folder, then the folder it had while it was called PSP-Recalibrate (versions before
   0.3.0), so a calibration made then is still used. */
static const char *const SETTINGS_PLACES[] = {
    "ms0:/SEPLUGINS/calibrate/settings.txt",
    "ef0:/SEPLUGINS/calibrate/settings.txt",
    "ms0:/SEPLUGINS/recalibrate/settings.txt",
    "ef0:/SEPLUGINS/recalibrate/settings.txt",
};

/* Held as the game starts: the plugin stays out of the way for that game. (ARK-4 keeps START
   for "no plugins at all" and SELECT for "no settings"; R and L at power-on are its own too,
   but L while a game starts is free.) */
#define SKIP_BUTTON PSP_CTRL_LTRIGGER

/* The in-game re-centre: these buttons, and no others, held for RECENTER_US with the stick let
   go. The rest point is measured over the second half of the hold. */
#define PAD_BUTTONS 0xF3F9      /* SELECT START the D-pad L R and the four symbols */
#define RECENTER_COMBO (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_TRIANGLE)
#define RECENTER_US 2000000u
#define RECENTER_STILL 8        /* raw units the stick may wander while it is measured */

/* The calibration app's buffers are in user memory; only there is the mark looked for. */
#define USER_LOW  0x08800000u
#define USER_HIGH 0x0A000000u

typedef char pad_is_16_bytes[sizeof(cal_pad) == 16 ? 1 : -1];

static int (*real_set_mode)(int mode);
static int (*real_peek_positive)(cal_pad *pad, int count);
static int (*real_peek_negative)(cal_pad *pad, int count);
static int (*real_read_positive)(cal_pad *pad, int count);
static int (*real_read_negative)(cal_pad *pad, int count);

static cal_settings g_settings;
static int g_settings_state = CAL_MISSING;

/* The correction in use, switched in one store when the rest point is measured again, so a
   reading in another thread always sees a whole one. */
static cal_map g_maps[2];
static cal_map *volatile g_map = &g_maps[0];
static cal_state g_state;

/* The program running asked for the stick (analog sampling). The firmware gives a centred
   stick (128, 128) to a program that did not, and that must stay centred. Programs start in
   digital sampling, and every change goes through the hook below. */
static volatile int g_analog;
static volatile int g_recentered;

/* The hooks are in: the plugin corrects in this game (not so with L held as it started) */
static int g_hooked;

static struct {
    int phase;              /* 0 waiting, 1 held, 2 done until let go */
    u32 start;
    int n, sum_x, sum_y, lo_x, hi_x, lo_y, hi_y;
} g_rc;

/* ---- the settings ---------------------------------------------------------------------------- */

static char g_text[2048];

/* Reads one settings file: CAL_OK, CAL_MISSING or CAL_BAD. */
static int read_settings(const char *path)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    int n;

    if (fd < 0)
        return CAL_MISSING;
    n = sceIoRead(fd, g_text, sizeof(g_text));
    sceIoClose(fd);
    /* A settings file is under a kilobyte; anything as big as the buffer is not one. */
    if (n <= 0 || n >= (int)sizeof(g_text))
        return CAL_BAD;
    return cal_parse(g_text, n, &g_settings, NULL);
}

/* settings.txt beside the plugin, from the path the custom firmware started it with
   ("ms0:/SEPLUGINS/calibrate/calibrate.prx"). 0 if the argument is not such a path. */
static int beside_plugin(SceSize args, const char *argp, char *out, int size)
{
    int i, colon = -1, slash = -1;

    if (argp == NULL || args < 6 || args > 256)
        return 0;
    for (i = 0; i < (int)args && argp[i] != 0; i++) {
        if (argp[i] == ':' && colon < 0)
            colon = i;
        if (argp[i] == '/')
            slash = i;
    }
    if (i == (int)args || colon < 2 || colon > 7 || slash < colon || slash + 14 > size)
        return 0;
    memcpy(out, argp, (size_t)slash + 1);
    memcpy(out + slash + 1, "settings.txt", 13);
    return 1;
}

static void load_settings(SceSize args, void *argp)
{
    static char path[272];
    unsigned int i;

    if (beside_plugin(args, (const char *)argp, path, sizeof(path))) {
        g_settings_state = read_settings(path);
        if (g_settings_state != CAL_MISSING)
            return;
    }
    for (i = 0; i < sizeof(SETTINGS_PLACES) / sizeof(SETTINGS_PLACES[0]); i++) {
        g_settings_state = read_settings(SETTINGS_PLACES[i]);
        if (g_settings_state != CAL_MISSING)
            return;
    }
}

/* ---- the hooks ------------------------------------------------------------------------------ */

/* Whether the calibration app marked this reading (see cal_link.h). */
static int asked(const cal_pad *pad)
{
    u32 at = (u32)pad;

    if ((at & 3) != 0 || at < USER_LOW || at > USER_HIGH - sizeof(*pad))
        return 0;
    return pad->reserved[0] == CAL_ASK_0 && pad->reserved[1] == CAL_ASK_1 &&
           pad->reserved[2] == CAL_ASK_2 && pad->reserved[3] == CAL_ASK_3;
}

static void answer(cal_pad *pad)
{
    int state = (g_settings_state & 3) << 4;

    if (g_map->active)
        state |= CAL_ST_ACTIVE;
    if (g_recentered)
        state |= CAL_ST_RECENTERED;
    if (g_settings_state == CAL_OK && g_settings.recenter)
        state |= CAL_ST_COMBO;
    if (g_analog)
        state |= CAL_ST_ANALOG;
    pad->reserved[0] = CAL_ANSWER_0;
    pad->reserved[1] = CAL_ANSWER_1;
    pad->reserved[2] = CAL_PLUGIN_VERSION;
    pad->reserved[3] = (unsigned char)state;
}

/* A new rest point, if it fits the range measured when the stick was calibrated. */
static void recenter(int x, int y)
{
    static cal_settings s;    /* not on the game's small kernel stack */
    cal_map *next = g_map == &g_maps[0] ? &g_maps[1] : &g_maps[0];
    int d;

    /* Not where the stick stays after a let-go, or near it: that is not where it rests. */
    for (d = 0; d < CAL_DIRS; d++) {
        const cal_trap *t = &g_map->trap[d];
        if (((g_map->traps >> d) & 1) && x >= t->out_lo_x && x <= t->out_hi_x && y >= t->out_lo_y && y <= t->out_hi_y)
            return;
    }
    s = g_settings;
    s.center_x = x;
    s.center_y = y;
    if (!cal_valid(&s))
        return;
    cal_prepare(next, &s);
    g_settings = s;
    g_map = next;
    cal_reset(&g_state);
    g_recentered = 1;
}

/* Follows the re-centre combination, from the newest reading of each call (raw values). */
static void watch_recenter(u32 buttons, int x, int y)
{
    u32 held;

    if ((buttons & PAD_BUTTONS) != RECENTER_COMBO) {
        g_rc.phase = 0;
        return;
    }
    if (g_rc.phase == 0) {
        g_rc.phase = 1;
        g_rc.start = sceKernelGetSystemTimeLow();
        g_rc.n = 0;
        return;
    }
    if (g_rc.phase != 1)
        return;
    held = sceKernelGetSystemTimeLow() - g_rc.start;
    if (held < RECENTER_US / 2)
        return;
    if (g_rc.n == 0) {
        g_rc.sum_x = g_rc.sum_y = 0;
        g_rc.lo_x = g_rc.hi_x = x;
        g_rc.lo_y = g_rc.hi_y = y;
    }
    g_rc.n++;
    g_rc.sum_x += x;
    g_rc.sum_y += y;
    if (x < g_rc.lo_x)
        g_rc.lo_x = x;
    if (x > g_rc.hi_x)
        g_rc.hi_x = x;
    if (y < g_rc.lo_y)
        g_rc.lo_y = y;
    if (y > g_rc.hi_y)
        g_rc.hi_y = y;
    if (held < RECENTER_US)
        return;
    g_rc.phase = 2;
    /* Only a stick that was let go: one that moved keeps the rest point it had. */
    if (g_rc.n >= 8 && g_rc.hi_x - g_rc.lo_x <= RECENTER_STILL && g_rc.hi_y - g_rc.lo_y <= RECENTER_STILL)
        recenter((g_rc.sum_x + g_rc.n / 2) / g_rc.n, (g_rc.sum_y + g_rc.n / 2) / g_rc.n);
}

/* While the menu is open: no buttons, the stick at rest */
static void quiet(cal_pad *pad, int n, int negative)
{
    int i;

    for (i = 0; i < n; i++) {
        pad[i].buttons = negative ? 0xFFFFFFFFu : 0;
        pad[i].x = 128;
        pad[i].y = 128;
    }
}

/* After the firmware filled in n readings: the correction, or the answer to the app. */
static void after(cal_pad *pad, int n, int negative, int ask)
{
    cal_map *m;
    int i;

    if (ask) {
        answer(pad);
        return;
    }
    if (menu_open) {
        quiet(pad, n, negative);
        return;
    }
    m = g_map;
    if (n <= 0 || !g_analog || !m->active)
        return;
    if (g_settings.recenter) {
        u32 buttons = pad[n - 1].buttons;
        watch_recenter(negative ? ~buttons : buttons, pad[n - 1].x, pad[n - 1].y);
        m = g_map;
    }
    for (i = 0; i < n; i++)
        cal_apply(m, &g_state, &pad[i].x, &pad[i].y, pad[i].time, NULL);
}

/*
 * The hooks run in kernel mode on the game's thread, through its system call, so the
 * firmware's function called from them checks the game's buffer exactly as it would have.
 * Only what it filled in (n readings, n <= count) is touched afterwards.
 */
static int hook_peek_positive(cal_pad *pad, int count)
{
    int ask = asked(pad), n = real_peek_positive(pad, count);

    after(pad, n, 0, ask);
    return n;
}

static int hook_peek_negative(cal_pad *pad, int count)
{
    int n = real_peek_negative(pad, count);

    after(pad, n, 1, 0);
    return n;
}

static int hook_read_positive(cal_pad *pad, int count)
{
    int n = real_read_positive(pad, count);

    after(pad, n, 0, 0);
    return n;
}

static int hook_read_negative(cal_pad *pad, int count)
{
    int n = real_read_negative(pad, count);

    after(pad, n, 1, 0);
    return n;
}

static int hook_set_mode(int mode)
{
    int previous = real_set_mode(mode);

    if (previous >= 0)
        g_analog = (mode == PSP_CTRL_MODE_ANALOG);
    return previous;
}

#define HOOK(nid, name) { nid, (void *)hook_##name, (void **)&real_##name }

static const struct {
    u32 nid;
    void *hook;
    void **real;
} g_hooks[] = {
    HOOK(NID_SET_MODE, set_mode),
    HOOK(NID_PEEK_POSITIVE, peek_positive),
    HOOK(NID_PEEK_NEGATIVE, peek_negative),
    HOOK(NID_READ_POSITIVE, read_positive),
    HOOK(NID_READ_NEGATIVE, read_negative),
};

#define NHOOKS (sizeof(g_hooks) / sizeof(g_hooks[0]))

/* All or nothing: every function is found before any is touched. */
static int find_functions(u32 *addr)
{
    unsigned int i;

    for (i = 0; i < NHOOKS; i++) {
        addr[i] = sctrlHENFindFunction(CTRL_MODULE, CTRL_LIBRARY, g_hooks[i].nid);
        if (addr[i] == 0)
            return -1;
    }
    for (i = 0; i < NHOOKS; i++)
        *g_hooks[i].real = (void *)addr[i];
    return 0;
}

/* The skip button, read straight from the firmware's function (kernel to kernel). */
static int skip_held(void)
{
    cal_pad pad;
    u32 k1 = pspSdkSetK1(0);
    int n = real_peek_positive(&pad, 1);

    pspSdkSetK1(k1);
    return n > 0 && (pad.buttons & SKIP_BUTTON) != 0;
}

/* For the menus (this one's and PSP-Connect's): whether the stick is corrected in this game */
int raven_calibrate_state(void)
{
    return g_hooked && g_map->active;
}

/* ---- module entry ---------------------------------------------------------------------------- */

int module_start(SceSize args, void *argp)
{
    u32 addr[NHOOKS];
    unsigned int i;

    /*
     * Never reports failure: whatever goes wrong, the plugin simply does nothing, and the
     * custom firmware goes on starting the game.
     */
    load_settings(args, argp);
    cal_prepare(&g_maps[0], g_settings_state == CAL_OK ? &g_settings : NULL);
    g_map = &g_maps[0];
    cal_reset(&g_state);

    if (find_functions(addr) < 0 || skip_held())
        return 0;
    /* Every real function is known before the first system call is sent to a hook. */
    for (i = 0; i < NHOOKS; i++)
        sctrlHENPatchSyscall((void *)addr[i], g_hooks[i].hook);
    g_hooked = 1;
    menu_start(real_peek_positive);
    return 0;
}
