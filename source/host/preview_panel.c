/* PC pictures of the touch screen's pages: preview_panel ROM OUTDIR writes one PPM per scene. */
#include <stdio.h>
#include <string.h>
#include "apu.h"
#include "game.h"
#include "overworld_map.h"
#include "panel.h"
#include "romdata.h"
#include "sm_map.h"
extern GameContext ff_ctx;
static uint16_t fb[PANEL_W * PANEL_H];
static const char* dir;
static PanelInfo p = { .slot_state = { 0, 1, 1 }, .speed = 2, .speed_max = 4, .size_name = "Original size", .version = "v0.4" };
static void shot(const char* name) {
    char s[256];
    Panel_Draw(fb, &p);
    snprintf(s, sizeof(s), "%s/%s.ppm", dir, name);
    FILE* f = fopen(s, "wb");
    fprintf(f, "P6 %d %d 255\n", PANEL_W, PANEL_H);
    for (int i = 0; i < PANEL_W * PANEL_H; i++) {
        uint16_t c = fb[i];
        fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static void run(int n) { InputState in = { 0 }; while (n--) Game_Update(&ff_ctx, &in); }
static void at(int x, int y) { ff_ctx.player.tile_x = x; ff_ctx.player.tile_y = y; }
static void map(int normal, int id, const char* name) {
    char s[64];
    Game_SetRandomEncounters(0);
    Game_DebugGoto(&ff_ctx, normal, id);
    run(300);
    p.page = PAGE_MAP;
    p.zoom = 0; snprintf(s, sizeof(s), "%s-all", name); shot(s);
    p.zoom = 1; snprintf(s, sizeof(s), "%s-near", name); shot(s);
    printf("%s: map %d mode %d state %d\n", name, SM_GetMapId(), ff_ctx.mode, ff_ctx.state);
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
    p.zoom = 0; shot("world-start");
    p.zoom = 1; shot("world-start-near");
    p.page = PAGE_ITEMS; shot("items-start");
    p.page = PAGE_SAVE; shot("save");
    Party_ApplyDebug(&ff_ctx.save);
    SaveData* s = &ff_ctx.save;
    s->characters[1].ailments = 3; s->characters[2].ailments = 2; s->characters[3].ailments = 1; s->characters[3].cur_hp = 0;
    s->characters[0].cur_hp /= 3;
    p.page = PAGE_PARTY; shot("party");
    Panel_Touch(&p, 100, 180, &v); shot("hero4");
    Panel_Touch(&p, 100, 180, &v); Panel_Touch(&p, 100, 20, &v); shot("hero1");
    Panel_Touch(&p, 100, 20, &v);
    p.page = PAGE_ITEMS; shot("items-debug");
    for (int i = 1; i <= 16; i++) s->items[i] = 1;
    s->has_canoe = 1; for (int i = 0x12; i < 0x15; i++) s->items[i] = 1;
    shot("items-all");
    s->game_flags[0x12] |= 1; s->bridge_vis = 1; s->ship_vis = 1; s->ship_x = 150; s->ship_y = 165;
    s->airship_vis = 0x1F; s->airship_x = 160; s->airship_y = 170; s->canal_vis = 0; s->items[0x15] = 1; s->items[0x13] = 0; s->items[0x10] = 0; s->items[0xF] = 0; s->items[7] = 0; s->items[0xD] = 0;
    at(153, 165); p.page = PAGE_MAP; p.zoom = 0; shot("world-late"); p.zoom = 1; shot("world-late-near");
    /* mid-story, for show */
    for (int i = 1; i <= 0x15; i++) s->items[i] = 0;
    s->items[1] = s->items[2] = s->items[5] = s->items[9] = 1; s->has_canoe = 0; s->airship_vis = 0;
    s->characters[1].ailments = 3; s->characters[2].ailments = s->characters[3].ailments = 0; s->characters[3].cur_hp = 120;
    ff_ctx.player.vehicle = 4; at(118, 170); p.zoom = 0; shot("show-world"); ff_ctx.player.vehicle = 1;
    p.page = PAGE_ITEMS; shot("show-items"); p.page = PAGE_PARTY; shot("show-party"); Panel_Touch(&p, 9, 70, &v); shot("show-hero"); Panel_Touch(&p, 9, 70, &v);
    map(1, 5, "show-cave"); map(0, 3, "show-town");
    ff_ctx.fx_next = FXNEXT_BATTLE; ff_ctx.pending_formation = 0x7F; ff_ctx.state = GS_FX; run(200); p.page = PAGE_PARTY; shot("battle-party"); printf("battle state %d\n", ff_ctx.state);
    static const struct { int n, id; const char* s; } go[] = { { 0, 0, "e0" }, { 0, 1, "e1" }, { 0, 2, "e2" }, { 0, 8, "e8" }, { 0, 12, "e12" }, { 0, 14, "e14" }, { 0, 22, "e22" }, { 1, 20, "n20" }, { 1, 40, "n40" }, { 1, 5, "n5" } };
    for (unsigned i = 0; i < sizeof(go) / sizeof(go[0]); i++) map(go[i].n, go[i].id, go[i].s);
    return 0;
}
