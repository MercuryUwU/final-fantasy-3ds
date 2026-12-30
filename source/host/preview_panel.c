/* PC pictures of the touch screen: preview_panel ROM OUTDIR writes one PPM per scene. */
#include <stdio.h>
#include <string.h>
#include "apu.h"
#include "game.h"
#include "guide.h"
#include "overworld_map.h"
#include "panel.h"
#include "romdata.h"
#include "sm_map.h"
extern GameContext ff_ctx;
static uint16_t fb[320 * 240];
static const char* dir;
static PanelInfo p = { .slot_state = { 0, 1, 1 }, .speed = 1, .speed_max = 4, .size_name = "Original", .version = "v1.1" };
static void shot(const char* name) {
    char s[256];
    for (int i = 0; i < 300; i++) Guide_Step(1000);
    Panel_Draw(fb, &p);
    snprintf(s, sizeof(s), "%s/%s.ppm", dir, name);
    FILE* f = fopen(s, "wb");
    fprintf(f, "P6 320 240 255\n");
    for (int i = 0; i < 320 * 240; i++) {
        uint16_t c = fb[i % 320 * 240 + 239 - i / 320];
        fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static void run(int n) { InputState in = { 0 }; while (n--) Game_Update(&ff_ctx, &in); }
static void at(int x, int y) { ff_ctx.player.tile_x = x; ff_ctx.player.tile_y = y; }
static void map(int normal, int id) {
    char s[64];
    Game_DebugGoto(&ff_ctx, normal, id);
    run(300);
    int m = SM_GetMapId();
    p.zoom = 0; snprintf(s, sizeof(s), "map%02d", m); shot(s);
    p.zoom = 1; snprintf(s, sizeof(s), "all%02d", m); shot(s); p.zoom = 0;
}
int main(int argc, char** argv) {
    int v;
    if (argc < 3 || RomData_Open(argv[1]) != ROM_OK || OWMap_Init()) return 1;
    dir = argv[2];
    Apu_Reset();
    Game_PowerOn(&ff_ctx);
    shot("title");
    Game_Init(&ff_ctx);
    run(200);
    Game_SetRandomEncounters(0);
    shot("world-start");
    p.zoom = 1; shot("world-whole"); p.zoom = 0;
    p.page = PAGE_ITEMS; shot("items-start");
    p.page = PAGE_SAVE; shot("save"); p.page = PAGE_MAP;
    Party_ApplyDebug(&ff_ctx.save);
    SaveData* s = &ff_ctx.save;
    s->characters[1].ailments = 3; s->characters[3].ailments = 1; s->characters[3].cur_hp = 0; s->characters[0].cur_hp /= 5;
    shot("party");
    for (int i = 0; i < 4; i++) { char n[16]; Panel_Touch(&p, 250, 30 + 47 * i, &v); snprintf(n, sizeof(n), "hero%d", i + 1); shot(n); Panel_Touch(&p, 100, 100, &v); }
    p.page = PAGE_ITEMS; shot("items-debug");
    for (int i = 1; i <= 16; i++) s->items[i] = 1;
    s->has_canoe = 1; for (int i = 0x12; i < 0x15; i++) s->items[i] = 1;
    s->airship_vis = 0x1F; s->airship_x = 160; s->airship_y = 170;
    shot("items-all"); p.page = PAGE_MAP;
    s->game_flags[0x12] |= 1; s->bridge_vis = 1; s->ship_vis = 1; s->ship_x = 150; s->ship_y = 165; s->canal_vis = 0;
    at(153, 165); shot("world-late");
    for (int i = 0; i < 32; i++) map(0, i);
    for (int i = 0; i < 64; i++) map(1, i);
    static const uint8_t form[] = { 0x00, 0x7F, 0x7B, 0x05, 0x20, 0x35, 0x4A };
    for (unsigned i = 0; i < sizeof(form); i++) {
        char n[16];
        ff_ctx.fx_next = FXNEXT_BATTLE; ff_ctx.pending_formation = form[i]; ff_ctx.state = GS_FX; run(200);
        snprintf(n, sizeof(n), "battle%d", i); shot(n);
        ff_ctx.state = GS_WALK;
    }
    return 0;
}
