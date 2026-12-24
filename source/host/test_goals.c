/* PC check of Panel_Goal: plays the story's conversations through the game's own
 * talk routines, in order, and prints the goal shown before each. */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "overworld_map.h"
#include "panel.h"
#include "romdata.h"
#include "talk.h"
extern GameContext ff_ctx;
static int fails;
static void expect(const char* part) {
    int x, y;
    const char* g = Panel_Goal(&x, &y);
    int ok = strstr(g, part) != NULL;
    printf("%s %3d,%3d %s\n", ok ? "ok  " : "FAIL", x, y, g);
    fails += !ok;
}
static void talk(int id) {
    TalkResult r;
    MapObjects* m = &ff_ctx.objs;
    memset(m, 0, sizeof(*m));
    m->obj[0].id = m->obj[0].rawid = id;
    Talk_ToObject(&ff_ctx.save, m, 0, &r);
}
int main(int argc, char** argv) {
    if (argc < 2 || RomData_Open(argv[1]) != ROM_OK || OWMap_Init()) return 1;
    static const uint8_t cls[4] = { 0, 1, 2, 3 }, names[4][4] = { { 0x8A, 0x8A, 0x8A, 0x8A }, { 0x8B, 0x8B, 0x8B, 0x8B }, { 0x8C, 0x8C, 0x8C, 0x8C }, { 0x8D, 0x8D, 0x8D, 0x8D } };
    Game_NewGame(&ff_ctx, cls, names);
    SaveData* s = &ff_ctx.save;
    uint8_t* it = s->items;
    expect("Garland"); talk(2); talk(3);
    expect("King"); talk(1);
    expect("LUTE"); talk(0x12);
    expect("Bikke"); talk(4); talk(4);
    expect("Marsh"); it[2]++;
    expect("Northwest"); talk(7);
    expect("Matoya"); talk(0xA);
    expect("doctor"); talk(5);
    expect("KEY from"); talk(6);
    expect("TNT from"); it[6]++;
    expect("Nerrick"); talk(8);
    expect("Vampire"); talk(0xC);
    expect("RUBY behind"); it[9]++;
    expect("Give the RUBY"); talk(0x14);
    expect("Sarda"); talk(0xD);
    expect("Lich"); it[0x15]++;
    expect("CANOE"); s->has_canoe++;
    expect("Kary"); it[0x12]++;
    expect("Find the FLOATER"); it[0xB]++;
    expect("Use the FLOATER"); s->airship_vis = 0x1F;
    expect("BOTTLE at"); it[0xF]++;
    expect("Open the BOTTLE"); it[0xF] = 0; s->game_flags[0x13] |= 1;
    expect("fairy"); talk(0x13);
    expect("submarine girl"); talk(0x10);
    expect("Kraken"); it[0x13]++;
    expect("SLAB in"); it[8]++;
    expect("Unne"); talk(0xB);
    expect("CHIME"); it[0xC]++;
    expect("CUBE"); talk(0x11);
    if (!it[0xE]) { printf("(CUBE given by hand)\n"); it[0xE]++; }
    expect("Tiamat"); it[0x14]++;
    expect("Black Orb"); talk(0xCA);
    expect("Chaos");
    printf("%d failed\n", fails);
    return fails;
}
