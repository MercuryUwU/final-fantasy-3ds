#pragma once
#include <stdint.h>
/* The game's frame (g_ppu) as a 256x256 RGB565 texture in the 3DS's 8x8 tile
 * order (the last 16 rows are left alone). */
void Video_Convert(uint16_t* tex);
