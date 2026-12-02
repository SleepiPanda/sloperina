/* The unused mask (unusedmask.c): Armor_Mask_Base on young Link, for the NPCs' third amiibo mask line. */
#ifndef UNUSEDMASK_H
#define UNUSEDMASK_H

#include <stdbool.h>

bool unusedmask_on(void);
void unusedmask_set(bool on); /* reloads the map */
void unusedmask_frame(void);  /* every frame: learns and keeps the "wearing a mask" number */

#endif
