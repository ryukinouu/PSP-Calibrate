/*
 * The calibration's measuring; see measure.h.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "measure.h"

/* The order the let-go step asks for the directions in: round from the top, clockwise. */
static const int ORDER[CAL_DIRS] = {
    CAL_UP, CAL_UP_RIGHT, CAL_RIGHT, CAL_DOWN_RIGHT, CAL_DOWN, CAL_DOWN_LEFT, CAL_LEFT, CAL_UP_LEFT,
};

void measure_start(measure *m)
{
    memset(m, 0, sizeof(*m));
    m->step = STEP_REST;
    m->last_sector = -1;
}

static void rest_restart(measure *m, int x, int y)
{
    m->rest_n = 1;
    m->rest_sx = x;
    m->rest_sy = y;
    m->rest_lo_x = m->rest_hi_x = x;
    m->rest_lo_y = m->rest_hi_y = y;
}

static void widen(measure *m, int x, int y)
{
    if (x < m->min_x)
        m->min_x = x;
    if (x > m->max_x)
        m->max_x = x;
    if (y < m->min_y)
        m->min_y = y;
    if (y > m->max_y)
        m->max_y = y;
}

int measure_sector(const measure *m, int x, int y)
{
    int dx = x - m->rest_x, dy = y - m->rest_y, s;
    float a;

    if (dx * dx + dy * dy < ROUND_REACH * ROUND_REACH)
        return -1;
    a = atan2f((float)dy, (float)dx);       /* -pi..pi, clockwise from the right on screen */
    if (a < 0)
        a += 6.2831853f;
    s = (int)(a * MEASURE_SECTORS / 6.2831853f);
    return s >= MEASURE_SECTORS ? MEASURE_SECTORS - 1 : s;
}

static int turns(const measure *m)
{
    int i, least = 255;

    for (i = 0; i < MEASURE_SECTORS; i++)
        if (m->sector_visits[i] < least)
            least = m->sector_visits[i];
    return least;
}

int measure_sectors_reached(const measure *m)
{
    int i, n = 0;

    for (i = 0; i < MEASURE_SECTORS; i++)
        if (m->sector_visits[i] > 0)
            n++;
    return n;
}

static int feed_rest(measure *m, int x, int y)
{
    if (m->rest_n == 0) {
        rest_restart(m, x, y);
        return 0;
    }
    if (x < m->rest_lo_x)
        m->rest_lo_x = x;
    if (x > m->rest_hi_x)
        m->rest_hi_x = x;
    if (y < m->rest_lo_y)
        m->rest_lo_y = y;
    if (y > m->rest_hi_y)
        m->rest_hi_y = y;
    if (m->rest_hi_x - m->rest_lo_x > REST_STILL || m->rest_hi_y - m->rest_lo_y > REST_STILL) {
        m->rest_restarts++;
        rest_restart(m, x, y);
        return 0;
    }
    m->rest_n++;
    m->rest_sx += x;
    m->rest_sy += y;
    if (m->rest_n < REST_FRAMES)
        return 0;
    m->rest_x = (m->rest_sx + m->rest_n / 2) / m->rest_n;
    m->rest_y = (m->rest_sy + m->rest_n / 2) / m->rest_n;
    m->min_x = m->max_x = m->rest_x;
    m->min_y = m->max_y = m->rest_y;
    m->step = STEP_RANGE;
    return 1;
}

static int feed_range(measure *m, int x, int y)
{
    int s = measure_sector(m, x, y);

    widen(m, x, y);
    if (s >= 0 && s != m->last_sector) {
        if (m->sector_visits[s] < 255)
            m->sector_visits[s]++;
        m->last_sector = s;
    }
    if (turns(m) < ROUND_TURNS)
        return 0;
    m->step = STEP_RELEASE;
    m->phase = REL_WAIT_PUSH;
    return 1;
}

/* A reading as a part of the way from the rest point to the edge as measured (1 = the edge). */
static void pure(const measure *m, float x, float y, float *nx, float *ny)
{
    float dx = x - (float)m->rest_x, dy = y - (float)m->rest_y;
    int sx = dx < 0 ? m->rest_x - m->min_x : m->max_x - m->rest_x;
    int sy = dy < 0 ? m->rest_y - m->min_y : m->max_y - m->rest_y;

    *nx = dx / (float)(sx > 0 ? sx : 1);
    *ny = dy / (float)(sy > 0 ? sy : 1);
}

/* The nearest of the eight directions. */
static int direction(float nx, float ny)
{
    float a = atan2f(ny, nx);
    int d = (int)floorf(a / 0.78539816f + 0.5f);

    return (d % CAL_DIRS + CAL_DIRS) % CAL_DIRS;
}

static int near_deep(const measure *m, int x, int y)
{
    int dx = x - m->deep_x, dy = y - m->deep_y;

    return dx * dx + dy * dy <= AGAIN_NEAR * AGAIN_NEAR;
}

static void pushed_at(measure *m, int x, int y, float r)
{
    float nx, ny;

    pure(m, (float)x, (float)y, &nx, &ny);
    m->phase = REL_PUSHED;
    m->deep_x = x;
    m->deep_y = y;
    m->deep_r = (int)(r * 1000);
    m->deep_dir = direction(nx, ny);
}

static int needed(const measure *m, int d)
{
    return m->per_dir_off[d] > 0 ? RELEASES_STUCK : RELEASES_EACH;
}

int measure_releases_done(const measure *m)
{
    int d, n = 0;

    for (d = 0; d < CAL_DIRS; d++)
        n += m->per_dir[d] < needed(m, d) ? m->per_dir[d] : needed(m, d);
    return n;
}

int measure_releases_needed(const measure *m)
{
    int d, n = 0;

    for (d = 0; d < CAL_DIRS; d++)
        n += needed(m, d);
    return n;
}

int measure_wanted(const measure *m)
{
    int round, i;

    for (round = 1; round <= RELEASES_STUCK; round++)
        for (i = 0; i < CAL_DIRS; i++) {
            int d = ORDER[i];
            if (m->per_dir[d] < round && round <= needed(m, d))
                return d;
        }
    return -1;
}

static void keep_release(measure *m)
{
    measure_release *r;
    float nx, ny;
    int d = m->deep_dir, w = measure_wanted(m);

    /* A push a little off the way asked for (the next direction round) counts as that way. */
    if (w >= 0 && ((d - w + CAL_DIRS) % CAL_DIRS == 1 || (w - d + CAL_DIRS) % CAL_DIRS == 1))
        d = w;
    m->phase = REL_WAIT_PUSH;
    if (m->per_dir[d] >= RELEASES_STUCK || m->releases >= RELEASES_MAX)
        return;
    r = &m->release[m->releases++];
    m->per_dir[d]++;
    r->dir = d;
    r->x = (m->s_sx + m->s_n / 2) / m->s_n;
    r->y = (m->s_sy + m->s_n / 2) / m->s_n;
    r->lo_x = m->s_lo_x;
    r->hi_x = m->s_hi_x;
    r->lo_y = m->s_lo_y;
    r->hi_y = m->s_hi_y;
    pure(m, (float)r->x, (float)r->y, &nx, &ny);
    r->came_back = nx * nx + ny * ny <= (CAME_BACK_PART / 100.0f) * (CAME_BACK_PART / 100.0f);
    if (!r->came_back)
        m->per_dir_off[d]++;
}

static int feed_release(measure *m, int x, int y)
{
    float nx, ny, r;
    int i, w = SETTLE_WINDOW;

    widen(m, x, y);
    pure(m, (float)x, (float)y, &nx, &ny);
    r = sqrtf(nx * nx + ny * ny);
    switch (m->phase) {
    case REL_WAIT_PUSH:
        if (r >= EDGE_PART / 100.0f)
            pushed_at(m, x, y, r);
        return 0;

    case REL_PUSHED:
        if ((int)(r * 1000) > m->deep_r) {
            pushed_at(m, x, y, r);
        } else {
            int dx = x - m->deep_x, dy = y - m->deep_y;
            if (dx * dx + dy * dy >= RELEASE_BACK * RELEASE_BACK) {
                m->phase = REL_SETTLING;
                m->hist_n = 0;
                m->waited = 0;
            }
        }
        return 0;

    case REL_SETTLING:
        if (near_deep(m, x, y) || r >= EDGE_PART / 100.0f) {
            pushed_at(m, x, y, r);
            return 0;
        }
        m->waited++;
        if (m->hist_n == 2 * w) {
            memmove(m->hist_x, m->hist_x + 1, sizeof(int) * (2 * w - 1));
            memmove(m->hist_y, m->hist_y + 1, sizeof(int) * (2 * w - 1));
            m->hist_n--;
        }
        m->hist_x[m->hist_n] = x;
        m->hist_y[m->hist_n++] = y;
        if (m->hist_n == 2 * w || m->waited >= SETTLE_TIMEOUT) {
            int ax = 0, ay = 0, bx = 0, by = 0, still;
            for (i = 0; i < w; i++) {
                ax += m->hist_x[i];
                ay += m->hist_y[i];
                bx += m->hist_x[w + i];
                by += m->hist_y[w + i];
            }
            still = m->hist_n == 2 * w && abs(ax - bx) <= SETTLE_MOVE * w && abs(ay - by) <= SETTLE_MOVE * w;
            if (still || m->waited >= SETTLE_TIMEOUT) {
                m->phase = REL_SAMPLING;
                m->s_n = 0;
                m->s_sx = m->s_sy = 0;
                m->s_lo_x = m->s_hi_x = x;
                m->s_lo_y = m->s_hi_y = y;
            }
        }
        return 0;

    default:    /* REL_SAMPLING */
        if (near_deep(m, x, y) || r >= EDGE_PART / 100.0f) {
            pushed_at(m, x, y, r);
            return 0;
        }
        m->s_n++;
        m->s_sx += x;
        m->s_sy += y;
        m->s_lo_x = x < m->s_lo_x ? x : m->s_lo_x;
        m->s_hi_x = x > m->s_hi_x ? x : m->s_hi_x;
        m->s_lo_y = y < m->s_lo_y ? y : m->s_lo_y;
        m->s_hi_y = y > m->s_hi_y ? y : m->s_hi_y;
        if (m->s_n < SAMPLE_FRAMES)
            return 0;
        keep_release(m);
        if (measure_wanted(m) >= 0)
            return 0;
        m->step = STEP_DONE;
        return 1;
    }
}

int measure_feed(measure *m, int x, int y)
{
    switch (m->step) {
    case STEP_REST:
        return feed_rest(m, x, y);
    case STEP_RANGE:
        return feed_range(m, x, y);
    case STEP_RELEASE:
        return feed_release(m, x, y);
    default:
        return 0;
    }
}

int measure_end_range(measure *m)
{
    if (m->step != STEP_RANGE || measure_sectors_reached(m) < MEASURE_SECTORS)
        return 0;
    m->step = STEP_RELEASE;
    m->phase = REL_WAIT_PUSH;
    return 1;
}

void measure_skip_releases(measure *m)
{
    if (m->step == STEP_RELEASE)
        m->step = STEP_DONE;
}

int measure_progress(const measure *m)
{
    int i, sum = 0;

    switch (m->step) {
    case STEP_REST:
        return m->rest_n * 100 / REST_FRAMES;
    case STEP_RANGE:
        for (i = 0; i < MEASURE_SECTORS; i++)
            sum += m->sector_visits[i] < ROUND_TURNS ? m->sector_visits[i] : ROUND_TURNS;
        return sum * 100 / (MEASURE_SECTORS * ROUND_TURNS);
    case STEP_RELEASE:
        return measure_releases_done(m) * 100 / measure_releases_needed(m);
    default:
        return 100;
    }
}

/* ---- the result ----------------------------------------------------------------------------- */

/* Makes the rest area (radius per direction, as parts of the travel) reach (x, y): raised
   as little as can be at the two directions the point is between. */
static void reach_point(const measure *m, float *zone, int x, int y)
{
    float nx, ny, ax, ay, t, have, need, wa, wd, den;
    int axis, diag;

    pure(m, (float)x, (float)y, &nx, &ny);
    ax = fabsf(nx);
    ay = fabsf(ny);
    need = sqrtf(nx * nx + ny * ny);
    if (need <= 0)
        return;
    if (nx >= 0)
        diag = ny >= 0 ? CAL_DOWN_RIGHT : CAL_UP_RIGHT;
    else
        diag = ny >= 0 ? CAL_DOWN_LEFT : CAL_UP_LEFT;
    if (ax >= ay) {
        axis = nx >= 0 ? CAL_RIGHT : CAL_LEFT;
        t = ay / ax;
    } else {
        axis = ny >= 0 ? CAL_DOWN : CAL_UP;
        t = ax / ay;
    }
    have = zone[axis] + (zone[diag] - zone[axis]) * t;
    if (have >= need)
        return;
    wa = 1 - t;
    wd = t;
    den = wa * wa + wd * wd;
    zone[axis] += (need - have) * wa / den;
    zone[diag] += (need - have) * wd / den;
}

static void reach_box(const measure *m, float *zone, int lo_x, int hi_x, int lo_y, int hi_y)
{
    reach_point(m, zone, lo_x, lo_y);
    reach_point(m, zone, hi_x, lo_y);
    reach_point(m, zone, lo_x, hi_y);
    reach_point(m, zone, hi_x, hi_y);
}

int measure_result(const measure *m, cal_settings *out)
{
    cal_settings s = *out;
    float zone[CAL_DIRS];
    int i, d, jx, jy;

    s.format = 2;
    s.center_x = m->rest_x;
    s.center_y = m->rest_y;
    s.min_x = m->min_x;
    s.max_x = m->max_x;
    s.min_y = m->min_y;
    s.max_y = m->max_y;
    s.rest_spread = 0;
    jx = (m->rest_hi_x - m->rest_lo_x + 1) / 2;
    jy = (m->rest_hi_y - m->rest_lo_y + 1) / 2;
    s.jitter = jx > jy ? jx : jy;
    if (s.jitter > CAL_JITTER_MAX)
        s.jitter = CAL_JITTER_MAX;
    for (d = 0; d < CAL_DIRS; d++) {
        s.zone[d] = 0;
        s.stuck[d].set = 0;
        zone[d] = 0;
    }
    if (!cal_valid(&s))
        return 0;

    /* The rest area: where the stick rested in step 1, and where it came back to after the
       let-goes that came back, as far as it wiggled there. */
    reach_box(m, zone, m->rest_lo_x, m->rest_hi_x, m->rest_lo_y, m->rest_hi_y);
    for (i = 0; i < m->releases; i++)
        if (m->release[i].came_back)
            reach_box(m, zone, m->release[i].lo_x, m->release[i].hi_x, m->release[i].lo_y, m->release[i].hi_y);
    for (d = 0; d < CAL_DIRS; d++) {
        int pc = (int)ceilf(zone[d] * 100 - 0.001f);
        s.zone[d] = pc < 0 ? 0 : pc > CAL_ZONE_MAX ? CAL_ZONE_MAX : pc;
    }

    /* The bands: for each side, everywhere the stick stayed after the let-goes that did not
       come back. */
    for (i = 0; i < m->releases; i++) {
        const measure_release *r = &m->release[i];
        cal_band *b = &s.stuck[r->dir];
        if (r->came_back)
            continue;
        if (!b->set) {
            b->set = 1;
            b->lo_x = r->lo_x;
            b->hi_x = r->hi_x;
            b->lo_y = r->lo_y;
            b->hi_y = r->hi_y;
        } else {
            b->lo_x = r->lo_x < b->lo_x ? r->lo_x : b->lo_x;
            b->hi_x = r->hi_x > b->hi_x ? r->hi_x : b->hi_x;
            b->lo_y = r->lo_y < b->lo_y ? r->lo_y : b->lo_y;
            b->hi_y = r->hi_y > b->hi_y ? r->hi_y : b->hi_y;
        }
    }
    for (d = 0; d < CAL_DIRS; d++) {
        cal_band *b = &s.stuck[d];
        if (b->set && s.center_x >= b->lo_x && s.center_x <= b->hi_x && s.center_y >= b->lo_y && s.center_y <= b->hi_y)
            b->set = 0;
    }

    /* A margin beyond the rest area; more of one when not every side was measured. */
    s.deadzone = measure_wanted(m) < 0 ? CAL_DEFAULT_MARGIN : 2 * CAL_DEFAULT_MARGIN;
    if (!cal_valid(&s))
        return 0;
    *out = s;
    return 1;
}
