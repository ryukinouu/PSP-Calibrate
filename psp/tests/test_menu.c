/*
 * The in-game menu's drawing on a PC (psp/plugin/menu.c, Raven Suite's menu in raven/): what it
 * shows, that it leaves the middle of the game's picture alone, and that drawing it again on
 * the same picture changes nothing. The picture here is not in video memory, so the processor
 * draws all of the menu, without the veil (how the graphics chip draws its part is tried by
 * PSP-Connect's preview, with the same raven/rsui.c).
 *
 * Usage: test_menu [folder]  (with a folder, the pictures are written there as PPM)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pspge.h>
#include "../plugin/menu.c"

static s64 now_us = 60000000;
static int calibrate = 1, projector = 0, model = 8, volume = 21, battery = 78;
static int failures;

/* ---- the PSP, as the menu asks it ---- */

int sceKernelGetSystemTime(SceKernelSysClock *t) { t->low = (u32)now_us; t->hi = (u32)(now_us >> 32); return 0; }
s64 sceKernelGetSystemTimeWide(void) { return now_us; }
int sceKernelGetModel(void) { return model; }
int scePowerIsBatteryExist(void) { return 1; }
int scePowerGetBatteryLifePercent(void) { return battery; }
int sceImposeGetParam(int param) { (void)param; return volume; }

int sceRtcGetCurrentClockLocalTime(ScePspDateTime *t)
{
    memset(t, 0, sizeof(*t));
    t->hour = 21;
    t->minute = 47;
    return 0;
}

int rs_test_module(const char *name) { return projector && strcmp(name, "PSPProjector") == 0; }
int rs_test_calibrate(void) { return calibrate; }

/* A PARAM.SFO with DISC_ID and TITLE, the title with the marks titles often have; and the disc
   image the game runs from */
static const char *sfo_title = "Monster Hunter\xC2\xAE Freedom Unite\xE2\x84\xA2";
static const char *image = NULL;

const char *rs_test_image(void) { return image; }

int rs_test_sfo(char *buffer, int size)
{
    static const char id[] = "ULUS10391";
    int title_size = (int)strlen(sfo_title) + 1;
    int keys = 20 + 2 * 16, values = keys + 16;

    if (size < 256)
        return 0;
    memset(buffer, 0, 256);
    memcpy(buffer, "\0PSF", 4);
    buffer[4] = 1;
    buffer[8] = (char)keys;
    buffer[12] = (char)values;
    buffer[16] = 2;
    memcpy(buffer + keys, "DISC_ID\0TITLE", 14);
    buffer[24] = sizeof(id);
    buffer[36] = 8;
    buffer[40] = (char)title_size;
    buffer[48] = 16;
    memcpy(buffer + values, id, sizeof(id));
    memcpy(buffer + values + 16, sfo_title, (size_t)title_size);
    return 256;
}

/* ---- the game's picture ---- */

#define STRIDE 512
static u8 video[STRIDE * 272 * 4];

void *rs_test_pixels(void *buffer) { return buffer; }
/* Not video memory: the graphics chip is not asked */
u32 rs_test_address(const void *memory) { return 0x08800000u + (u32)((uintptr_t)memory & 0xFFFFFu); }
int rs_test_ge_enqueue(const void *list, void *stall, int cbid, PspGeListArgs *arg) { (void)list; (void)stall; (void)cbid; (void)arg; return -1; }
int rs_test_ge_list_sync(int id, int mode) { (void)id; (void)mode; return 0; }
int rs_test_ge_draw_sync(int mode) { (void)mode; return 0; }
void rs_test_cache(const void *memory, unsigned int size) { (void)memory; (void)size; }

/* A sky over a field, as 0xAABBGGRR */
static u32 sky(int x, int y)
{
    u32 r = (u32)(40 + y / 4), g = (u32)(60 + y / 3), b = (u32)(140 + x / 8);
    if (y > 180)
        r = 30, g = (u32)(90 + x / 10), b = 40;
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static void game(void)
{
    int x, y;
    for (y = 0; y < 272; y++)
        for (x = 0; x < STRIDE; x++)
            ((u32 *)video)[y * STRIDE + x] = sky(x, y);
}

static CANVAS canvas(void)
{
    CANVAS c;
    c.width = 480;
    c.height = 272;
    c.lineWidth = STRIDE;
    c.pixelFormat = PSP_DISPLAY_PIXEL_FORMAT_8888;
    c.scale = 1;
    c.buffer = (u32 *)video;
    return c;
}

static void paint(void)
{
    CANVAS c = canvas();
    menu_paint(&c);
}

static int marked(void)
{
    CANVAS c = canvas();
    RsScreen s;
    return rs_open(&s, &c) && raven_marks(&s, LAYOUT_MENU, 0);
}

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("FAILED  %s\n", what);
        failures++;
    }
}

static const char *folder;

static void save(const char *name)
{
    char path[512];
    FILE *f;
    int x, y;

    if (folder == NULL)
        return;
    snprintf(path, sizeof(path), "%s/%s.ppm", folder, name);
    f = fopen(path, "wb");
    if (f == NULL)
        return;
    fprintf(f, "P6\n480 272\n255\n");
    for (y = 0; y < 272; y++)
        for (x = 0; x < 480; x++) {
            u32 p = ((u32 *)video)[y * STRIDE + x];
            fputc((int)(p & 0xFF), f);
            fputc((int)((p >> 8) & 0xFF), f);
            fputc((int)((p >> 16) & 0xFF), f);
        }
    fclose(f);
}

/* The name the menu shows for a game with this title, run from this disc image (or none) */
static void named(const char *title, const char *from, const char *want)
{
    sfo_title = title;
    image = from;
    raven_game_known = 0;
    raven_game_read();
    check(strcmp(raven_game_name, want) == 0, want);
}

static void plain(const char *in, const char *want)
{
    char out[64];
    int ok = raven_plain_name(out, sizeof(out), (const unsigned char *)in, (int)strlen(in) + 1, 0);
    if (want == NULL)
        check(!ok, in);
    else
        check(ok && strcmp(out, want) == 0, want);
}

int main(int argc, char **argv)
{
    static u8 before[sizeof(video)];

    if (argc > 1)
        folder = argv[1];

    /* The game's name, in the menu's letters */
    raven_game_read();
    check(strcmp(raven_game_name, "Monster Hunter Freedom Unite") == 0, "the game's name from its PARAM.SFO");
    plain("Tactics Ogre\xE2\x84\xA2", "Tactics Ogre");
    plain("Patapon\xC2\xAE 2", "Patapon 2");
    plain("Don\xE2\x80\x99t Stop \xE2\x80\x93 Now", "Don't Stop - Now");
    plain("Two\nLines", "Two Lines");
    plain("\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88", NULL);
    plain("BLAZBLUE CONTINUUM SHIFT \xE2\x85\xA1", "BLAZBLUE CONTINUUM SHIFT II");
    plain("Phantasy Star Portable 2\xE2\x88\x9E", "Phantasy Star Portable 2 Infinity");
    plain("Pok\xC3\xA9mon \xC3\x9C\xC3\x9F", "Pokemon Uss");
    plain("\xEF\xBC\xA1\xEF\xBC\xA2\xE3\x80\x80" "C", "AB C");
    plain("Cut\xE2", NULL);
    /* A Japanese title: the disc image's name, else the title's start, else the disc ID */
    named("\xE3\x82\xB7\xE3\x83\xA3\xE3\x82\xA4", "ms0:/ISO/Shining Blade.iso", "Shining Blade");
    named("\xE3\x82\xB7\xE3\x83\xA3\xE3\x82\xA4", "ms0:/ISO/Shining Blade", "Shining Blade");
    named("BULE ROSES\xEF\xBD\x9E\xE5\xA6\x96\xE7\xB2\xBE", NULL, "BULE ROSES");
    named("\xE3\x82\xB7\xE3\x83\xA3+ \xE3\x82\xA4", NULL, "ULUS10391");
    named("BLAZBLUE CONTINUUM SHIFT \xE2\x85\xA1", "ms0:/ISO/bb.iso", "BLAZBLUE CONTINUUM SHIFT II");
    named("Monster Hunter\xC2\xAE Freedom Unite\xE2\x84\xA2", NULL, "Monster Hunter Freedom Unite");

    /* The menu: the plugin bars, the game and the volume, the footer; the middle left alone */
    game();
    paint();
    check(marked(), "the menu's marks are on the picture");
    check(((u32 *)video)[136 * STRIDE + 240] == sky(240, 136), "the middle of the picture is the game's");
    check(((u32 *)video)[20 * STRIDE + 240] != sky(240, 20), "the header is drawn");
    memcpy(before, video, sizeof(video));
    paint();
    paint();
    check(memcmp(before, video, sizeof(video)) == 0, "drawing again changes nothing");
    save("01-menu");

    /* Something changes: it is drawn */
    calibrate = 0;
    projector = 1;
    paint();
    check(memcmp(before, video, sizeof(video)) != 0, "a change is drawn on the same picture");
    game();
    paint();
    save("02-not-calibrated-with-project");
    calibrate = 1;
    projector = 0;

    /* START held towards quitting */
    g_held = 1900000;
    game();
    paint();
    save("03-quitting");
    g_held = 0;

    /* A PSP that names its key HOME; a PSP Go, whose battery is not shown */
    model = 1;
    game();
    paint();
    save("04-home-key");
    model = 4;
    game();
    paint();
    save("05-psp-go");
    model = 8;

    printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
    return failures != 0;
}
