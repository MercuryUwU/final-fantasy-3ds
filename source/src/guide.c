#include <string.h>
#include "guide.h"
#include "game.h"
#include "overworld_map.h"
#include "sm_map.h"
#include "../data/generated/mapobj_data.h"
#include "../data/generated/rom_banks.h"
#include "../data/generated/teleport_data.h"
#include "../data/generated/treasure_data.h"

extern GameContext ff_ctx;
#define G (&ff_ctx)

/* ---------------------------------------------------------------- the story */
enum { IT_LUTE = 1, IT_CROWN, IT_CRYSTAL, IT_HERB, IT_KEY, IT_TNT, IT_ADAMANT, IT_SLAB, IT_RUBY, IT_ROD,
       IT_FLOATER, IT_CHIME, IT_TAIL, IT_CUBE, IT_BOTTLE, IT_OXYALE,
       ORB_FIRE = 0x12, ORB_WATER, ORB_AIR, ORB_EARTH };
enum { OB_KING = 1, OB_GARLAND, OB_PRINCESS, OB_BIKKE, OB_ELFDOC, OB_ELFPRINCE, OB_ASTOS, OB_NERRICK, OB_SMITH, OB_MATOYA,
       OB_UNNE, OB_VAMPIRE, OB_SARDA, OB_BAHAMUT, OB_SUBENGINEER = 0x10, OB_CUBEBOT, OB_PRINCESS_2, OB_FAIRY, OB_TITAN,
       OB_SAGE, OB_RODPLATE, OB_LUTEPLATE, OB_LAST, OB_LICH = 0x1B, OB_KARY, OB_KRAKEN, OB_TIAMAT, OB_CHIME = 0xBB, OB_BLACKORB = 0xCA };
#define HAS(i)     (G->save.items[i] != 0)
#define VISIBLE(o) (G->save.game_flags[o] & 1)
#define EVENT(o)   (G->save.game_flags[o] & 2)
enum { W_CARAVAN = 2, W_FLOATER = 3 };

const Goal* Guide_Goal(void) {
    static Goal g;
#define GOAL(k, a, gx, gy, s, w) do { g = (Goal){ s, w, __LINE__, k, a, gx, gy }; return &g; } while (0)
    const SaveData* s = &G->save;
    if (!VISIBLE(OB_PRINCESS_2)) {
        if (VISIBLE(OB_GARLAND)) GOAL(G_OBJ, OB_GARLAND, 129, 123, "Beat Garland", "Temple of Fiends");
        GOAL(G_OBJ, OB_PRINCESS, 129, 123, "Talk to the princess", "Temple of Fiends");
    }
    if (!s->bridge_vis) GOAL(G_OBJ, OB_KING, 152, 159, "Talk to the King", "Coneria Castle, 2F");
    if (!s->ship_vis) {
        if (!HAS(IT_LUTE)) GOAL(G_OBJ, OB_PRINCESS_2, 152, 159, "Get the princess's LUTE", "Coneria Castle, 2F");
        GOAL(G_OBJ, OB_BIKKE, 210, 149, EVENT(OB_BIKKE) ? "Get the ship from Bikke" : "Beat Bikke's pirates", "Pravoka");
    }
    if (s->canal_vis) {
        if (HAS(IT_TNT)) GOAL(G_OBJ, OB_NERRICK, 100, 155, "Give the TNT to Nerrick", "Dwarf Cave");
        if (HAS(IT_KEY)) GOAL(G_CHEST, IT_TNT, 152, 159, "Get the TNT", "Coneria Castle, locked room");
        if (EVENT(OB_ELFPRINCE)) GOAL(G_OBJ, OB_ELFPRINCE, 135, 221, "Get the KEY from the prince", "Elfland Castle");
        if (HAS(IT_HERB)) GOAL(G_OBJ, OB_ELFDOC, 135, 221, "Give the HERB to the doctor", "Elfland Castle");
        if (HAS(IT_CRYSTAL)) GOAL(G_OBJ, OB_MATOYA, 168, 117, "Give Matoya her CRYSTAL", "Matoya's Cave");
        if (HAS(IT_CROWN)) GOAL(G_OBJ, OB_ASTOS, 102, 186, "Show the king the CROWN", "Northwest Castle");
        GOAL(G_CHEST, IT_CROWN, 102, 236, "Find the CROWN", "Marsh Cave B3");
    }
    if (!HAS(ORB_EARTH)) {
        if (VISIBLE(OB_VAMPIRE)) GOAL(G_OBJ, OB_VAMPIRE, 65, 186, "Beat the Vampire", "Earth Cave B3");
        if (!HAS(IT_ROD)) {
            if (VISIBLE(OB_TITAN)) {
                if (HAS(IT_RUBY)) GOAL(G_OBJ, OB_TITAN, 42, 174, "Give the RUBY to Titan", "Titan's Tunnel");
                GOAL(G_CHEST, IT_RUBY, 65, 186, "Take the Vampire's RUBY", "Earth Cave B3");
            }
            GOAL(G_OBJ, OB_SARDA, 30, 190, "Get the ROD from Sarda", "Sarda's Cave");
        }
        if (VISIBLE(OB_RODPLATE)) GOAL(G_OBJ, OB_RODPLATE, 65, 186, "Use the ROD on the plate", "Earth Cave B3");
        if (VISIBLE(OB_LICH)) GOAL(G_OBJ, OB_LICH, 65, 186, "Beat Lich", "Earth Cave B5");
        GOAL(G_TILE, SM_TP_SPEC_EARTHORB, 65, 186, "Light the Earth orb", "Earth Cave B5");
    }
    if (!s->has_canoe) GOAL(G_OBJ, OB_SAGE, 219, 216, "Get the CANOE from a sage", "Crescent Lake");
    if (!HAS(ORB_FIRE) && VISIBLE(OB_KARY)) GOAL(G_OBJ, OB_KARY, 188, 203, "Beat Kary", "Gurgu Volcano B5");
    if (!HAS(ORB_FIRE)) GOAL(G_TILE, SM_TP_SPEC_FIREORB, 188, 203, "Light the Fire orb", "Gurgu Volcano B5");
    if (!s->airship_vis) {
        if (HAS(IT_FLOATER)) GOAL(G_WORLD, W_FLOATER, 218, 237, "Use the FLOATER here", "Desert by Crescent Lake");
        GOAL(G_CHEST, IT_FLOATER, 197, 183, "Find the FLOATER", "Ice Cave B2");
    }
    if (!HAS(ORB_WATER)) {
        if (HAS(IT_OXYALE)) {
            if (VISIBLE(OB_SUBENGINEER)) GOAL(G_OBJ, OB_SUBENGINEER, 61, 57, "Go to the submarine", "Onrac");
            if (!HAS(IT_SLAB) && !EVENT(OB_UNNE)) GOAL(G_CHEST, IT_SLAB, 61, 57, "Find the SLAB", "Sea Shrine, by submarine");
            if (VISIBLE(OB_KRAKEN)) GOAL(G_OBJ, OB_KRAKEN, 61, 57, "Beat Kraken", "Sea Shrine, by submarine");
            GOAL(G_TILE, SM_TP_SPEC_WATERORB, 61, 57, "Light the Water orb", "Sea Shrine, by submarine");
        }
        if (VISIBLE(OB_FAIRY)) GOAL(G_OBJ, OB_FAIRY, 222, 27, "Get OXYALE from the fairy", "Gaia, at the spring");
        if (HAS(IT_BOTTLE)) GOAL(G_NOWHERE, 0, 222, 27, "Open the BOTTLE", "START, then ITEM");
        GOAL(G_WORLD, W_CARAVAN, 29, 49, "Buy the BOTTLE, 50000 G", "Hidden caravan, desert");
    }
    if (!HAS(ORB_AIR)) {
        if (!HAS(IT_CHIME)) {
            if (EVENT(OB_UNNE)) GOAL(G_OBJ, OB_CHIME, 235, 98, "Get the CHIME", "Lefein");
            if (HAS(IT_SLAB)) GOAL(G_OBJ, OB_UNNE, 81, 159, "Take the SLAB to Dr. Unne", "Melmond");
            GOAL(G_CHEST, IT_SLAB, 61, 57, "Find the SLAB", "Sea Shrine, by submarine");
        }
        if (!HAS(IT_CUBE)) GOAL(G_OBJ, OB_CUBEBOT, 54, 29, "Get the robot's CUBE", "Waterfall, by canoe");
        if (VISIBLE(OB_TIAMAT)) GOAL(G_OBJ, OB_TIAMAT, 194, 58, "Beat Tiamat", "Sky Palace 5F");
        GOAL(G_TILE, SM_TP_SPEC_AIRORB, 194, 58, "Light the Air orb", "Sky Palace 5F");
    }
    if (!HAS(IT_LUTE)) GOAL(G_OBJ, OB_PRINCESS_2, 152, 159, "Get the princess's LUTE", "Coneria Castle, 2F");
    if (VISIBLE(OB_BLACKORB)) GOAL(G_OBJ, OB_BLACKORB, 129, 123, "Touch the Black Orb", "Temple of Fiends");
    if (VISIBLE(OB_LUTEPLATE)) GOAL(G_OBJ, OB_LUTEPLATE, 129, 123, "Use the LUTE on the plate", "Temple of Fiends, the past");
    GOAL(G_OBJ, OB_LAST, 129, 123, "Beat Chaos", "Temple of Fiends, the past");
#undef GOAL
}

/* ---------------------------------------------------------------- the maps, from the ROM */
#define MAPS 61
enum { LAND = MAPS, SEA, AIR };         /* the world map: on foot or by canoe, by ship, by airship */

static uint8_t grid[MAPS][4096], have[MAPS];

static const uint8_t* load(int map) {   /* (as SM_LoadMap, which only holds the map the party is on) */
    uint8_t* g = grid[map];
    if (have[map]) return g;
    unsigned pos = rom_sm_maps[map * 2] | rom_sm_maps[map * 2 + 1] << 8;
    int n = 0;
    while (n < 4096 && pos + 1 < sizeof(rom_sm_maps)) {
        int c = rom_sm_maps[pos++];
        if (c == 0xFF) break;
        if (!(c & 0x80)) { g[n++] = (uint8_t)c; continue; }
        int k = rom_sm_maps[pos++];
        for (k = k ? k : 256; k-- && n < 4096; ) g[n++] = c & 0x7F;
    }
    have[map] = 1;
    return g;
}

/* A tile's two property bytes. */
static const uint8_t* props(int map, int x, int y) { return rom_bank_00 + 0x800 + tilesets[map] * 256 + load(map)[y * 64 + x] * 2; }

/* ---------------------------------------------------------------- the search */
typedef struct { uint8_t map, x, y, via, first, fx, fy; } Node;         /* first: fx, fy is the way out of the present map that was taken */
#define QUEUE 200000
static Node queue[QUEUE];
static int head, tail, running, round_edge;     /* round_edge: off a map's edge to its other side as well */
static uint8_t seen[MAPS][512], seen_world[3][8192];
static int8_t depth[MAPS];              /* how many floors a warp can go back from this map; -1: not from here */
static int from_map, goal_id;           /* what the search is for */
static Goal goal;
static struct { int ok, map, id, x, y, here, via; } found;

static int present(void) { return G->mode == MODE_OW ? LAND : SM_GetMapId(); }

static void put(int map, int x, int y, const Node* n, int via, int out) {
    uint8_t* s = map < MAPS ? &seen[map][(y & 63) * 8 + (x & 63) / 8] : &seen_world[map - LAND][(y & 255) * 32 + (x & 255) / 8];
    if (*s >> (x & 7) & 1 || tail == QUEUE) return;
    *s |= (uint8_t)(1 << (x & 7));
    Node* o = &queue[tail++];
    *o = *n;
    o->map = (uint8_t)map;
    o->x = (uint8_t)x;
    o->y = (uint8_t)y;
    o->via = (uint8_t)via;
    if (out && !o->first) { o->first = 1; o->fx = n->x; o->fy = n->y; }
}

static void start(int edge) {
    Node n = { 0 };
    round_edge = edge;
    head = tail = 0;
    running = 1;
    memset(seen, 0, sizeof(seen));
    memset(seen_world, 0, sizeof(seen_world));
    memset(depth, -1, sizeof(depth));
    goal = *Guide_Goal();
    goal_id = goal.id;
    from_map = present();
    if (from_map == LAND) {
        int v = G->player.vehicle;
        put(v == 8 ? AIR : v == 4 ? SEA : LAND, G->player.tile_x & 255, G->player.tile_y & 255, &n, 0, 0);
    } else if (from_map >= 0 && from_map < MAPS) {
        depth[from_map] = (int8_t)G->warp_depth;
        put(from_map, G->player.tile_x & 63, G->player.tile_y & 63, &n, 0, 0);
    } else running = 0;
}

static void arrived(const Node* n, int x, int y) {
    running = 0;
    /* where a town's whole edge leads out, stay with the place shown first */
    if (n->first && found.ok && found.map == from_map && found.id == goal_id && !found.here && from_map < MAPS) {
        const uint8_t *a = props(from_map, found.x, found.y), *b = props(from_map, n->fx, n->fy);
        if (a[0] == b[0] && a[1] == b[1] && (a[0] & 0xC0) != SM_TP_TELE_NORM) { found.via = n->via; return; }
    }
    found.ok = 1;
    found.map = from_map;
    found.id = goal_id;
    found.here = !n->first;
    found.x = n->first ? n->fx : x;
    found.y = n->first ? n->fy : y;
    found.via = n->via;
}

static int is_goal(int map, int x, int y) {
    if (map >= LAND) return goal.kind == G_WORLD && map == LAND && OWMap_GetSpecial(x, y) == goal.arg;
    if (goal.kind == G_OBJ) {
        if (map == from_map) {          /* (people walk about) */
            for (int i = 0; i < MAPOBJ_SLOTS; i++) {
                const MapObj* o = &G->objs.obj[i];
                if (o->rawid == goal.arg && (o->phys_x & 63) == x && (o->phys_y & 63) == y) return 1;
            }
            return 0;
        }
        const uint8_t* o = lut_MapObjects + map * 48;
        for (int i = 0; i < MAPOBJ_SLOTS; i++, o += 3) if (o[0] == goal.arg && (o[1] & 63) == x && (o[2] & 63) == y) return 1;
        return 0;
    }
    const uint8_t* p = props(map, x, y);
    if (goal.kind == G_CHEST) return (p[0] & SM_TP_SPEC_MASK) == SM_TP_SPEC_TREASURE && treasure_data[p[1]] == goal.arg;
    return goal.kind == G_TILE && (p[0] & SM_TP_SPEC_MASK) == goal.arg;
}

static int blocked(int map, int x, int y) {             /* by someone who never moves */
    const uint8_t* o = lut_MapObjects + map * 48;
    for (int i = 0; i < MAPOBJ_SLOTS; i++, o += 3)
        if (o[0] && (o[1] & 0x40) && (o[1] & 63) == x && (o[2] & 63) == y && VISIBLE(o[0])) return 1;
    return 0;
}

static int can_walk(int map, int x, int y) {
    int p = props(map, x, y)[0];
    if ((p & 0x1F) == 1) return 0;
    switch (p & SM_TP_SPEC_MASK) {
    case SM_TP_SPEC_TREASURE: return 0;
    case SM_TP_SPEC_LOCKED: if (!HAS(IT_KEY)) return 0; break;
    case SM_TP_SPEC_CROWN:  if (!HAS(IT_CROWN)) return 0; break;
    case SM_TP_SPEC_CUBE:   if (!HAS(IT_CUBE)) return 0; break;
    case SM_TP_SPEC_4ORBS:  if (!(HAS(ORB_FIRE) && HAS(ORB_WATER) && HAS(ORB_AIR) && HAS(ORB_EARTH))) return 0; break;
    }
    return !blocked(map, x, y);
}

/* The party has stepped on x, y of a town or cave. */
static void step_inside(const Node* n, int x, int y) {
    const uint8_t* p = props(n->map, x, y);
    Node at = *n;
    int map, nx, ny, ts;
    at.x = (uint8_t)x;
    at.y = (uint8_t)y;
    switch (p[0] & SM_TP_TELE_MASK) {
    case SM_TP_TELE_NONE: put(n->map, x, y, n, n->via, 0); return;
    case SM_TP_TELE_NORM:
        SM_LookupNormal(p[1], &map, &nx, &ny, &ts);
        if (map < MAPS) put(map, nx, ny, &at, n->via, 1);
        return;
    case SM_TP_TELE_EXIT:
        SM_LookupExit(p[1], &nx, &ny);
        put(LAND, nx, ny, &at, n->via, 1);
        return;
    }
    int d = depth[n->map];              /* a warp */
    if (d > 0) {
        const MapReturn* r = &G->warp_stack[d - 1];
        if (r->map >= MAPS) return;
        if (depth[r->map] < 0) depth[r->map] = (int8_t)(d - 1);
        put(r->map, r->x & 63, r->y & 63, &at, n->via, 1);
    } else if (d == 0) put(LAND, G->ow_return_x & 255, G->ow_return_y & 255, &at, n->via, 1);
}

static int is_canal(int x, int y) { return G->save.canal_vis && x == G->save.canal_x && y == G->save.canal_y; }

static void step_world(const Node* n, int x, int y) {
    const SaveData* s = &G->save;
    int terrain = OWMap_GetTerrain(x, y), land, river = s->has_canoe && !(terrain & 2);
    if (n->map == AIR) { put(AIR, x, y, n, n->via, 0); return; }
    const OWMetatile* m = OWMap_GetMetatile(OWMap_GetTileID(x, y));
    if (n->map == SEA) {
        if (!(terrain & 4)) { if (!is_canal(x, y)) put(SEA, x, y, n, n->via, 0); return; }
        land = (terrain & 0x21) == 0x20;
    } else {
        land = !(terrain & 1);
        if (land && !(m->prop1 & 0x40) && (terrain & 0xC0) == 0x40 && !HAS(IT_CHIME)) land = 0;
        if (is_canal(x, y) || (s->bridge_vis && x == s->bridge_x && y == s->bridge_y)) land = 1;
        if (!land && !river && s->ship_vis && x == s->ship_x && y == s->ship_y) { put(SEA, x, y, n, n->via | VIA_SHIP, 0); return; }
    }
    if (!land && !river) return;
    if (m->prop1 & 0x80 && !(m->prop1 & 0x40)) {
        int map, nx, ny, ts;
        Node at = *n;
        at.x = (uint8_t)x;
        at.y = (uint8_t)y;
        SM_LookupEntrance(m->prop1 & 0x3F, &map, &nx, &ny, &ts);
        if (map < MAPS) put(map, nx, ny, &at, n->via, 1);
        return;
    }
    put(LAND, x, y, n, n->via, 0);
}

static int step(void) {                 /* one tile; 0: nothing left */
    static const int8_t dx[4] = { 0, 0, -1, 1 }, dy[4] = { -1, 1, 0, 0 };
    if (head == tail) return 0;
    Node n = queue[head++];
    if (is_goal(n.map, n.x, n.y)) { arrived(&n, n.x, n.y); return 1; }
    if (n.map == LAND && G->save.airship_vis && n.x == G->save.airship_x && n.y == G->save.airship_y)
        put(AIR, n.x, n.y, &n, n.via | VIA_AIRSHIP, 0);
    if (n.map == AIR && !(OWMap_GetTerrain(n.x, n.y) & 8)) put(LAND, n.x, n.y, &n, n.via, 0);
    for (int i = 0; i < 4; i++) {
        int x, y;
        if (n.map >= LAND) {
            x = (n.x + dx[i]) & 255;
            y = (n.y + dy[i]) & 255;
            step_world(&n, x, y);
        } else {
            x = n.x + dx[i];
            y = n.y + dy[i];
            if (((unsigned)x > 63 || (unsigned)y > 63) && !round_edge) continue;
            x &= 63;
            y &= 63;
            if (is_goal(n.map, x, y)) { arrived(&n, x, y); return 1; }
            if (can_walk(n.map, x, y)) step_inside(&n, x, y);
        }
    }
    return 1;
}

void Guide_Step(int tiles) {
    static int pause;
    if (Guide_Goal()->kind == G_NOWHERE) { running = 0; return; }
    if (G->state != GS_WALK && G->state != GS_DIALOGUE && G->state != GS_MENU && G->state != GS_FX) return;
    if (running && (from_map != present() || goal_id != Guide_Goal()->id)) running = 0, pause = 0;
    if (!running) {
        if (found.map != present() || found.id != Guide_Goal()->id) pause = 0;
        if (pause > 0) { pause--; return; }
        if (G->state == GS_FX) return;                  /* (the map may be about to change) */
        start(0);
        pause = 180;                                    /* (after this one: the party walks on) */
    }
    while (running && tiles--) if (!step()) {
        if (!round_edge) { start(1); continue; }        /* no way: once more, by the rarer paths */
        running = 0; found.ok = 0; found.map = from_map; found.id = goal_id;
    }
}

int Guide_Dot(int* x, int* y, int* here, int* via) {
    const Goal* g = Guide_Goal();
    if (g->kind == G_NOWHERE || !found.ok || found.map != present() || found.id != g->id) return 0;
    *x = found.x;
    *y = found.y;
    if (found.here && g->kind == G_OBJ && found.map < MAPS)
        for (int i = 0; i < MAPOBJ_SLOTS; i++)
            if (G->objs.obj[i].rawid == g->arg) { *x = G->objs.obj[i].phys_x & 63; *y = G->objs.obj[i].phys_y & 63; break; }
    *here = found.here;
    *via = found.via;
    return 1;
}
