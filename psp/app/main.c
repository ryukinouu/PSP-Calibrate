/*
 * PSP-Calibrate's calibration app: shows the stick as it is and as games will get it,
 * measures it (let go, turned round, let go from every side), and saves what it measured to
 * the settings file the plugin reads when a game starts. Also adjusts the correction.
 *
 * The screen: the stick's gate on the left (a ring = the stick as it is, a dot = what games
 * get, the shaded middle = the dead zone, a box = where the stick stays after a let-go and
 * reads as let go), and the step or the menu on the right.
 */
#include <pspkernel.h>
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "gfx.h"
#include "input.h"
#include "measure.h"
#include "store.h"
#include "../common/cal_core.h"
#include "../common/cal_link.h"

PSP_MODULE_INFO("Calibrate", 0, 0, 3);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(1024);

enum { SCR_HOME, SCR_CALIB, SCR_RESULT, SCR_ADJUST };
enum { ROW_DEADZONE, ROW_STRENGTH, ROW_REACH, ROW_SMOOTHING, ROW_RELEASE, ROW_RECENTER, ROWS };

/* The stick's gate. */
#define VIEW_X 10
#define VIEW_Y 40
#define VIEW_W 198
#define VIEW_H 200
#define GATE_X 109.0f
#define GATE_Y 140.0f
#define GATE_R 74.0f

/* The step or the menu. */
#define PANEL_X 218
#define PANEL_W 252
#define TEXT_X (PANEL_X + 14)
#define TEXT_W (PANEL_W - 28)

static const char *const SMOOTHING[] = {"Off", "Light", "Medium", "Strong"};

static struct {
    int screen, dirty, menu, row;
    char app_dir[192];
    cal_settings saved;       /* as in the file (the defaults if there is none) */
    int saved_state;
    int saved_now;              /* saved since the app started */
    cal_settings work;        /* being calibrated or adjusted */
    int result_ok;
    measure meas;
    cal_map map;              /* the correction the gate shows */
    cal_settings shown;       /* ...and the settings it is from */
    cal_state state;
    int plugin_files, plugin_key;
    int sectors_key, release_key;
    char toast[96];
    int toast_frames;
    color toast_color;
    input_state in;
    SceUID log;
} g;

/* ---- start and end -------------------------------------------------------------------------- */

static int exit_callback(int a, int b, void *c)
{
    (void)a; (void)b; (void)c;
    sceKernelExitGame();
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    int id;

    (void)args; (void)argp;
    id = sceKernelCreateCallback("Exit", exit_callback, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void)
{
    SceUID th = sceKernelCreateThread("ExitThread", callback_thread, 0x11, 0xFA0, 0, NULL);

    if (th >= 0)
        sceKernelStartThread(th, 0, NULL);
}

static void use_map(const cal_settings *s, int active)
{
    cal_prepare(&g.map, active ? s : NULL);
    if (active && s)
        g.shown = *s;
    cal_reset(&g.state);
    g.dirty = 1;
}

static void toast(const char *text, color c)
{
    snprintf(g.toast, sizeof(g.toast), "%s", text);
    g.toast_color = c;
    g.toast_frames = 240;
}

/* ---- the gate ------------------------------------------------------------------------------- */

static float to_sx(int raw)
{
    return GATE_X + (raw - 128) * GATE_R / 128.0f;
}

static float to_sy(int raw)
{
    return GATE_Y + (raw - 128) * GATE_R / 128.0f;
}

/* A box on the gate, from raw readings: shaded inside, outlined. */
static void draw_box(int lo_x, int hi_x, int lo_y, int hi_y, int fill, int line)
{
    float x0 = to_sx(lo_x), x1 = to_sx(hi_x + 1), y0 = to_sy(lo_y), y1 = to_sy(hi_y + 1);

    if (fill)
        gfx_rect((int)x0, (int)y0, (int)(x1 - x0 + 0.5f), (int)(y1 - y0 + 0.5f), C_ACCENT, fill);
    gfx_line(x0, y0, x1, y0, 1, C_ACCENT, line);
    gfx_line(x1, y0, x1, y1, 1, C_ACCENT, line);
    gfx_line(x1, y1, x0, y1, 1, C_ACCENT, line);
    gfx_line(x0, y1, x0, y0, 1, C_ACCENT, line);
}

static void draw_gate_static(void)
{
    int px, py;

    gfx_card(VIEW_X, VIEW_Y, VIEW_W, VIEW_H);
    gfx_circle(GATE_X, GATE_Y, GATE_R, C_INK1, 256);
    /* The dead zone: where the stick, as it is, reads as centred. */
    if (g.map.active && g.map.strength > 0)
        for (py = (int)(GATE_Y - GATE_R); py <= (int)(GATE_Y + GATE_R); py++)
            for (px = (int)(GATE_X - GATE_R); px <= (int)(GATE_X + GATE_R); px++) {
                float dx = px + 0.5f - GATE_X, dy = py + 0.5f - GATE_Y;
                int rx, ry, ox, oy, dead;
                if (dx * dx + dy * dy > GATE_R * GATE_R)
                    continue;
                rx = 128 + (int)(dx * 128 / GATE_R);
                ry = 128 + (int)(dy * 128 / GATE_R);
                rx = rx < 0 ? 0 : rx > 255 ? 255 : rx;
                ry = ry < 0 ? 0 : ry > 255 ? 255 : ry;
                cal_correct(&g.map, rx, ry, &ox, &oy, &dead);
                if (dead)
                    gfx_blend(px, py, C_ACCENT, 76);
            }
    gfx_line(GATE_X - GATE_R, GATE_Y, GATE_X + GATE_R, GATE_Y, 1, C_WHITE, 16);
    gfx_line(GATE_X, GATE_Y - GATE_R, GATE_X, GATE_Y + GATE_R, 1, C_WHITE, 16);
    gfx_ring(GATE_X, GATE_Y, GATE_R, 1.5f, C_WHITE, 40);
    /* Where the stick stayed after the let-goes (filled), and the margin round it where it
       reads as let go after one (outlined). */
    if (g.map.active && g.map.strength > 0) {
        int d;
        for (d = 0; d < CAL_DIRS; d++)
            if ((g.map.traps >> d) & 1) {
                const cal_band *b = &g.shown.stuck[d];
                const cal_trap *t = &g.map.trap[d];
                draw_box(t->out_lo_x, t->out_hi_x, t->out_lo_y, t->out_hi_y, 0, 70);
                draw_box(b->lo_x, b->hi_x, b->lo_y, b->hi_y, 110, 200);
            }
    }
}

/* The direction the let-go step asks for, on the rim. */
static void draw_wanted(void)
{
    int d = measure_wanted(&g.meas);
    float a = d * 0.78539816f;

    if (d < 0)
        return;
    gfx_arc(GATE_X, GATE_Y, GATE_R + 8, 5, a - 0.32f, a + 0.32f, C_ACCENT, 256);
    gfx_line(GATE_X + 20 * cosf(a), GATE_Y + 20 * sinf(a), GATE_X + (GATE_R - 6) * cosf(a),
             GATE_Y + (GATE_R - 6) * sinf(a), 2, C_ACCENT, 90);
}

/* The 16 directions of the range step, round the gate: dim until reached. */
static void draw_sectors(void)
{
    int i, k;

    for (i = 0; i < MEASURE_SECTORS; i++) {
        int visits = g.meas.sector_visits[i];
        color c = visits ? C_ACCENT : C_WHITE;
        int alpha = visits ? (visits >= ROUND_TURNS ? 256 : 110 + visits * 50) : 26;
        float a0 = i * 6.2831853f / MEASURE_SECTORS + 0.07f, a1 = (i + 1) * 6.2831853f / MEASURE_SECTORS - 0.07f;
        float r = GATE_R + 7;

        for (k = 0; k < 3; k++) {
            float b0 = a0 + (a1 - a0) * k / 3, b1 = a0 + (a1 - a0) * (k + 1) / 3;
            gfx_line(GATE_X + r * cosf(b0), GATE_Y + r * sinf(b0), GATE_X + r * cosf(b1), GATE_Y + r * sinf(b1), 3, c, alpha);
        }
    }
}

static void draw_gate_dynamic(int show_games)
{
    unsigned char cx = (unsigned char)g.in.x, cy = (unsigned char)g.in.y;
    float rx = to_sx(g.in.x), ry = to_sy(g.in.y);
    char text[48];

    snprintf(text, sizeof(text), "Stick %d, %d", g.in.x, g.in.y);
    gfx_text(&font_s, VIEW_X + 12, VIEW_Y + 20, text, C_TEXT2);
    if (show_games) {
        cal_apply(&g.map, &g.state, &cx, &cy, g.in.time, NULL);
        if (g.state.stuck >= 0) {
            const cal_trap *t = &g.map.trap[g.state.stuck];
            draw_box(t->out_lo_x, t->out_hi_x, t->out_lo_y, t->out_hi_y, 0, 256);
            gfx_text(&font_s, VIEW_X + 12, VIEW_Y + VIEW_H - 10, "Let go: read as centred", C_ACCENT);
        }
        snprintf(text, sizeof(text), "Games %d, %d", cx, cy);
        gfx_text_right(&font_s, VIEW_X + VIEW_W - 12, VIEW_Y + 20, text, C_ACCENT);
        if (cx != g.in.x || cy != g.in.y)
            gfx_line(rx, ry, to_sx(cx), to_sy(cy), 1.5f, C_ACCENT, 100);
    }
    gfx_ring(rx, ry, 5.5f, 2, C_TEXT2, 230);
    if (show_games)
        gfx_circle(to_sx(cx), to_sy(cy), 5, C_ACCENT, 256);
}

/* ---- pieces --------------------------------------------------------------------------------- */

static void draw_footer(const char *hints)
{
    gfx_rect(0, 248, SCR_W, 24, C_INK0, 256);
    gfx_text(&font_s, 12, 264, hints, C_TEXT3);
}

static int plugin_key(void)
{
    return (g.in.plugin ? 2000 : 0) + (g.saved_now ? 1000 : 0) + g.in.plugin_state * 4 + g.plugin_files +
           g.in.plugin_version * 4096;
}

static void plugin_note(const char **text, color *c, const char **pill, color *pill_color)
{
    int settings = CAL_ST_SETTINGS(g.in.plugin_state);

    if (g.in.plugin && g.in.plugin_version < CAL_PLUGIN_VERSION) {
        /* Version 0.1.0's plugin cannot read this version's settings, and leaves the stick as
           it is. */
        *pill = "Plugin out of date";
        *pill_color = C_WARN;
        *c = C_WARN;
        *text = "The plugin on the PSP is an older version. Install this one with PSP-Calibrate on a PC.";
        return;
    }
    if (g.in.plugin) {
        *pill = "Plugin on";
        *pill_color = C_OK;
        if (g.saved_now) {
            /* The plugin read the settings as this app started; it reads them again when a
               game starts. */
            *text = "The plugin is on: games started from now on get the new settings.";
            *c = C_TEXT2;
        } else if (settings == CAL_OK) {
            *text = "The plugin is on: games get the corrected stick.";
            *c = C_TEXT2;
        } else if (settings == CAL_MISSING) {
            *text = "The plugin is on and waits for a calibration.";
            *c = C_WARN;
        } else {
            *text = "The plugin is on but cannot read settings.txt, so it leaves the stick as it is.";
            *c = C_DANGER;
            *pill_color = C_DANGER;
        }
        return;
    }
    *c = C_WARN;
    *pill_color = C_WARN;
    switch (g.plugin_files) {
    case PLUGIN_MISSING:
        *pill = "Plugin not installed";
        *text = "The plugin is not installed. Install it with PSP-Calibrate on a PC.";
        break;
    case PLUGIN_LISTED_ON:
        *pill = "Plugin not running";
        *text = "The plugin is listed as on but is not running. Was L held as the app started?";
        break;
    default:
        *pill = "Plugin off";
        *text = "The plugin is off. Turn it on with the PC app or in ARK-4's plugin manager.";
        break;
    }
}

static void draw_header(void)
{
    const char *note, *pill;
    color c, pill_color;
    int w;

    gfx_rect(0, 0, SCR_W, 30, C_INK0, 256);
    gfx_round_rect(10, 6, 19, 19, 5, C_ACCENT, 256);
    gfx_ring(19.5f, 15.5f, 5.2f, 1.6f, C_INK0, 256);
    gfx_circle(19.5f, 15.5f, 1.9f, C_INK0, 256);
    gfx_text(&font_mb, 37, 20, "Calibrate", C_TEXT);
    plugin_note(&note, &c, &pill, &pill_color);
    w = gfx_text_width(&font_s, pill);
    gfx_round_rect((float)(SCR_W - 10 - w - 26), 7, (float)(w + 26), 17, 8.5f, C_WHITE, 20);
    gfx_circle((float)(SCR_W - 10 - w - 14), 15.5f, 3, pill_color, 256);
    gfx_text(&font_s, SCR_W - 10 - w - 8, 20, pill, C_TEXT2);
}

static void label(const char *text, color c)
{
    gfx_text(&font_s, TEXT_X, 60, text, c);
}

/* A row of the result and adjust screens: a name, and its value to the right. */
static void value_row(int y, const char *name, const char *value, int selected, int changeable)
{
    int right = PANEL_X + PANEL_W - 14;

    if (selected) {
        gfx_round_rect(PANEL_X + 6, (float)(y - 18), PANEL_W - 12, 26, 7, C_INK3, 256);
        gfx_round_rect(PANEL_X + 9, (float)(y - 11), 3, 12, 1.5f, C_ACCENT, 256);
    }
    gfx_text(&font_m, TEXT_X + 4, y, name, selected ? C_TEXT : C_TEXT2);
    if (selected && changeable) {
        int w = gfx_text_width(&font_mb, value);
        gfx_triangle_mark((float)right - 4, (float)y - 5, 8, 1, C_ACCENT);
        gfx_text(&font_mb, right - 14 - w, y, value, C_TEXT);
        gfx_triangle_mark((float)(right - 24 - w), (float)y - 5, 8, 0, C_ACCENT);
    } else {
        gfx_text_right(&font_mb, right, y, value, selected ? C_TEXT : C_TEXT2);
    }
}

/* ---- the screens: what stays the same ----------------------------------------------------- */

/* Where the stick stays off after a let-go, in words: "after down", "after 2 sides" or "nowhere". */
static void stays_off(const cal_settings *s, char *text, int size)
{
    int d, n = 0, last = 0;

    for (d = 0; d < CAL_DIRS; d++)
        if (s->stuck[d].set) {
            n++;
            last = d;
        }
    if (n == 0)
        snprintf(text, size, "nowhere");
    else if (n == 1)
        snprintf(text, size, "after %s", CAL_DIR_WORDS[last]);
    else
        snprintf(text, size, "after %d sides", n);
}

static void deadzone_text(const cal_settings *s, char *text, int size)
{
    snprintf(text, size, s->format == 1 ? "%d%%" : "+%d%%", s->deadzone);
}

static void draw_home(void)
{
    char text[96];
    const char *note, *pill;
    color c, pill_color;
    static const char *const items[2] = {"Calibrate", "Adjust"};
    static const char *const hints[2] = {"about two minutes", "dead zone, strength"};
    int i;

    gfx_card(PANEL_X, VIEW_Y, PANEL_W, 102);
    label("CALIBRATION", C_TEXT3);
    if (g.saved_state == CAL_OK) {
        gfx_text(&font_l, TEXT_X, 86, "Calibrated", C_TEXT);
        if (g.saved.date[0]) {
            snprintf(text, sizeof(text), "Measured %s", g.saved.date);
            gfx_text(&font_s, TEXT_X, 106, text, C_TEXT3);
        }
        if (g.saved.format == 1) {
            gfx_text(&font_s, TEXT_X, 106, "Measured by version 0.1.0: calibrate again", C_WARN);
            snprintf(text, sizeof(text), "Rest point %d, %d  " T_MIDDOT "  Dead zone %d%%", g.saved.center_x,
                     g.saved.center_y, g.saved.deadzone);
        } else {
            char where[32];
            stays_off(&g.saved, where, sizeof(where));
            snprintf(text, sizeof(text), "Rest point %d, %d  " T_MIDDOT "  Stays off %s", g.saved.center_x,
                     g.saved.center_y, where);
        }
        gfx_text(&font_s, TEXT_X, 126, text, C_TEXT2);
    } else if (g.saved_state == CAL_MISSING) {
        gfx_text(&font_l, TEXT_X, 86, "Not calibrated yet", C_TEXT);
        gfx_text_wrap(&font_s, TEXT_X, 106, TEXT_W, 16,
                      "Choose Calibrate. Until then the plugin leaves the stick as it is.", C_TEXT2);
    } else {
        gfx_text(&font_l, TEXT_X, 86, "Settings damaged", C_DANGER);
        gfx_text_wrap(&font_s, TEXT_X, 106, TEXT_W, 16,
                      "settings.txt could not be read, so the stick is left as it is. Calibrate again.", C_TEXT2);
    }

    for (i = 0; i < 2; i++) {
        int y = 152 + i * 30, enabled = i == 0 || g.saved_state == CAL_OK;
        if (g.menu == i) {
            gfx_round_rect(PANEL_X, (float)y, PANEL_W, 26, 7, C_INK3, 256);
            gfx_round_rect(PANEL_X + 5, (float)(y + 7), 3, 12, 1.5f, C_ACCENT, 256);
        }
        gfx_text(&font_mb, PANEL_X + 16, y + 18, items[i], enabled ? C_TEXT : C_TEXT3);
        gfx_text_right(&font_s, PANEL_X + PANEL_W - 12, y + 17, enabled ? hints[i] : "calibrate first", C_TEXT3);
    }

    plugin_note(&note, &c, &pill, &pill_color);
    gfx_text_wrap(&font_s, PANEL_X + 2, 222, PANEL_W - 4, 15, note, c);
    draw_footer(T_CROSS " Choose    HOME Quit");
}

static void draw_calib(void)
{
    static const char *const titles[3] = {"Let go of the stick", "Turn it round", "Let go from every side"};
    static const char *const bodies[2] = {
        "Take your thumb off the stick and keep the PSP still while it measures where the stick rests.",
        "Push the stick all the way to the edge and turn it slowly round, three times.",
    };
    char body[160];
    static const char *const footers[3] = {
        T_CIRCLE " Cancel",
        T_CROSS " Done (once every way is reached)    " T_CIRCLE " Cancel",
        T_TRIANGLE " Skip this step    " T_CIRCLE " Cancel",
    };
    int step = g.meas.step > STEP_RELEASE ? STEP_RELEASE : g.meas.step, d = measure_wanted(&g.meas);
    char text[32];

    if (g.meas.step == STEP_RANGE)
        draw_sectors();
    if (g.meas.step == STEP_RELEASE)
        draw_wanted();
    gfx_card(PANEL_X, VIEW_Y, PANEL_W, 200);
    snprintf(text, sizeof(text), "STEP %d OF 3", step + 1);
    label(text, C_ACCENT);
    gfx_text(&font_l, TEXT_X, 88, titles[step], C_TEXT);
    if (step == STEP_RELEASE)
        snprintf(body, sizeof(body), "Push the stick all the way %s and let go. Wherever it stops counts, even away "
                 "from the middle.", d >= 0 ? CAL_DIR_WORDS[d] : "out");
    else
        snprintf(body, sizeof(body), "%s", bodies[step]);
    gfx_text_wrap(&font_m, TEXT_X, 112, TEXT_W, 19, body, C_TEXT2);
    draw_footer(footers[step]);
}

static void draw_result(void)
{
    char text[48];

    gfx_card(PANEL_X, VIEW_Y, PANEL_W, 200);
    if (!g.result_ok) {
        label("NOT SAVED", C_DANGER);
        gfx_text(&font_l, TEXT_X, 88, "That did not work", C_TEXT);
        gfx_text_wrap(&font_m, TEXT_X, 112, TEXT_W, 19,
                      "The stick did not reach far enough each way to be measured. Push it all the way "
                      "to the edge as you turn it round.", C_TEXT2);
        draw_footer(T_CROSS " Try again    " T_CIRCLE " Back");
        return;
    }
    label("MEASURED", C_ACCENT);
    gfx_text(&font_l, TEXT_X, 88, "Calibrated", C_TEXT);
    snprintf(text, sizeof(text), "%d, %d", g.work.center_x, g.work.center_y);
    value_row(116, "Rest point", text, 0, 0);
    snprintf(text, sizeof(text), "%d" T_DASH "%d, %d" T_DASH "%d", g.work.min_x, g.work.max_x, g.work.min_y, g.work.max_y);
    value_row(140, "Range", text, 0, 0);
    stays_off(&g.work, text, sizeof(text));
    value_row(164, "Stays off", text, 0, 0);
    deadzone_text(&g.work, text, sizeof(text));
    value_row(190, "Dead zone", text, 1, 1);
    gfx_text_wrap(&font_s, TEXT_X, 214, TEXT_W, 15,
                  "Try the stick: the amber dot is what games will get. Left and right change the dead zone.",
                  C_TEXT3);
    draw_footer(T_CROSS " Save    " T_CIRCLE " Discard");
}

static void row_text(int row, char *text, int size, const char **name, const char **about)
{
    switch (row) {
    case ROW_DEADZONE:
        *name = "Dead zone";
        deadzone_text(&g.work, text, size);
        *about = g.work.format == 1
                     ? "Around the rest point the stick reads as centred. Bigger stops more drift; smaller keeps small moves."
                     : "How much further than where it came back to the stick still reads as centred. Bigger "
                       "stops more drift; smaller keeps small moves.";
        break;
    case ROW_STRENGTH:
        *name = "Strength";
        snprintf(text, size, "%d%%", g.work.strength);
        *about = "How much of the correction games get. At 0%, games get the stick exactly as it is.";
        break;
    case ROW_REACH:
        *name = "Reach";
        snprintf(text, size, "%d%%", g.work.reach);
        *about = "Full tilt at this part of the measured travel. Lower it if the stick no longer reaches its edge.";
        break;
    case ROW_SMOOTHING:
        *name = "Smoothing";
        snprintf(text, size, "%s", SMOOTHING[g.work.smoothing]);
        *about = "Holds the stick steady through tiny flickers. It never slows down a real move.";
        break;
    case ROW_RELEASE: {
        int d, any = 0;
        for (d = 0; d < CAL_DIRS; d++)
            any |= g.work.stuck[d].set;
        *name = "After a let-go";
        snprintf(text, size, "%s", g.work.release ? "On" : "Off");
        *about = any ? "Reads the stick as let go where it stays off after a let-go (the box). A quick move that "
                       "stops right there reads as let go too."
                     : "Calibration found no side where the stick stays off after a let-go, so this changes nothing.";
        break;
    }
    default:
        *name = "Re-centre in games";
        snprintf(text, size, "%s", g.work.recenter ? "On" : "Off");
        *about = "Hold L + R + " T_TRIANGLE " for 2 seconds in a game, stick let go, to measure the rest point again.";
        break;
    }
}

static void draw_adjust(void)
{
    char text[32];
    const char *name, *about;
    int i;

    gfx_card(PANEL_X, VIEW_Y, PANEL_W, 200);
    label("ADJUST THE CORRECTION", C_TEXT3);
    for (i = 0; i < ROWS; i++) {
        row_text(i, text, sizeof(text), &name, &about);
        value_row(84 + i * 22, name, text, i == g.row, 1);
    }
    row_text(g.row, text, sizeof(text), &name, &about);
    gfx_text_wrap(&font_s, TEXT_X, 214, TEXT_W, 15, about, C_TEXT3);
    draw_footer(T_CROSS " Save    " T_CIRCLE " Back    Left and right change it");
}

static void draw_static(void)
{
    gfx_clear(C_INK1);
    draw_header();
    draw_gate_static();
    switch (g.screen) {
    case SCR_HOME:
        draw_home();
        break;
    case SCR_CALIB:
        draw_calib();
        break;
    case SCR_RESULT:
        draw_result();
        break;
    default:
        draw_adjust();
        break;
    }
}

/* ---- the screens: what moves ---------------------------------------------------------------- */

static void draw_progress(void)
{
    char text[64];
    int progress = measure_progress(&g.meas), i;
    color c = C_TEXT2;
    static const char *const phase[4] = {"Push it to the edge" T_ELLIPSIS, T_ELLIPSIS "and let it go.",
                                         "Coming to rest" T_ELLIPSIS, "Measuring where it stays" T_ELLIPSIS};

    gfx_round_rect(TEXT_X, 196, TEXT_W, 6, 3, C_INK4, 256);
    if (progress > 0)
        gfx_round_rect(TEXT_X, 196, (float)(TEXT_W * progress / 100 < 6 ? 6 : TEXT_W * progress / 100), 6, 3, C_ACCENT, 256);
    switch (g.meas.step) {
    case STEP_REST:
        if (g.meas.rest_restarts > 0 && g.meas.rest_n < 40) {
            snprintf(text, sizeof(text), "The stick moved. Let it rest.");
            c = C_WARN;
        } else {
            snprintf(text, sizeof(text), "Measuring" T_ELLIPSIS);
        }
        break;
    case STEP_RANGE:
        snprintf(text, sizeof(text), "%d of 16 directions reached", measure_sectors_reached(&g.meas));
        break;
    default:
        snprintf(text, sizeof(text), "%d of %d  " T_MIDDOT "  %s", measure_releases_done(&g.meas),
                 measure_releases_needed(&g.meas), phase[g.meas.phase]);
        break;
    }
    gfx_text(&font_s, TEXT_X, 224, text, c);

    /* What has been measured so far, on the gate. */
    if (g.meas.step >= STEP_RANGE) {
        float x0 = to_sx(g.meas.min_x), x1 = to_sx(g.meas.max_x), y0 = to_sy(g.meas.min_y), y1 = to_sy(g.meas.max_y);
        float rx = to_sx(g.meas.rest_x), ry = to_sy(g.meas.rest_y);
        gfx_line(x0, y0, x1, y0, 1, C_WHITE, 70);
        gfx_line(x1, y0, x1, y1, 1, C_WHITE, 70);
        gfx_line(x1, y1, x0, y1, 1, C_WHITE, 70);
        gfx_line(x0, y1, x0, y0, 1, C_WHITE, 70);
        gfx_line(rx - 5, ry, rx + 5, ry, 1.5f, C_TEXT3, 256);
        gfx_line(rx, ry - 5, rx, ry + 5, 1.5f, C_TEXT3, 256);
        /* Where each let-go came to rest: grey back near the middle, amber where it stayed off. */
        for (i = 0; i < g.meas.releases; i++) {
            const measure_release *r = &g.meas.release[i];
            if (!r->came_back)
                draw_box(r->lo_x, r->hi_x, r->lo_y, r->hi_y, 0, 120);
            gfx_circle(to_sx(r->x), to_sy(r->y), 2.5f, r->came_back ? C_TEXT2 : C_ACCENT, 256);
        }
    }
}

static void draw_dynamic(void)
{
    draw_gate_dynamic(g.screen != SCR_CALIB);
    if (g.screen == SCR_CALIB)
        draw_progress();
    if (g.toast_frames > 0) {
        g.toast_frames--;
        gfx_rect(0, 248, SCR_W, 24, C_INK0, 256);
        gfx_circle(16, 260, 3, g.toast_color, 256);
        gfx_text(&font_s, 26, 264, g.toast, C_TEXT);
    }
}

/* ---- what the buttons do -------------------------------------------------------------------- */

static void go_home(void)
{
    g.screen = SCR_HOME;
    use_map(&g.saved, g.saved_state == CAL_OK);
}

static void start_calibration(void)
{
    measure_start(&g.meas);
    g.work = g.saved;
    g.screen = SCR_CALIB;
    g.sectors_key = g.release_key = 0;
    use_map(NULL, 0);
}

static void save(void)
{
    if (store_save(&g.work) < 0) {
        toast("Could not save to the memory stick. Is it full or locked?", C_DANGER);
        return;
    }
    g.saved = g.work;
    g.saved_state = CAL_OK;
    g.saved_now = 1;
    toast(g.in.plugin ? "Saved. Start a game to use it." : "Saved. Turn the plugin on to use it in games.", C_OK);
    go_home();
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void change(int row, int step)
{
    switch (row) {
    case ROW_DEADZONE:
        g.work.deadzone = clampi(g.work.deadzone + step, 0, CAL_DEADZONE_MAX);
        break;
    case ROW_STRENGTH:
        g.work.strength = clampi(g.work.strength + step * 5, 0, 100);
        break;
    case ROW_REACH:
        g.work.reach = clampi(g.work.reach + step, CAL_REACH_MIN, 100);
        break;
    case ROW_SMOOTHING:
        g.work.smoothing = clampi(g.work.smoothing + step, 0, CAL_SMOOTHING_MAX);
        break;
    case ROW_RELEASE:
        g.work.release = !g.work.release;
        break;
    default:
        g.work.recenter = !g.work.recenter;
        break;
    }
    use_map(&g.work, 1);
}

static void update(void)
{
    unsigned int p = g.in.pressed;
    int step = (p & PSP_CTRL_RIGHT) ? 1 : (p & PSP_CTRL_LEFT) ? -1 : 0;

    switch (g.screen) {
    case SCR_HOME:
        if (p & (PSP_CTRL_UP | PSP_CTRL_DOWN)) {
            g.menu ^= 1;
            g.dirty = 1;
        }
        if (p & PSP_CTRL_CROSS) {
            if (g.menu == 0) {
                start_calibration();
            } else if (g.saved_state == CAL_OK) {
                g.work = g.saved;
                g.row = 0;
                g.screen = SCR_ADJUST;
                use_map(&g.work, 1);
            }
        }
        break;

    case SCR_CALIB: {
        int key = 0, i;
        if (p & PSP_CTRL_CIRCLE) {
            go_home();
            toast("Calibration cancelled. Nothing was changed.", C_TEXT3);
            break;
        }
        if (measure_feed(&g.meas, g.in.x, g.in.y))
            g.dirty = 1;
        if ((p & PSP_CTRL_CROSS) && measure_end_range(&g.meas))
            g.dirty = 1;
        if ((p & PSP_CTRL_TRIANGLE) && g.meas.step == STEP_RELEASE) {
            measure_skip_releases(&g.meas);
            g.dirty = 1;
        }
        if (g.meas.step == STEP_RELEASE && measure_releases_done(&g.meas) * 9 + measure_wanted(&g.meas) + 1 != g.release_key) {
            g.release_key = measure_releases_done(&g.meas) * 9 + measure_wanted(&g.meas) + 1;
            g.dirty = 1;
        }
        for (i = 0; i < MEASURE_SECTORS; i++)
            key += g.meas.sector_visits[i] < ROUND_TURNS ? g.meas.sector_visits[i] : ROUND_TURNS;
        if (key != g.sectors_key) {
            g.sectors_key = key;
            g.dirty = 1;
        }
        if (g.meas.step == STEP_DONE) {
            g.result_ok = measure_result(&g.meas, &g.work);
            g.screen = SCR_RESULT;
            use_map(&g.work, g.result_ok);
        }
        break;
    }

    case SCR_RESULT:
        if (!g.result_ok) {
            if (p & PSP_CTRL_CROSS)
                start_calibration();
            else if (p & PSP_CTRL_CIRCLE)
                go_home();
            break;
        }
        if (step)
            change(ROW_DEADZONE, step);
        if (p & PSP_CTRL_CROSS)
            save();
        else if (p & PSP_CTRL_CIRCLE) {
            go_home();
            toast("Not saved: the stick is corrected as before.", C_TEXT3);
        }
        break;

    default:
        if (p & PSP_CTRL_UP) {
            g.row = (g.row + ROWS - 1) % ROWS;
            g.dirty = 1;
        }
        if (p & PSP_CTRL_DOWN) {
            g.row = (g.row + 1) % ROWS;
            g.dirty = 1;
        }
        if (step)
            change(g.row, step);
        if (p & PSP_CTRL_CROSS)
            save();
        else if (p & PSP_CTRL_CIRCLE)
            go_home();
        break;
    }
}

/* ---- tests ---------------------------------------------------------------------------------- */

/* One line per picture the script takes: what was on the screen, for tests to compare. */
static void log_shot(const char *name)
{
    static const char *const screens[] = {"home", "calibrate", "result", "adjust"};
    static const char *const states[] = {"ok", "missing", "bad"};
    char line[320];
    int n;

    n = snprintf(line, sizeof(line), "%s %s", name, screens[g.screen]);
    if (g.screen == SCR_CALIB)
        n += snprintf(line + n, sizeof(line) - n, " step=%d", g.meas.step + 1);
    if (g.screen == SCR_CALIB && g.meas.step == STEP_RELEASE)
        n += snprintf(line + n, sizeof(line) - n, " letgoes=%d/%d wanted=%s", measure_releases_done(&g.meas),
                      measure_releases_needed(&g.meas),
                      measure_wanted(&g.meas) >= 0 ? CAL_DIR_KEYS[measure_wanted(&g.meas)] : "none");
    if (g.screen == SCR_RESULT && g.result_ok) {
        int d;
        n += snprintf(line + n, sizeof(line) - n, " center=%d,%d range=%d-%d,%d-%d deadzone=%d", g.work.center_x,
                      g.work.center_y, g.work.min_x, g.work.max_x, g.work.min_y, g.work.max_y, g.work.deadzone);
        for (d = 0; d < CAL_DIRS; d++)
            if (g.work.stuck[d].set)
                n += snprintf(line + n, sizeof(line) - n, " stays_%s", CAL_DIR_KEYS[d]);
    }
    if (g.screen != SCR_CALIB && g.state.stuck >= 0)
        n += snprintf(line + n, sizeof(line) - n, " letgo_%s", CAL_DIR_KEYS[g.state.stuck]);
    if (g.screen == SCR_RESULT && !g.result_ok)
        n += snprintf(line + n, sizeof(line) - n, " failed");
    if (g.screen == SCR_ADJUST)
        n += snprintf(line + n, sizeof(line) - n, " row=%d deadzone=%d strength=%d reach=%d smoothing=%d release=%d recenter=%d",
                      g.row, g.work.deadzone, g.work.strength, g.work.reach, g.work.smoothing, g.work.release,
                      g.work.recenter);
    n += snprintf(line + n, sizeof(line) - n, " settings=%s plugin=%s\n", states[g.saved_state],
                  !g.in.plugin ? "off" : g.in.plugin_version < CAL_PLUGIN_VERSION ? "old" : "on");
    if (g.log >= 0)
        sceIoWrite(g.log, line, n);
}

static void take_shot(const char *name)
{
    char path[256];

    snprintf(path, sizeof(path), "%s/shots/%s.bmp", g.app_dir, name);
    gfx_save_bmp(path);
    log_shot(name);
}

/* ---- main ----------------------------------------------------------------------------------- */

int main(int argc, char *argv[])
{
    const char *shot;
    char path[256], *slash;

    setup_callbacks();
    snprintf(g.app_dir, sizeof(g.app_dir), "ms0:/PSP/GAME/Calibrate");
    if (argc > 0 && argv[0] && (slash = strrchr(argv[0], '/')) != NULL && slash - argv[0] < (int)sizeof(g.app_dir)) {
        memcpy(g.app_dir, argv[0], slash - argv[0]);
        g.app_dir[slash - argv[0]] = 0;
    }
    input_init(g.app_dir);
    store_init(argc > 0 ? argv[0] : NULL, g.app_dir, input_scripted());
    gfx_init();

    g.log = -1;
    if (input_scripted()) {
        snprintf(path, sizeof(path), "%s/shots", g.app_dir);
        sceIoMkdir(path, 0777);
        snprintf(path, sizeof(path), "%s/shots/states.txt", g.app_dir);
        g.log = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    }
    cal_defaults(&g.saved);
    g.saved_state = store_load(&g.saved);
    if (g.saved_state != CAL_OK)
        cal_defaults(&g.saved);
    g.plugin_files = store_plugin();
    go_home();

    for (;;) {
        input_poll(&g.in);
        update();
        if (plugin_key() != g.plugin_key) {
            g.plugin_key = plugin_key();
            g.dirty = 1;
        }
        if (g.dirty) {
            gfx_to_background(1);
            draw_static();
            gfx_to_background(0);
            g.dirty = 0;
        }
        gfx_begin();
        draw_dynamic();
        gfx_end();
        shot = input_shot();
        if (shot)
            take_shot(shot);
        if (input_quit())
            break;
    }

    if (g.log >= 0) {
        SceUID fd;
        sceIoClose(g.log);
        snprintf(path, sizeof(path), "%s/shots/done.txt", g.app_dir);
        fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) {
            sceIoWrite(fd, "done\n", 5);
            sceIoClose(fd);
        }
    }
    sceKernelExitGame();
    return 0;
}
