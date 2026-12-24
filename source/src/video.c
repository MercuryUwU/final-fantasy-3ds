#include "video.h"
#include "ppu.h"
#include "../data/generated/palette_data.h"

/* x and y bits interleaved: where a pixel goes inside its 8x8 tile */
static const uint8_t mx[8] = { 0, 1, 4, 5, 16, 17, 20, 21 };

static uint16_t rgb565(uint8_t color, int emphasis) {
    const uint8_t* c = nes_master_palette[color & 0x3F];
    unsigned v[3];
    for (int i = 0; i < 3; i++) {
        v[i] = c[i];
        if (emphasis && (emphasis == 7 || !(emphasis & (1 << i)))) v[i] = v[i] * 3 / 4;
    }
    return (uint16_t)((v[0] >> 3) << 11 | (v[1] >> 2) << 5 | v[2] >> 3);
}

void Video_Convert(uint16_t* tex) {
    uint16_t pal[32], grey[32];
    int em = g_ppu.emphasis & 7;
    for (int i = 0; i < 32; i++) {
        pal[i] = rgb565(g_ppu.palette[i], em);
        grey[i] = rgb565(g_ppu.palette[i] & 0x30, em);
    }
    for (int y = 0; y < PPU_HEIGHT; y++) {
        uint16_t* row = tex + (y >> 3) * PPU_WIDTH * 8 + mx[y & 7] * 2;
        int sy = y + g_ppu.shake_y, shake = g_ppu.shake_x;
        int on = y >= g_ppu.bg_top && y < g_ppu.bg_top + g_ppu.bg_rows && sy >= 0 && sy < PPU_HEIGHT;
        int m0 = g_ppu.mono_x0[y], m1 = g_ppu.mono_x1[y];
        const uint8_t* src = on ? g_ppu.pixels[sy] : 0;
        if (on && !shake && m0 >= m1) {    /* nearly every line */
            for (int x = 0; x < PPU_WIDTH; x += 8, row += 64, src += 8)
                for (int i = 0; i < 8; i++) row[mx[i]] = pal[src[i] & 31];
            continue;
        }
        for (int x = 0; x < PPU_WIDTH; x++) {
            int sx = x + shake;
            int c = (on && sx >= 0 && sx < PPU_WIDTH) ? src[sx] & 31 : 0;
            row[(x >> 3) * 64 + mx[x & 7]] = (x >= m0 && x < m1) ? grey[c] : pal[c];
        }
    }
}
