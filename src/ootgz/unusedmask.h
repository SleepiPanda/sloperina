/* The unused mask (unusedmask.c): the cut third amiibo mask's number, for the NPCs' third amiibo mask line. */
#ifndef UNUSEDMASK_H
#define UNUSEDMASK_H

#include <stdbool.h>

bool unusedmask_on(void);
void unusedmask_set(bool on);
void unusedmask_frame(void);  /* every frame: holds the "wearing a mask" number */

#endif
