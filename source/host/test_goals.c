/* PC check of the guide: goes through the whole story by following the red dot, from the start to Chaos.
 * At each dot the party is put beside it and takes the last step (or talks) in the real game;
 * the way there is the search's.  test_goals ROM [OUTDIR for pictures] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "guide.h"
#include "overworld_map.h"
#include "romdata.h"
#include "sm_map.h"
#include "panel.h"
#include "skip.h"
extern GameContext ff_ctx;
#define G (&ff_ctx)
static uint16_t fb[320 * 240];
static const char* dir;
static int frames, shots;
static PanelInfo p = { .slot_state = { 0, 1, 1 }, .speed = 1, .speed_max = 4, .size_name = "Original", .version = "v1.1" };
static void frame(int held, int pressed) { if (G->state == GS_DIALOGUE) G->dlgsfx = 0;      /* (no waiting for the jingle) */ InputState in = { (uint8_t)held, (uint8_t)pressed, 0 }; Game_Update(G, &in); frames++; }
static void settle(void) { for (int i = 0; i < 5000 && G->state != GS_WALK; i++) frame(0, G->state == GS_DIALOGUE || G->state == GS_STORY ? BTN_A : 0); while (G->player.moving) frame(0, 0); }
static void shot(void) {
    char s[256];
    if (!dir) return;
    Panel_Draw(fb, &p);
    snprintf(s, sizeof(s), "%s/story%03d.ppm", dir, shots++);
    FILE* f = fopen(s, "wb");
    fprintf(f, "P6 320 240 255\n");
    for (int i = 0; i < 320 * 240; i++) { uint16_t c = fb[i % 320 * 240 + 239 - i / 320]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 4, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
static int place(void) { return G->mode == MODE_OW ? -1 : SM_GetMapId(); }
static const int dxy[4][3] = { { 0, 1, BTN_UP }, { 0, -1, BTN_DOWN }, { 1, 0, BTN_LEFT }, { -1, 0, BTN_RIGHT } };
static int walkable(int x, int y) { return G->mode == MODE_OW ? !(OWMap_GetTerrain(x & 255, y & 255) & 1) || !(OWMap_GetTerrain(x & 255, y & 255) & 2) : (SM_GetMetatile(SM_GetTileID(x, y))->prop0 & 0x1F) != 1 && (SM_GetMetatile(SM_GetTileID(x, y))->prop0 & 0x1E) != 8 && !(SM_GetMetatile(SM_GetTileID(x, y))->prop0 & 0xC0); }
/* beside x, y, then one step onto it (or talk to it); 1: something changed */
static int do_step(int x, int y, int talk) {
    int id = Guide_Goal()->id, was = place();
    for (int i = 0; i < 4; i++) {
        int px = x + dxy[i][0], py = y + dxy[i][1];
        if (!walkable(px, py)) continue;
        G->player.tile_x = px & (was < 0 ? 255 : 63); G->player.tile_y = py & (was < 0 ? 255 : 63);
        if (was < 0) G->player.vehicle = G->player.vehicle_next = OWMap_GetTerrain(px & 255, py & 255) & 1 ? 2 : 1;
        int ox = G->player.tile_x, oy = G->player.tile_y;
        for (int k = 0; k < 24 && G->state == GS_WALK; k++) { if (G->player.moving) frame(0, 0); else if (G->player.tile_x == ox && G->player.tile_y == oy) frame(dxy[i][2], 0); else break; }
        if (talk && G->state == GS_WALK) { G->player.facing = dxy[i][2]; frame(0, BTN_A); }
        int fight = 0;
        for (int k = 0; k < 5000 && G->state != GS_WALK; k++) {
            if (G->state == GS_BATTLE) { fight = 1; for (int c = 0; c < 4; c++) G->save.characters[c].ailments = 0; G->state = GS_WALK; break; }    /* (won) */
            frame(0, G->state == GS_DIALOGUE || G->state == GS_STORY ? BTN_A : 0);
        }
        settle();
        if (Guide_Goal()->id != id || place() != was || fight || (was >= 0 && (abs(G->player.tile_x - x) + abs(G->player.tile_y - y)) > 1)) return 1;
    }
    return 0;
}
int main(int argc, char** argv) {
    if (argc < 2 || RomData_Open(argv[1]) != ROM_OK || OWMap_Init()) return 1;
    dir = argc > 2 ? argv[2] : NULL;
    static const uint8_t cls[4] = { 0, 1, 4, 5 }, names[4][4] = { { 0x8A, 0x8A, 0x8A, 0x8A }, { 0x8B, 0x8B, 0x8B, 0x8B }, { 0x8C, 0x8C, 0x8C, 0x8C }, { 0x8D, 0x8D, 0x8D, 0x8D } };
    Game_NewGame(G, cls, names);
    Game_SetRandomEncounters(0);
    settle();
    SaveData* s = &G->save;
    int last = 0, same = 0;
    for (int hop = 0; hop < 400; hop++) {
        const Goal g = *Guide_Goal();
        int x = -1, y = -1, here = 0, via = 0, n = 0, ok;
        for (int i = 0; i < 400; i++) { Guide_Step(1000); if (Guide_Dot(&x, &y, &here, &via) && ++n > 3) break; }
        ok = Guide_Dot(&x, &y, &here, &via);
        /* the test jumps, so the ship stays behind: moor it at the nearest landing place it has a way from */
        if (!ok && s->ship_vis) {
            int cx = place() < 0 ? G->player.tile_x : G->ow_return_x, cy = place() < 0 ? G->player.tile_y : G->ow_return_y;
            if (g.kind != G_NOWHERE) for (int r = 1; r < 60 && !ok; r++) for (int a = -r; a <= r && !ok; a++) for (int e = 0; e < 4 && !ok; e++) {
                int sx = (cx + (e < 2 ? a : e == 2 ? r : -r)) & 255, sy = (cy + (e >= 2 ? a : e == 0 ? r : -r)) & 255, dock = 0;
                if (s->airship_vis) {
                    if (OWMap_GetTerrain(sx, sy) & 9) continue;
                    s->airship_x = (uint8_t)sx; s->airship_y = (uint8_t)sy;
                    for (int i = 0; i < 600; i++) Guide_Step(1000);
                    ok = Guide_Dot(&x, &y, &here, &via);
                    if (ok) printf("   (airship landed at %d,%d)\n", sx, sy);
                    continue;
                }
                if (OWMap_GetTerrain(sx, sy) & 4) continue;
                for (int k = 0; k < 4; k++) dock |= (OWMap_GetTerrain((sx + dxy[k][0]) & 255, (sy + dxy[k][1]) & 255) & 0x21) == 0x20;
                if (!dock) continue;
                s->ship_x = (uint8_t)sx; s->ship_y = (uint8_t)sy;
                for (int i = 0; i < 600; i++) Guide_Step(1000);
                ok = Guide_Dot(&x, &y, &here, &via);
                if (ok) printf("   (ship moored at %d,%d)\n", sx, sy);
            }
        }
        if (g.id != last) { printf("== %s (%s)\n", g.what, g.where); last = g.id; same = 0; }
        printf("   %s %d at %d,%d -> %s%d,%d%s%s\n", place() < 0 ? "world" : "map", place(), G->player.tile_x, G->player.tile_y, ok ? here ? "GOAL " : "" : "NO WAY ", x, y, via & 1 ? " by ship" : "", via & 2 ? " by airship" : "");
        shot();
        if (!strncmp(g.what, "Open the BOTTLE", 15)) { s->items[15] = 0; s->game_flags[0x13] |= 1; if (place() >= 0) MapObj_Show(&G->objs, s, 0x13); continue; }
        if (!ok) { printf("FAILED\n"); return 1; }
        if (++same > 25) { printf("FAILED: going round in circles\n"); return 1; }
        if (!strcmp(g.what, "Beat Chaos") && here) { printf("the end, %d hops, all found\n", hop); return 0; }
        if (here && g.kind == G_WORLD) { if (g.arg == 2) { s->items[15] = 1; G->player.tile_x = x; G->player.tile_y = y + 3; } else { G->player.tile_x = x; G->player.tile_y = y; G->player.vehicle = G->player.vehicle_next = 1; s->airship_vis = 0x1F; s->airship_x = x; s->airship_y = y; } continue; }
        if (here && !strncmp(g.what, "Use the ROD", 11)) { s->game_flags[0x16] &= ~1; MapObj_Hide(&G->objs, s, 0x16); continue; }
        if (here && !strncmp(g.what, "Use the LUTE", 11)) { MapObj_Hide(&G->objs, s, 0x17); continue; }
        if (!do_step(x, y, here && g.kind != G_TILE) ) { printf("FAILED: the step did nothing: %d,%d state %d tiles", G->player.tile_x, G->player.tile_y, G->state); for (int k = 0; k < 4; k++) printf(" %02x", SM_GetMetatile(SM_GetTileID(x + dxy[k][0], y + dxy[k][1]))->prop0); printf("\n"); return 1; }
        if (s->ship_vis && !s->ship_x) { s->ship_x = 208; s->ship_y = 151; }
    }
    return 1;
}
