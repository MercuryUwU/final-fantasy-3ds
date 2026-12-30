#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "panel.h"
#include "guide.h"
#include "rpg.h"
#include "state.h"
#include "game.h"
#include "overworld_map.h"
#include "sm_map.h"
#include "ppu.h"
#include "battle_internal.h"
#include "../data/generated/battle_ui.h"
#include "../data/generated/enemy_names.h"
#include "../data/generated/level_up_data.h"
#include "../data/generated/menu_data.h"
#include "../data/generated/palette_data.h"

extern GameContext ff_ctx;
#define G (&ff_ctx)
#define ORANGE rgb(255, 170, 80)
#define HAS(i) (G->save.items[i] != 0)
#define EVENT(o) (G->save.game_flags[o] & 2)
enum { IT_CROWN = 2, IT_ADAMANT = 7, IT_TAIL = 13, IT_CANOE = 17, ORB_FIRE = 0x12, ORB_WATER, ORB_AIR, ORB_EARTH, IT_TENT };
enum { OB_BAHAMUT = 0x0E };

static int started(void) { return G->state != GS_INTRO && G->state != GS_TITLE && G->state != GS_PARTYGEN; }
static uint16_t nes(uint8_t c) {
    const uint8_t* p = nes_master_palette[c & 0x3F];
    return rgb(p[0], p[1], p[2]);
}
static void title(const char* place) {
    char s[16];
    snprintf(s, sizeof(s), "%lu G", (unsigned long)Party_Gold(&G->save));
    rpg_title(place, s);
}

static const char* place_name(int map) {
    static const char* const names[61] = {
        "Coneria", "Pravoka", "Elfland", "Melmond", "Crescent Lake", "Gaia", "Onrac", "Lefein",
        "Coneria Castle", "Elfland Castle", "Northwest Castle", "Castle of Ordeals", "Temple of Fiends",
        "Earth Cave B1", "Gurgu Volcano B1", "Ice Cave B1", "Cardia", "Bahamut's Cave", "Waterfall",
        "Dwarf Cave", "Matoya's Cave", "Sarda's Cave", "Marsh Cave B1", "Mirage Tower 1F",
        "Coneria Castle 2F", "Castle of Ordeals", "Castle of Ordeals", "Marsh Cave B2", "Marsh Cave B3",
        "Earth Cave B2", "Earth Cave B3", "Earth Cave B4", "Earth Cave B5",
        "Gurgu Volcano B2", "Gurgu Volcano B3", "Gurgu Volcano B4", "Gurgu Volcano B5",
        "Ice Cave B2", "Ice Cave B3", "Bahamut's Cave", "Mirage Tower 2F", "Mirage Tower 3F",
        "Sea Shrine", "Sea Shrine", "Sea Shrine", "Sea Shrine", "Sea Shrine",
        "Sky Palace 1F", "Sky Palace 2F", "Sky Palace 3F", "Sky Palace 4F", "Sky Palace 5F",
        "Temple of Fiends", "Temple of Fiends", "Temple of Fiends", "Temple of Fiends",
        "Temple of Fiends", "Temple of Fiends", "Temple of Fiends", "Temple of Fiends", "Titan's Tunnel",
    };
    return map >= 0 && map < 61 ? names[map] : "";
}

/* ---------------------------------------------------------------- map */
/* One 16x16 map tile as RGB. */
static void metatile_rgb(const OWMetatile* m, ChrBank bank, int base, const uint8_t* pals, uint8_t out[16][16][3]) {
    const uint8_t quad[4] = { m->ul, m->ur, m->dl, m->dr };
    const uint8_t* pal = pals + (m->attr & 3) * 4;
    for (int q = 0; q < 4; q++) {
        const uint8_t* t = Ppu_ChrTile(bank, base + quad[q]);
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int v = t ? (t[y] >> (7 - x) & 1) | (t[y + 8] >> (7 - x) & 1) << 1 : 0;
                memcpy(out[y + (q >> 1) * 8][x + (q & 1) * 8], nes_master_palette[(v ? pal[v] : pals[0]) & 0x3F], 3);
            }
    }
}

static int contrast(uint8_t p[16][16][3]) {
    int d = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 1; x < 16; x++)
            for (int k = 0; k < 3; k++) { int e = p[y][x][k] - p[y][x - 1][k]; d += e < 0 ? -e : e; }
    return d;
}


/* The 128 map tiles, t x t pixels each.  `room`: the palette inside rooms; the game blanks
 * rooms seen from outside (and the outside from a room), the map shows both. */
#define BIG 14
static uint16_t tiles[128][BIG * BIG];
static void make_tiles(int key, int t, const OWMetatile* (*get)(uint8_t), ChrBank bank, int base,
                       const uint8_t* pals, const uint8_t* room) {
    static int done_key = -1, done_t;
    static uint8_t a[16][16][3], b[16][16][3];
    if (done_key == key && done_t == t) return;
    done_key = key;
    done_t = t;
    for (int id = 0; id < 128; id++) {
        const OWMetatile* m = get((uint8_t)id);
        uint8_t (*p)[16][3] = a;
        if (!m) continue;
        metatile_rgb(m, bank, base, pals, a);
        if (room) {
            metatile_rgb(m, bank, base, room, b);
            if (contrast(b) > contrast(a)) p = b;
        }
        for (int j = 0; j < t; j++)
            for (int i = 0; i < t; i++) {               /* the average of 3 x 3 points */
                int s[3] = { 0, 0, 0 };
                for (int k = 0; k < 9; k++) {
                    const uint8_t* q = p[(j * 3 + k / 3) * 16 / (t * 3)][(i * 3 + k % 3) * 16 / (t * 3)];
                    for (int c = 0; c < 3; c++) s[c] += q[c];
                }
                tiles[id][j * t + i] = rgb(s[0] / 9, s[1] / 9, s[2] / 9);
            }
    }
}

/* The middle of the part shown: between the party and the goal, but the party always in sight. */
static int middle(int you, int goal, int size, int whole) {
    int m = (you + goal) / 2, most = size / 2 - 12, at;
    if (m > you + most) m = you + most;
    if (m < you - most) m = you - most;
    at = m - size / 2;
    if (whole <= size) return (whole - size) / 2;
    return at < 0 ? 0 : at > whole - size ? whole - size : at;
}

static void world_whole(int px, int py, int gx, int gy, int dot) {
    static uint16_t pic[RPG_MH * RPG_MH];
    static int made;
    if (!made) {                                        /* 256 tiles on 142 points, once */
        uint8_t avg[128][3], pals[32];
        made = 1;
        OWMap_GetMapPalettes(pals);
        for (int id = 0; id < 128; id++) {
            uint8_t p[16][16][3];
            int s[3] = { 0, 0, 0 };
            metatile_rgb(OWMap_GetMetatile((uint8_t)id), CHR_BANK_02, 0, pals, p);
            for (int i = 0; i < 256; i++) for (int k = 0; k < 3; k++) s[k] += p[i >> 4][i & 15][k];
            for (int k = 0; k < 3; k++) avg[id][k] = (uint8_t)(s[k] >> 8);
        }
        for (int y = 0; y < RPG_MH; y++)
            for (int x = 0; x < RPG_MH; x++) {
                int s[3] = { 0, 0, 0 };
                for (int q = 0; q < 4; q++) {
                    const uint8_t* c = avg[OWMap_GetTileID((x * 2 + (q & 1)) * 128 / RPG_MH, (y * 2 + (q >> 1)) * 128 / RPG_MH) & 127];
                    for (int k = 0; k < 3; k++) s[k] += c[k];
                }
                pic[y * RPG_MH + x] = rgb(s[0] / 4, s[1] / 4, s[2] / 4);
            }
    }
    int ox = (RPG_MW - RPG_MH) / 2;
    for (int y = 0; y < RPG_MH; y++) for (int x = 0; x < RPG_MH; x++) bpix(ox + x, RPG_MY + y, pic[y * RPG_MH + x]);
    rpg_you(ox + px * RPG_MH / 256, RPG_MY + py * RPG_MH / 256);
    if (dot) rpg_goal(ox + (gx & 255) * RPG_MH / 256, RPG_MY + (gy & 255) * RPG_MH / 256, "");
}

static void world_map(int whole) {
    static const char* const ride[] = { "World map", "By canoe", "By ship", "By airship" };
    static char where[64];
    const Goal* g = Guide_Goal();
    int px = G->player.tile_x & 255, py = G->player.tile_y & 255, gx, gy, here, via = 0, v = G->player.vehicle;
    int sure = Guide_Dot(&gx, &gy, &here, &via);
    int dot = sure || g->kind != G_NOWHERE;
    if (!dot) { gx = px; gy = py; }
    else if (!sure) { gx = g->x; gy = g->y; }           /* no way found: at least where it is */
    gx = px + (int8_t)(gx - px);                        /* the world is round */
    gy = py + (int8_t)(gy - py);
    rpg_area(RPG_MH);
    if (whole) world_whole(px, py, gx, gy, dot);
    else {
        uint8_t pals[32];
        int t = 5;                                      /* as near as it goes with both in sight */
        while (t > 2 && ((abs(gx - px) + 3) * t > RPG_MW - 10 || (abs(gy - py) + 3) * t > RPG_MH - 10)) t--;
        OWMap_GetMapPalettes(pals);
        make_tiles(1000, t, OWMap_GetMetatile, CHR_BANK_02, 0, pals, NULL);
        int x0 = middle(px * t, gx * t, RPG_MW, 1 << 20), y0 = middle(py * t, gy * t, RPG_MH, 1 << 20);
        if (gx < px || px * t < RPG_MW / 2) { int m = (px + gx) * t / 2, most = RPG_MW / 2 - 12; x0 = (m < px * t - most ? px * t - most : m) - RPG_MW / 2; }
        if (gy < py || py * t < RPG_MH / 2) { int m = (py + gy) * t / 2, most = RPG_MH / 2 - 12; y0 = (m < py * t - most ? py * t - most : m) - RPG_MH / 2; }
        for (int sx = 0; sx < RPG_MW; sx++) {
            int mx = x0 + sx + 256 * t, tx = mx / t, fx = mx % t;
            for (int sy = 0; sy < RPG_MH; ) {
                int my = y0 + sy + 256 * t, fy = my % t;
                const uint16_t* q = tiles[OWMap_GetTileID(tx & 255, my / t & 255) & 127] + fx;
                for (; fy < t && sy < RPG_MH; fy++, sy++) bpix(sx, RPG_MY + sy, q[fy * t]);
            }
        }
        rpg_you(px * t + t / 2 - x0, RPG_MY + py * t + t / 2 - y0);
        if (dot) rpg_goal(gx * t + t / 2 - x0, RPG_MY + gy * t + t / 2 - y0, "");
    }
    title(ride[v == 8 ? 3 : v == 4 ? 2 : v == 2 ? 1 : 0]);
    const char *way = rpg_compass(gx - px, gy - py), *by = via & VIA_AIRSHIP ? "by airship" : via & VIA_SHIP ? "by ship" : "";
    snprintf(where, sizeof(where), "%s%s%s%s%s", g->where, *way ? ": " : "", way, *by ? ", " : "", by);
    if (text_w(&font_11, where) > 176) {         /* short: "NW" */
        char ab[3] = { way[0], 0, 0 };
        const char* dash = strchr(way, '-');
        if (dash) ab[1] = dash[1] == 'w' ? 'W' : 'E';
        snprintf(where, sizeof(where), "%s: %s%s%s", g->where, ab, *by ? ", " : "", by);
        if (text_w(&font_11, where) > 176) snprintf(where, sizeof(where), "%s%s%s", way, *by ? ", " : "", by);
    }
    rpg_next(g->what, where);
}

/* What belongs to the place the party is in: all that is joined to its tile without the empty
 * filling in between.  Other parts of the same map are left out. */
static uint8_t in[64][64];
static int filling(void) {
    static int key = -1, most;
    int now = SM_GetMapId(), count[128] = { 0 };
    if (key == now) return most;
    key = now;
    most = 0;
    for (int i = 0; i < 4096; i++) count[SM_GetTileID(i & 63, i >> 6) & 127]++;
    for (int i = 1; i < 128; i++) if (count[i] > count[most]) most = i;
    return most;
}
static void room(int px, int py, int* b) {
    static uint16_t q[4096];
    static int key = -1, k0[4];
    int fill_id = filling(), n = 0;
    if (key == SM_GetMapId() && in[py][px]) { memcpy(b, k0, sizeof(k0)); return; }
    key = SM_GetMapId();
    memset(in, 0, sizeof(in));
    if ((SM_GetTileID(px, py) & 127) == fill_id) {      /* out on open ground: everything */
        memset(in, 1, sizeof(in));
        b[0] = b[1] = 63; b[2] = b[3] = 0;
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) if ((SM_GetTileID(x, y) & 127) != fill_id) {
            if (x < b[0]) b[0] = x;
            if (x > b[2]) b[2] = x;
            if (y < b[1]) b[1] = y;
            if (y > b[3]) b[3] = y;
        }
        if (px < b[0]) b[0] = px;
        if (px > b[2]) b[2] = px;
        if (py < b[1]) b[1] = py;
        if (py > b[3]) b[3] = py;
        memcpy(k0, b, sizeof(k0));
        return;
    }
    b[0] = b[2] = px; b[1] = b[3] = py;
    q[n++] = (uint16_t)(py * 64 + px);
    in[py][px] = 1;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 9; k++) {
            int x = q[i] % 64 + k % 3 - 1, y = q[i] / 64 + k / 3 - 1;
            if ((unsigned)x > 63 || (unsigned)y > 63 || in[y][x] || (SM_GetTileID(x, y) & 127) == fill_id) continue;
            in[y][x] = 1;
            q[n++] = (uint16_t)(y * 64 + x);
            if (x < b[0]) b[0] = x;
            if (x > b[2]) b[2] = x;
            if (y < b[1]) b[1] = y;
            if (y > b[3]) b[3] = y;
        }
    memcpy(k0, b, sizeof(k0));
}

static void inside_map(int whole) {
    uint8_t pals[32], rpal[16];
    int map = SM_GetMapId(), ts = SM_GetTileset(), px = G->player.tile_x & 63, py = G->player.tile_y & 63, gx, gy, here = 0, via, b[4];
    const Goal* g = Guide_Goal();
    int dot = Guide_Dot(&gx, &gy, &here, &via), fill_id = filling();
    if (!dot) { gx = px; gy = py; }
    rpg_area(RPG_MH);
    room(px, py, b);
    int w = b[2] - b[0] + 1, h = b[3] - b[1] + 1, tx = RPG_MW / w, ty = RPG_MH / h, t = tx < ty ? tx : ty;
    if (t < 7 && !whole) t = 7;                         /* a large one: the part around the party, unless asked for all */
    if (t < 2) t = 2;
    if (t > BIG) t = BIG;
    SM_GetMapPalettes(map, pals);
    SM_GetRoomPalette(map, rpal);
    make_tiles(map * 8 + ts, t, SM_GetMetatile, CHR_BANK_03, ts * 128, pals, rpal);
    int x0 = middle((px - b[0]) * t + t / 2, (gx - b[0]) * t + t / 2, RPG_MW, w * t) + b[0] * t;
    int y0 = middle((py - b[1]) * t + t / 2, (gy - b[1]) * t + t / 2, RPG_MH, h * t) + b[1] * t;
    for (int sx = 0; sx < RPG_MW; sx++) {
        int mx = x0 + sx + 64 * t, cx = mx / t - 64, fx = mx % t;
        for (int sy = 0; sy < RPG_MH; ) {
            int my = y0 + sy + 64 * t, cy = my / t - 64, fy = my % t;
            int out = (unsigned)cx > 63 || (unsigned)cy > 63 || !in[cy][cx];
            const uint16_t* q = tiles[out ? fill_id : SM_GetTileID(cx, cy) & 127] + fx;
            for (; fy < t && sy < RPG_MH; fy++, sy++) bpix(sx, RPG_MY + sy, q[fy * t]);
        }
    }
    rpg_you(px * t + t / 2 - x0, RPG_MY + py * t + t / 2 - y0);
    if (dot) rpg_goal(gx * t + t / 2 - x0, RPG_MY + gy * t + t / 2 - y0, "");
    title(place_name(map));
    rpg_next(g->what, g->where);
}

/* ---------------------------------------------------------------- party */
static int detail = -1;                 /* the character shown alone */

static const char* ailment(int i) {
    if (G->state == GS_BATTLE) {
        int a = g_btl.disp_ail[i];
        return a & BTL_AIL_DEAD ? "Dead" : a & BTL_AIL_STONE ? "Stone" : a & BTL_AIL_STUN ? "Stun" : a & BTL_AIL_SLEEP ? "Sleep"
            : a & BTL_AIL_CONF ? "Confused" : a & BTL_AIL_MUTE ? "Mute" : a & BTL_AIL_DARK ? "Blind" : a & BTL_AIL_POISON ? "Poison" : "";
    }
    static const char* const s[4] = { "", "Dead", "Stone", "Poison" };
    return s[G->save.characters[i].ailments & 3];
}
static int hp_of(int i) { return G->state == GS_BATTLE ? g_btl.disp_hp[i] : G->save.characters[i].cur_hp; }

/* The upper part of the battle picture, twice as large: head and shoulders. */
static const u16* face(int i) {
    static u16 pic[4][32 * 32];
    static int have[4] = { -1, -1, -1, -1 };
    int cls = G->save.characters[i].class < 12 ? G->save.characters[i].class : 0;
    if (have[i] == cls) return pic[i];
    const uint8_t* pal = BattleSpritePalettes + (lutClassBatSprPalette[cls] & 3) * 4;
    for (int k = 0; k < 4; k++) {
        const uint8_t* s = Ppu_ChrTile(CHR_BANK_09, 0x100 + cls * 32 + k);
        if (!s) return pic[i];
        for (int p = 0; p < 256; p++) {
            int x = p & 15, y = p >> 4, c = (s[y / 2] >> (7 - x / 2) & 1) | (s[y / 2 + 8] >> (7 - x / 2) & 1) << 1;
            pic[i][((k >> 1) * 16 + y) * 32 + (k & 1) * 16 + x] = c ? nes(pal[c]) : rgb(8, 10, 24);
        }
    }
    have[i] = cls;
    return pic[i];
}

static void party(void) {
    RpgMember m[4];
    char name[4][5];
    for (int i = 0; i < 4; i++) {
        const CharacterStats* c = &G->save.characters[i];
        const CharacterMagic* a = &G->save.character_magic[i];
        int mp = 0, most = 0;
        for (int l = 0; l < 8; l++) { mp += a->cur_mp[l]; most += a->max_mp[l]; }
        Party_NameToAscii(c, name[i]);
        m[i] = (RpgMember){ name[i], c->level + 1, hp_of(i), c->max_hp, mp, most ? most : -1, ailment(i), face(i), 32, 32 };
    }
    rpg_party(m, 4);
}

static void enemies(void) {
    RpgEnemy e[MAX_ENEMIES];
    int n = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const BattleEnemy* b = &g_btl.enemy[i];
        if (b->present && !b->fled && b->hp && b->id < ENEMY_NAME_COUNT) e[n++] = (RpgEnemy){ enemy_name_table[b->id], b->hp, b->maxhp };
    }
    rpg_enemies(e, n);
}

/* ---------------------------------------------------------------- one character */
/* A name from the ROM; the little pictures of the kinds of things are words here. */
static void item_name(int id, char* out, int size) {
    static const char* const kind[] = { "Sword", "Hammer", "Knife", "Axe", "Staff", "Nunchuck", "Armor", "Shield", "Helmet", "Gauntlet", "Bracelet", "Shirt" };
    uint8_t t[8];
    int n = Text_ToTiles(Text_ItemName((uint8_t)id), t, 8), k = 0, icon = 0;
    for (int i = 0; i < n && k < size - 1; i++) {
        int c = t[i];
        if (c >= 0x80 && c < 0x8A) out[k++] = (char)('0' + c - 0x80);
        else if (c >= 0x8A && c < 0xA4) out[k++] = (char)('A' + c - 0x8A);
        else if (c >= 0xA4 && c < 0xBE) out[k++] = (char)('a' + c - 0xA4);
        else if (c >= 0xBE && c < 0xC6) out[k++] = "',. -.!?"[c - 0xBE];
        else if (c >= 0xD4 && c < 0xE0) icon = c;
        else if (c == 0xFF && k && out[k - 1] != ' ') out[k++] = ' ';
    }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
    if (icon) snprintf(out + k, (size_t)(size - k), " %s", kind[icon - 0xD4]);
}

static void fit(int x, int y, int w, const char* s, u16 c) {
    char t[32];
    snprintf(t, sizeof(t), "%s", s);
    while (*t && text_w(&font_11, t) > w) t[strlen(t) - 1] = 0;
    text(&font_11, x, y, t, c);
}

static void one_hero(int i) {
    const CharacterStats* c = &G->save.characters[i];
    const CharacterMagic* a = &G->save.character_magic[i];
    char s[48], nm[24];
    uint32_t e = c->exp[0] | c->exp[1] << 8 | (uint32_t)c->exp[2] << 16;
    frame(0, 0, 320, 205);
    for (int p = 0; p < 1024; p++) bpix(8 + p % 32, 8 + p / 32, face(i)[p]);
    Party_NameToAscii(c, nm);
    text(&font_18, 48, 4, nm, RPG_WHITE);
    item_name(0xF0 + (c->class < 12 ? c->class : 0), nm, sizeof(nm));
    text(&font_14, 110, 7, nm, RPG_GREY);
    snprintf(s, sizeof(s), "Level %d", c->level + 1);
    text_r(&font_14, 312, 7, s, RPG_YELLOW);
    snprintf(s, sizeof(s), "HP %d/%d  %s", hp_of(i), c->max_hp, ailment(i));
    text(&font_14, 48, 24, s, hp_of(i) * 4 < c->max_hp ? RPG_RED : RPG_GREEN);
    if (c->level >= 49) snprintf(s, sizeof(s), "Top level");
    else snprintf(s, sizeof(s), "Next level: %lu EXP", (unsigned long)(lut_ExpToAdvance[c->level] > e ? lut_ExpToAdvance[c->level] - e : 0));
    text_r(&font_11, 312, 27, s, RPG_GREY);
    const struct { const char* n; int v; } st[9] = {
        { "Strength", c->str }, { "Agility", c->agil }, { "Intellect", c->intel }, { "Vitality", c->vit }, { "Luck", c->luck },
        { "Damage", c->damage }, { "Hit", c->hit_rate }, { "Absorb", c->absorb }, { "Evade", c->evade } };
    for (int k = 0; k < 9; k++) {
        int y = 46 + k * 15 + (k > 4) * 5;
        text(&font_11, 8, y, st[k].n, RPG_GREY);
        snprintf(s, sizeof(s), "%d", st[k].v);
        text_r(&font_11, 92, y, s, RPG_WHITE);
    }
    for (int k = 0; k < 4; k++) {                       /* worn: white; only carried: grey */
        int w = c->weapons[k], r = c->armor[k], y = 46 + k * 13;
        if (w & 0x7F) { item_name(0x1B + (w & 0x7F), nm, sizeof(nm)); fit(104, y, 102, nm, w & 0x80 ? RPG_WHITE : RPG_GREY); }
        if (r & 0x7F) { item_name(0x43 + (r & 0x7F), nm, sizeof(nm)); fit(210, y, 104, nm, r & 0x80 ? RPG_WHITE : RPG_GREY); }
    }
    int any = 0;
    for (int l = 0; l < 8; l++) any |= a->max_mp[l];
    if (!any) text(&font_11, 104, 104, "No magic", RPG_GREY);
    else for (int l = 0; l < 8; l++) {
        int y = 100 + l * 12;
        snprintf(s, sizeof(s), "%d", l + 1);
        text(&font_11, 104, y, s, RPG_GREY);
        snprintf(s, sizeof(s), "%d/%d", a->cur_mp[l], a->max_mp[l]);
        text(&font_11, 118, y, s, a->max_mp[l] ? rgb(140, 190, 255) : COL_NOBAR);
        for (int k = 0; k < 3; k++) {
            int v = a->spells[l * 4 + k];
            if (v >= 1 && v <= 8) { item_name(0xB0 + l * 8 + v - 1, nm, sizeof(nm)); text(&font_11, 150 + k * 54, y, nm, RPG_WHITE); }
        }
    }
    text(&font_11, 8, 191, "Tap: back", RPG_GREY);
}

/* ---------------------------------------------------------------- items */
static void orb(int x, int y, u16 c, int lit) {
    for (int j = -9; j <= 9; j++)
        for (int i = -9; i <= 9; i++) {
            int d = i * i + j * j;
            if (d <= 82) bpix(x + i, y + j, d > 62 ? (lit ? RPG_WHITE : COL_NOBAR) : lit ? c : COL_BACK);
        }
    if (lit) fill(x - 4, y - 5, 3, 2, RPG_WHITE);
}

static void page_items(void) {
    static const char* const use[18] = { "",
        "Opens the last temple's floor", "Astos, Castle of Ordeals", "Matoya wants her eye back", "Wakes the elf prince",
        "Opens locked rooms", "Nerrick opens the canal", "The Smith makes a sword", "Dr. Unne can read it",
        "Titan's food", "Opens the Earth Cave's floor", "Raises the airship", "Opens the Mirage Tower",
        "Bahamut gives new classes", "Warps to the Sky Palace", "Something is inside", "Air for the Sea Shrine",
        "Crosses rivers" };
    static const uint8_t orbs[4] = { ORB_EARTH, ORB_FIRE, ORB_WATER, ORB_AIR };
    static const char* const orb_name[4] = { "Earth", "Fire", "Water", "Air" };
    static const char* const goods[6] = { "Tent", "Cabin", "House", "Heal", "Pure", "Soft" };
    const u16 orb_color[4] = { rgb(214, 160, 60), rgb(240, 70, 50), rgb(70, 130, 255), rgb(90, 220, 130) };
    char s[24];
    title("Items");
    frame(0, 18, 320, 52);
    for (int i = 0; i < 4; i++) {
        orb(24 + i * 40, 34, orb_color[i], HAS(orbs[i]));
        text(&font_11, 24 + i * 40 - text_w(&font_11, orb_name[i]) / 2, 49, orb_name[i], HAS(orbs[i]) ? RPG_WHITE : RPG_GREY);
    }
    for (int i = 0; i < 6; i++) {
        int n = G->save.items[IT_TENT + i], x = 174 + i % 3 * 48, y = 21 + i / 3 * 23;
        snprintf(s, sizeof(s), "%d", n);
        text(&font_11, x, y, goods[i], n ? RPG_WHITE : RPG_GREY);
        text(&font_11, x, y + 10, s, n ? RPG_YELLOW : RPG_GREY);
    }
    frame(0, 72, 320, 133);
    /* worth doing on the side */
    const char* extra = HAS(IT_ADAMANT) ? "Extra: ADAMANT to the Smith in the Dwarf Cave"
        : EVENT(OB_BAHAMUT) || !G->save.airship_vis ? NULL
        : HAS(IT_TAIL) ? "Extra: TAIL to Bahamut in Cardia, new classes"
        : HAS(IT_CROWN) ? "Extra: a TAIL waits in the Castle of Ordeals" : NULL;
    if (extra) text(&font_11, 8, 190, extra, RPG_GREEN);
    int n = 0, k = 0, rows = extra ? 8 : 9;
    #define HELD(i) ((i) == IT_CANOE ? G->save.has_canoe != 0 : HAS(i))
    for (int i = 1; i <= 17; i++) n += HELD(i);
    if (!n) text_c(&font_14, 160, 130, "No key items yet", RPG_GREY);
    for (int i = 1; i <= 17; i++) {
        if (!HELD(i)) continue;
        char nm[16];
        item_name(i, nm, sizeof(nm));
        if (n <= rows) {
            text(&font_11, 8, 75 + k * 14, nm, RPG_YELLOW);
            text(&font_11, 80, 75 + k * 14, use[i], RPG_WHITE);
        } else text(&font_14, 12 + k % 3 * 102, 77 + k / 3 * 18, nm, RPG_YELLOW);
        k++;
    }
}

/* ---------------------------------------------------------------- save */
static void page_save(const PanelInfo* p) {
    char s[64];
    text(&font_18, 8, 3, "Final Fantasy", RPG_YELLOW);
    text_r(&font_11, 312, 9, p->version, RPG_GREY);
    button(8, 30, 149, 60, 70, 160, 60, &font_18, "Save", 0);
    button(163, 30, 149, 60, 45, 150, 175, &font_18, "Load", 0);
    for (int i = 0; i < 3; i++) {
        snprintf(s, sizeof(s), "Slot %d: %s", i + 1, p->slot_state[i] == STATE_OK ? "saved" : p->slot_state[i] == STATE_NONE ? "empty" : "can't load");
        if (i == p->slot) button(8 + i * 103, 97, 98, 34, 205, 140, 35, &font_11, s, 0);
        else button(8 + i * 103, 97, 98, 34, 60, 64, 88, &font_11, s, 0);
    }
    snprintf(s, sizeof(s), "Screen size: %s", p->size_name);
    button(8, 138, 304, 44, 50, 95, 195, &font_14, s, 0);
    text_r(&font_11, 312, 190, "START: skip talk", RPG_GREY);
}

/* ---------------------------------------------------------------- the panel */
void Panel_Draw(uint16_t* rgb565, const PanelInfo* p) {
    static const char* const tab[PAGE_COUNT] = { "Map", "Items", "Save" };
    char s[16];
    bfb = rgb565;
    for (int y = 0; y < 240; y++) fill(0, y, 320, 1, rgb(14 + y / 24, 18 + y / 20, 44 + y / 8));
    if (p->page == PAGE_SAVE) page_save(p);
    else if (!started()) text_c(&font_14, 160, 100, "Start or continue a game first.", RPG_GREY);
    else if (p->page == PAGE_ITEMS) page_items();
    else if (detail >= 0) one_hero(detail);
    else {
        party();
        if (G->state == GS_BATTLE) { title("Battle"); enemies(); }
        else if (G->mode == MODE_OW) world_map(p->zoom);
        else inside_map(p->zoom);
    }
    fill(0, PANEL_H, 320, 34, rgb(8, 10, 24));
    fill(0, PANEL_H, 320, 1, COL_EDGE);
    for (int i = 0; i < PAGE_COUNT; i++)
        if (i == p->page) button(2 + i * 85, 209, 83, 29, 205, 140, 35, &font_14, tab[i], 0);
        else button(2 + i * 85, 209, 83, 29, 52, 58, 92, &font_14, tab[i], 0);
    snprintf(s, sizeof(s), p->skip ? "Skip" : "%dx", p->speed);
    if (p->speed > 1 || p->skip) button(258, 209, 60, 29, 190, 70, 60, &font_14, s, 0);
    else button(258, 209, 60, 29, 60, 100, 70, &font_14, s, 0);
    if (p->note) {
        int w = text_w(&font_14, p->note) + 28;
        frame((320 - w) / 2, 84, w, 30);
        text_c(&font_14, 160, 98, p->note, RPG_WHITE);
    }
}

static int touched(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }

int Panel_Touch(PanelInfo* p, int x, int y, int* value) {
    if (y >= PANEL_H) {
        if (x >= 256) { *value = p->speed % p->speed_max + 1; return PANEL_SPEED; }
        p->page = x / 86;
        detail = -1;
        return PANEL_REDRAW;
    }
    if (p->page == PAGE_SAVE) {
        if (touched(x, y, 8, 30, 149, 60)) return PANEL_SAVE_STATE;
        if (touched(x, y, 163, 30, 149, 60)) return PANEL_LOAD_STATE;
        if (touched(x, y, 8, 94, 308, 40)) { *value = (x - 8) / 103; return PANEL_SLOT; }
        if (touched(x, y, 8, 138, 304, 44)) return PANEL_SIZE;
        return PANEL_NOTHING;
    }
    if (p->page != PAGE_MAP || !started()) return PANEL_NOTHING;
    if (detail >= 0) detail = -1;
    else if (x >= RPG_MW + 2) { if (y >= RPG_MY) detail = (y - RPG_MY) / 47 > 3 ? 3 : (y - RPG_MY) / 47; }
    else if (G->state != GS_BATTLE) p->zoom = !p->zoom;
    return PANEL_REDRAW;
}
