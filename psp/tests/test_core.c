/*
 * Tests of the correction and the settings file (psp/common/cal_core.c), built for the host:
 *
 *   test_core <tests folder>            run the tests; check vectors.txt and golden-settings.txt
 *   test_core <tests folder> --write    write vectors.txt again (after a deliberate change)
 *
 * vectors.txt holds corrected readings for a few calibrations; the PC app's preview
 * (src/lib/correct.ts) is checked against the same file, so the two cannot drift apart.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../common/cal_core.h"

static int failures = 0, checks = 0;
static unsigned int tick;

#define CHECK(cond, ...)                                              \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            printf("FAILED %s:%d: ", __FILE__, __LINE__);             \
            printf(__VA_ARGS__);                                      \
            printf("\n");                                             \
        }                                                             \
    } while (0)

static cal_settings calib(int cx, int cy, int min_x, int max_x, int min_y, int max_y, int dz, int strength, int reach)
{
    cal_settings s;

    cal_defaults(&s);
    s.format = 1;       /* as version 0.1.0 wrote them: one round dead zone */
    s.center_x = cx;
    s.center_y = cy;
    s.min_x = min_x;
    s.max_x = max_x;
    s.min_y = min_y;
    s.max_y = max_y;
    s.deadzone = dz;
    s.strength = strength;
    s.reach = reach;
    s.smoothing = 0;
    return s;
}

static void correct(const cal_settings *s, int x, int y, int *ox, int *oy, int *dead)
{
    cal_map m;

    cal_prepare(&m, s);
    cal_correct(&m, x, y, ox, oy, dead);
}

/* ---- the correction ------------------------------------------------------------------------- */

static void a_healthy_stick_is_left_as_it_is(void)
{
    /* Rest at 128, full range, no dead zone: every reading comes out as it went in, give or
       take the rounding of one step. */
    cal_settings s = calib(128, 128, 0, 255, 0, 255, 0, 100, 100);
    int x, y, ox, oy, worst = 0;

    for (x = 0; x < 256; x++)
        for (y = 0; y < 256; y++) {
            correct(&s, x, y, &ox, &oy, NULL);
            if (abs(ox - x) > worst)
                worst = abs(ox - x);
            if (abs(oy - y) > worst)
                worst = abs(oy - y);
        }
    CHECK(worst <= 1, "a healthy stick moved by up to %d", worst);

    /* With the usual small dead zone, only readings close to the middle change. */
    s.deadzone = 6;
    correct(&s, 131, 126, &ox, &oy, NULL);
    CHECK(ox == 128 && oy == 128, "a twitch inside the dead zone reads %d,%d", ox, oy);
    correct(&s, 255, 128, &ox, &oy, NULL);
    CHECK(ox == 255 && oy == 128, "full right reads %d,%d", ox, oy);
    correct(&s, 0, 0, &ox, &oy, NULL);
    CHECK(ox == 0 && oy == 0, "the top left corner reads %d,%d", ox, oy);
}

static void a_drifting_stick_rests_in_the_middle(void)
{
    /* The stick rests up and to the right, and wanders a little around there. */
    cal_settings s = calib(151, 109, 18, 250, 4, 246, 12, 100, 100);
    int ox, oy, dead, x, y;

    correct(&s, 151, 109, &ox, &oy, &dead);
    CHECK(ox == 128 && oy == 128 && dead, "the rest point reads %d,%d", ox, oy);
    for (x = 145; x <= 157; x++)
        for (y = 103; y <= 115; y++) {
            correct(&s, x, y, &ox, &oy, &dead);
            CHECK(ox == 128 && oy == 128, "%d,%d near the rest point reads %d,%d", x, y, ox, oy);
        }
    /* Uncorrected, the rest point would have been a push of 23 to the right and 19 up. */
    correct(&s, 128, 128, &ox, &oy, &dead);
    CHECK(!dead && ox < 128 && oy > 128, "128,128 is a push left and down from this rest point: %d,%d", ox, oy);

    /* The edges it reached are full tilt. */
    correct(&s, 250, 109, &ox, &oy, NULL);
    CHECK(ox == 255 && oy == 128, "full right reads %d,%d", ox, oy);
    correct(&s, 18, 109, &ox, &oy, NULL);
    CHECK(ox == 0 && oy == 128, "full left reads %d,%d", ox, oy);
    correct(&s, 151, 4, &ox, &oy, NULL);
    CHECK(ox == 128 && oy == 0, "full up reads %d,%d", ox, oy);
    correct(&s, 151, 246, &ox, &oy, NULL);
    CHECK(ox == 128 && oy == 255, "full down reads %d,%d", ox, oy);
}

static void the_dead_zone_edge_is_soft(void)
{
    /* Just outside the dead zone the stick reads just off centre, and from there on it rises
       one step at a time: no jump. */
    cal_settings s = calib(140, 120, 10, 250, 5, 245, 15, 100, 100);
    int x, ox, oy, dead, last = 128, first = -1;

    for (x = 140; x <= 250; x++) {
        correct(&s, x, 120, &ox, &oy, &dead);
        CHECK(oy == 128, "a push to the right moved y to %d", oy);
        CHECK(ox >= last, "right of the rest point the stick went back from %d to %d at %d", last, ox, x);
        CHECK(ox - last <= 3, "the stick jumped from %d to %d at %d", last, ox, x);
        if (!dead && first < 0)
            first = ox;
        last = ox;
    }
    CHECK(first >= 128 && first <= 130, "the first reading out of the dead zone is %d", first);
    CHECK(last == 255, "the edge reads %d", last);
}

static void reach_makes_full_tilt_come_earlier(void)
{
    cal_settings s = calib(128, 128, 8, 248, 8, 248, 0, 100, 90);
    int ox, oy;

    /* 90 % of the way to the measured edge is already full tilt. */
    correct(&s, 128 + 108, 128, &ox, &oy, NULL);
    CHECK(ox == 255, "90 %% of the way right reads %d", ox);
    correct(&s, 128 - 108, 128, &ox, &oy, NULL);
    CHECK(ox == 0, "90 %% of the way left reads %d", ox);
    correct(&s, 128 + 54, 128, &ox, &oy, NULL);
    CHECK(ox >= 190 && ox <= 193, "45 %% of the way right reads %d", ox);
}

static void strength_blends(void)
{
    cal_settings s = calib(150, 100, 20, 250, 0, 230, 10, 0, 100);
    int ox, oy, x, y;

    for (x = 0; x < 256; x += 5)
        for (y = 0; y < 256; y += 5) {
            correct(&s, x, y, &ox, &oy, NULL);
            CHECK(ox == x && oy == y, "strength 0 changed %d,%d to %d,%d", x, y, ox, oy);
        }
    s.strength = 50;
    correct(&s, 150, 100, &ox, &oy, NULL);
    CHECK(ox == 139 && oy == 114, "half strength at the rest point reads %d,%d", ox, oy);
    s.strength = 100;
    correct(&s, 150, 100, &ox, &oy, NULL);
    CHECK(ox == 128 && oy == 128, "full strength at the rest point reads %d,%d", ox, oy);
}

static void extremes_stay_in_range(void)
{
    /* The most lopsided settings the file allows, every reading: never out of 0..255, and the
       arithmetic never overflows (the readings stay on the right side of the centre). */
    cal_settings all[4];
    int i, x, y, ox, oy;

    all[0] = calib(32, 223, 8, 255, 199, 255, 50, 100, 50);
    all[1] = calib(223, 32, 199, 255, 0, 56, 0, 100, 50);
    all[2] = calib(128, 128, 104, 152, 104, 152, 50, 100, 100);
    all[3] = calib(32, 32, 0, 255, 0, 255, 0, 37, 77);
    for (i = 0; i < 4; i++) {
        int bad = 0;
        CHECK(cal_valid(&all[i]), "settings %d are not valid", i);
        for (x = 0; x < 256; x++)
            for (y = 0; y < 256; y++) {
                correct(&all[i], x, y, &ox, &oy, NULL);
                if (ox < 0 || ox > 255 || oy < 0 || oy > 255)
                    bad++;
                else if (all[i].strength == 100 && ((x > all[i].center_x && ox < 128) || (x < all[i].center_x && ox > 128)))
                    bad++;
            }
        CHECK(bad == 0, "settings %d: %d readings out of range or on the wrong side", i, bad);
    }
}

static void without_settings_nothing_changes(void)
{
    cal_map m;
    cal_state sm;
    cal_settings s = calib(150, 100, 20, 250, 0, 230, 10, 100, 100);
    unsigned char x = 77, y = 201;
    int ox, oy;

    cal_reset(&sm);
    cal_prepare(&m, NULL);
    CHECK(!m.active, "a map without settings is active");
    cal_correct(&m, 77, 201, &ox, &oy, NULL);
    CHECK(ox == 77 && oy == 201, "without settings 77,201 reads %d,%d", ox, oy);
    cal_apply(&m, &sm, &x, &y, ++tick, NULL);
    CHECK(x == 77 && y == 201, "without settings 77,201 is applied as %d,%d", x, y);

    s.max_x = 160;      /* a range the stick cannot have: not valid, so not used */
    cal_prepare(&m, &s);
    CHECK(!m.active, "a map from settings that are not valid is active");
}

static void smoothing_holds_still_and_follows_moves(void)
{
    cal_settings s = calib(128, 128, 0, 255, 0, 255, 8, 100, 100);
    cal_map m;
    cal_state sm;
    unsigned char x, y;
    int i, first_x = -1, moved = 0;

    s.smoothing = 1;
    cal_prepare(&m, &s);
    cal_reset(&sm);
    /* Held at a push to the right, flickering by one step. */
    for (i = 0; i < 40; i++) {
        x = (unsigned char)(200 + (i % 2));
        y = (unsigned char)(128 + (i % 2));
        cal_apply(&m, &sm, &x, &y, ++tick, NULL);
        if (first_x < 0)
            first_x = x;
        else if (x != first_x)
            moved++;
    }
    CHECK(moved == 0, "a flicker of one step came through %d times", moved);
    /* A real move comes through at once. */
    x = 230;
    y = 128;
    cal_apply(&m, &sm, &x, &y, ++tick, NULL);
    CHECK(x >= 228, "a move to 230 read %d", x);
    /* And let go, the stick is centred at once, not one step off. */
    x = 129;
    y = 127;
    cal_apply(&m, &sm, &x, &y, ++tick, NULL);
    CHECK(x == 128 && y == 128, "let go, the stick read %d,%d", x, y);
    x = 130;
    y = 128;
    cal_apply(&m, &sm, &x, &y, ++tick, NULL);
    CHECK(x == 128 && y == 128, "at rest the stick read %d,%d", x, y);
}

static void square_roots(void)
{
    unsigned int v;

    for (v = 0; v < 70000; v++) {
        unsigned int r = cal_isqrt(v);
        if (!(r * r <= v && (r + 1) * (r + 1) > v)) {
            CHECK(0, "isqrt(%u) = %u", v, r);
            break;
        }
    }
    CHECK(cal_isqrt(134217728u) == 11585, "isqrt of the largest radius");
}

/* ---- the settings file ---------------------------------------------------------------------- */

static const char *GOOD =
    "format = 1\n"
    "center_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\n";

static int parse(const char *text, cal_settings *s, int *line)
{
    return cal_parse(text, (int)strlen(text), s, line);
}

static void reads_a_settings_file(void)
{
    cal_settings s;
    int line;

    CHECK(parse(GOOD, &s, &line) == CAL_OK, "the smallest good file is refused (line %d)", line);
    CHECK(s.center_x == 131 && s.center_y == 120 && s.min_x == 6 && s.max_y == 249, "values read wrong");
    CHECK(s.deadzone == CAL_DEFAULT_DEADZONE && s.strength == 100 && s.reach == CAL_DEFAULT_REACH &&
              s.smoothing == CAL_DEFAULT_SMOOTHING && s.recenter == 1 && s.date[0] == 0,
          "the defaults are not used for what the file leaves out");

    /* Windows line ends, a byte order mark, comments, capitals, spaces, keys from later. */
    CHECK(parse("\xEF\xBB\xBF# note\r\nFORMAT=1\r\n  Center_X =  131   # rests here\r\ncenter_y=120\r\n"
                "min_x = 6\r\nmax_x = 251\r\nmin_y = 2\r\nmax_y = 249\r\ndeadzone = 0\r\n"
                "something_new = 7\r\n; another note\r\nrecenter = OFF\r\ndate = 2026-12-09 14:03\r\n",
                &s, &line) == CAL_OK,
          "a file written by hand is refused (line %d)", line);
    CHECK(s.center_x == 131 && s.deadzone == 0 && s.recenter == 0 && strcmp(s.date, "2026-12-09 14:03") == 0,
          "a file written by hand is read wrong");
}

static void refuses_a_bad_settings_file(void)
{
    static const struct {
        const char *what;
        const char *text;
        int line;
    } bad[] = {
        {"empty", "", 0},
        {"no format", "center_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\n", 0},
        {"a later format", "format = 3\n", 1},
        {"a band with three numbers", "format = 2\nstuck_down = 126 134 192\n", 2},
        {"a band in words", "format = 2\nstuck_down = low high\n", 2},
        {"a rest area that is not a number", "format = 2\nzone_up = some\n", 2},
        {"a band round the rest point", "format = 2\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\nstuck_down = 100 140 100 200\n", 0},
        {"a band upside down", "format = 2\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\nstuck_down = 126 134 228 192\n", 0},
        {"too big a rest area", "format = 2\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\nzone_left = 51\n", 0},
        {"too much jitter", "format = 2\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\njitter = 41\n", 0},
        {"a let-go switch that is neither", "format = 2\nrelease = sometimes\n", 2},
        {"no rest point", "format = 1\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\n", 0},
        {"a range that does not hold the rest point", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 140\nmax_x = 251\nmin_y = 2\nmax_y = 249\n", 0},
        {"a range of almost nothing", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 120\nmax_x = 140\nmin_y = 2\nmax_y = 249\n", 0},
        {"a rest point at the edge", "format = 1\ncenter_x = 250\ncenter_y = 120\nmin_x = 6\nmax_x = 255\nmin_y = 2\nmax_y = 249\n", 0},
        {"past 255", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 256\nmin_y = 2\nmax_y = 249\n", 0},
        {"a negative number", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = -6\nmax_x = 251\nmin_y = 2\nmax_y = 249\n", 4},
        {"not a number", "format = 1\ncenter_x = middle\n", 2},
        {"a fraction", "format = 1\ncenter_x = 131.5\n", 2},
        {"no value", "format = 1\ncenter_x =\n", 2},
        {"no equals sign", "format = 1\ncenter_x 131\n", 2},
        {"too big a dead zone", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\ndeadzone = 51\n", 0},
        {"too much strength", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\nstrength = 101\n", 0},
        {"too little reach", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\nreach = 49\n", 0},
        {"too much smoothing", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\nsmoothing = 4\n", 0},
        {"a switch that is neither", "format = 1\nrecenter = maybe\n", 2},
        {"a strange date", "format = 1\ndate = yesterday\n", 2},
        {"half a file", "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 2", 0},
        {"binary", "format = 1\n\0\0\0\0", 2},
    };
    unsigned int i;

    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        cal_settings s;
        int line = -1, len = (int)strlen(bad[i].text);

        if (strcmp(bad[i].what, "binary") == 0)
            len += 4;
        s.center_x = 999;
        CHECK(cal_parse(bad[i].text, len, &s, &line) == CAL_BAD, "%s: not refused", bad[i].what);
        CHECK(line == bad[i].line, "%s: the line at fault is %d, not %d", bad[i].what, line, bad[i].line);
        CHECK(s.center_x == 999, "%s: the settings were changed anyway", bad[i].what);
    }
}

static char *read_file(const char *path, int *len)
{
    FILE *f = fopen(path, "rb");
    char *buf;
    long n;

    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t)n + 1);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n)
        n = 0;
    buf[n] = 0;
    fclose(f);
    *len = (int)n;
    return buf;
}

static void writes_the_settings_file(const char *dir)
{
    char path[512], buf[2048];
    cal_settings s = calib(131, 120, 6, 251, 2, 249, 9, 100, 95), back;
    int len, n;
    char *golden;

    s.rest_spread = 3;
    s.smoothing = 1;
    strcpy(s.date, "2026-12-09 14:03");
    n = cal_format(&s, buf, sizeof(buf));
    CHECK(n > 0, "the settings could not be written");
    snprintf(path, sizeof(path), "%s/golden-settings-v1.txt", dir);
    golden = read_file(path, &len);
    CHECK(golden != NULL, "%s is missing", path);
    if (golden) {
        CHECK(n == len && memcmp(buf, golden, (size_t)len) == 0,
              "the written file differs from golden-settings-v1.txt:\n%s", buf);
        free(golden);
    }
    CHECK(cal_parse(buf, n, &back, NULL) == CAL_OK && memcmp(&back, &s, sizeof(s)) == 0,
          "the written file does not read back the same");
    CHECK(cal_format(&s, buf, 100) == -1, "a buffer too small is not noticed");
    s.date[0] = 0;
    s.recenter = 0;
    n = cal_format(&s, buf, sizeof(buf));
    CHECK(strstr(buf, "date") == NULL && strstr(buf, "recenter = off\n") != NULL, "without a date:\n%s", buf);
}

/* The settings of the worn stick in golden-settings.txt. */
static cal_settings worn_settings(void)
{
    static const int zone[CAL_DIRS] = {3, 3, 4, 3, 3, 2, 3, 2};
    cal_settings s;
    int d;

    cal_defaults(&s);
    s.center_x = 132;
    s.center_y = 116;
    s.min_x = 6;
    s.max_x = 251;
    s.min_y = 2;
    s.max_y = 249;
    s.jitter = 2;
    for (d = 0; d < CAL_DIRS; d++)
        s.zone[d] = zone[d];
    s.stuck[CAL_DOWN].set = 1;
    s.stuck[CAL_DOWN].lo_x = 126;
    s.stuck[CAL_DOWN].hi_x = 134;
    s.stuck[CAL_DOWN].lo_y = 192;
    s.stuck[CAL_DOWN].hi_y = 228;
    strcpy(s.date, "2026-12-10 09:30");
    return s;
}

static void writes_and_reads_format_2(const char *dir)
{
    char path[512], buf[2048];
    cal_settings s = worn_settings(), back, big;
    int len, n, d;
    char *golden;

    n = cal_format(&s, buf, sizeof(buf));
    CHECK(n > 0, "the settings could not be written");
    snprintf(path, sizeof(path), "%s/golden-settings.txt", dir);
    golden = read_file(path, &len);
    CHECK(golden != NULL, "%s is missing", path);
    if (golden) {
        CHECK(n == len && memcmp(buf, golden, (size_t)len) == 0,
              "the written file differs from golden-settings.txt:\n%s", buf);
        free(golden);
    }
    CHECK(cal_parse(buf, n, &back, NULL) == CAL_OK && memcmp(&back, &s, sizeof(s)) == 0,
          "the written file does not read back the same");

    /* Before version 0.3.0 the first line, a comment, said PSP-Recalibrate: such a file reads
       the same. */
    if (n > 0 && n < (int)sizeof(buf)) {
        char then[2304];
        const char *name;
        int at, m;

        buf[n] = '\0';
        name = strstr(buf, "PSP-Calibrate settings");
        CHECK(name != NULL, "the file does not start with the app's name");
        if (name) {
            at = (int)(name - buf) + 4;
            m = snprintf(then, sizeof(then), "%.*sRecalibrate%s", at, buf, buf + at + 9);
            memset(&back, 0, sizeof(back));
            CHECK(m == n + 2 && cal_parse(then, m, &back, NULL) == CAL_OK && memcmp(&back, &s, sizeof(s)) == 0,
                  "a file written by PSP-Recalibrate is read wrong");
        }
    }

    /* The largest file there can be is still one the plugin reads. */
    big = s;
    for (d = 0; d < CAL_DIRS; d++) {
        big.zone[d] = 50;
        big.stuck[d] = s.stuck[CAL_DOWN];
        big.stuck[d].lo_x = 250;
        big.stuck[d].hi_x = 255;
    }
    n = cal_format(&big, buf, sizeof(buf));
    CHECK(n > 0 && n < 2048 && cal_parse(buf, n, &back, NULL) == CAL_OK, "the largest file is %d bytes", n);

    /* Left out: the margin is the one for format 2, the let-go detection on. */
    n = snprintf(buf, sizeof(buf), "format = 2\ncenter_x = 132\ncenter_y = 116\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\n"
                 "zone_somewhere_new = 4\nstuck_down = 126\t134  192 228 # it stays here\n");
    CHECK(cal_parse(buf, n, &back, NULL) == CAL_OK && back.deadzone == CAL_DEFAULT_MARGIN && back.release == 1 &&
              back.stuck[CAL_DOWN].set && back.stuck[CAL_DOWN].hi_y == 228 && back.zone[CAL_UP] == 0,
          "a short format 2 file is read wrong");
}

static void reads_version_0_1_0s_file_as_it_did(const char *dir)
{
    char path[512];
    cal_settings s;
    cal_map m;
    int len, ox, oy, dead, d;
    char *text;

    snprintf(path, sizeof(path), "%s/golden-settings-v1.txt", dir);
    text = read_file(path, &len);
    CHECK(text && cal_parse(text, len, &s, NULL) == CAL_OK, "0.1.0's file is refused");
    free(text);
    CHECK(s.format == 1 && s.deadzone == 9 && s.rest_spread == 3 && s.jitter == 0, "0.1.0's file is read wrong");
    cal_prepare(&m, &s);
    for (d = 0; d < CAL_DIRS; d++)
        CHECK(m.zone[d] == 9 * CAL_ONE / 100, "0.1.0's dead zone %s is %d", CAL_DIR_WORDS[d], m.zone[d]);
    CHECK(m.hyst == 0 && m.traps == 0 && m.hold == 1, "0.1.0's file gets hysteresis %d, bands %d, hold %d", m.hyst, m.traps, m.hold);
    cal_correct(&m, 131, 120, &ox, &oy, &dead);
    CHECK(ox == 128 && oy == 128 && dead, "0.1.0's rest point reads %d,%d", ox, oy);

    /* Keys of format 2 in a format 1 file mean nothing, as they did to 0.1.0. */
    {
        const char *t = "format = 1\ncenter_x = 131\ncenter_y = 120\nmin_x = 6\nmax_x = 251\nmin_y = 2\nmax_y = 249\n"
                        "zone_down = 30\nstuck_down = 126 134 192 228\njitter = 5\n";
        CHECK(parse(t, &s, NULL) == CAL_OK && s.zone[CAL_DOWN] == 0 && !s.stuck[CAL_DOWN].set && s.jitter == 0 &&
                  s.deadzone == CAL_DEFAULT_DEADZONE,
              "format 2's keys were used in a format 1 file");
    }
}

static void the_rest_area_depends_on_the_direction(void)
{
    cal_settings s = worn_settings();
    cal_map m;
    int ox, oy, dead;

    s.zone[CAL_DOWN] = 20;
    s.deadzone = 0;
    s.reach = 100;
    cal_prepare(&m, &s);
    /* 20 % of the travel down (133) is 26 steps; up it is 3 % of 114, 3 steps. */
    cal_correct(&m, 132, 116 + 25, &ox, &oy, &dead);
    CHECK(dead, "25 down reads %d,%d", ox, oy);
    cal_correct(&m, 132, 116 + 29, &ox, &oy, &dead);
    CHECK(!dead && oy > 128 && oy < 135, "29 down reads %d,%d", ox, oy);
    cal_correct(&m, 132, 116 - 6, &ox, &oy, &dead);
    CHECK(!dead && oy < 128, "6 up reads %d,%d", ox, oy);
    /* Between down and down-right, the area is between the two (about 12 % here). */
    cal_correct(&m, 132 + 5, 116 + 12, &ox, &oy, &dead);
    CHECK(dead, "5 right, 12 down reads %d,%d", ox, oy);
    cal_correct(&m, 132 + 10, 116 + 10, &ox, &oy, &dead);
    CHECK(!dead, "10 down-right, where the area is 3 %%, reads %d,%d", ox, oy);
    /* And full tilt is still full tilt every way. */
    cal_correct(&m, 132, 249, &ox, &oy, NULL);
    CHECK(oy == 255 && ox == 128, "full down reads %d,%d", ox, oy);
    cal_correct(&m, 132, 2, &ox, &oy, NULL);
    CHECK(oy == 0 && ox == 128, "full up reads %d,%d", ox, oy);
}

/* ---- vectors for the PC app's preview ------------------------------------------------------- */

static int vectors(char *out, int size)
{
    cal_settings sets[6];
    int i, x, y, n = 0;

    sets[0] = calib(128, 128, 0, 255, 0, 255, 0, 100, 100);
    sets[1] = calib(151, 109, 18, 250, 4, 246, 12, 100, 95);
    sets[2] = calib(140, 120, 10, 250, 5, 245, 30, 60, 80);
    sets[3] = calib(100, 160, 2, 240, 40, 252, 50, 100, 50);
    /* Format 2: rest areas that differ by direction. */
    sets[4] = worn_settings();
    sets[4].zone[CAL_DOWN] = 22;
    sets[4].zone[CAL_DOWN_LEFT] = 9;
    sets[5] = worn_settings();
    sets[5].zone[CAL_RIGHT] = 40;
    sets[5].zone[CAL_UP_LEFT] = 17;
    sets[5].deadzone = 8;
    sets[5].strength = 70;
    sets[5].reach = 80;
    for (i = 0; i < 6; i++) {
        cal_settings *s = &sets[i];
        cal_map m;
        int d;

        cal_prepare(&m, s);
        n += snprintf(out + n, (size_t)(size - n), "%s %d %d %d %d %d %d %d %d %d", s->format == 1 ? "settings" : "settings2",
                      s->center_x, s->center_y, s->min_x, s->max_x, s->min_y, s->max_y, s->deadzone, s->strength, s->reach);
        if (s->format != 1)
            for (d = 0; d < CAL_DIRS; d++)
                n += snprintf(out + n, (size_t)(size - n), " %d", s->zone[d]);
        n += snprintf(out + n, (size_t)(size - n), "\n");
        for (x = 0; x < 256; x += 15)
            for (y = 0; y < 256; y += 15) {
                int ox, oy, dead;
                cal_correct(&m, x, y, &ox, &oy, &dead);
                n += snprintf(out + n, (size_t)(size - n), "%d %d %d %d %d\n", x, y, ox, oy, dead);
            }
    }
    return n;
}

static void the_vectors_are_current(const char *dir, int write)
{
    static char buf[200000];
    char path[512];
    int n = vectors(buf, sizeof(buf)), len;
    char *old;

    snprintf(path, sizeof(path), "%s/vectors.txt", dir);
    if (write) {
        FILE *f = fopen(path, "wb");
        CHECK(f && fwrite(buf, 1, (size_t)n, f) == (size_t)n, "%s could not be written", path);
        if (f)
            fclose(f);
        printf("wrote %s\n", path);
        return;
    }
    old = read_file(path, &len);
    CHECK(old && len == n && memcmp(old, buf, (size_t)n) == 0,
          "vectors.txt is out of date: if the change is meant, run test_core <tests> --write");
    free(old);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "psp/tests";
    int write = argc > 2 && strcmp(argv[2], "--write") == 0;

    a_healthy_stick_is_left_as_it_is();
    a_drifting_stick_rests_in_the_middle();
    the_dead_zone_edge_is_soft();
    reach_makes_full_tilt_come_earlier();
    strength_blends();
    extremes_stay_in_range();
    without_settings_nothing_changes();
    smoothing_holds_still_and_follows_moves();
    square_roots();
    reads_a_settings_file();
    refuses_a_bad_settings_file();
    writes_the_settings_file(dir);
    writes_and_reads_format_2(dir);
    reads_version_0_1_0s_file_as_it_did(dir);
    the_rest_area_depends_on_the_direction();
    the_vectors_are_current(dir, write);

    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
