/* pace_log.c: how long each step of the game stays on the screen, written down.
 *
 * Pictures wait for the display one by one (FIFO), so each one is on the screen for one refresh, unless the next comes too
 * late: then it stays for more. The time each picture is handed over is therefore the display's own clock, but for a little
 * jitter. All is kept in memory and written at the end, so that the disk never holds up a picture.
 *
 * The time is the program's, not the display's own report: single pictures can be off by a part of a refresh, sums cannot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pace_log.h"

#define MOST 1300000u                   /* 90 minutes at 240 a second */
#define SETTLE_NS 3000000000ull         /* the first pictures, while the window opens, are not judged */
#define BREAK_NS 250000000ull           /* longer than this is a stop (another window, a load), not a step */
#define KINDS 17

typedef struct { uint64_t ns; uint32_t update; float between; uint8_t ahead, each, paced; } Picture;

static Picture *kept;
static uint32_t count, lost, hz;
static const char *path;

void pace_log_start(uint32_t update_hz)
{
    path = getenv("NSHVC_PACE_LOG");
    if (!path || !*path)
        return;
    kept = (Picture *)malloc(MOST * sizeof *kept);
    if (!kept)
        return;
    memset(kept, 1, MOST * sizeof *kept);       /* the memory is there before the game starts */
    hz = update_hz;
}

void pace_log_picture(uint64_t ns, uint64_t update, uint32_t ahead, float between, int each, int paced)
{
    Picture *p;
    if (!kept)
        return;
    if (count == MOST) {
        lost++;
        return;
    }
    p = &kept[count++];
    p->ns = ns;
    p->update = (uint32_t)update;
    p->between = between;
    p->ahead = (uint8_t)ahead;
    p->each = (uint8_t)each;
    p->paced = (uint8_t)(paced != 0);
}

static int by_size(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

/* a refresh in ns: the middle one of all the times between two pictures, then the mean of those near it */
static double refresh_ns(uint32_t first)
{
    uint64_t *d = (uint64_t *)malloc((count + 1) * sizeof *d), middle;
    double sum = 0;
    uint32_t i, n = 0, near = 0;
    if (!d)
        return 0;
    for (i = first + 1; i < count; i++)
        if (kept[i].paced && kept[i - 1].paced && kept[i].ns - kept[i - 1].ns < BREAK_NS)
            d[n++] = kept[i].ns - kept[i - 1].ns;
    if (n < 100) {
        free(d);
        return 0;
    }
    qsort(d, n, sizeof *d, by_size);
    middle = d[n / 2];
    for (i = 0; i < n; i++)
        if (d[i] > middle - middle / 4 && d[i] < middle + middle / 4) {
            sum += (double)d[i];
            near++;
        }
    free(d);
    return sum / near;
}

static void line(FILE *f, const char *what, const uint64_t *of, uint64_t all)
{
    int k;
    fprintf(f, "%s\n", what);
    for (k = 0; k < KINDS; k++)
        if (of[k])
            fprintf(f, "  %2d%s  %8llu  %6.2f %%\n", k, k == KINDS - 1 ? "+" : " ", (unsigned long long)of[k],
                    100.0 * (double)of[k] / (double)all);
}

static void report(FILE *f)
{
    uint64_t pictures[KINDS] = { 0 }, refreshes[KINDS] = { 0 }, steps = 0, skipped = 0, back = 0, stops = 0, late = 0, aheads = 0, by_screen = 0, changes = 0;
    uint32_t first = 0, i, from;
    double refresh, played = 0;
    while (first < count && kept[first].ns - kept[0].ns < SETTLE_NS)
        first++;
    refresh = refresh_ns(first);
    fprintf(f, "pictures %u, not kept %u, game steps a second %u\n", count, lost, hz);
    if (refresh <= 0) {
        fprintf(f, "too few pictures paced by a display: nothing to judge\n");
        return;
    }
    for (i = first; i < count; i++) {
        by_screen += kept[i].each != 0;
        changes += i > first && kept[i].each != kept[i - 1].each;
    }
    for (i = from = first + 1; i < count; i++) {
        const Picture *p = &kept[i], *q = &kept[i - 1];
        uint64_t gap = p->ns - q->ns;
        long long on = (long long)(p->update + p->ahead) - (long long)(q->update + q->ahead);
        if (gap >= BREAK_NS || !p->paced || !q->paced) {
            stops++;
            from = 0;                   /* this step was cut: not judged */
            continue;
        }
        played += (double)gap;
        if ((double)gap > 1.5 * refresh)
            late++;
        if (p->ahead != q->ahead)
            aheads++;
        if (on == 0)
            continue;
        if (on > 1)
            skipped += (uint64_t)(on - 1);
        if (on < 0)
            back++;
        if (from && from != first + 1) {
            uint32_t n = i - from;
            int r = (int)((double)(p->ns - kept[from].ns) / refresh + 0.5);
            pictures[n < KINDS ? n : KINDS - 1]++;
            refreshes[r < 0 ? 0 : r < KINDS ? r : KINDS - 1]++;
            steps++;
        }
        from = i;
    }
    fprintf(f, "the screen, as measured: %.3f refreshes a second (%.3f ms each)\n", 1e9 / refresh, refresh / 1e6);
    fprintf(f, "a game step should stay for %.2f refreshes\n", 1e9 / refresh / hz);
    fprintf(f, "the screen was the clock for %.2f %% of the pictures, changes of the clock %llu\n",
            100.0 * (double)by_screen / (double)(count - first), (unsigned long long)changes);
    fprintf(f, "played %.1f s, steps judged %llu\n", played / 1e9, (unsigned long long)steps);
    fprintf(f, "late pictures (the one before stayed too long) %llu\n", (unsigned long long)late);
    fprintf(f, "steps never shown %llu, steps back %llu, changes of the run ahead %llu, stops %llu\n", (unsigned long long)skipped,
            (unsigned long long)back, (unsigned long long)aheads, (unsigned long long)stops);
    if (!steps)
        return;
    line(f, "how many PICTURES showed one step:", pictures, steps);
    line(f, "how many REFRESHES one step stayed, by the clock:", refreshes, steps);
}

void pace_log_end(void)
{
    FILE *f;
    uint32_t i;
    if (!kept)
        return;
    if (!(f = fopen(path, "w"))) {
        fprintf(stderr, "nativeshvc: cannot write %s\n", path);
    } else {
        report(f);
        fprintf(f, "\nus between step ahead place each paced\n");
        for (i = 1; i < count; i++)
            fprintf(f, "%llu %u %u %.3f %u %u\n", (unsigned long long)((kept[i].ns - kept[i - 1].ns) / 1000), kept[i].update, kept[i].ahead,
                    (double)kept[i].between, kept[i].each, kept[i].paced);
        fclose(f);
        report(stderr);
    }
    free(kept);
    kept = NULL;
}
