/*
 * Tests of the calibration's measuring (psp/app/measure.c) and of what the correction then
 * makes of the stick, built for the host. A made-up stick is moved the way the app asks a
 * person to move it, one reading per frame.
 *
 * The worn sticks rest at 132, 116 and wiggle by 2 there, as a PSP-3000's did:
 *   - the real one: let go from below, it does not come back but stays somewhere between 200
 *     and 220 down (x 128 to 132), wiggling by 10 until nudged; from any other side it comes
 *     back to its rest point;
 *   - one stuck on four sides: let go from the left, bottom-left, bottom or bottom-right it
 *     stays 60 to 80 % of the way out that side, wiggling by 10 along it; from the right, top,
 *     top-left and top-right it comes back;
 *   - one whose bottom-left and bottom-right spots lie right beside the bottom one, so that
 *     the bands overlap.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "../app/measure.h"

static int failures = 0, checks = 0;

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

/* ---- the made-up sticks --------------------------------------------------------------------- */

#define REST_X 132
#define REST_Y 116
#define REST_WIGGLE 2
#define STUCK_WIGGLE 10

/* As far as it goes each way. */
static const int GATE_LO_X = 6, GATE_HI_X = 251, GATE_LO_Y = 2, GATE_HI_Y = 249;

/* Where a let-go from each side stays (anywhere in the box), or {0}: it comes back. */
typedef struct {
    int set, lo_x, hi_x, lo_y, hi_y;
} spot;

static const spot REAL[CAL_DIRS] = {
    [CAL_DOWN] = {1, 128, 132, 200, 220},
};
static const spot FOUR_SIDES[CAL_DIRS] = {
    [CAL_LEFT] = {1, 38, 56, 112, 120},
    [CAL_DOWN_LEFT] = {1, 64, 80, 172, 190},
    [CAL_DOWN] = {1, 128, 132, 200, 220},
    [CAL_DOWN_RIGHT] = {1, 182, 198, 172, 190},
};
static const spot NEIGHBOURS[CAL_DIRS] = {
    [CAL_DOWN] = {1, 128, 132, 200, 220},
    [CAL_DOWN_RIGHT] = {1, 140, 152, 196, 214},
    [CAL_DOWN_LEFT] = {1, 104, 116, 190, 206},
};

static const spot *stick = REAL;

static unsigned int seed = 12345;

/* A whole number from lo to hi, the same ones every run. */
static int rnd(int lo, int hi)
{
    seed = seed * 1103515245u + 12345u;
    return lo + (int)((seed >> 16) % (unsigned int)(hi - lo + 1));
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static double unit_x(int d)
{
    return cos(d * 3.14159265 / 4);
}

static double unit_y(int d)
{
    return sin(d * 3.14159265 / 4);
}

/* Where the stick is at the edge in direction d (CAL_RIGHT ...): a round gate. */
static void edge_of(int d, int *x, int *y)
{
    double c = unit_x(d), s = unit_y(d);

    *x = REST_X + (int)lround(c * (c < 0 ? REST_X - GATE_LO_X : GATE_HI_X - REST_X));
    *y = REST_Y + (int)lround(s * (s < 0 ? REST_Y - GATE_LO_Y : GATE_HI_Y - REST_Y));
}

/* Where it comes to rest let go from direction d. */
static void landing_of(int d, int *x, int *y)
{
    if (stick[d].set) {
        *x = rnd(stick[d].lo_x, stick[d].hi_x);
        *y = rnd(stick[d].lo_y, stick[d].hi_y);
    } else {
        *x = REST_X;
        *y = REST_Y;
    }
}

/* One reading of a stick resting at (x, y) after a let-go from d: where it stays off, it
   wiggles by 10 along that side (and 2 across); at rest by 2. */
static void resting(int d, int x, int y, int *rx, int *ry)
{
    if (x == REST_X && y == REST_Y) {
        *rx = x + rnd(-REST_WIGGLE, REST_WIGGLE);
        *ry = y + rnd(-REST_WIGGLE, REST_WIGGLE);
    } else {
        int t = rnd(-STUCK_WIGGLE, STUCK_WIGGLE);
        *rx = x + (int)lround(t * unit_x(d)) + rnd(-2, 2);
        *ry = y + (int)lround(t * unit_y(d)) + rnd(-2, 2);
    }
    *rx = clampi(*rx, GATE_LO_X, GATE_HI_X);
    *ry = clampi(*ry, GATE_LO_Y, GATE_HI_Y);
}

/* ---- calibrating it ------------------------------------------------------------------------- */

static measure m;

static void feed(int x, int y)
{
    measure_feed(&m, clampi(x, GATE_LO_X, GATE_HI_X), clampi(y, GATE_LO_Y, GATE_HI_Y));
}

static void glide(int x0, int y0, int x1, int y1, int n)
{
    int i;

    for (i = 1; i <= n; i++)
        feed(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n);
}

/* Turns round the gate, pushed to the edge, around the middle of the hardware. */
static void turn(int count, int per_turn)
{
    int i;

    for (i = 0; i < count * per_turn; i++) {
        double a = 2 * 3.14159265 * i / per_turn;
        feed(128 + (int)lround(140 * cos(a)), 128 + (int)lround(140 * sin(a)));
    }
}

/* Steps 1 and 2; ends at the rest point. */
static void rest_and_range(void)
{
    int i, x, y;

    measure_start(&m);
    for (i = 0; i < REST_FRAMES + 5; i++) {
        resting(0, REST_X, REST_Y, &x, &y);
        feed(x, y);
    }
    turn(3, 120);
    glide(128, 128, REST_X, REST_Y, 10);
}

/* Pushes to the edge in direction d from (*x, *y), lets go, and keeps it where it rests for
   `frames` readings. (*x, *y) is where it rests after. */
static void let_go(int d, int *x, int *y, int frames)
{
    int ex, ey, lx, ly, i, rx, ry;

    edge_of(d, &ex, &ey);
    glide(*x, *y, ex, ey, 12);
    for (i = 0; i < 10; i++)
        feed(ex, ey);
    landing_of(d, &lx, &ly);
    glide(ex, ey, lx, ly, 2);           /* a spring is quick */
    for (i = 0; i < frames; i++) {
        resting(d, lx, ly, &rx, &ry);
        feed(rx, ry);
    }
    *x = lx;
    *y = ly;
}

/* The whole calibration, done as the app asks. 1 if every let-go counted in time. */
static int calibrate(cal_settings *s)
{
    int x = REST_X, y = REST_Y, d, tries = 0, done;

    rest_and_range();
    if (m.step != STEP_RELEASE)
        return 0;
    while ((d = measure_wanted(&m)) >= 0 && tries++ < 60) {
        done = measure_releases_done(&m);
        let_go(d, &x, &y, SETTLE_TIMEOUT + SAMPLE_FRAMES + 20);
        if (measure_releases_done(&m) != done + 1)
            return 0;
    }
    cal_defaults(s);
    return m.step == STEP_DONE && measure_result(&m, s);
}

static cal_settings worn;

/* Calibrates the stick and checks that a band was found exactly for the sides it stays off,
   around where it stays. */
static int calibrated(const char *name)
{
    int d, ok, stuck = 0;

    ok = calibrate(&worn);
    CHECK(ok, "%s: the calibration did not finish: step %d, %d let-goes, %d wanted next", name, m.step,
          measure_releases_done(&m), measure_wanted(&m));
    if (!ok)
        return 0;
    for (d = 0; d < CAL_DIRS; d++)
        stuck += stick[d].set;
    CHECK(m.releases == CAL_DIRS * RELEASES_EACH + stuck * (RELEASES_STUCK - RELEASES_EACH) &&
              measure_releases_needed(&m) == m.releases,
          "%s: %d let-goes kept, %d asked for", name, m.releases, measure_releases_needed(&m));
    CHECK(worn.format == 2 && cal_valid(&worn), "%s: the calibration is not valid", name);
    CHECK(abs(worn.center_x - REST_X) <= 1 && abs(worn.center_y - REST_Y) <= 1, "%s: rest point %d,%d", name,
          worn.center_x, worn.center_y);
    CHECK(worn.jitter >= 1 && worn.jitter <= 3, "%s: jitter %d", name, worn.jitter);
    CHECK(worn.deadzone == CAL_DEFAULT_MARGIN, "%s: dead zone margin %d", name, worn.deadzone);
    for (d = 0; d < CAL_DIRS; d++) {
        const cal_band *b = &worn.stuck[d];
        CHECK(worn.zone[d] <= 4, "%s: the rest area reaches %d %% %s", name, worn.zone[d], CAL_DIR_WORDS[d]);
        CHECK(b->set == stick[d].set, "%s: a band %s: %d", name, CAL_DIR_WORDS[d], b->set);
        if (b->set && stick[d].set)
            /* The band holds where it stayed, wiggle and all, and not much more. */
            CHECK(b->lo_x >= stick[d].lo_x - 14 && b->hi_x <= stick[d].hi_x + 14 && b->lo_y >= stick[d].lo_y - 14 &&
                      b->hi_y <= stick[d].hi_y + 14 && b->lo_x <= stick[d].lo_x + 12 && b->hi_x >= stick[d].hi_x - 12 &&
                      b->lo_y <= stick[d].lo_y + 12 && b->hi_y >= stick[d].hi_y - 12,
                  "%s: the band %s is %d-%d, %d-%d", name, CAL_DIR_WORDS[d], b->lo_x, b->hi_x, b->lo_y, b->hi_y);
    }
    return 1;
}

static void the_real_stick_is_calibrated(void)
{
    stick = REAL;
    calibrated("the real stick");
    /* Its band, as the PSP showed it: x about 130, y 200 to 220. */
    CHECK(worn.stuck[CAL_DOWN].lo_y >= 188 && worn.stuck[CAL_DOWN].lo_y <= 205 &&
              worn.stuck[CAL_DOWN].hi_y >= 212 && worn.stuck[CAL_DOWN].hi_y <= 232,
          "the band below is %d-%d", worn.stuck[CAL_DOWN].lo_y, worn.stuck[CAL_DOWN].hi_y);
}

static void a_let_go_counts_wherever_it_stays(void)
{
    int i, x = REST_X, y = REST_Y, before;

    stick = REAL;
    /* From below first: the stick never comes back near the middle, and it still counts. */
    rest_and_range();
    before = measure_releases_done(&m);
    let_go(CAL_DOWN, &x, &y, SETTLE_TIMEOUT + SAMPLE_FRAMES + 20);
    CHECK(measure_releases_done(&m) == before + 1, "a let-go from below was not counted");
    CHECK(m.releases == 1 && !m.release[0].came_back && m.release[0].dir == CAL_DOWN,
          "it was kept as %d let-goes, came back %d, from %d", m.releases, m.release[0].came_back, m.release[0].dir);
    /* Sitting where it stays, wiggling, does not count as another push. */
    for (i = 0; i < 300; i++) {
        int rx, ry;
        resting(CAL_DOWN, x, y, &rx, &ry);
        feed(rx, ry);
    }
    CHECK(m.releases == 1 && m.phase == REL_WAIT_PUSH, "wiggling where it stayed counted: %d let-goes", m.releases);

    /* A stick that never keeps still after the let-go is counted after the wait. */
    let_go(CAL_UP, &x, &y, 0);
    for (i = 0; i < SETTLE_TIMEOUT + SAMPLE_FRAMES + 10; i++)
        feed(REST_X + rnd(-20, 20), REST_Y + 30 + rnd(-20, 20));
    CHECK(m.releases == 2 && m.release[1].dir == CAL_UP, "a restless let-go was not counted (%d)", m.releases);

    /* A push a little off the way asked for counts as that way. */
    CHECK(measure_wanted(&m) == CAL_UP_RIGHT, "after up, %d is asked for", measure_wanted(&m));
    x = REST_X;
    y = REST_Y;
    let_go(CAL_RIGHT, &x, &y, SETTLE_TIMEOUT + SAMPLE_FRAMES + 20);
    CHECK(m.releases == 3 && m.release[2].dir == CAL_UP_RIGHT, "a push to the right was kept as from %d",
          m.release[2].dir);

    /* Triangle leaves the step with what there is. */
    measure_skip_releases(&m);
    CHECK(m.step == STEP_DONE, "the step could not be left");
}

static void a_stick_that_is_not_pushed_far_is_not_calibrated(void)
{
    cal_settings s, before;
    int i;

    measure_start(&m);
    for (i = 0; i < REST_FRAMES; i++)
        feed(130 + (i % 3) - 1, 126 + (i % 2));
    CHECK(m.step == STEP_RANGE, "the rest step did not end");
    for (i = 0; i < 600; i++)
        feed(130 + (int)lround(40 * cos(i / 20.0)), 126 + (int)lround(40 * sin(i / 20.0)));
    CHECK(m.step == STEP_RANGE && measure_sectors_reached(&m) == 0, "small circles reached %d directions",
          measure_sectors_reached(&m));
    CHECK(measure_end_range(&m) == 0, "the range step could be ended without reaching the edge");
    m.step = STEP_DONE;
    m.min_x = 120;
    m.max_x = 140;
    cal_defaults(&s);
    before = s;
    CHECK(measure_result(&m, &s) == 0, "a calibration from too small a range");
    CHECK(memcmp(&s, &before, sizeof(s)) == 0, "the settings were changed anyway");
}

static void the_let_go_step_can_be_left_out(void)
{
    cal_settings s;

    stick = REAL;
    rest_and_range();
    measure_skip_releases(&m);
    cal_defaults(&s);
    s.reach = 90;
    CHECK(measure_result(&m, &s) == 1, "no calibration without the let-go step");
    CHECK(s.deadzone == 2 * CAL_DEFAULT_MARGIN, "without let-goes the margin is %d %%", s.deadzone);
    CHECK(s.reach == 90 && s.strength == 100, "the tuning was not kept");
}

/* ---- what games get ------------------------------------------------------------------------- */

static cal_map map;
static cal_state st;
static unsigned int now;
static int ox, oy, dead;

/* One reading through the correction, as the plugin does it. */
static void apply(int x, int y)
{
    unsigned char cx = (unsigned char)clampi(x, 0, 255), cy = (unsigned char)clampi(y, 0, 255);

    cal_apply(&map, &st, &cx, &cy, ++now, &dead);
    ox = cx;
    oy = cy;
}

static void begin(void)
{
    cal_prepare(&map, &worn);
    cal_reset(&st);
}

static double out_radius(void)
{
    return sqrt((ox - 128.0) * (ox - 128.0) + (oy - 128.0) * (oy - 128.0));
}

/* Pushed to the edge in direction d from rest, and let go: counts the readings after the
   landing that did not come out as let go (from the CAL_RELEASE_READINGS-th on: a let-go
   may take that long to land, as the spring's own travel does). */
static int let_go_in_game(int d, int frames, int *lx, int *ly)
{
    int ex, ey, i, wrong = 0, x, y;

    edge_of(d, &ex, &ey);
    for (i = 1; i <= 10; i++)
        apply(REST_X + (ex - REST_X) * i / 10, REST_Y + (ey - REST_Y) * i / 10);
    for (i = 0; i < 20; i++)
        apply(ex, ey);
    landing_of(d, lx, ly);
    apply((ex + *lx) / 2, (ey + *ly) / 2);
    for (i = 0; i < frames; i++) {
        resting(d, *lx, *ly, &x, &y);
        apply(x, y);
        if (i >= CAL_RELEASE_READINGS - 1 && (ox != 128 || oy != 128))
            wrong++;
    }
    return wrong;
}

/* Let go from every side, `times` each, in turn: each one must read as let go. */
static void let_goes_read_as_let_go(const char *name, int times)
{
    int k, d, wrong, lx, ly;

    begin();
    for (k = 0; k < times; k++)
        for (d = 0; d < CAL_DIRS; d++) {
            wrong = let_go_in_game(d, k == 0 ? 300 : 60, &lx, &ly);
            CHECK(wrong == 0, "%s: let go from %s to %d,%d, %d readings were not centred", name, CAL_DIR_WORDS[d],
                  lx, ly, wrong);
            if (stick[d].set)
                CHECK(st.stuck >= 0, "%s: let go from %s to %d,%d was not seen as let go", name, CAL_DIR_WORDS[d],
                      lx, ly);
            /* A nudge back to rest ends it. */
            apply(REST_X + (lx - REST_X) / 3, REST_Y + (ly - REST_Y) / 3);
            apply(REST_X, REST_Y);
            CHECK(st.stuck < 0, "%s: a nudge after a let-go from %s did not end it", name, CAL_DIR_WORDS[d]);
        }
}

/* Slow moves through everything: they must come through as they are. */
static void slow_moves_come_through(const char *name)
{
    int d, i, k, wrong;

    for (d = 0; d < CAL_DIRS; d++) {
        int ex, ey, last = -1, out_of_zone = 0;

        /* From rest out to the edge over two seconds: once out of the rest area, never centred
           again and always further out. */
        begin();
        edge_of(d, &ex, &ey);
        wrong = 0;
        for (i = 1; i <= 120; i++) {
            apply(REST_X + (ex - REST_X) * i / 120, REST_Y + (ey - REST_Y) * i / 120);
            if (!dead)
                out_of_zone = 1;
            if (out_of_zone && (dead || (int)out_radius() < last - 1))
                wrong++;
            last = (int)out_radius();
        }
        CHECK(wrong == 0 && last >= 125, "%s: slowly out %s went wrong %d times, ended %d from the middle", name,
              CAL_DIR_WORDS[d], wrong, last);

        /* And back from the edge to rest over two seconds: centred only in the rest area. */
        wrong = 0;
        for (i = 1; i <= 120; i++) {
            int x = ex + (REST_X - ex) * i / 120, y = ey + (REST_Y - ey) * i / 120;
            apply(x, y);
            if (dead && i < 100)
                wrong++;
        }
        CHECK(wrong == 0, "%s: slowly back from %s read as centred %d times", name, CAL_DIR_WORDS[d], wrong);

        /* Back from the edge over a sixth of a second (10 readings) to 70 % that way, held. */
        begin();
        for (i = 0; i < 20; i++)
            apply(ex, ey);
        for (i = 1; i <= 10; i++)
            apply(ex + (int)lround((REST_X - ex) * 0.3 * i / 10), ey + (int)lround((REST_Y - ey) * 0.3 * i / 10));
        wrong = 0;
        for (i = 0; i < 120; i++) {
            apply(ex + (int)lround((REST_X - ex) * 0.3) + rnd(-1, 1), ey + (int)lround((REST_Y - ey) * 0.3) + rnd(-1, 1));
            wrong += dead;
        }
        CHECK(wrong == 0, "%s: eased back from %s and held at 70 %%, read as let go %d times", name,
              CAL_DIR_WORDS[d], wrong);

        /* A tilt of 70 % that way, reached over two thirds of a second and held. */
        begin();
        for (i = 1; i <= 40; i++)
            apply(REST_X + (int)lround((ex - REST_X) * 0.7 * i / 40), REST_Y + (int)lround((ey - REST_Y) * 0.7 * i / 40));
        wrong = 0;
        for (i = 0; i < 300; i++) {
            apply(REST_X + (int)lround((ex - REST_X) * 0.7) + rnd(-2, 2), REST_Y + (int)lround((ey - REST_Y) * 0.7) + rnd(-2, 2));
            if (dead || out_radius() < 70)
                wrong++;
        }
        CHECK(wrong == 0, "%s: a held tilt of 70 %% %s was lost %d times", name, CAL_DIR_WORDS[d], wrong);
    }

    /* Round and round at 50 %, 70 % and 85 % of the way out, through every band, slowly: never
       centred, and always about as far out. */
    for (k = 0; k < 3; k++) {
        double part = k == 0 ? 0.5 : k == 1 ? 0.7 : 0.85;
        double lo = 1e9, hi = 0;
        begin();
        wrong = 0;
        for (i = 0; i < 2 * 240; i++) {
            double a = 2 * 3.14159265 * i / 240, c = cos(a), s = sin(a);
            int x = REST_X + (int)lround(part * c * (c < 0 ? REST_X - GATE_LO_X : GATE_HI_X - REST_X));
            int y = REST_Y + (int)lround(part * s * (s < 0 ? REST_Y - GATE_LO_Y : GATE_HI_Y - REST_Y));
            apply(x, y);
            if (dead)
                wrong++;
            if (i > 10) {
                lo = out_radius() < lo ? out_radius() : lo;
                hi = out_radius() > hi ? out_radius() : hi;
            }
        }
        CHECK(wrong == 0 && hi - lo < 22, "%s: round at %d %%, centred %d times, %.0f to %.0f from the middle", name,
              (int)(part * 100), wrong, lo, hi);
    }

    /* Round the edge, then slowly in from each side: the same. */
    for (d = 0; d < CAL_DIRS; d++) {
        int ex, ey;
        begin();
        for (i = 0; i <= 120; i++) {
            double a = 2 * 3.14159265 * i / 120 + d * 3.14159265 / 4;
            apply(REST_X + (int)lround(125 * cos(a)), REST_Y + (int)lround(133 * sin(a)));
        }
        edge_of(d, &ex, &ey);
        wrong = 0;
        for (i = 1; i <= 60; i++) {
            apply(ex + (REST_X - ex) * i / 120, ey + (REST_Y - ey) * i / 120);
            wrong += dead;
        }
        CHECK(wrong == 0, "%s: round the edge and slowly in from %s, centred %d times", name, CAL_DIR_WORDS[d], wrong);
    }

    /* Full tilt every way is full tilt. */
    for (d = 0; d < CAL_DIRS; d++) {
        int ex, ey;
        begin();
        edge_of(d, &ex, &ey);
        for (i = 1; i <= 30; i++)
            apply(REST_X + (ex - REST_X) * i / 30, REST_Y + (ey - REST_Y) * i / 30);
        CHECK(out_radius() >= 125, "%s: full %s reads %d,%d", name, CAL_DIR_WORDS[d], ox, oy);
        if (d == CAL_RIGHT || d == CAL_LEFT)
            CHECK(ox == (d == CAL_RIGHT ? 255 : 0) && abs(oy - 128) <= 1, "%s: full %s reads %d,%d", name,
                  CAL_DIR_WORDS[d], ox, oy);
        if (d == CAL_DOWN || d == CAL_UP)
            CHECK(oy == (d == CAL_DOWN ? 255 : 0) && abs(ox - 128) <= 1, "%s: full %s reads %d,%d", name,
                  CAL_DIR_WORDS[d], ox, oy);
    }
}

static void the_real_stick_in_games(void)
{
    int i, wrong = 0, lx, ly, last = 0;

    stick = REAL;
    let_goes_read_as_let_go("the real stick", 20);
    slow_moves_come_through("the real stick");

    /* Slowly down from rest to the edge, through the band: games see every step of it. */
    begin();
    for (i = 0; i <= 120; i++) {
        int y = REST_Y + (GATE_HI_Y - REST_Y) * i / 120;
        apply(130, y);
        if (oy < last)
            wrong++;
        last = oy;
        if (y >= 200 && y <= 225)
            CHECK(!dead && oy > 128 + 60, "slowly down at %d read %d (dead %d)", y, oy, dead);
    }
    CHECK(wrong == 0 && last == 255, "slowly down went back %d times and ended at %d", wrong, last);

    /* What it gets wrong: from full down, a flick back to three quarters within a reading or two,
       held there still, looks exactly like a let-go, and reads as one. */
    begin();
    for (i = 0; i < 20; i++)
        apply(130, GATE_HI_Y);
    apply(130, 230);
    wrong = 0;
    for (i = 0; i < 60; i++) {
        apply(130, 212);
        wrong += dead;
    }
    CHECK(wrong == 60, "a flick to three quarters down and held read as let go %d times of 60", wrong);
    /* Moving on from there is seen at once. */
    apply(130, 238);
    apply(130, 244);
    CHECK(!dead && oy > 240, "pushing on from the flick read %d", oy);

    /* Pushing on down from where it stays is seen at once; so is a clear move to the side. */
    begin();
    let_go_in_game(CAL_DOWN, 30, &lx, &ly);
    apply(130, GATE_HI_Y);
    CHECK(!dead && oy == 255, "pushed down from where it stays read %d", oy);
    begin();
    let_go_in_game(CAL_DOWN, 30, &lx, &ly);
    apply(lx + 40, ly);
    CHECK(!dead && ox > 160, "a move to the side from where it stays read %d,%d", ox, oy);

    /* A game started with the stick already where it stays: it was let go before. */
    begin();
    apply(130, 210);
    CHECK(dead && ox == 128 && oy == 128, "resting where it stays as the game starts read %d,%d", ox, oy);
    begin();
    apply(REST_X, REST_Y);
    apply(130, 210);
    CHECK(!dead, "moved there right after the start, it read as let go");

    /* With the let-go detection off, the stick is passed on as it is (here: three quarters). */
    worn.release = 0;
    begin();
    let_go_in_game(CAL_DOWN, 30, &lx, &ly);
    apply(lx, ly);
    CHECK(!dead && oy > 128 + 60, "with the detection off a let-go from below read %d", oy);
    worn.release = 1;
}

static void a_stick_stuck_on_four_sides(void)
{
    stick = FOUR_SIDES;
    if (!calibrated("four sides"))
        return;
    let_goes_read_as_let_go("four sides", 10);
    slow_moves_come_through("four sides");
}

static void neighbouring_bands_that_overlap(void)
{
    int i, lx, ly, wrong;

    stick = NEIGHBOURS;
    if (!calibrated("neighbours"))
        return;
    begin();
    CHECK(map.traps == (1 << CAL_DOWN | 1 << CAL_DOWN_RIGHT | 1 << CAL_DOWN_LEFT) &&
              map.trap[CAL_DOWN].hi_x >= map.trap[CAL_DOWN_RIGHT].lo_x &&
              map.trap[CAL_DOWN].lo_x <= map.trap[CAL_DOWN_LEFT].hi_x,
          "the bands below, below-right and below-left do not overlap: %d-%d, %d-%d, %d-%d",
          map.trap[CAL_DOWN_LEFT].lo_x, map.trap[CAL_DOWN_LEFT].hi_x, map.trap[CAL_DOWN].lo_x,
          map.trap[CAL_DOWN].hi_x, map.trap[CAL_DOWN_RIGHT].lo_x, map.trap[CAL_DOWN_RIGHT].hi_x);
    let_goes_read_as_let_go("neighbours", 10);
    slow_moves_come_through("neighbours");

    /* Let go from below-right, it wiggles over into the band below and back: still let go. */
    begin();
    let_go_in_game(CAL_DOWN_RIGHT, 30, &lx, &ly);
    wrong = 0;
    for (i = 0; i < 60; i++) {
        apply(i % 2 ? 140 : 146, 205 + (i % 3) * 3);
        wrong += !dead;
    }
    CHECK(wrong == 0, "wiggling between the two bands read %d times", wrong);

    /* Pushed from where it stays below over to the far side of the band below-right, slowly: it
       leaves the let-go there and comes through. */
    begin();
    let_go_in_game(CAL_DOWN, 30, &lx, &ly);
    for (i = 1; i <= 40; i++)
        apply(lx + (175 - lx) * i / 40, ly + (215 - ly) * i / 40);
    CHECK(!dead && ox > 150, "pushed from below over to 175, 215 read %d,%d", ox, oy);
}

static void the_edge_of_the_rest_area_does_not_flicker(void)
{
    int i, changes = 0, was = -1, edge_y, x, y, d;

    begin();
    /* A stick sitting just at the dead zone's edge below the rest point, wiggling by 2. */
    for (edge_y = REST_Y; edge_y < REST_Y + 60; edge_y++) {
        cal_correct(&map, REST_X, edge_y, &x, &y, &d);
        if (!d)
            break;
    }
    for (i = 0; i < 300; i++) {
        apply(REST_X, edge_y + rnd(-2, 1));
        if (was >= 0 && dead != was)
            changes++;
        was = dead;
    }
    CHECK(changes <= 2, "at the edge of the dead zone it changed %d times", changes);
}

static void smoothing_holds_the_wiggle_and_not_moves(void)
{
    int i, first = -1, moved = 0;

    begin();
    for (i = 1; i <= 20; i++)
        apply(REST_X + 80 * i / 20, REST_Y);
    for (i = 0; i < 120; i++) {
        apply(REST_X + 80 + rnd(-1, 1), REST_Y + rnd(-1, 1));
        if (first < 0)
            first = ox;
        else if (ox != first)
            moved++;
    }
    CHECK(moved == 0, "a tilt held with a wiggle of 1 moved %d times", moved);
    apply(REST_X + 100, REST_Y);
    CHECK(ox > first + 20, "a real move from %d read %d", first, ox);
}

int main(void)
{
    the_real_stick_is_calibrated();
    the_real_stick_in_games();
    the_edge_of_the_rest_area_does_not_flicker();
    smoothing_holds_the_wiggle_and_not_moves();
    a_stick_stuck_on_four_sides();
    neighbouring_bands_that_overlap();
    a_let_go_counts_wherever_it_stays();
    a_stick_that_is_not_pushed_far_is_not_calibrated();
    the_let_go_step_can_be_left_out();
    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
