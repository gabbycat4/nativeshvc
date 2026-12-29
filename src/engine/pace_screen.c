/* pace_screen.c: how often the screen refreshes, measured (pace_screen.h). */
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "pace.h"
#include "pace_screen.h"

#define KEPT 240                        /* the last times between two pictures */
#define EVERY 60                        /* looked at each so many pictures */
#define BREAK_NS 100000000ull           /* longer than this is a stop: it says nothing of the screen */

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

/* the middle one of the times, then the mean of those near it: a late picture now and then does not count */
static void look(void)
{
    uint64_t sorted[KEPT], middle;
    double sum = 0, rate;
    uint32_t i, near = 0;
    int now = atomic_load(&each), n;
    memcpy(sorted, apart, sizeof sorted);
    qsort(sorted, KEPT, sizeof *sorted, by_size);
    middle = sorted[KEPT / 2];
    for (i = 0; i < KEPT; i++)
        if (sorted[i] > middle - middle / 4 && sorted[i] < middle + middle / 4) {
            sum += (double)sorted[i];
            near++;
        }
    rate = 1e9 * near / sum;
    n = (int)(rate / hz + 0.5);
    /* taken up only when nearly all are alike, and given up only when many are not */
    if (n < 1 || n > PACE_SCREEN_MOST || !pace_same(rate / n, hz) || near * 100 < KEPT * (now == n ? 75u : 95u))
        n = 0;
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
