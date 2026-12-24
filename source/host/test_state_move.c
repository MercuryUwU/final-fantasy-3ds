/* PC check that a state made by one build loads in another whose memory is laid out
 * differently.  Built twice (PAD moves everything); `make` ROM DIR saves a state in many
 * places and the hash of what follows; `check` loads each and compares. */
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
extern char ff_bss_begin[];
static uint8_t held;
static uint32_t rnd;
static uint16_t tex[65536];
static uint32_t hash(uint32_t h, const void* p, size_t n) { const uint8_t* b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static uint32_t play(int frames, int buttons) {
    static int16_t a[600];
    uint32_t h = 2166136261u;
    for (int i = 0; i < frames; i++) {
        if (i % 9 == 0) rnd = rnd * 1664525u + 1013904223u;
        uint8_t b = buttons && i % 9 < 6 ? (uint8_t)(1u << ((rnd >> 24) % 6)) : 0;
        InputState in = { b, (uint8_t)(b & ~held), (uint8_t)(held & ~b) };
        held = b;
        Game_Update(&ff_ctx, &in);
        Apu_Render(a, 547, 32728);
        Game_Draw(&ff_ctx);
        Video_Convert(tex);
        h = hash(hash(h, tex, sizeof(tex)), a, 1094);
    }
    return h;
}
enum { SHOPS = 71 };
static void scene(int n) {
    Game_PowerOn(&ff_ctx);
    if (n == 0) { play(400, 0); return; }
    Game_Init(&ff_ctx);
    Party_ApplyDebug(&ff_ctx.save);
    play(120, 0);
    if (n <= SHOPS) { ff_ctx.pending_shop_id = n; ff_ctx.fx_next = FXNEXT_SHOP; ff_ctx.state = GS_FX; play(200, 0); }
    else if (n == SHOPS + 1) { ff_ctx.fx_next = FXNEXT_MENU; ff_ctx.state = GS_FX; play(100, 0); }
    else if (n == SHOPS + 2) { ff_ctx.fx_next = FXNEXT_MINIMAP; ff_ctx.state = GS_FX; play(100, 0); }
    else if (n == SHOPS + 3) { ff_ctx.fx_next = FXNEXT_MINIGAME; ff_ctx.state = GS_FX; play(100, 0); }
    else if (n == SHOPS + 4) { ff_ctx.fx_next = FXNEXT_BRIDGE; ff_ctx.state = GS_FX; play(150, 0); }
    else if (n < SHOPS + 10) { ff_ctx.fx_next = FXNEXT_BATTLE; ff_ctx.pending_formation = n; ff_ctx.state = GS_FX; play(150, 0); }
    else { Game_DebugGoto(&ff_ctx, 0, n % 30); play(200, 0);                       /* a town, with its menu open */
           if (n & 1) { ff_ctx.fx_next = FXNEXT_MENU; ff_ctx.state = GS_FX; play(60, 0); } }
}
int main(int argc, char** argv) {
    int make = !strcmp(argv[1], "make"), fails = 0, seen[16] = { 0 };
    if (RomData_Open(argv[2]) != ROM_OK || OWMap_Init()) return 1;
    Game_SetSavePath("/nonexistent/ff1.sav");
    Game_SetRandomEncounters(1);
    Apu_Reset();
    Game_PowerOn(&ff_ctx);
    printf("%s: bss at %p\n", argv[1], (void*)ff_bss_begin);
    if (!make) { scene(SHOPS + 2); play(50, 1); }      /* be somewhere else first */
    const int count = SHOPS + 24;
    for (int n = 0; n < count; n++) {
        char p[256], q[256];
        snprintf(p, sizeof(p), "%s/%d.bin", argv[3], n);
        snprintf(q, sizeof(q), "%s/%d.txt", argv[3], n);
        rnd = 5 + n;
        if (make) { scene(n); if (State_Save(p)) return 2; }
        else { int r = State_Load(p); if (r) { printf("scene %d: load %d\n", n, r); return 3; } }
        seen[ff_ctx.state]++;
        held = 0; rnd = 99 + n;
        uint32_t h = play(250, 1), want = 0;
        FILE* f = fopen(q, make ? "w" : "r");
        if (make) fprintf(f, "%u", h); else { if (fscanf(f, "%u", &want) != 1) return 4; if (want != h) { fails++; printf("scene %d (state %d) DIFFERENT\n", n, ff_ctx.state); } }
        fclose(f);
    }
    printf("%d scenes, %d different; by game state:", count, fails);
    for (int i = 0; i < 16; i++) printf(" %d", seen[i]);
    puts("");
    return fails;
}
