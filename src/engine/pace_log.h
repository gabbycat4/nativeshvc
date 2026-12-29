/* pace_log.h: how long each step of the game stays on the screen, written down (pace_log.c). It changes nothing. */
#ifndef ENGINE_PACE_LOG_H
#define ENGINE_PACE_LOG_H

#include <stdint.h>

/* NSHVC_PACE_LOG names the file; without it nothing is kept and the calls below do nothing */
void pace_log_start(uint32_t update_hz);
/* on the render thread, once a picture has been handed to the display: the time, the game's updates in it, the steps it
   was run ahead, where it lies between two updates, the pictures an update (0: the wall clock), whether a display paced it */
void pace_log_picture(uint64_t ns, uint64_t update, uint32_t ahead, float between, int each, int paced);
void pace_log_end(void);        /* when no thread draws any more: the file written */

#endif
