/*
 * PSP-Calibrate's in-game menu: Raven Suite's menu (raven/rsmenu.inc) on the PS (HOME) key, in
 * every game PSP-Connect does not take online. (In one it does, PSP-Connect's plugin is in the
 * game, and its own menu, the same with its chat, opens instead: this one stays closed.)
 *
 * What it shows: the suite's plugins in the game (this one, and PSP-Projector's), the game's
 * name, the volume, the clock and the battery; holding START for 3 seconds quits the game.
 *
 * How:
 *   - The PSP's own HOME menu ("Quit the game?") is kept away the way PSP-Connect does it: the
 *     game's exit callback is not handed to the firmware (its registration is answered here),
 *     so the firmware has nothing to show that menu for. It is kept, and quitting from this menu
 *     calls it, as the firmware would: the game ends the way it chose (a reader saves its
 *     place). A game that has not ended EXIT_WAIT after that is ended (back to the home screen).
 *   - A thread reads the buttons every MENU_POLL_US, and opens and closes the menu on HOME.
 *     While the menu is open it draws on the picture on the screen after each vertical blank
 *     (for a game whose picture stands still).
 *   - The game's sceDisplaySetFrameBuf passes through here, and each new picture gets the menu
 *     before it is shown.
 *   - A program whose picture stands still (a reader between pages) draws nothing new when the
 *     menu closes, so what the menu drew would stay on its picture. Where no new picture has
 *     come for STILL_US, a copy of the one on the screen is kept while the menu is open, in
 *     memory the program has left free, and put back as the menu closes if the program has not
 *     shown another since.
 *   - While the menu is open the game reads no buttons and a stick at rest (main.c).
 *   - The menu's panels are drawn by the PSP's graphics chip (raven/rsui.h), whose lists have
 *     to lie in the game's memory: a block of RS_GE_MEMORY bytes is taken from it as the game
 *     starts. Without it the processor draws everything (without the veil over the game).
 */
#ifndef RS_TEST
#include <pspkernel.h>
#include <psploadexec_kernel.h>
#include <pspinit.h>
#endif
#include <pspsdk.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspimpose_driver.h>
#include <pspsysmem_kernel.h>
#include <string.h>
#include <stdio.h>
#include "sysctrl.h"
#include "draw.h"
#include "menu.h"
#include "raven/rsmenu.inc"

/* The display library's user functions (numbers that are the same in every firmware), and
   the exit callback's registration */
#define DISPLAY_MODULE              "sceDisplay_Service"
#define DISPLAY_LIBRARY             "sceDisplay"
#define NID_SET_FRAME_BUF           0x289D82FE  /* sceDisplaySetFrameBuf */
#define NID_GET_FRAME_BUF           0xEEDA2E54  /* sceDisplayGetFrameBuf */
#define NID_WAIT_VBLANK_START       0x984C27E7  /* sceDisplayWaitVblankStart */
#define LOADEXEC_MODULE             "sceLoadExec"
#define LOADEXEC_LIBRARY            "LoadExecForUser"
#define NID_REGISTER_EXIT_CALLBACK  0x4AC57943  /* sceKernelRegisterExitCallback */

/* PSP-Connect's plugin: while it is in the game, its menu is the one */
#define CONNECT_MODULE "ATPRO"

#define MENU_POLL_US 20000          /* how often the closed menu looks at the buttons */
#define EXIT_WAIT 3000000           /* how long a game has to end after its exit callback */
#define RAVEN_PATIENCE 8            /* new pictures with the GE busy before the processor draws */
#define STILL_US 150000             /* no new picture for this long: the picture stands still */

volatile int menu_open = 0;

static volatile unsigned int g_held;   /* START held towards quitting, in microseconds */

/* ---- one picture of the menu ------------------------------------------------------------- */

/* The pictures the menu drew on last, and what it showed there */
typedef struct {
    void *pixels;
    u32 stamp;
} RavenDrawn;

static RavenDrawn g_drawn[4];
static int g_drawn_next;
static int g_processor;     /* for as long as the menu stays open: the processor draws all */
static int g_misses;        /* new pictures in a row for which the GE was busy */
static int g_battery = -1;
static u32 g_battery_at;
static RavenMenu g_view;    /* (not on the game's small kernel stack) */

static void menu_all(RsScreen *screen)
{
    rs_veil(screen, 0, 0, RS_WIDTH, RS_HEIGHT);
    raven_menu_parts(screen, &g_view);
}

/* What the menu shows now */
static void menu_view(void)
{
    ScePspDateTime t;
    u32 now = (u32)sceKernelGetSystemTimeWide(), k1;
    int model = sceKernelGetModel();

    memset(&g_view, 0, sizeof(g_view));
    g_view.layout = LAYOUT_MENU;
    g_view.keys = RAVEN_KEYS_MENU;
    k1 = pspSdkSetK1(0);
    memset(&t, 0, sizeof(t));
    sceRtcGetCurrentClockLocalTime(&t);
    /* The battery, every five seconds (a PSP Go's is not shown) */
    if (model != 4 && (g_battery < 0 || now - g_battery_at > 5000000)) {
        g_battery_at = now;
        g_battery = scePowerIsBatteryExist() ? scePowerGetBatteryLifePercent() : 0;
        if (g_battery < 0)
            g_battery = 0;
    }
    g_view.volume = sceImposeGetParam(PSP_IMPOSE_MAIN_VOLUME);
    pspSdkSetK1(k1);
    g_view.hour = t.hour;
    g_view.minute = t.minute;
    g_view.battery = (model == 4) ? -1 : g_battery;
    g_view.held = g_held;
    /* HOME is written on the first two PSPs; from the PSP-3000 on the key shows PlayStation's sign */
    g_view.key = (model == 0 || model == 1) ? "HOME" : "PS";
    g_view.game = raven_game_name;
    raven_look_for_plugins(now);
    raven_find_calibrate(&g_view);
    raven_find_project(&g_view);
}

/* Draws the menu on a picture (see raven/rsui.h for the two passes, and the marks that tell a
   picture the menu is on already) */
static void menu_paint(const CANVAS *canvas)
{
    RsScreen screen;
    RavenDrawn *drawn = NULL;
    u32 stamp;
    int i, taken;

    if (!rs_open(&screen, canvas))
        return;
    menu_view();
    stamp = raven_menu_stamp(2166136261u, &g_view);
    for (i = 0; i < 4; i++)
        if (g_drawn[i].pixels == screen.pixels)
            drawn = &g_drawn[i];
    if (raven_marks(&screen, LAYOUT_MENU, 0)) {
        /* The menu is on this picture already */
        if (drawn != NULL && drawn->stamp == stamp)
            return;
        screen.fresh = 0;
    }

    /* The veil and the fills by the GE, if it is free */
    if (!g_processor) {
        taken = rs_ge_begin(&screen);
        if (taken > 0) {
            menu_all(&screen);
            taken = rs_ge_end(&screen);
            if (taken < 0) {
                /* The GE was not seen to finish: this picture is left as it is, and the
                   processor draws the next ones */
                g_processor = 1;
                return;
            }
        }
        if (taken > 0)
            g_misses = 0;
        else if (taken == 0 && ++g_misses < RAVEN_PATIENCE)
            return;
        else
            g_processor = 1;
    }
    /* The lettering, or all of it */
    menu_all(&screen);
    raven_marks(&screen, LAYOUT_MENU, 1);
    if (drawn == NULL) {
        drawn = &g_drawn[g_drawn_next];
        g_drawn_next = (g_drawn_next + 1) & 3;
        drawn->pixels = screen.pixels;
    }
    drawn->stamp = stamp;
}

#ifndef RS_TEST

static int (*peek_buttons)(cal_pad *pad, int count);
static int (*real_set_frame_buf)(void *top, int width, int format, int sync);
static int (*real_get_frame_buf)(void **top, int *width, int *format, int sync);
static int (*real_wait_vblank_start)(void);

static SceUID g_exit_callback = -1;    /* the game's, kept */
static volatile int g_drawing;         /* one picture at a time (the thread and the game's) */

/* A picture that stands still, kept while the menu is open (see the top of this file) */
static volatile u32 g_pictures;        /* new pictures the game has shown */
static volatile u32 g_picture_time;    /* when the last came */
static SceUID g_still = -1;            /* the copy's block of memory */
static void *g_still_top;              /* the picture it is a copy of */
static int g_still_width, g_still_format, g_still_size;
static u32 g_still_pictures;           /* g_pictures when it was copied */

/* A picture's address past the processor's cache: what the screen shows */
static void *uncached(void *top)
{
    return (void *)(((u32)top & 0x1FFFFFFF) | 0x40000000);
}

static int picture_size(int width, int format)
{
    return width * RS_HEIGHT * (format == PSP_DISPLAY_PIXEL_FORMAT_8888 ? 4 : 2);
}

/* Takes the right to draw (or to change the copy), unless the other side has it */
static int drawing_take(void)
{
    int intr = sceKernelCpuSuspendIntr();
    int mine = !g_drawing;

    if (mine)
        g_drawing = 1;
    sceKernelCpuResumeIntr(intr);
    return mine;
}

/* Whether interrupts are let through: not in an interrupt handler, nor where a game shut them
   out. There the menu does not draw (the thread draws a moment later). */
static int interrupts_on(void)
{
    int ret;
    asm volatile("mfic %0, $0\n"
                 "nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\n"
                 : "=r"(ret));
    return ret;
}

/* Draws on one picture, unless another picture is being drawn on right now. `still`: a new
   picture after the game's stood still, which the kept copy becomes. */
static void menu_draw(void *top, int width, int format, int still)
{
    CANVAS canvas;

    if (!menu_open || top == NULL || width <= 0 || !interrupts_on())
        return;
    if (!drawing_take())
        return;
    canvas.buffer = top;
    canvas.lineWidth = width;
    canvas.pixelFormat = format;
    canvas.width = RS_WIDTH;
    canvas.height = RS_HEIGHT;
    canvas.scale = 1;
    if (menu_open) {
        if (still && g_still >= 0 && picture_size(width, format) == g_still_size) {
            memcpy(sceKernelGetBlockHeadAddr(g_still), uncached(top), g_still_size);
            g_still_top = top;
            g_still_width = width;
            g_still_format = format;
            g_still_pictures = g_pictures;
        }
        menu_paint(&canvas);
    }
    g_drawing = 0;
}

/* ---- the hooks --------------------------------------------------------------------------- */

/* A new picture of the game: the menu goes on it before it is shown */
static int hook_set_frame_buf(void *top, int width, int format, int sync)
{
    u32 now = sceKernelGetSystemTimeLow();
    int still = now - g_picture_time >= STILL_US;

    g_picture_time = now;
    g_pictures++;
    menu_draw(top, width, format, still);
    return real_set_frame_buf(top, width, format, sync);
}

/* The game's exit callback is kept, not given to the firmware (see the top of this file) */
static int hook_register_exit_callback(int id)
{
    g_exit_callback = id;
    return 0;
}

/* ---- the thread -------------------------------------------------------------------------- */

/* The menu opens on a picture that has stood still: a copy of it is kept, where the game's
   memory has room for one (else the menu stays on that picture until the program draws again) */
static void still_keep(void)
{
    void *top = NULL;
    int width = 0, format = 0, size;
    SceUID block;

    if (g_pictures != 0 && sceKernelGetSystemTimeLow() - g_picture_time < STILL_US)
        return;
    if (real_get_frame_buf(&top, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE) < 0 || top == NULL
        || width <= 0 || width > 1024)
        return;
    size = picture_size(width, format);
    block = sceKernelAllocPartitionMemory(2, "Raven Suite still", PSP_SMEM_High, size, NULL);
    if (block < 0)
        return;
    memcpy(sceKernelGetBlockHeadAddr(block), uncached(top), size);
    g_still_top = top;
    g_still_width = width;
    g_still_format = format;
    g_still_size = size;
    g_still_pictures = g_pictures;
    g_still = block;
}

static void still_free(void)
{
    sceKernelFreePartitionMemory(g_still);
    g_still = -1;
}

/* The game moves again (new pictures come one after another): the copy is let go of */
static void still_let_go(void)
{
    if (g_still < 0 || g_pictures == g_still_pictures
        || sceKernelGetSystemTimeLow() - g_picture_time >= STILL_US || !drawing_take())
        return;
    if (g_still >= 0)
        still_free();
    g_drawing = 0;
}

/* The menu has closed: the still picture is put back, if the game has not shown another */
static void still_put_back(void)
{
    void *top = NULL;
    int width = 0, format = 0;

    if (g_still < 0)
        return;
    if (g_pictures == g_still_pictures
        && real_get_frame_buf(&top, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE) >= 0
        && top == g_still_top && width == g_still_width && format == g_still_format)
        memcpy(uncached(top), sceKernelGetBlockHeadAddr(g_still), g_still_size);
    still_free();
}

static void menu_close(void)
{
    menu_open = 0;
    g_held = 0;
    /* What held while it was open is over */
    while (g_drawing)
        sceKernelDelayThread(1000);
    still_put_back();
    g_processor = 0;
    g_misses = 0;
}

/* START was held long enough: the game is asked to end, as the firmware's HOME menu asks it */
static void menu_quit(void)
{
    if (g_exit_callback >= 0) {
        sceKernelNotifyCallback(g_exit_callback, 0);
        sceKernelDelayThread(EXIT_WAIT);
    }
    sceKernelExitVSHVSH(NULL);
}

/* The picture on the screen now, drawn on */
static void menu_draw_shown(void)
{
    void *top = NULL;
    int width = 0, format = 0;

    if (real_get_frame_buf(&top, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE) >= 0)
        menu_draw(top, width, format, 0);
}

static int menu_thread(SceSize args, void *argp)
{
    u32 previous = 0, start = 0;
    int holding = 0;

    (void)args;
    (void)argp;
    for (;;) {
        cal_pad pad;
        u32 buttons = 0;

        /* The firmware's own reading, as the kernel sees it: with HOME */
        if (peek_buttons(&pad, 1) > 0)
            buttons = pad.buttons;

        if ((buttons & PSP_CTRL_HOME) != 0 && (previous & PSP_CTRL_HOME) == 0 && !holding) {
            if (menu_open)
                menu_close();
            else if (sceKernelFindModuleByName(CONNECT_MODULE) == NULL) {
                /* (PSP-Connect's menu opens instead, where its plugin is in the game) */
                raven_game_read();
                still_keep();
                menu_open = 1;
            }
        }
        previous = buttons;

        if (!menu_open) {
            holding = 0;
            sceKernelDelayThread(MENU_POLL_US);
            continue;
        }

        /* START held for EXIT_HOLD quits the game */
        if ((buttons & PSP_CTRL_START) != 0) {
            u32 now = sceKernelGetSystemTimeLow();
            if (!holding) {
                holding = 1;
                start = now;
            }
            g_held = now - start;
            if (g_held >= EXIT_HOLD)
                menu_quit();
        } else {
            holding = 0;
            g_held = 0;
        }

        /* Once a frame, the picture on the screen (one the game has not drawn again keeps
           the menu, and shows its clock and START's bar move) */
        real_wait_vblank_start();
        still_let_go();
        menu_draw_shown();
    }
    return 0;
}

/* ---- start --------------------------------------------------------------------------------- */

static int file_exists(const char *path)
{
    SceIoStat stat;
    return sceIoGetstat(path, &stat) >= 0;
}

/* The block of the game's memory for the GE's lists (raven/rsui.h), taken before the game
   counts what is free */
static void menu_memory(void)
{
    SceUID block = sceKernelAllocPartitionMemory(2, "Raven Suite menu", PSP_SMEM_High, RS_GE_MEMORY, NULL);

    if (block >= 0)
        rs_ge_memory(sceKernelGetBlockHeadAddr(block), RS_GE_MEMORY);
}

int menu_start(int (*peek)(cal_pad *pad, int count))
{
    u32 set_frame_buf, register_exit;
    SceUID thread;

    /* Games and homebrew only (not the home screen, where the plugin may be on too). Where HOME
       is not the PSP's own (a PS Vita), or the PSP's home screen is not there to go back to
       (ARK-4 as the PSP's only firmware), the PSP's own HOME menu stays. */
    if (sceKernelInitKeyConfig() != PSP_INIT_KEYCONFIG_GAME)
        return -1;
    if (!file_exists("flash0:/kd/usb.prx") || !file_exists("flash0:/vsh/module/vshmain.prx"))
        return -1;
    peek_buttons = peek;
    set_frame_buf = sctrlHENFindFunction(DISPLAY_MODULE, DISPLAY_LIBRARY, NID_SET_FRAME_BUF);
    real_get_frame_buf = (void *)sctrlHENFindFunction(DISPLAY_MODULE, DISPLAY_LIBRARY, NID_GET_FRAME_BUF);
    real_wait_vblank_start = (void *)sctrlHENFindFunction(DISPLAY_MODULE, DISPLAY_LIBRARY, NID_WAIT_VBLANK_START);
    register_exit = sctrlHENFindFunction(LOADEXEC_MODULE, LOADEXEC_LIBRARY, NID_REGISTER_EXIT_CALLBACK);
    if (peek == NULL || set_frame_buf == 0 || real_get_frame_buf == NULL || real_wait_vblank_start == NULL || register_exit == 0)
        return -1;
    real_set_frame_buf = (void *)set_frame_buf;

    thread = sceKernelCreateThread("raven_menu", menu_thread, 0x10, 0x4000, 0, NULL);
    if (thread < 0)
        return -1;
    menu_memory();
    sctrlHENPatchSyscall((void *)set_frame_buf, hook_set_frame_buf);
    sctrlHENPatchSyscall((void *)register_exit, hook_register_exit_callback);
    sceKernelStartThread(thread, 0, NULL);
    return 0;
}

#endif /* RS_TEST */
