/*
 * The calibration, as the app guides it: three steps, each fed one reading of the stick per
 * frame (60 a second). Plain C with no PSP calls, so the tests run it on a PC.
 *
 *   1. Rest: the stick let go. The readings are averaged once they have kept within a few steps
 *      of each other for a second and a half; if the stick moves, the count starts again.
 *   2. Range: the stick pushed to the edge and turned round. Its lowest and highest readings
 *      each way are kept, and which of 16 directions it has reached (at least ROUND_REACH away
 *      from the rest point). Done after three turns, or earlier when the user says so once
 *      every direction was reached.
 *   3. Let go from every side: pushed to the edge in each of the eight directions, twice (four
 *      times where it stays off), and let go. A let-go is the stick coming back from the edge; where it then comes to rest
 *      counts wherever that is, once it has stopped travelling (its middle no longer moves,
 *      however much it wiggles), or after a second and a half whatever it does. Then
 *      three quarters of a second of it is kept: its middle and how far it wiggles.
 *
 * The result: the rest point is where the stick rested in step 1. Let-goes that came back near
 * it give the rest area its shape (how far it reaches each way, with the wiggle); a side whose
 * let-goes stayed well off gets a band where the plugin reads the stick as let go after it is
 * let go from that side.
 */
#ifndef CAL_MEASURE_H
#define CAL_MEASURE_H

#include "../common/cal_core.h"

#define MEASURE_SECTORS 16

#define REST_FRAMES 90      /* 1.5 s */
#define REST_STILL 6        /* readings within this many steps of each other count as still */
#define ROUND_REACH 56      /* this far from the rest point counts as at the edge */
#define ROUND_TURNS 3

#define RELEASES_EACH 2     /* let-goes asked for from each direction */
#define RELEASES_STUCK 4    /* from a direction where the stick stayed off: where it stays varies */
#define RELEASES_MAX 32     /* kept at most (four from each direction) */
#define EDGE_PART 90        /* a push this many percent of the way to the edge counts */
#define RELEASE_BACK 16     /* back this far from the furthest point counts as let go */
#define AGAIN_NEAR 10       /* within this of the furthest point again: pushed again */
#define SETTLE_WINDOW 6     /* two windows of this many readings... */
#define SETTLE_MOVE 4       /* ...whose middles are this close: it has stopped travelling */
#define SETTLE_TIMEOUT 90   /* or this many readings after the let-go, whatever it does */
#define SAMPLE_FRAMES 45    /* then this many are kept */
#define CAME_BACK_PART 25   /* coming to rest within this percent of the travel: it came back */

enum { STEP_REST, STEP_RANGE, STEP_RELEASE, STEP_DONE };
enum { REL_WAIT_PUSH, REL_PUSHED, REL_SETTLING, REL_SAMPLING };

/* One let-go: where it was let go from, and where it stayed. */
typedef struct {
    int dir;
    int x, y;                       /* the middle of where it came to rest */
    int lo_x, hi_x, lo_y, hi_y;     /* and as far as it wiggled there */
    int came_back;                  /* close to the rest point */
} measure_release;

typedef struct {
    int step;

    /* rest */
    int rest_n, rest_sx, rest_sy, rest_lo_x, rest_hi_x, rest_lo_y, rest_hi_y;
    int rest_restarts;
    int rest_x, rest_y;

    /* range */
    int min_x, max_x, min_y, max_y;
    unsigned char sector_visits[MEASURE_SECTORS];
    int last_sector;

    /* let go from every side */
    int phase;                      /* REL_... */
    int deep_x, deep_y, deep_r, deep_dir;
    int hist_x[2 * SETTLE_WINDOW], hist_y[2 * SETTLE_WINDOW], hist_n, waited;
    int s_n, s_sx, s_sy, s_lo_x, s_hi_x, s_lo_y, s_hi_y;
    int releases;
    measure_release release[RELEASES_MAX];
    unsigned char per_dir[CAL_DIRS];
    unsigned char per_dir_off[CAL_DIRS];     /* of them, the ones where it stayed off */
} measure;

void measure_start(measure *m);
/* One reading. Returns 1 when the step changed. */
int measure_feed(measure *m, int x, int y);
/* Ends the range step early (the user is done turning). 0 if not every direction was reached. */
int measure_end_range(measure *m);
/* Ends the let-go step with what was measured so far. */
void measure_skip_releases(measure *m);

/* How far the current step is, 0..100. */
int measure_progress(const measure *m);
/* Directions reached in the range step. */
int measure_sectors_reached(const measure *m);
/* The sector (0..15, clockwise from the right) a reading is in, or -1 when it is not at the edge. */
int measure_sector(const measure *m, int x, int y);
/* The direction to push next in the let-go step (CAL_RIGHT ...), or -1 when all are done. */
int measure_wanted(const measure *m);
/* Let-goes counted so far, and how many are asked for: RELEASES_EACH from each direction,
   RELEASES_STUCK from one where the stick stayed off. */
int measure_releases_done(const measure *m);
int measure_releases_needed(const measure *m);

/*
 * The calibration from what was measured, into s (in format 2; its tuning is kept, the dead
 * zone set to the margin beyond the rest area). Returns 1, or 0 if the stick did not reach far
 * enough to be calibrated (s is not changed then).
 */
int measure_result(const measure *m, cal_settings *s);

#endif
