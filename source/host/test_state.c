/* PC check of save states and 2x speed: plays with random buttons from power-on, saves,
 * plays on, loads and plays the same again; pictures and sound must be the same. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apu.h"
#include "game.h"
#include "overworld_map.h"
#include "ppu.h"
#include "romdata.h"
#include "state.h"
#include "video.h"
extern GameContext ff_ctx;
static uint8_t held;
static uint16_t tex[256 * 256];
static uint32_t rnd;
static uint32_t hash(uint32_t h, const void* p, size_t n) { const uint8_t* b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static uint32_t play(int frames, int fast, uint8_t* held0, int check) {
    uint32_t h = 2166136261u;
    static int16_t a[600];
    for (int i = 0; i < frames; i++) {
        if (fast) { InputState s = { *held0, 0, 0 }; Game_SetMusicHold(1); for (int k = 0; k < fast; k++) Game_Update(&ff_ctx, &s); Game_SetMusicHold(0); }
        if (i % 9 == 0) rnd = rnd * 1664525u + 1013904223u;
        uint8_t b = i % 9 < 6 ? (uint8_t)(1u << ((rnd >> 24) % 6)) : 0;      /* a direction, A or B */
        if (i % 9 < 6 && (rnd >> 20 & 15) == 0) b = 0x80;
        uint8_t c = b ^ *held0;
        InputState in = { b, c & b, c & ~b };
        *held0 = b;
        Game_Update(&ff_ctx, &in);
        Apu_Render(a, 547, 32728);
        Game_Draw(&ff_ctx);
        Video_Convert(tex);
        if (check) {                      /* the texture against ff1-recomp's own picture */
            static uint32_t px[240 * 256];
            Ppu_ToRGBA(px, 256);
            for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) {
                int o = 0;
                for (int k = 0; k < 3; k++) o |= (x >> k & 1) << (2 * k) | (y >> k & 1) << (2 * k + 1);
                uint32_t p = px[y * 256 + x];
                uint16_t w = (p >> 27) << 11 | (p >> 18 & 63) << 5 | (p >> 11 & 31);
                if (tex[((y >> 3) * 32 + (x >> 3)) * 64 + o] != w) { printf("FAIL picture %d,%d\n", x, y); exit(1); }
            }
        }
        h = hash(hash(h, tex, sizeof(tex)), a, 547 * 2);
    }
    return h;
}
int main(int argc, char** argv) {
    if (argc < 3 || RomData_Open(argv[1]) != ROM_OK || OWMap_Init()) return 1;
    Game_SetSavePath("/nonexistent/ff1.sav");
    Apu_Reset();
    Game_PowerOn(&ff_ctx);
    int fails = 0;
    for (int round = 0; round < 12; round++) {
        rnd = 77 + round * 1001;
        play(900, round & 3, &held, round < 4);
        if (State_Save(argv[2]) != STATE_OK) return 2;
        uint8_t held1 = held;
        uint32_t r1 = rnd, a = play(700, round & 3, &held, 0);
        int mode = ff_ctx.mode, state = ff_ctx.state;
        if (State_Load(argv[2]) != STATE_OK) return 3;
        held = held1; rnd = r1;
        uint32_t b = play(700, round & 3, &held, 0);
        printf("round %2d, speed %dx: %s (mode %d state %d)\n", round, (round & 3) + 1, a == b ? "same" : "DIFFERENT", mode, state);
        fails += a != b;
        if (round == 5) Game_Init(&ff_ctx);     /* then from inside the world, with battles */
    }
    return fails;
}
