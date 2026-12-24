#include <stdio.h>
#include <string.h>
#include "panel.h"
#include "state.h"
#include "game.h"
#include "overworld_map.h"
#include "sm_map.h"
#include "ppu.h"
#include "battle_internal.h"
#include "../data/generated/battle_ui.h"
#include "../data/generated/level_up_data.h"
#include "../data/generated/menu_data.h"
#include "../data/generated/palette_data.h"

extern GameContext ff_ctx;
#define G (&ff_ctx)

/* ---------------------------------------------------------------- drawing */
#define RGB(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)
#define WHITE  RGB(255, 255, 255)
#define GREY   RGB(150, 155, 190)
#define DIM    RGB(92, 92, 150)
#define YELLOW RGB(255, 216, 64)
#define GREEN  RGB(110, 230, 110)
#define RED    RGB(255, 90, 80)
#define CYAN   RGB(110, 220, 255)
#define ORANGE RGB(255, 160, 60)
#define BLACK  0
#define FILL   RGB(0x27, 0x1B, 0x8F)            /* the game's box blue */
#define DARK   RGB(0x14, 0x0E, 0x4C)

static uint16_t* fb;
static unsigned tick;                           /* drawings so far: blinking */

static void rect(int x, int y, int w, int h, uint16_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > PANEL_W) w = PANEL_W - x;
    if (y + h > PANEL_H) h = PANEL_H - y;
    for (int j = 0; j < h; j++) {
        uint16_t* p = fb + (y + j) * PANEL_W + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

static void box(int x, int y, int w, int h, uint16_t fill) {
    rect(x + 1, y, w - 2, h, WHITE);
    rect(x, y + 1, w, h - 2, WHITE);
    rect(x + 2, y + 2, w - 4, h - 4, fill);
    rect(x + 2, y + 2, 1, 1, WHITE);
    rect(x + w - 3, y + 2, 1, 1, WHITE);
    rect(x + 2, y + h - 3, 1, 1, WHITE);
    rect(x + w - 3, y + h - 3, 1, 1, WHITE);
}

static void glyph(int tile, int x, int y, int size, uint16_t c) {
    const uint8_t* t = Ppu_ChrTile(CHR_BANK_09, tile);
    if (!t) return;
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
            if (t[j] & t[j + 8] & (0x80 >> i)) rect(x + i * size, y + j * size, size, size, c);
}

static int ascii_tile(char c) {
    if (c >= '0' && c <= '9') return 0x80 + c - '0';
    if (c >= 'A' && c <= 'Z') return 0x8A + c - 'A';
    if (c >= 'a' && c <= 'z') return 0xA4 + c - 'a';
    switch (c) {
    case '\'': return 0xBE;
    case ',': return 0xBF;
    case '.': return 0xC0;
    case '-': return 0xC2;
    case '!': return 0xC4;
    case '?': return 0xC5;
    }
    return 0xFF;
}

static int text2(const char* s, int x, int y, int size, uint16_t c) {
    for (; *s; s++, x += 8 * size) {
        if (*s == ' ') continue;
        if (*s == ':') {                        /* (signs the game's font lacks) */
            rect(x + 3 * size, y + 2 * size, 2 * size, 2 * size, c);
            rect(x + 3 * size, y + 5 * size, 2 * size, 2 * size, c);
        } else if (*s == '/') {
            for (int i = 0; i < 7; i++) rect(x + (6 - i) * size, y + i * size, size + 1, size, c);
        } else glyph(ascii_tile(*s), x, y, size, c);
    }
    return x;
}
static int text(const char* s, int x, int y, uint16_t c) { return text2(s, x, y, 1, c); }

static void centered(const char* s, int x, int y, int w, int h, int size, uint16_t c) {
    text2(s, x + (w - (int)strlen(s) * 8 * size) / 2, y + (h - 8 * size) / 2, size, c);
}

/* A name from the ROM, with its icon. */
static void name_text(int item_id, int x, int y, uint16_t c) {
    uint8_t t[8];
    int n = Text_ToTiles(Text_ItemName((uint8_t)item_id), t, 8);
    for (int i = 0; i < n; i++) if (t[i] != 0xFF) glyph(t[i], x + i * 8, y, 1, c);
}

/* Word wrap; returns the y below the last line. */
static int wrapped(const char* s, int x, int y, int cols, int pitch, uint16_t c) {
    while (*s) {
        int n = (int)strlen(s);
        if (n > cols) for (n = cols; n > 1 && s[n] != ' '; n--) ;
        char line[48];
        snprintf(line, sizeof(line), "%.*s", n, s);
        text(line, x, y, c);
        y += pitch;
        s += n;
        while (*s == ' ') s++;
    }
    return y;
}

static void button(int x, int y, int w, int h, const char* label, int size, int on) {
    box(x, y, w, h, on ? RGB(0x3C, 0x50, 0xE0) : DARK);
    centered(label, x, y, w, h, size, on ? WHITE : GREY);
}

static uint16_t nes(uint8_t c) {
    const uint8_t* p = nes_master_palette[c & 0x3F];
    return RGB(p[0], p[1], p[2]);
}

/* ---------------------------------------------------------------- what the save says */
enum { IT_LUTE = 1, IT_CROWN, IT_CRYSTAL, IT_HERB, IT_KEY, IT_TNT, IT_ADAMANT, IT_SLAB, IT_RUBY, IT_ROD,
       IT_FLOATER, IT_CHIME, IT_TAIL, IT_CUBE, IT_BOTTLE, IT_OXYALE, IT_CANOE,
       ORB_FIRE = 0x12, ORB_WATER, ORB_AIR, ORB_EARTH, IT_TENT, IT_CABIN, IT_HOUSE, IT_HEAL, IT_PURE, IT_SOFT };
enum { OB_BIKKE = 4, OB_ELFPRINCE = 6, OB_UNNE = 0x0B, OB_VAMPIRE = 0x0C, OB_BAHAMUT = 0x0E, OB_SUBENGINEER = 0x10,
       OB_PRINCESS_2 = 0x12, OB_FAIRY = 0x13, OB_TITAN = 0x14, OB_BLACKORB = 0xCA };
#define HAS(i)     (G->save.items[i] != 0)
#define VISIBLE(o) (G->save.game_flags[o] & 1)
#define EVENT(o)   (G->save.game_flags[o] & 2)

static int started(void) { return G->state != GS_INTRO && G->state != GS_TITLE && G->state != GS_PARTYGEN; }

const char* Panel_Goal(int* x, int* y) {
#define GOAL(gx, gy, s) do { *x = gx; *y = gy; return s; } while (0)
    const SaveData* s = &G->save;
    if (!VISIBLE(OB_PRINCESS_2)) GOAL(129, 123, "Beat Garland in the Temple of Fiends and free the princess.");
    if (!s->bridge_vis) GOAL(152, 159, "Talk to the King in Coneria Castle.");
    if (!s->ship_vis) {
        if (!HAS(IT_LUTE)) GOAL(152, 159, "Get the LUTE from the princess in Coneria Castle.");
        GOAL(210, 149, "Beat Bikke's pirates in Pravoka and get the ship.");
    }
    if (s->canal_vis) {
        if (HAS(IT_TNT)) GOAL(100, 155, "Take the TNT to Nerrick in the Dwarf Cave.");
        if (HAS(IT_KEY)) GOAL(152, 159, "Get the TNT from a locked room in Coneria Castle.");
        if (EVENT(OB_ELFPRINCE)) GOAL(135, 221, "Get the KEY from the prince in Elfland Castle.");
        if (HAS(IT_HERB)) GOAL(135, 221, "Take the HERB to the doctor in Elfland Castle.");
        if (HAS(IT_CRYSTAL)) GOAL(168, 117, "Take the CRYSTAL to Matoya in her cave.");
        if (HAS(IT_CROWN)) GOAL(102, 186, "Show the CROWN to the king in the Northwest Castle.");
        GOAL(102, 236, "Find the CROWN in the Marsh Cave.");
    }
    if (!HAS(ORB_EARTH)) {
        if (VISIBLE(OB_VAMPIRE)) GOAL(65, 186, "Beat the Vampire in the Earth Cave.");
        if (!HAS(IT_ROD)) {
            if (VISIBLE(OB_TITAN)) {
                if (HAS(IT_RUBY)) GOAL(42, 174, "Give the RUBY to Titan in his tunnel.");
                GOAL(65, 186, "Take the RUBY behind the Vampire's room.");
            }
            GOAL(30, 190, "Get the ROD from Sarda in his cave.");
        }
        GOAL(65, 186, "Use the ROD past the Vampire's room and beat Lich.");
    }
    if (!s->has_canoe) GOAL(219, 216, "Get the CANOE from the sages in Crescent Lake.");
    if (!HAS(ORB_FIRE)) GOAL(188, 203, "Beat Kary in the Gurgu Volcano.");
    if (!s->airship_vis) {
        if (HAS(IT_FLOATER)) GOAL(218, 237, "Use the FLOATER in the desert to raise the airship.");
        GOAL(197, 183, "Find the FLOATER in the Ice Cave.");
    }
    if (!HAS(ORB_WATER)) {
        if (HAS(IT_OXYALE)) {
            if (VISIBLE(OB_SUBENGINEER)) GOAL(61, 57, "Show the OXYALE to the submarine girl in Onrac.");
            GOAL(61, 57, "Take the submarine in Onrac and beat Kraken. Find the SLAB too.");
        }
        if (VISIBLE(OB_FAIRY)) GOAL(222, 27, "Get OXYALE from the fairy at Gaia's spring.");
        if (HAS(IT_BOTTLE)) GOAL(222, 27, "Open the BOTTLE from the ITEM menu.");
        GOAL(29, 49, "Buy the BOTTLE at the caravan in the desert. 50000 G.");
    }
    if (!HAS(ORB_AIR)) {
        if (!HAS(IT_CHIME)) {
            if (EVENT(OB_UNNE)) GOAL(235, 98, "Get the CHIME in Lefein.");
            if (HAS(IT_SLAB)) GOAL(81, 159, "Take the SLAB to Dr. Unne in Melmond.");
            GOAL(61, 57, "Find the SLAB in the Sea Shrine, by Onrac.");
        }
        if (!HAS(IT_CUBE)) GOAL(54, 29, "Get the CUBE from the robot in the Waterfall.");
        GOAL(194, 58, "Go up the Mirage Tower to the Sky Palace and beat Tiamat.");
    }
    if (!HAS(IT_LUTE)) GOAL(152, 159, "Get the LUTE from the princess in Coneria Castle.");
    if (VISIBLE(OB_BLACKORB)) GOAL(129, 123, "Touch the Black Orb in the Temple of Fiends.");
    GOAL(129, 123, "Use the LUTE in the past Temple of Fiends and beat Chaos.");
}

/* Worth doing on the side, or NULL. */
static const char* side_goal(int* x, int* y) {
    if (HAS(IT_ADAMANT)) GOAL(100, 155, "Extra: ADAMANT to the Smith, Dwarf Cave.");
    if (EVENT(OB_BAHAMUT) || !G->save.airship_vis) return NULL;
    if (HAS(IT_TAIL)) GOAL(96, 51, "Extra: TAIL to Bahamut, new classes.");
    if (HAS(IT_CROWN)) GOAL(129, 45, "Extra: TAIL in the Castle of Ordeals.");
    return NULL;
#undef GOAL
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
#define MAP_X 2
#define MAP_Y 4
#define MAP_SIZE 200

typedef struct { int key, size; uint16_t px[128][64]; } Thumbs;
static Thumbs th_world, th_floor, th_near;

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

/* The 128 map tiles in small.  `room`: the palette inside rooms; the game blanks
 * rooms seen from outside (and the outside from a room), the map shows both. */
static void make_thumbs(Thumbs* t, int key, int size, const OWMetatile* (*get)(uint8_t), ChrBank bank, int base,
                        const uint8_t* pals, const uint8_t* room) {
    static uint8_t a[16][16][3], b[16][16][3];
    if (t->key == key && t->size == size) return;
    t->key = key;
    t->size = size;
    for (int id = 0; id < 128; id++) {
        const OWMetatile* m = get(id);
        uint8_t (*p)[16][3] = a;
        if (!m) continue;
        metatile_rgb(m, bank, base, pals, a);
        if (room) {
            metatile_rgb(m, bank, base, room, b);
            if (contrast(b) > contrast(a)) p = b;
        }
        for (int j = 0; j < size; j++)
            for (int i = 0; i < size; i++) {
                int s[3] = { 0, 0, 0 }, n = 0;
                for (int y = j * 16 / size; y < (j + 1) * 16 / size; y++)
                    for (int x = i * 16 / size; x < (i + 1) * 16 / size; x++, n++)
                        for (int k = 0; k < 3; k++) s[k] += p[y][x][k];
                t->px[id][j * size + i] = RGB(s[0] / n, s[1] / n, s[2] / n);
            }
    }
}

/* What the map shows now: map tile vx/256, vy/256 at its top left, `wrap` tiles round. */
static struct { int x0, y0, w, scale, wrap, near; } view;       /* scale: pixels per tile, x 256 */

/* A map tile's middle on the screen; 0 if it is outside.  `edge`: put it on the edge instead. */
static int place(int tx, int ty, int edge, int* px, int* py) {
    int half = view.wrap / 2, dx = tx * 256 + 128 - view.x0, dy = ty * 256 + 128 - view.y0;
    if (view.near) {                            /* the nearest way round */
        int c = view.w * 128 / view.scale * 256;                 /* the middle, in tiles x 256 */
        while (dx - c > half * 256) dx -= view.wrap * 256;
        while (dx - c < -half * 256) dx += view.wrap * 256;
        while (dy - c > half * 256) dy -= view.wrap * 256;
        while (dy - c < -half * 256) dy += view.wrap * 256;
    }
    int x = dx * view.scale / 65536, y = dy * view.scale / 65536, in = x >= 0 && y >= 0 && x < view.w && y < view.w;
    if (!in && !edge) return 0;
    int m = edge ? 5 : 1;
    if (x < m) x = m;
    if (y < m) y = m;
    if (x > view.w - 1 - m) x = view.w - 1 - m;
    if (y > view.w - 1 - m) y = view.w - 1 - m;
    *px = MAP_X + (MAP_SIZE - view.w) / 2 + x;
    *py = MAP_Y + (MAP_SIZE - view.w) / 2 + y;
    return 1;
}

static void dot(int x, int y, int r, uint16_t c) {
    rect(x - r - 1, y - r - 1, 2 * r + 3, 2 * r + 3, BLACK);
    rect(x - r, y - r, 2 * r + 1, 2 * r + 1, c);
}

static void diamond(int x, int y, int r, uint16_t c) {
    for (int j = -r - 1; j <= r + 1; j++) { int w = r + 1 - (j < 0 ? -j : j); rect(x - w, y + j, 2 * w + 1, 1, BLACK); }
    for (int j = -r; j <= r; j++) { int w = r - (j < 0 ? -j : j); rect(x - w, y + j, 2 * w + 1, 1, c); }
}

static void flag(int x, int y, uint16_t c) {
    rect(x - 2, y - 8, 9, 7, BLACK);
    rect(x - 1, y - 7, 1, 8, WHITE);
    rect(x, y - 7, 6, 5, c);
}

static void draw_tiles(const Thumbs* t, uint8_t (*tile)(int, int), int mask) {
    int s = t->size, ox = MAP_X + (MAP_SIZE - view.w) / 2, oy = MAP_Y + (MAP_SIZE - view.w) / 2;
    for (int ty = 0; ty * s < view.w; ty++)
        for (int tx = 0; tx * s < view.w; tx++) {
            const uint16_t* p = t->px[tile(((view.x0 >> 8) + tx) & mask, ((view.y0 >> 8) + ty) & mask) & 127];
            for (int j = 0; j < s; j++)
                memcpy(fb + (oy + ty * s + j) * PANEL_W + ox + tx * s, p + j * s, s * 2);
        }
}

/* The whole world, made once. */
static const uint16_t* world_picture(void) {
    static uint16_t pic[MAP_SIZE * MAP_SIZE];
    static int made;
    if (made) return pic;
    made = 1;
    uint8_t avg[128][3];
    for (int id = 0; id < 128; id++) {
        int s[3] = { 0, 0, 0 };
        for (int i = 0; i < 16; i++) {
            uint16_t c = th_world.px[id][i];
            s[0] += c >> 11; s[1] += c >> 5 & 63; s[2] += c & 31;
        }
        for (int k = 0; k < 3; k++) avg[id][k] = s[k] / (k == 1 ? 4 : 2);
    }
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            int s[3] = { 0, 0, 0 };
            for (int q = 0; q < 4; q++) {
                int tx = ((x * 4 + 1 + (q & 1) * 2) * OW_MAP_WIDTH) / (MAP_SIZE * 4);
                int ty = ((y * 4 + 1 + (q >> 1) * 2) * OW_MAP_HEIGHT) / (MAP_SIZE * 4);
                for (int k = 0; k < 3; k++) s[k] += avg[OWMap_GetTileID(tx, ty) & 127][k];
            }
            pic[y * MAP_SIZE + x] = RGB(s[0] / 4, s[1] / 4, s[2] / 4);
        }
    return pic;
}

/* The part of the floor that isn't its empty surround: its corner and size (square). */
static int floor_part(int* x0, int* y0) {
    static int key = -1, fx, fy, fn;
    int now = SM_GetMapId() * 8 + SM_GetTileset(), count[128] = { 0 }, fill = 0;
    if (key != now) {
        int x1 = 0, y1 = 0;
        key = now;
        fx = fy = 63;
        for (int i = 0; i < 64 * 64; i++) count[SM_GetTileID(i & 63, i >> 6) & 127]++;
        for (int i = 1; i < 128; i++) if (count[i] > count[fill]) fill = i;
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                if ((SM_GetTileID(x, y) & 127) == fill) continue;
                if (x < fx) fx = x;
                if (y < fy) fy = y;
                if (x > x1) x1 = x;
                if (y > y1) y1 = y;
            }
        fn = (x1 - fx > y1 - fy ? x1 - fx : y1 - fy) + 3;       /* a tile of the surround each side */
        if (fn < 25) fn = 25;
        if (fn > 64) fn = 64;
        int size = MAP_SIZE / fn;                               /* fill the picture at this size */
        fn = MAP_SIZE / size > 64 ? 64 : MAP_SIZE / size;
        fx = (fx + x1 + 1 - fn) / 2;
        fy = (fy + y1 + 1 - fn) / 2;
        fx = fx < 0 ? 0 : fx > 64 - fn ? 64 - fn : fx;
        fy = fy < 0 ? 0 : fy > 64 - fn ? 64 - fn : fy;
    }
    *x0 = fx;
    *y0 = fy;
    return fn;
}

static int line_y;
static void legend(int kind, uint16_t c, const char* s) {
    int x = 214, y = line_y + 3;
    if (kind == 0) diamond(x, y, 3, c);
    else if (kind == 1) dot(x, y, 1, c);
    else flag(x - 1, y + 4, c);
    text(s, 224, line_y, WHITE);
    line_y += 12;
}

static void page_map(const PanelInfo* p) {
    uint8_t pals[32], room[16];
    int x, y, gx, gy, ex, ey, chests = 0, all_chests = 0, world = G->mode == MODE_OW, blink = tick & 4;
    const char* goal = Panel_Goal(&gx, &gy);
    const char* extra = side_goal(&ex, &ey);
    rect(MAP_X, MAP_Y, MAP_SIZE, MAP_SIZE, BLACK);
    view.near = p->zoom;
    if (world) {
        OWMap_GetMapPalettes(pals);
        make_thumbs(&th_world, 1, 4, OWMap_GetMetatile, CHR_BANK_02, 0, pals, NULL);
        view.w = MAP_SIZE;
        view.wrap = 256;
        view.scale = p->zoom ? 4 * 256 : MAP_SIZE;
        view.x0 = p->zoom ? (G->player.tile_x - 25) * 256 : 0;
        view.y0 = p->zoom ? (G->player.tile_y - 25) * 256 : 0;
        if (p->zoom) draw_tiles(&th_world, OWMap_GetTileID, 255);
        else {
            const uint16_t* pic = world_picture();
            for (int j = 0; j < MAP_SIZE; j++)
                memcpy(fb + (MAP_Y + j) * PANEL_W + MAP_X, pic + j * MAP_SIZE, MAP_SIZE * 2);
        }
        if (G->save.ship_vis && G->player.vehicle != 4 && place(G->save.ship_x, G->save.ship_y, 0, &x, &y)) dot(x, y, 1, ORANGE);
        if (G->save.airship_vis && G->player.vehicle != 8 && place(G->save.airship_x, G->save.airship_y, 0, &x, &y)) dot(x, y, 1, CYAN);
        if (extra && place(ex, ey, 1, &x, &y)) flag(x, y, GREEN);
        if (place(gx, gy, 1, &x, &y)) flag(x, y, RED);
    } else {
        int map = SM_GetMapId(), ts = SM_GetTileset(), key = 1 + map * 8 + ts, stairs = 0, exits = 0, fx, fy, fn = floor_part(&fx, &fy);
        SM_GetMapPalettes(map, pals);
        SM_GetRoomPalette(map, room);
        Thumbs* t = p->zoom ? &th_near : &th_floor;
        make_thumbs(t, key, p->zoom ? 8 : MAP_SIZE / fn, SM_GetMetatile, CHR_BANK_03, ts * 128, pals, room);
        view.w = p->zoom ? MAP_SIZE : fn * t->size;
        view.wrap = 64;
        view.scale = t->size * 256;
        view.x0 = p->zoom ? (G->player.tile_x - 12) * 256 : fx * 256;
        view.y0 = p->zoom ? (G->player.tile_y - 12) * 256 : fy * 256;
        draw_tiles(t, SM_GetTileID, 63);
        int big = t->size > 4 ? 2 : 1;
        for (int pass = 0; pass < 2; pass++)
            for (int ty = 0; ty < 64; ty++)
                for (int tx = 0; tx < 64; tx++) {
                    const OWMetatile* m = SM_GetMetatile(SM_GetTileID(tx, ty));
                    if (!m) continue;
                    int tele = m->prop0 & SM_TP_TELE_MASK;
                    if (tele) {
                        if (!pass) { if (tele == SM_TP_TELE_NORM) stairs++; else exits++; }
                        /* (a town's whole border is exits) */
                        else if ((tele == SM_TP_TELE_NORM ? stairs <= 12 : exits <= 4) && place(tx, ty, 0, &x, &y))
                            dot(x, y, big, CYAN);
                    } else if (pass && (m->prop0 & SM_TP_SPEC_MASK) == SM_TP_SPEC_TREASURE) {
                        all_chests++;
                        if (G->save.game_flags[m->prop1] & 4) continue;         /* open */
                        chests++;
                        if (place(tx, ty, 0, &x, &y)) dot(x, y, big, YELLOW);
                    }
                }
        for (int i = 0; i < MAPOBJ_SLOTS; i++) {
            const MapObj* o = &G->objs.obj[i];
            if (o->id && place(o->phys_x & 63, o->phys_y & 63, 0, &x, &y)) dot(x, y, 1, GREEN);
        }
    }
    if (place(world ? G->player.tile_x & 255 : G->player.tile_x & 63, world ? G->player.tile_y & 255 : G->player.tile_y & 63, 1, &x, &y))
        diamond(x, y, 3, blink ? WHITE : RED);

    box(204, 4, 114, 200, FILL);
    static const char* const ride[] = { "World map", "By canoe", "By ship", "By airship" };
    int v = G->player.vehicle;
    y = wrapped(world ? ride[v == 8 ? 3 : v == 4 ? 2 : v == 2 ? 1 : 0] : place_name(SM_GetMapId()), 210, 10, 13, 10, YELLOW);
    y = wrapped(goal, 210, y + 4, 13, 10, WHITE);
    if (extra && y < 104) y = wrapped(extra, 210, y + 4, 13, 10, GREEN);
    line_y = 138;
    if (world) {
        if (G->save.airship_vis) line_y -= 12;
        legend(0, WHITE, "You");
        legend(2, RED, "Goal");
        if (G->save.ship_vis && G->player.vehicle != 4) legend(1, ORANGE, "Ship");
        if (G->save.airship_vis && G->player.vehicle != 8) legend(1, CYAN, "Airship");
    } else {
        char s[16];
        line_y = 126;
        legend(0, WHITE, "You");
        legend(1, GREEN, "People");
        legend(1, CYAN, "Stairs");
        snprintf(s, sizeof(s), chests == 1 ? "%d chest" : "%d chests", chests);
        if (all_chests) legend(1, YELLOW, s);
    }
    button(209, 176, 104, 23, p->zoom ? "Show all" : "Zoom in", 1, 1);
}

/* ---------------------------------------------------------------- party */
static int detail = -1;                 /* the character shown alone */

static uint32_t exp_of(const CharacterStats* c) { return c->exp[0] | c->exp[1] << 8 | (uint32_t)c->exp[2] << 16; }

static const char* ailment(int i, uint16_t* color) {
    if (G->state == GS_BATTLE) {
        int a = g_btl.disp_ail[i];
        *color = ORANGE;
        if (a & BTL_AIL_DEAD) { *color = RED; return "Dead"; }
        if (a & BTL_AIL_STONE) { *color = GREY; return "Stone"; }
        if (a & BTL_AIL_STUN) return "Stunned";
        if (a & BTL_AIL_SLEEP) return "Asleep";
        if (a & BTL_AIL_CONF) return "Confused";
        if (a & BTL_AIL_MUTE) return "Muted";
        if (a & BTL_AIL_DARK) return "Blind";
        if (a & BTL_AIL_POISON) { *color = GREEN; return "Poison"; }
        return "";
    }
    switch (G->save.characters[i].ailments) {
    case 1: *color = RED; return "Dead";
    case 2: *color = GREY; return "Stone";
    case 3: *color = GREEN; return "Poison";
    }
    return "";
}

static void draw_name(const CharacterStats* c, int x, int y) {
    for (int i = 0; i < 4; i++) if (c->name[i] >= 0x80 && c->name[i] != 0xFF) glyph(c->name[i], x + i * 8, y, 1, WHITE);
}

static void draw_hero(int i, int x, int y) {
    const CharacterStats* c = &G->save.characters[i];
    uint16_t col;
    int cls = c->class < 12 ? c->class : 0, t = 0x100 + cls * 32;
    const char* a = ailment(i, &col);
    int down = *a == 'D' || *a == 'S' || *a == 'P', stone = a[0] == 'S' && a[2] == 'o';
    const uint8_t* pal = BattleSpritePalettes + (stone ? 3 : lutClassBatSprPalette[cls] & 3) * 4;
    if (down) t += 0x14;                /* kneeling */
    for (int k = 0; k < 6; k++) {
        const uint8_t* s = Ppu_ChrTile(CHR_BANK_09, t + k);
        for (int j = 0; s && j < 8; j++)
            for (int b = 0; b < 8; b++) {
                int v = (s[j] >> (7 - b) & 1) | (s[j + 8] >> (7 - b) & 1) << 1;
                if (v) rect(x + (k & 1) * 8 + b, y + (k >> 1) * 8 + j, 1, 1, nes(pal[v]));
            }
    }
}

static void hero_top(int i, int y) {
    const CharacterStats* c = &G->save.characters[i];
    char s[32];
    uint16_t col = WHITE;
    int hp = G->state == GS_BATTLE ? g_btl.disp_hp[i] : c->cur_hp, max = c->max_hp ? c->max_hp : 1;
    rect(9, y + 3, 24, 32, BLACK);
    draw_hero(i, 13, y + 7);
    draw_name(c, 40, y);
    name_text(0xF0 + (c->class < 12 ? c->class : 0), 80, y, GREY);
    snprintf(s, sizeof(s), "Level %d", c->level + 1);
    text(s, 152, y, YELLOW);
    const char* a = ailment(i, &col);
    text(a, 312 - (int)strlen(a) * 8, y, col);
    /* health */
    if (hp > max) hp = max;
    int w = hp * 130 / max;
    if (hp && !w) w = 1;
    text("HP", 40, y + 13, WHITE);
    rect(60, y + 12, 134, 10, WHITE);
    rect(61, y + 13, 132, 8, BLACK);
    rect(62, y + 14, w, 6, hp * 4 <= max ? RED : hp * 2 <= max ? YELLOW : GREEN);
    snprintf(s, sizeof(s), "%3d/%3d", hp, c->max_hp);
    text(s, 202, y + 13, WHITE);
}

static void next_level(const CharacterStats* c, int x, int y) {
    char s[32];
    if (c->level >= 49) snprintf(s, sizeof(s), "Top level");
    else {
        uint32_t e = exp_of(c), to = lut_ExpToAdvance[c->level];
        snprintf(s, sizeof(s), "Next %lu", (unsigned long)(to > e ? to - e : 0));
    }
    text(s, x, y, GREY);
}

static void page_party(void) {
    for (int i = 0; i < 4; i++) {
        const CharacterMagic* m = &G->save.character_magic[i];
        int y = 2 + i * 51, any = 0;
        char s[40], *e = s;
        box(2, y, 316, 50, FILL);
        hero_top(i, y + 7);
        for (int l = 0; l < 8; l++) {
            any |= m->max_mp[l];
            e += sprintf(e, l ? "/%d" : "%d", m->cur_mp[l] % 10);
        }
        if (any) { text("MP", 40, y + 33, WHITE); text(s, 60, y + 33, CYAN); }
        else text("No magic", 40, y + 33, DIM);
        next_level(&G->save.characters[i], 202, y + 33);
    }
}

static void page_hero(int i) {
    const CharacterStats* c = &G->save.characters[i];
    const CharacterMagic* m = &G->save.character_magic[i];
    char s[48];
    box(2, 2, 316, 204, FILL);
    hero_top(i, 8);
    snprintf(s, sizeof(s), "EXP %lu", (unsigned long)exp_of(c));
    text(s, 40, 34, GREY);
    next_level(c, 202, 34);
    const struct { const char* n; int v; } st[9] = {
        { "Strength", c->str }, { "Agility", c->agil }, { "Intellect", c->intel }, { "Vitality", c->vit }, { "Luck", c->luck },
        { "Damage", c->damage }, { "Hit", c->hit_rate }, { "Absorb", c->absorb }, { "Evade", c->evade } };
    for (int k = 0; k < 9; k++) {
        int y = 52 + k * 10 + (k > 4 ? 4 : 0);
        text(st[k].n, 9, y, GREY);
        snprintf(s, sizeof(s), "%3d", st[k].v);
        text(s, 85, y, WHITE);
    }
    text("Weapons", 124, 52, YELLOW);
    text("Armor", 220, 52, YELLOW);
    for (int k = 0; k < 4; k++) {
        int w = c->weapons[k], a = c->armor[k], y = 64 + k * 10;
        if (w & 0x7F) { if (w & 0x80) text("E", 124, y, GREEN); name_text(0x1B + (w & 0x7F), 136, y, WHITE); }
        if (a & 0x7F) { if (a & 0x80) text("E", 220, y, GREEN); name_text(0x43 + (a & 0x7F), 232, y, WHITE); }
    }
    text("Magic", 124, 112, YELLOW);
    for (int l = 0; l < 8; l++) {
        int y = 124 + l * 9;
        snprintf(s, sizeof(s), "%d", l + 1);
        text(s, 124, y, GREY);
        snprintf(s, sizeof(s), "%d/%d", m->cur_mp[l], m->max_mp[l]);
        text(s, 140, y, m->max_mp[l] ? CYAN : DIM);
        for (int k = 0; k < 3; k++) {
            int v = m->spells[l * 4 + k];
            if (v >= 1 && v <= 8) name_text(0xB0 + l * 8 + v - 1, 176 + k * 44, y, WHITE);
        }
    }
    button(8, 172, 104, 26, "Back", 1, 1);
}

/* ---------------------------------------------------------------- items */
static void orb(int x, int y, uint16_t c, int lit) {
    for (int j = -8; j <= 8; j++)
        for (int i = -8; i <= 8; i++) {
            int d = i * i + j * j;
            if (d <= 72) rect(x + i, y + j, 1, 1, d > 52 ? (lit ? WHITE : DIM) : lit ? c : DARK);
        }
    if (lit) rect(x - 4, y - 5, 3, 2, WHITE);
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
    static const uint16_t orb_color[4] = { RGB(214, 160, 60), RGB(240, 70, 50), RGB(70, 130, 255), RGB(90, 220, 130) };
    char s[24];
    box(2, 2, 316, 64, FILL);
    for (int i = 0; i < 4; i++) {
        orb(26 + i * 46, 18, orb_color[i], HAS(orbs[i]));
        centered(orb_name[i], 6 + i * 46, 30, 40, 8, 1, HAS(orbs[i]) ? WHITE : DIM);
    }
    snprintf(s, sizeof(s), "%lu G", (unsigned long)Party_Gold(&G->save));
    text(s, 310 - (int)strlen(s) * 8, 12, YELLOW);
    static const char* const goods[6] = { "TENT", "CABIN", "HOUSE", "HEAL", "PURE", "SOFT" };
    for (int i = 0; i < 6; i++) {
        int n = G->save.items[IT_TENT + i], x = 8 + i * 51;
        snprintf(s, sizeof(s), "%d", n);
        text(goods[i], x, 42, n ? WHITE : DIM);
        text(s, x, 52, n ? YELLOW : DIM);
    }
    box(2, 68, 316, 138, FILL);
    int n = 0;
    for (int i = 1; i <= 17; i++) n += i == IT_CANOE ? G->save.has_canoe != 0 : HAS(i);
    if (!n) { centered("No key items yet", 2, 68, 316, 138, 1, GREY); return; }
    int k = 0, wide = n <= 10;
    for (int i = 1; i <= 17; i++) {
        if (!(i == IT_CANOE ? G->save.has_canoe != 0 : HAS(i))) continue;
        if (wide) {
            name_text(i, 10, 75 + k * 13, YELLOW);
            text(use[i], 76, 75 + k * 13, WHITE);
        } else name_text(i, 24 + k % 3 * 100, 78 + k / 3 * 20, YELLOW);
        k++;
    }
}

/* ---------------------------------------------------------------- save */
static void page_save(const PanelInfo* p) {
    char s[48];
    box(2, 2, 316, 204, FILL);
    text("Final Fantasy", 10, 9, YELLOW);
    text(p->version, 310 - (int)strlen(p->version) * 8, 9, GREY);
    button(8, 22, 150, 64, "Save", 2, 1);
    button(162, 22, 150, 64, "Load", 2, 1);
    for (int i = 0; i < 3; i++) {
        int x = 8 + i * 102;
        const char* what = p->slot_state[i] == STATE_OK ? "saved" : p->slot_state[i] == STATE_NONE ? "empty" : "can't load";
        button(x, 90, 100, 40, "", 1, i == p->slot);
        snprintf(s, sizeof(s), "Slot %d", i + 1);
        centered(s, x, 96, 100, 12, 1, WHITE);
        centered(what, x, 111, 100, 12, 1, p->slot_state[i] == STATE_OK ? GREEN : GREY);
    }
    text("Speed", 10, 146, WHITE);
    for (int i = 0; i < p->speed_max; i++) {
        snprintf(s, sizeof(s), "%dx", i + 1);
        button(60 + i * 64, 136, 60, 28, s, 1, i + 1 == p->speed);
    }
    text("Screen", 10, 178, WHITE);
    button(64, 168, 248, 28, p->size_name, 1, 0);
}

/* ---------------------------------------------------------------- the panel */
void Panel_Draw(uint16_t* rgb565, const PanelInfo* p) {
    static const char* const tab[PAGE_COUNT] = { "Map", "Party", "Items", "Save" };
    fb = rgb565;
    tick++;
    rect(0, 0, PANEL_W, PANEL_H, BLACK);
    if (p->page != PAGE_SAVE && !started()) {
        box(2, 2, 316, 204, FILL);
        centered("Start or continue a game first.", 2, 2, 316, 204, 1, WHITE);
    } else if (p->page == PAGE_MAP) page_map(p);
    else if (p->page == PAGE_PARTY) { if (detail >= 0) page_hero(detail); else page_party(); }
    else if (p->page == PAGE_ITEMS) page_items();
    else page_save(p);
    for (int i = 0; i < PAGE_COUNT; i++) button(i * 80 + 1, 208, 78, 31, tab[i], 1, i == p->page);
    if (p->note) {
        int w = (int)strlen(p->note) * 8 + 24;
        box((PANEL_W - w) / 2, 90, w, 28, BLACK);
        centered(p->note, 0, 90, PANEL_W, 28, 1, WHITE);
    }
}

static int in(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }

int Panel_Touch(PanelInfo* p, int x, int y, int* value) {
    if (y >= 206) {
        int page = x / 80;
        if (page < 0 || page >= PAGE_COUNT) return PANEL_NOTHING;
        if (page == p->page) detail = -1;
        p->page = page;
        return PANEL_REDRAW;
    }
    if (p->page != PAGE_SAVE && !started()) return PANEL_NOTHING;
    switch (p->page) {
    case PAGE_MAP:
        if (x >= 204 && y < 168) return PANEL_NOTHING;
        p->zoom = !p->zoom;
        return PANEL_REDRAW;
    case PAGE_PARTY:
        detail = detail >= 0 ? -1 : y / 51 > 3 ? 3 : y / 51;
        return PANEL_REDRAW;
    case PAGE_SAVE:
        if (in(x, y, 8, 22, 150, 64)) return PANEL_SAVE_STATE;
        if (in(x, y, 162, 22, 150, 64)) return PANEL_LOAD_STATE;
        if (in(x, y, 8, 88, 304, 44)) { *value = (x - 8) / 102; return PANEL_SLOT; }
        if (in(x, y, 60, 134, 64 * p->speed_max, 32)) { *value = (x - 60) / 64 + 1; return PANEL_SPEED; }
        if (in(x, y, 8, 166, 304, 34)) return PANEL_SIZE;
    }
    return PANEL_NOTHING;
}
