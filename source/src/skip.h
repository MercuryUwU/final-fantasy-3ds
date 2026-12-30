#pragma once
#include "input.h"
/* START skips dialogue: while a box or a scene that only waits for a button is on the screen,
 * START closes it and whatever follows by itself.  Never answers a choice.  Call once per
 * screen refresh with the player's buttons; changes them to what the game shall see.
 * Returns 1 while skipping. */
int Skip_Buttons(InputState* in);
