/*
 * PSP-Calibrate: the stick correction and the settings file. See cal_core.h.
 */
#include "cal_core.h"

const char *const CAL_DIR_KEYS[CAL_DIRS] = {
    "right", "down_right", "down", "down_left", "left", "up_left", "up", "up_right",
};
const char *const CAL_DIR_WORDS[CAL_DIRS] = {
    "right", "down-right", "down", "down-left", "left", "up-left", "up", "up-right",
};

/* ---- settings ------------------------------------------------------------------------------- */

void cal_defaults(cal_settings *s)
{
    char *p = (char *)s;
    unsigned int i;

    for (i = 0; i < sizeof(*s); i++)
        p[i] = 0;
    s->format = CAL_FORMAT;
    s->deadzone = CAL_DEFAULT_MARGIN;
    s->strength = CAL_DEFAULT_STRENGTH;
    s->reach = CAL_DEFAULT_REACH;
    s->smoothing = CAL_DEFAULT_SMOOTHING;
    s->recenter = CAL_DEFAULT_RECENTER;
    s->release = CAL_DEFAULT_RELEASE;
}

static int band_valid(const cal_band *b, int cx, int cy)
{
    if (!b->set)
        return 1;
    if (b->lo_x < 0 || b->lo_y < 0 || b->hi_x > 255 || b->hi_y > 255 || b->lo_x > b->hi_x || b->lo_y > b->hi_y)
        return 0;
    /* A band round the rest point would hold the stick at rest: not one. */
    return !(cx >= b->lo_x && cx <= b->hi_x && cy >= b->lo_y && cy <= b->hi_y);
}

int cal_valid(const cal_settings *s)
{
    int i;

    if (s->format != 1 && s->format != 2)
        return 0;
    if (s->center_x < CAL_CENTER_MIN || s->center_x > CAL_CENTER_MAX ||
        s->center_y < CAL_CENTER_MIN || s->center_y > CAL_CENTER_MAX)
        return 0;
    if (s->min_x < 0 || s->min_y < 0 || s->max_x > 255 || s->max_y > 255)
        return 0;
    if (s->center_x - s->min_x < CAL_SPAN_MIN || s->max_x - s->center_x < CAL_SPAN_MIN ||
        s->center_y - s->min_y < CAL_SPAN_MIN || s->max_y - s->center_y < CAL_SPAN_MIN)
        return 0;
    if (s->rest_spread < 0 || s->rest_spread > 255)
        return 0;
    if (s->jitter < 0 || s->jitter > CAL_JITTER_MAX)
        return 0;
    for (i = 0; i < CAL_DIRS; i++)
        if (s->zone[i] < 0 || s->zone[i] > CAL_ZONE_MAX || !band_valid(&s->stuck[i], s->center_x, s->center_y))
            return 0;
    if (s->deadzone < 0 || s->deadzone > CAL_DEADZONE_MAX)
        return 0;
    if (s->strength < 0 || s->strength > 100)
        return 0;
    if (s->reach < CAL_REACH_MIN || s->reach > 100)
        return 0;
    if (s->smoothing < 0 || s->smoothing > CAL_SMOOTHING_MAX)
        return 0;
    if ((s->recenter != 0 && s->recenter != 1) || (s->release != 0 && s->release != 1))
        return 0;
    return 1;
}

/* The keys with one value, in the order they are written. */
enum {
    K_FORMAT, K_DATE, K_CENTER_X, K_CENTER_Y, K_MIN_X, K_MAX_X, K_MIN_Y, K_MAX_Y,
    K_REST_SPREAD, K_JITTER, K_DEADZONE, K_STRENGTH, K_REACH, K_SMOOTHING, K_RECENTER, K_RELEASE,
    K_COUNT
};

static const char *const KEYS[K_COUNT] = {
    "format", "date", "center_x", "center_y", "min_x", "max_x", "min_y", "max_y",
    "rest_spread", "jitter", "deadzone", "strength", "reach", "smoothing", "recenter", "release",
};

/* The keys a file must have. */
#define REQUIRED ((1 << K_FORMAT) | (1 << K_CENTER_X) | (1 << K_CENTER_Y) | (1 << K_MIN_X) | \
                  (1 << K_MAX_X) | (1 << K_MIN_Y) | (1 << K_MAX_Y))

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

/* Whether text[0..n) is `word`, in any capitals. */
static int is_word(const char *text, int n, const char *word)
{
    int i;

    for (i = 0; i < n; i++)
        if (word[i] == 0 || lower((unsigned char)text[i]) != word[i])
            return 0;
    return word[n] == 0;
}

/* Whether text[0..n) is `prefix` followed by one of the direction keys: which one, or -1. */
static int dir_key(const char *text, int n, const char *prefix)
{
    int p = 0, d;

    while (prefix[p]) {
        if (p >= n || lower((unsigned char)text[p]) != prefix[p])
            return -1;
        p++;
    }
    for (d = 0; d < CAL_DIRS; d++)
        if (is_word(text + p, n - p, CAL_DIR_KEYS[d]))
            return d;
    return -2;      /* the prefix, with a direction from a later version */
}

/* A whole number of 1 to 4 digits, or -1. */
static int number(const char *text, int n)
{
    int i, v = 0;

    if (n < 1 || n > 4)
        return -1;
    for (i = 0; i < n; i++) {
        if (text[i] < '0' || text[i] > '9')
            return -1;
        v = v * 10 + (text[i] - '0');
    }
    return v;
}

/* on / off and the like: 1, 0, or -1. */
static int switch_value(const char *text, int n)
{
    if (is_word(text, n, "on") || is_word(text, n, "1") || is_word(text, n, "yes") || is_word(text, n, "true"))
        return 1;
    if (is_word(text, n, "off") || is_word(text, n, "0") || is_word(text, n, "no") || is_word(text, n, "false"))
        return 0;
    return -1;
}

static int is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

/* Four numbers with blanks between them: a band. 1 if read. */
static int band_value(const char *text, int n, cal_band *b)
{
    int v[4], i = 0, k;

    for (k = 0; k < 4; k++) {
        int start;
        while (i < n && is_blank(text[i]))
            i++;
        start = i;
        while (i < n && !is_blank(text[i]))
            i++;
        v[k] = number(text + start, i - start);
        if (v[k] < 0)
            return 0;
    }
    while (i < n && is_blank(text[i]))
        i++;
    if (i != n)
        return 0;
    b->set = 1;
    b->lo_x = v[0];
    b->hi_x = v[1];
    b->lo_y = v[2];
    b->hi_y = v[3];
    return 1;
}

/* One line, text[0..n): 1 if it was read (or is a comment or empty), 0 if it is wrong. */
static int read_line(const char *text, int n, cal_settings *s, int *seen)
{
    int i = 0, k, d, key_start, key_end, v_start, v_end, v;
    int *field[K_COUNT];

    while (i < n && is_blank(text[i]))
        i++;
    if (i == n || text[i] == '#' || text[i] == ';')
        return 1;

    key_start = i;
    while (i < n && !is_blank(text[i]) && text[i] != '=')
        i++;
    key_end = i;
    while (i < n && is_blank(text[i]))
        i++;
    if (i == n || text[i] != '=' || key_end == key_start)
        return 0;
    i++;
    while (i < n && is_blank(text[i]))
        i++;
    v_start = i;
    while (i < n && text[i] != '#')
        i++;
    v_end = i;
    while (v_end > v_start && is_blank(text[v_end - 1]))
        v_end--;

    d = dir_key(text + key_start, key_end - key_start, "zone_");
    if (d >= 0) {
        v = number(text + v_start, v_end - v_start);
        if (v < 0)
            return 0;
        s->zone[d] = v;
        return 1;
    }
    if (d == -1)
        d = dir_key(text + key_start, key_end - key_start, "stuck_");
    if (d >= 0)
        return band_value(text + v_start, v_end - v_start, &s->stuck[d]);
    if (d == -2)
        return 1;           /* a direction from a later version */

    for (k = 0; k < K_COUNT; k++)
        if (is_word(text + key_start, key_end - key_start, KEYS[k]))
            break;
    if (k == K_COUNT)
        return 1;           /* a key from a later version */

    if (k == K_DATE) {
        int len = v_end - v_start, j;

        if (len > 16)
            return 0;
        for (j = 0; j < len; j++) {
            char c = text[v_start + j];
            if (!((c >= '0' && c <= '9') || c == '-' || c == ':' || c == ' '))
                return 0;
            s->date[j] = c;
        }
        s->date[len] = 0;
        *seen |= 1 << k;
        return 1;
    }
    if (k == K_RECENTER || k == K_RELEASE) {
        v = switch_value(text + v_start, v_end - v_start);
        if (v < 0)
            return 0;
        if (k == K_RECENTER)
            s->recenter = v;
        else
            s->release = v;
        *seen |= 1 << k;
        return 1;
    }

    v = number(text + v_start, v_end - v_start);
    if (v < 0)
        return 0;
    field[K_FORMAT] = &s->format;
    field[K_DATE] = 0;
    field[K_RECENTER] = 0;
    field[K_RELEASE] = 0;
    field[K_CENTER_X] = &s->center_x;
    field[K_CENTER_Y] = &s->center_y;
    field[K_MIN_X] = &s->min_x;
    field[K_MAX_X] = &s->max_x;
    field[K_MIN_Y] = &s->min_y;
    field[K_MAX_Y] = &s->max_y;
    field[K_REST_SPREAD] = &s->rest_spread;
    field[K_JITTER] = &s->jitter;
    field[K_DEADZONE] = &s->deadzone;
    field[K_STRENGTH] = &s->strength;
    field[K_REACH] = &s->reach;
    field[K_SMOOTHING] = &s->smoothing;
    if (k == K_FORMAT && v != 1 && v != 2)
        return 0;
    *field[k] = v;
    *seen |= 1 << k;
    return 1;
}

int cal_parse(const char *text, int len, cal_settings *out, int *bad_line)
{
    static cal_settings s;    /* not on the stack: the plugin reads it on a small one */
    int i = 0, line = 0, seen = 0, d;

    if (bad_line)
        *bad_line = 0;
    cal_defaults(&s);
    if (len >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF)
        i = 3;
    while (i < len) {
        int start = i;

        line++;
        while (i < len && text[i] != '\n') {
            if (text[i] == 0) {         /* not a text file */
                if (bad_line)
                    *bad_line = line;
                return CAL_BAD;
            }
            i++;
        }
        if (!read_line(text + start, i - start, &s, &seen)) {
            if (bad_line)
                *bad_line = line;
            return CAL_BAD;
        }
        i++;
    }
    if (s.format == 1) {
        /* As version 0.1.0 read it: it knew none of the later keys. */
        if (!(seen & (1 << K_DEADZONE)))
            s.deadzone = CAL_DEFAULT_DEADZONE;
        s.jitter = 0;
        s.release = CAL_DEFAULT_RELEASE;
        for (d = 0; d < CAL_DIRS; d++) {
            s.zone[d] = 0;
            s.stuck[d].set = 0;
        }
    }
    if ((seen & REQUIRED) != REQUIRED || !cal_valid(&s))
        return CAL_BAD;
    *out = s;
    return CAL_OK;
}

/* ---- writing -------------------------------------------------------------------------------- */

typedef struct {
    char *buf;
    int size, len, over;
} out_text;

static void put(out_text *o, const char *text)
{
    while (*text) {
        if (o->len + 1 >= o->size) {
            o->over = 1;
            return;
        }
        o->buf[o->len++] = *text++;
    }
    o->buf[o->len] = 0;
}

static void put_int(out_text *o, int v)
{
    char digits[12];
    int n = 0;

    if (v < 0) {
        put(o, "-");
        v = -v;
    }
    do {
        digits[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0);
    while (n > 0) {
        char c[2];
        c[0] = digits[--n];
        c[1] = 0;
        put(o, c);
    }
}

static void put_value(out_text *o, const char *key, int v)
{
    put(o, key);
    put(o, " = ");
    put_int(o, v);
    put(o, "\n");
}

int cal_format(const cal_settings *s, char *buf, int size)
{
    out_text o;
    int d;

    o.buf = buf;
    o.size = size;
    o.len = 0;
    o.over = 0;
    if (size > 0)
        buf[0] = 0;
    put(&o, "# PSP-Calibrate settings. The plugin reads them when a game starts; if this file is\n"
            "# missing or a value in it is wrong, the stick is left exactly as it is.\n");
    put_value(&o, "format", s->format);
    if (s->date[0]) {
        put(&o, "date = ");
        put(&o, s->date);
        put(&o, "\n");
    }
    if (s->format == 1) {
        put(&o, "\n# The stick at rest and as far as it reached, as measured on this PSP (0 to 255).\n");
    } else {
        put(&o, "\n# The stick at rest and as far as it reached, as measured on this PSP (0 to 255), and how\n"
                "# far it wiggles at rest.\n");
    }
    put_value(&o, "center_x", s->center_x);
    put_value(&o, "center_y", s->center_y);
    put_value(&o, "min_x", s->min_x);
    put_value(&o, "max_x", s->max_x);
    put_value(&o, "min_y", s->min_y);
    put_value(&o, "max_y", s->max_y);
    if (s->format == 1) {
        put_value(&o, "rest_spread", s->rest_spread);
        put(&o, "\n# Dead zone around the rest point, in percent of the stick's travel (0 to 50).\n");
    } else {
        put_value(&o, "jitter", s->jitter);
        put(&o, "\n# How far from the rest point the stick came back to when let go from each side, in\n"
                "# percent of its travel that way (0 to 50).\n");
        for (d = 0; d < CAL_DIRS; d++) {
            put(&o, "zone_");
            put_value(&o, CAL_DIR_KEYS[d], s->zone[d]);
        }
        put(&o, "\n# Where it stays instead after being let go from a side, if it does: left, right, top and\n"
                "# bottom (0 to 255).\n");
        for (d = 0; d < CAL_DIRS; d++) {
            const cal_band *b = &s->stuck[d];
            if (!b->set)
                continue;
            put(&o, "stuck_");
            put(&o, CAL_DIR_KEYS[d]);
            put(&o, " = ");
            put_int(&o, b->lo_x);
            put(&o, " ");
            put_int(&o, b->hi_x);
            put(&o, " ");
            put_int(&o, b->lo_y);
            put(&o, " ");
            put_int(&o, b->hi_y);
            put(&o, "\n");
        }
        put(&o, "\n# Dead zone beyond the rest area, in percent of the stick's travel (0 to 50).\n");
    }
    put_value(&o, "deadzone", s->deadzone);
    put(&o, "# How much of the correction is used, in percent (0 leaves the stick as it is).\n");
    put_value(&o, "strength", s->strength);
    put(&o, "# The stick is at full tilt at this percent of the measured range (50 to 100).\n");
    put_value(&o, "reach", s->reach);
    put(&o, "# Smoothing against jitter: 0 off, 1 light, 2 medium, 3 strong.\n");
    put_value(&o, "smoothing", s->smoothing);
    if (s->format != 1) {
        put(&o, "# Read the stick as let go when it lands in a band above after being let go: on or off.\n");
        put(&o, s->release ? "release = on\n" : "release = off\n");
    }
    put(&o, "# Re-centre in a game: hold L + R + Triangle for 2 seconds with the stick let go.\n");
    put(&o, s->recenter ? "recenter = on\n" : "recenter = off\n");
    return o.over ? -1 : o.len;
}

/* ---- the correction ------------------------------------------------------------------------- */

unsigned int cal_isqrt(unsigned int v)
{
    unsigned int res = 0, bit = 1u << 30;

    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* d raw units as a part of span (1/16 raw units), CAL_ONE = the edge; at most twice that. */
static int norm(int d, int span)
{
    int v = d * 16 * CAL_ONE / span;

    return clampi(v, -2 * CAL_ONE, 2 * CAL_ONE);
}

static void normalised(const cal_map *m, int x, int y, int *nx, int *ny)
{
    int dx = x - m->cx, dy = y - m->cy;

    *nx = norm(dx, dx < 0 ? m->span_l : m->span_r);
    *ny = norm(dy, dy < 0 ? m->span_u : m->span_d);
}

int cal_radius(const cal_map *m, int x, int y)
{
    int nx, ny;

    normalised(m, x, y, &nx, &ny);
    return (int)cal_isqrt((unsigned int)(nx * nx + ny * ny));
}

/* The nearest of the eight directions (tan 22.5 degrees is 0.4142). */
static int dir_of(int nx, int ny)
{
    int ax = nx < 0 ? -nx : nx, ay = ny < 0 ? -ny : ny;

    if (ay * 10000 <= ax * 4142)
        return nx >= 0 ? CAL_RIGHT : CAL_LEFT;
    if (ax * 10000 <= ay * 4142)
        return ny >= 0 ? CAL_DOWN : CAL_UP;
    if (nx >= 0)
        return ny >= 0 ? CAL_DOWN_RIGHT : CAL_UP_RIGHT;
    return ny >= 0 ? CAL_DOWN_LEFT : CAL_UP_LEFT;
}

int cal_direction(const cal_map *m, int x, int y)
{
    int nx, ny;

    normalised(m, x, y, &nx, &ny);
    return dir_of(nx, ny);
}

/* The dead zone in the direction of (nx, ny): between the nearest straight direction and the
   nearest diagonal, blended by how far the reading is from the one towards the other. */
static int zone_at(const cal_map *m, int nx, int ny)
{
    int ax = nx < 0 ? -nx : nx, ay = ny < 0 ? -ny : ny, axis, diag, t;

    if (ax == 0 && ay == 0)
        return m->zone[CAL_RIGHT];
    if (nx >= 0)
        diag = ny >= 0 ? CAL_DOWN_RIGHT : CAL_UP_RIGHT;
    else
        diag = ny >= 0 ? CAL_DOWN_LEFT : CAL_UP_LEFT;
    if (ax >= ay) {
        axis = nx >= 0 ? CAL_RIGHT : CAL_LEFT;
        t = ay * CAL_ONE / ax;
    } else {
        axis = ny >= 0 ? CAL_DOWN : CAL_UP;
        t = ax * CAL_ONE / ay;
    }
    return m->zone[axis] + (m->zone[diag] - m->zone[axis]) * t / CAL_ONE;
}

/* The directions as unit steps (CAL_ONE long), for how far out a reading is along one. */
static const int UNIT_X[CAL_DIRS] = {CAL_ONE, 2896, 0, -2896, -CAL_ONE, -2896, 0, 2896};
static const int UNIT_Y[CAL_DIRS] = {0, 2896, CAL_ONE, 2896, 0, -2896, -CAL_ONE, -2896};

static int along(int d, int nx, int ny)
{
    return (UNIT_X[d] * nx + UNIT_Y[d] * ny) / CAL_ONE;
}

static int along_raw(const cal_map *m, int d, int x, int y)
{
    int nx, ny;

    normalised(m, x, y, &nx, &ny);
    return along(d, nx, ny);
}

/*
 * The margins of a band on one axis, lo..hi, for a band whose side points `sign` that way (-1,
 * 0 across, 1). Where the stick stays varies from one let-go to the next, mostly along the way
 * it was let go (from below: how far down), and a few let-goes in the calibration do not show
 * all of it, so the band gets a wide margin that way; across, a narrower one. *out_far is how
 * much further out it is watched on its outer side, in raw steps.
 */
static void band_margins(int lo, int hi, int sign, int *in_lo, int *in_hi, int *out_lo, int *out_hi, int *out_far)
{
    int size = hi - lo, margin = sign ? clampi(size / 2, 6, 16) : clampi(size / 6, 4, 10), stay = clampi(size / 4, 4, 8);

    *out_far = sign ? margin + stay : 0;
    *in_lo = clampi(lo - margin, 0, 255);
    *in_hi = clampi(hi + margin, 0, 255);
    *out_lo = clampi(*in_lo - stay, 0, 255);
    *out_hi = clampi(*in_hi + stay, 0, 255);
}

/*
 * A band, ready to watch: the band with a margin to land in, a wider one to stay in, and how
 * far out along its side it is watched (`far`): the band's outer edge and those margins, never
 * past CAL_FAR_MAX, so a push towards that edge always leaves it and always counts as past
 * it. 0 if the band is too far out to be told from a push.
 */
static int prepare_trap(const cal_map *m, cal_trap *t, const cal_band *b, int d)
{
    int sx = UNIT_X[d] > 0 ? 1 : UNIT_X[d] < 0 ? -1 : 0, sy = UNIT_Y[d] > 0 ? 1 : UNIT_Y[d] < 0 ? -1 : 0;
    int far_x, far_y, mid, outer, a;

    band_margins(b->lo_x, b->hi_x, sx, &t->lo_x, &t->hi_x, &t->out_lo_x, &t->out_hi_x, &far_x);
    band_margins(b->lo_y, b->hi_y, sy, &t->lo_y, &t->hi_y, &t->out_lo_y, &t->out_hi_y, &far_y);
    /* The band's middle, and its corner furthest out along the side. */
    mid = along_raw(m, d, (b->lo_x + b->hi_x) / 2, (b->lo_y + b->hi_y) / 2);
    outer = along_raw(m, d, b->lo_x, b->lo_y);
    a = along_raw(m, d, b->hi_x, b->lo_y);
    outer = a > outer ? a : outer;
    a = along_raw(m, d, b->lo_x, b->hi_y);
    outer = a > outer ? a : outer;
    a = along_raw(m, d, b->hi_x, b->hi_y);
    outer = a > outer ? a : outer;
    /* Plus the outer margins, as a part of the travel that way. */
    t->far = outer + along_raw(m, d, m->cx + sx * far_x, m->cy + sy * far_y);
    t->far = t->far < CAL_FAR_MAX ? t->far : CAL_FAR_MAX;
    return mid < t->far - CAL_ONE / 50;
}

void cal_prepare(cal_map *m, const cal_settings *s)
{
    int d, base, least;

    m->active = 0;
    m->cx = m->cy = 128;
    m->span_l = m->span_r = m->span_u = m->span_d = 128 * 16;
    for (d = 0; d < CAL_DIRS; d++)
        m->zone[d] = 0;
    m->hyst = 0;
    m->strength = 0;
    m->smoothing = 0;
    m->hold = 0;
    m->traps = 0;
    if (!s || !cal_valid(s))
        return;
    m->cx = s->center_x;
    m->cy = s->center_y;
    m->span_l = (s->center_x - s->min_x) * 16 * s->reach / 100;
    m->span_r = (s->max_x - s->center_x) * 16 * s->reach / 100;
    m->span_u = (s->center_y - s->min_y) * 16 * s->reach / 100;
    m->span_d = (s->max_y - s->center_y) * 16 * s->reach / 100;
    base = s->deadzone * CAL_ONE / 100;
    for (d = 0; d < CAL_DIRS; d++) {
        /* The rest area was measured in parts of the whole travel; the correction counts in
           parts of `reach` of it. */
        int zone = base + (s->format >= 2 ? (s->zone[d] * CAL_ONE + s->reach / 2) / s->reach : 0);
        m->zone[d] = zone < CAL_ONE * 3 / 4 ? zone : CAL_ONE * 3 / 4;
    }
    m->strength = s->strength;
    m->smoothing = s->smoothing;
    m->hold = s->smoothing;
    if (s->format >= 2) {
        least = m->span_l;
        least = m->span_r < least ? m->span_r : least;
        least = m->span_u < least ? m->span_u : least;
        least = m->span_d < least ? m->span_d : least;
        /* Hysteresis: twice the wiggle at rest, 2 to 6 % of the travel. */
        m->hyst = clampi(2 * s->jitter * 16 * CAL_ONE / least, CAL_ONE * 2 / 100, CAL_ONE * 6 / 100);
        /* Smoothing holds a flicker of about a step of the stick each way at light, two at
           medium, three at strong (a step of the stick is a little more than one of the
           output), and more for a wigglier stick. */
        m->hold = s->smoothing ? clampi(s->smoothing * (2 + s->jitter) / 2 + 1, 0, 12) : 0;
        if (s->release)
            for (d = 0; d < CAL_DIRS; d++)
                if (s->stuck[d].set && prepare_trap(m, &m->trap[d], &s->stuck[d], d))
                    m->traps |= 1 << d;
    }
    m->active = 1;
}

/* A part of the way to the edge as a reading: 0 is 128, the edge 255 or 0. */
static int to_raw(int n)
{
    int v;

    if (n >= 0) {
        v = 128 + (n * 127 + CAL_ONE / 2) / CAL_ONE;
        return v > 255 ? 255 : v;
    }
    v = 128 - (-n * 128 + CAL_ONE / 2) / CAL_ONE;
    return v < 0 ? 0 : v;
}

/* a / 100, rounded to the nearest whole number. */
static int div100(int a)
{
    return a >= 0 ? (a + 50) / 100 : -((-a + 50) / 100);
}

/* Outside the dead zone `zone`: the distance past its edge, stretched so the stick's edge is
   still the edge. */
static void beyond_zone(int nx, int ny, unsigned int r2, int zone, int *cx, int *cy)
{
    int r = (int)cal_isqrt(r2), rn;

    if (r <= zone)
        r = zone + 1;
    rn = (r - zone) * CAL_ONE / (CAL_ONE - zone);
    *cx = to_raw(nx * rn / r);
    *cy = to_raw(ny * rn / r);
}

void cal_correct(const cal_map *m, int x, int y, int *ox, int *oy, int *dead)
{
    int nx, ny, cx = 128, cy = 128, zone, in_dead = 0;
    unsigned int r2;

    if (!m->active) {
        *ox = x;
        *oy = y;
        if (dead)
            *dead = 0;
        return;
    }
    normalised(m, x, y, &nx, &ny);
    r2 = (unsigned int)(nx * nx + ny * ny);
    zone = zone_at(m, nx, ny);
    if (r2 <= (unsigned int)(zone * zone))
        in_dead = 1;
    else
        beyond_zone(nx, ny, r2, zone, &cx, &cy);
    *ox = x + div100((cx - x) * m->strength);
    *oy = y + div100((cy - y) * m->strength);
    if (dead)
        *dead = in_dead;
}

static void forget_past(cal_state *st)
{
    int k;

    for (k = 0; k < CAL_RELEASE_READINGS; k++) {
        st->past_r[k] = -1;
        st->past_sides[k] = 0;
        st->past_dir[k] = 0;
    }
}

/* A new reading into the last few: r if it was past the bands of `sides`, else -1. */
static void remember(cal_state *st, int r, int sides, int dir)
{
    int k;

    for (k = CAL_RELEASE_READINGS - 1; k > 0; k--) {
        st->past_r[k] = st->past_r[k - 1];
        st->past_sides[k] = st->past_sides[k - 1];
        st->past_dir[k] = st->past_dir[k - 1];
    }
    st->past_r[0] = sides ? r : -1;
    st->past_sides[0] = sides;
    st->past_dir[0] = dir;
}

void cal_reset(cal_state *st)
{
    st->have = st->x = st->y = 0;
    st->inside = 0;
    st->timed = 0;
    st->time = 0;
    forget_past(st);
    st->back = -1;
    st->back_n = 0;
    st->stuck = -1;
}

int cal_in_band(const cal_trap *t, int x, int y)
{
    return x >= t->lo_x && x <= t->hi_x && y >= t->lo_y && y <= t->hi_y;
}

/* In the band's margin, and not further out along its side than it is watched: at the first
   reading, a stick already let go. */
static int lands(const cal_trap *t, int d, int x, int y, int nx, int ny)
{
    return cal_in_band(t, x, y) && along(d, nx, ny) <= t->far;
}

/* In its wider margin, and not further out along its side than it is watched: a stick let go
   stays let go here, and a let-go lands here. */
static int stays(const cal_trap *t, int d, int x, int y, int nx, int ny)
{
    return x >= t->out_lo_x && x <= t->out_hi_x && y >= t->out_lo_y && y <= t->out_hi_y && along(d, nx, ny) <= t->far;
}

/*
 * The let-go detection. A reading further out than a band along its side, pointing that way
 * or next to it, is past that band (it can be past several: bands of neighbouring sides may
 * lie close together or overlap). A reading that lands in a band's wider margin at most
 * CAL_RELEASE_READINGS readings after one that was past it, having come in fast and far
 * enough since (see CAL_RELEASE_DROP), is a stick let go: from then on it reads as centred
 * while it stays there. Easing in, arriving without having been
 * past, or passing through on the way to the rest point, the band means nothing (or a reading
 * or two). A stick in a band at the very first reading (a game starting after it was let go)
 * reads as let go too.
 */
static void watch_release(const cal_map *m, cal_state *st, int x, int y, int nx, int ny, unsigned int r2,
                          unsigned int time)
{
    int fresh = !st->timed || time != st->time, first = !st->timed, d, d0, j, k, r, sides;

    st->timed = 1;
    st->time = time;
    if (first)
        for (d = 0; d < CAL_DIRS; d++)
            if (((m->traps >> d) & 1) && lands(&m->trap[d], d, x, y, nx, ny)) {
                st->stuck = d;
                return;
            }
    if (st->stuck >= 0) {
        if (stays(&m->trap[st->stuck], st->stuck, x, y, nx, ny))
            return;
        /* Out of it, it reads normally at once; back in within a few readings (a wiggle wider
           than any measured), it reads as let go again. */
        st->back = st->stuck;
        st->back_n = 0;
        st->stuck = -1;
    }
    if (!fresh)
        return;
    d0 = dir_of(nx, ny);
    r = (int)cal_isqrt(r2);
    sides = 0;
    for (k = -1; k <= 1; k++) {
        d = (d0 + k + CAL_DIRS) % CAL_DIRS;
        if (((m->traps >> d) & 1) && along(d, nx, ny) > m->trap[d].far)
            sides |= 1 << d;
    }
    if (sides) {
        remember(st, r, sides, d0);
        st->back = -1;
        return;
    }
    if (st->back >= 0) {
        if (stays(&m->trap[st->back], st->back, x, y, nx, ny)) {
            st->stuck = st->back;
            st->back = -1;
            forget_past(st);
            return;
        }
        if (++st->back_n >= CAL_RELEASE_READINGS)
            st->back = -1;
    }
    /* Came in fast and far enough from a reading past a band, and landed in it? */
    for (j = 0; j < CAL_RELEASE_READINGS; j++) {
        int drop = st->past_r[j] - r;
        if (st->past_r[j] < 0 || drop < CAL_RELEASE_DROP || drop < (j + 1) * CAL_RELEASE_SPEED)
            continue;
        /* The way it was pointing then first, then its neighbours. */
        for (k = 0; k < 3; k++) {
            d = (st->past_dir[j] + (k == 1 ? -1 : k == 2 ? 1 : 0) + CAL_DIRS) % CAL_DIRS;
            if (((st->past_sides[j] >> d) & 1) && stays(&m->trap[d], d, x, y, nx, ny)) {
                st->stuck = d;
                forget_past(st);
                return;
            }
        }
    }
    remember(st, r, 0, d0);
}

void cal_apply(const cal_map *m, cal_state *st, unsigned char *px, unsigned char *py, unsigned int time, int *dead)
{
    int x = *px, y = *py, nx, ny, zone, limit, centred, cx = 128, cy = 128, ox, oy;
    unsigned int r2;

    if (dead)
        *dead = 0;
    if (!m->active)
        return;
    normalised(m, x, y, &nx, &ny);
    r2 = (unsigned int)(nx * nx + ny * ny);
    zone = zone_at(m, nx, ny);
    limit = st->inside ? zone + m->hyst : zone;
    st->inside = r2 <= (unsigned int)(limit * limit);
    if (m->traps) {
        watch_release(m, st, x, y, nx, ny, r2, time);
    } else {
        forget_past(st);
        st->back = -1;
        st->stuck = -1;
    }
    centred = st->inside || st->stuck >= 0;
    if (!centred)
        beyond_zone(nx, ny, r2, zone, &cx, &cy);
    ox = x + div100((cx - x) * m->strength);
    oy = y + div100((cy - y) * m->strength);
    if (m->smoothing > 0) {
        int dx = ox - st->x, dy = oy - st->y;

        if (dx < 0)
            dx = -dx;
        if (dy < 0)
            dy = -dy;
        /* A centred stick is always shown as centred, and full tilt as full tilt, so smoothing
           never leaves either off by a step. */
        if (!centred && st->have && dx <= m->hold && dy <= m->hold && ox != 0 && ox != 255 && oy != 0 &&
            oy != 255) {
            ox = st->x;
            oy = st->y;
        }
        st->x = ox;
        st->y = oy;
        st->have = 1;
    }
    *px = (unsigned char)ox;
    *py = (unsigned char)oy;
    if (dead)
        *dead = centred;
}
