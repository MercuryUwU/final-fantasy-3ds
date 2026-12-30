/* PC check of "START skips dialogue": talks to the King (a jingle), then the bridge scene; the START that
 * skips must not open the menu, a later one must.  test_skip ROM */
#include <stdio.h>
#include "game.h"
#include "overworld_map.h"
#include "romdata.h"
#include "skip.h"
extern GameContext ff_ctx;
#define G (&ff_ctx)
static int step(int held, int pressed) {
    InputState in = { (uint8_t)held, (uint8_t)pressed, 0 };
    int on = Skip_Buttons(&in);
    if (on) for (int i = 0; i < 3; i++) { InputState s = { 0 }; Game_Update(G, &s); }
    Game_Update(G, &in);
    return on;
}
static int until_walk(const char* what, int menu_ok) {
    int n = 0, menu = 0;
    step(BTN_START, BTN_START);
    for (; n < 3000 && G->state != GS_WALK; n++) { step(n < 10 ? BTN_START : 0, 0); menu |= G->state == GS_MENU; }
    for (int i = 0; i < 30; i++) { step(0, 0); menu |= G->state == GS_MENU; }
    printf("%s: %d frames, menu %d\n", what, n, menu);
    return n >= 3000 || menu != menu_ok;
}
int main(int argc, char** argv) {
    int bad = 0;
    if (argc < 2 || RomData_Open(argv[1]) != ROM_OK || OWMap_Init()) return 1;
    Game_Init(G);
    Game_SetRandomEncounters(0);
    for (int i = 0; i < 300; i++) step(0, 0);
    G->save.game_flags[0x12] |= 1; G->save.bridge_vis = 0;
    Game_DebugGoto(G, 1, 0);
    for (int i = 0; i < 300; i++) step(0, 0);
    int found = -1;
    for (int id = 0; id < 64 && found < 0; id++) { int m, x, y, t; extern void SM_LookupNormal(uint8_t, int*, int*, int*, int*); SM_LookupNormal((uint8_t)id, &m, &x, &y, &t); if (m == 24) found = id; }
    Game_DebugGoto(G, 1, (uint8_t)found);
    for (int i = 0; i < 300; i++) step(0, 0);
    G->player.tile_x = 12; G->player.tile_y = 5; G->player.facing = BTN_UP;
    step(BTN_A, BTN_A);
    if (G->state != GS_DIALOGUE) { printf("no talk\n"); return 1; }
    for (int i = 0; i < 20; i++) step(0, 0);
    bad |= until_walk("talk", 0);
    printf("bridge built: %d\n", G->save.bridge_vis);
    Game_DebugGoto(G, 0, 0);
    G->mode = MODE_OW; G->state = GS_WALK; G->player.tile_x = 152; G->player.tile_y = 155; G->save.bridgescene = 1;
    for (int i = 0; i < 400 && G->state != GS_STORY; i++) step(0, 0);
    if (G->state != GS_STORY) { printf("no scene\n"); return 1; }
    for (int i = 0; i < 100; i++) step(0, 0);
    bad |= until_walk("bridge scene", 0);
    step(BTN_START, BTN_START);
    for (int i = 0; i < 100; i++) step(0, 0);
    printf("menu after START: %d\n", G->state == GS_MENU);
    bad |= G->state != GS_MENU;
    printf(bad ? "FAILED\n" : "ok\n");
    return bad;
}
