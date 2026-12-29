/* pace_screen.h: the screen is the clock (pace_screen.c, loop.c's run_live).
 *
 * On a screen that refreshes a whole number of times for each update of the game (240 Hz: 4, 120: 2, 60: 1) an update runs
 * every so many pictures, whatever the wall clock says. By the wall clock alone some updates stay a refresh longer or shorter
 * than the others, as no screen keeps to exactly 240: 239.79 Hz gave about one in 85.
 *
 * The rate is measured from the pictures themselves, so it is that of the screen the window is really on. */
#ifndef ENGINE_PACE_SCREEN_H
#define ENGINE_PACE_SCREEN_H

#include <stdint.h>

#define PACE_SCREEN_MOST 16             /* pictures an update */
#define PACE_SCREEN_LOST 2.5            /* this many updates behind, a picture is asked for: the time is let go, never jumped over */
#define PACE_SCREEN_HIDDEN 6.0          /* and with no picture asked for (a hidden window): the game goes on by the clock */

void pace_screen_start(uint32_t update_hz);     /* NSHVC_SCREEN_CLOCK=0 leaves the wall clock in charge */
/* on the render thread, once a picture has been handed to the display: the time, and whether a display paced it */
void pace_screen_picture(uint64_t ns, int paced);
/* any thread: the pictures an update; 0 while the rate is not known, not steady, or not the game's own a whole number of times */
int  pace_screen_each(void);
void pace_screen_again(void);           /* any thread: what was measured no longer holds: measured anew */

#endif
