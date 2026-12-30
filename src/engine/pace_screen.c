/* pace_screen.c: how often the screen refreshes, measured (pace_screen.h). */
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "pace.h"
#include "pace_screen.h"

#define KEPT 240                        /* the last times between two pictures */
#define EVERY 60                        /* looked at each so many pictures */
#define BREAK_NS 100000000ull           /* longer than this is a stop: it says nothing of the screen */

#define TOGETHER 4                      /* and the mean of so many of them one after the other */

static uint64_t apart[KEPT];            /* the render thread's, as all here but the two atomics */
static uint32_t count, at, since;
static uint64_t last;
static double hz;                       /* the game's updates a second; 0: not in use */
static atomic_int each, again;

void pace_screen_start(uint32_t update_hz)
{
    const char *e = getenv("NSHVC_SCREEN_CLOCK");
    hz = e && !strcmp(e, "0") ? 0 : (double)update_hz;
}

int pace_screen_each(void) { return atomic_load(&each); }
void pace_screen_again(void)
{
    atomic_store(&each, 0);
    atomic_store(&again, 1);
}

static void forget(void)
{
    count = at = since = 0;
    last = 0;
    atomic_store(&each, 0);
}

static int by_size(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

/* the middle one of the times, then the mean of those near it: a late picture now and then does not count. Gives back how
   many of them are near */
static uint32_t rate_of(uint64_t *times, double *rate)
{
    uint64_t middle;
    double sum = 0;
    uint32_t i, near = 0;
    qsort(times, KEPT, sizeof *times, by_size);
    middle = times[KEPT / 2];
    for (i = 0; i < KEPT; i++)
        if (times[i] > middle - middle / 4 && times[i] < middle + middle / 4) {
            sum += (double)times[i];
            near++;
        }
    *rate = near ? 1e9 * near / sum : 0;
    return near;
}

/* how many pictures an update that is, 0 if none. Taken up only when nearly all are alike, and given up only when many are not */
static int each_by(uint64_t *times, int now)
{
    double rate;
    uint32_t near = rate_of(times, &rate);
    int n = (int)(rate / hz + 0.5);
    if (n < 1 || n > PACE_SCREEN_MOST || !pace_same(rate / n, hz) || near * 100 < KEPT * (now == n ? 75u : 95u))
        return 0;
    return n;
}

/* Where the first picture of an update takes longer to make than the others, it is handed over a little late each time and the
   next one as much too soon, while the screen shows all of them evenly. So if the single times are too uneven, several
   together are asked, in which that is gone. */
static void look(void)
{
    uint64_t times[KEPT];
    uint32_t i, k;
    int now = atomic_load(&each), n;
    memcpy(times, apart, sizeof times);
    n = each_by(times, now);
    if (n == 0) {
        for (i = 0; i < KEPT; i++) {
            times[i] = 0;
            for (k = 0; k < TOGETHER; k++)
                times[i] += apart[(i + k) % KEPT];
            times[i] /= TOGETHER;
        }
        n = each_by(times, now);
    }
    if (n != now)
        atomic_store(&each, n);
}

void pace_screen_picture(uint64_t ns, int paced)
{
    if (hz <= 0)
        return;
    if (atomic_exchange(&again, 0) || !paced)
        forget();
    if (!paced)
        return;
    if (last && ns - last < BREAK_NS) {
        apart[at] = ns - last;
        at = (at + 1) % KEPT;
        if (count < KEPT)
            count++;
        if (++since >= EVERY && count == KEPT) {
            since = 0;
            look();
        }
    }
    last = ns;
}
