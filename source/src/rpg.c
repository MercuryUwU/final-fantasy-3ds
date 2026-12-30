// The shared look of the role-playing games' bottom screen. See rpg.h.
#include "rpg.h"
#include <stdlib.h>

static int ah = RPG_MH;                                     // height of the map area
static u16 dark(void) { return COL_BACK; }

void rpg_title(const char *place, const char *money) {
    int w = text_w(&font_14, money);
    text(text_w(&font_14, place) + w < 300 ? &font_14 : &font_11, 6, text_w(&font_14, place) + w < 300 ? 0 : 2, place, RPG_YELLOW);
    text_r(&font_14, 314, 0, money, RPG_YELLOW);
}

// ------------------------------------------------------------------ party
static void face(const RpgMember *m, int x, int y, int size) {
    int w = m->fw, h = m->fh;
    if (w <= size && h <= size) {                           // as it is, in the middle
        x += (size - w) / 2; y += (size - h) / 2;
        for (int i = 0; i < h; i++) for (int k = 0; k < w; k++) bpix(x + k, y + i, m->face[i * w + k]);
        return;
    }
    int ow = w >= h ? size : size * w / h, oh = h >= w ? size : size * h / w;
    x += (size - ow) / 2; y += (size - oh) / 2;
    for (int i = 0; i < oh; i++) for (int k = 0; k < ow; k++) {     // smaller: the average of what a point covers
        int r = 0, g = 0, b = 0, n = 0;
        for (int yy = i * h / oh; yy < (i + 1) * h / oh || yy == i * h / oh; yy++) for (int xx = k * w / ow; xx < (k + 1) * w / ow || xx == k * w / ow; xx++) {
            u16 c = m->face[yy * w + xx]; r += c >> 11; g += c >> 5 & 63; b += c & 31; n++;
        }
        bpix(x + k, y + i, (u16)(r / n << 11 | g / n << 5 | b / n));
    }
}
static void gauge(int x, int r, int y, int under, const char *what, int v, int max, u16 c, u16 tc) {
    char s[24]; snprintf(s, sizeof s, "%d/%d", v, max);
    if (text_w(&font_11, s) + 17 < r - x) text(&font_11, x, y, what, RPG_GREY);     // 9999/9999 needs the room of the word
    text_r(&font_11, r, y, s, tc);
    bar(x, y + under, r - x, 2, v, max, c);
}
// Everybody's level is always there, and in the same place for the whole party: at the right of the name, or on the line of the MP
// when nobody has MP. "Lv" goes for all as soon as it does not fit beside one of the names; a name too long even for the bare
// number loses its end. Widths are taken for two digits, so that nothing moves at level 10.
void rpg_party(const RpgMember *m, int n) {
    if (n > 5) n = 5;
    int five = n > 4, step = five ? 37 : 47, size = five ? 32 : 36, own = 1, bare = 0;
    #define FACE_W(M) ((M)->face ? (M)->fw < size ? (M)->fw : size : 0)
    #define TEXT_X(M) ((M)->face ? 209 + FACE_W(M) : 208)
    for (int i = 0; i < n; i++) {
        if (m[i].mpmax >= 0) own = 0;
        if (text_w(&font_11, m[i].name) + text_w(&font_11, m[i].lv > 99 ? "Lv888" : "Lv88") + 2 > 316 - TEXT_X(&m[i])) bare = 1;
    }
    for (int i = 0; i < n; i++, m++) {
        int y = RPG_MY + i * step, slot = FACE_W(m), x = TEXT_X(m), r = 316, w = r - x, low = m->hp * 4 < m->hpmax;
        frame(203, y, 117, step - 1);
        if (m->face) face(m, 206 - (size - slot) / 2, y + (step - 1 - size) / 2, size);
        char lv[16], nm[32]; const char *s = lv; int bad = m->state && m->state[0]; u16 c = bad ? RPG_RED : RPG_YELLOW;
        snprintf(lv, sizeof lv, bare && !own ? "%d" : "Lv%d", m->lv); snprintf(nm, sizeof nm, "%s", m->name);
        if (bad && (own || text_w(&font_11, nm) + text_w(&font_11, m->state) + 2 <= w)) s = m->state;      // no room for the word: the level in red
        int room = own ? w : w - text_w(&font_11, s) - 2; const Font *f = !five && text_w(&font_14, nm) <= room ? &font_14 : &font_11;
        while (nm[0] && text_w(f, nm) > room) nm[strlen(nm) - 1] = 0;
        text(f, x, five ? y : y + 1, nm, m->hp ? RPG_WHITE : RPG_RED);
        text_r(&font_11, r, own ? five ? y + 23 : y + 29 : five ? y : y + 2, s, c);
        gauge(x, r, five ? y + 9 : y + 14, five ? 12 : 13, "HP", m->hp, m->hpmax, low ? RPG_RED : RPG_GREEN, low ? RPG_RED : RPG_WHITE);
        if (m->mpmax >= 0) gauge(x, r, five ? y + 21 : y + 29, 13, "MP", m->mp, m->mpmax, RPG_BLUE, RPG_WHITE);
    }
}

// ------------------------------------------------------------------ enemies
void rpg_enemies(const RpgEnemy *e, int n) {
    frame(0, RPG_MY, RPG_MW, RPG_MH_FULL);
    if (n > 9) n = 9;
    int step = n > 8 ? 20 : n > 6 ? 23 : 30, y = RPG_MY + 3;
    for (int i = 0; i < n; i++, e++, y += step) {
        char s[24]; int low = e->hp * 4 < e->hpmax; const Font *f = &font_14;
        snprintf(s, sizeof s, "%d/%d", e->hp, e->hpmax);
        if (!e->hpmax) snprintf(s, sizeof s, "HP ?");           // some enemies have none and fall another way
        if (text_w(f, s) + text_w(f, e->name) > 182) f = &font_11;
        text(f, 7, y, e->name, RPG_WHITE); text_r(f, 194, y, s, low ? RPG_RED : RPG_WHITE);
        bar(7, y + (n > 8 ? 16 : 18), 187, n > 8 ? 2 : n > 6 ? 3 : 5, e->hp, e->hpmax, low ? RPG_RED : RPG_GREEN);
    }
}

// ------------------------------------------------------------------ the guide
// (the dot and the player are the same in the Sega CD base: keep them alike)
static void red_dot(int x, int y, int beat, void (*px)(int, int, u16)) {        // 9 wide with its dark edge
    for (int i = -4; i <= 4; i++) for (int k = -4; k <= 4; k++) {
        int d = i * i + k * k;
        if (d <= 18) px(x + k, y + i, d <= (beat ? 10 : 8) ? rgb(238, 28, 30) : rgb(40, 0, 0));
    }
}
static void anywhere(int x, int y, u16 c) { bpix(x, y, c); }
void rpg_next(const char *what, const char *where) {
    if (!what[0]) return;
    u16 e = COL_GOLD; int y = RPG_MY + RPG_MH + 1, h = PANEL_H - y;
    fill(0, y, RPG_MW, h, e); fill(1, y + 1, RPG_MW - 2, h - 2, COL_NEXT);
    red_dot(11, y + 23, 1, anywhere);
    text(&font_11, 22, y + 1, "NEXT", RPG_YELLOW);
    const Font *f = text_w(&font_14, what) <= 175 ? &font_14 : &font_11;
    text(f, 22, y + (f == &font_14 ? 12 : 14), what, RPG_WHITE); text(&font_11, 22, y + 29, where, rgb(160, 180, 225));
}

// ------------------------------------------------------------------ the map
void rpg_mpix(int x, int y, u16 c) { if ((unsigned)x < RPG_MW && y >= RPG_MY && y < RPG_MY + ah) bfb[x * 240 + 239 - y] = c; }
static int you_x = -99, you_y, you_beat;
void rpg_area(int height) { ah = height; you_x = -99; fill(0, RPG_MY, RPG_MW, height, dark()); }
int rpg_vx(RpgView v, int x) { return (x - v.x0) * v.num / v.den; }
int rpg_vy(RpgView v, int y) { return RPG_MY + (y - v.y0) * v.num / v.den; }
RpgView rpg_map(const u16 *pix, int w, int h, int stride, int x, int y, int height) { return rpg_map_goal(pix, w, h, stride, x, y, x, y, height); }
static int between(int p, int g, int size) {                // the middle of the two, but never so far that the player gets near the edge
    int m = (p + g) / 2, most = size / 2 - 14; return m > p + most ? p + most : m < p - most ? p - most : m;
}
RpgView rpg_map_goal(const u16 *pix, int w, int h, int stride, int x, int y, int gx, int gy, int height) {
    rpg_area(height);
    x = between(x, gx, RPG_MW); y = between(y, gy, height);
    x -= RPG_MW / 2; y -= height / 2;                       // keep the point in the middle, but show no more than the map has
    if (x > w - RPG_MW) x = w - RPG_MW;
    if (x < 0) x = 0;
    if (y > h - height) y = h - height;
    if (y < 0) y = 0;
    if (w < RPG_MW) x = -(RPG_MW - w) / 2;
    if (h < height) y = -(height - h) / 2;
    for (int sx = 0; sx < RPG_MW; sx++) {
        int mx = x + sx; if (mx < 0 || mx >= w) continue;
        u16 *o = &bfb[sx * 240 + 239 - RPG_MY];
        for (int sy = 0; sy < height; sy++) if (y + sy >= 0 && y + sy < h) o[-sy] = pix[(y + sy) * stride + mx];
    }
    return (RpgView){ x, y, 1, 1 };
}
void rpg_label(int x, int y, const char *s, u16 c) {
    int w = text_w(&font_11, s);
    if (x + w > RPG_MW - 2) x = RPG_MW - 2 - w;
    if (x < 2) x = 2;
    if (y > RPG_MY + ah - 14) y = RPG_MY + ah - 14;
    if (y < RPG_MY) y = RPG_MY;
    for (int i = -1; i < 2; i++) for (int k = -1; k < 2; k++) if (i || k) text(&font_11, x + k, y + i, s, 0);
    text(&font_11, x, y, s, c);
}
static void you_dot(int x, int y) {
    for (int i = -4; i <= 4; i++) for (int k = -4; k <= 4; k++) {
        int d = i * i + k * k;
        if (d <= 18) rpg_mpix(x + k, y + i, d <= (you_beat >> 1 & 1 ? 8 : 5) ? rgb(255, 255, 255) : 0);
    }
}
void rpg_you(int x, int y) {
    int r = RPG_MW - 5, b = RPG_MY + ah - 5; x = x < 4 ? 4 : x > r ? r : x; y = y < RPG_MY + 4 ? RPG_MY + 4 : y > b ? b : y;       // whole, also at the edge
    you_x = x; you_y = y; you_beat++; you_dot(x, y);
}
void rpg_place(int x, int y) {
    for (int i = -2; i <= 2; i++) for (int k = -2; k <= 2; k++) rpg_mpix(x + k, y + i, abs(i) == 2 || abs(k) == 2 ? 0 : RPG_YELLOW);
}
void rpg_goal(int x, int y, const char *what) {
    static int blink; blink++; (void)what;
    int l = 5, r = RPG_MW - 6, t = RPG_MY + 5, b = RPG_MY + ah - 6;
    x = x < l ? l : x > r ? r : x; y = y < t ? t : y > b ? b : y;                // out of sight: at the edge, on the side where it is
    red_dot(x, y, blink >> 2 & 1, rpg_mpix);
    if (you_x > -99) you_dot(you_x, you_y);                                      // the player stays on top
}
// the marks of the first version of the look: all are the one red dot now
void rpg_pin(int x, int y, const char *label) { (void)label; rpg_goal(x, y, "GO HERE"); }
void rpg_leave(int x, int y, const char *label) { rpg_goal(x, y, label); }
void rpg_arrow(int x, int y, int dir, const char *label) { (void)dir; rpg_goal(x, y, label); }
void rpg_dot(int x, int y) { (void)x; (void)y; }
void rpg_route(int x0, int y0, int x1, int y1) { (void)x0; (void)y0; (void)x1; (void)y1; }

// ------------------------------------------------------------------ lists
int rpg_list(const char *const *name, const char *const *kind, const int *count, int n, int page, const char *empty) {
    int pages = n ? (n + 19) / 20 : 1; char s[48];
    page %= pages;
    frame(0, RPG_MY, 320, RPG_MH_FULL);
    if (!n) text_c(&font_14, 160, 104, empty, RPG_GREY);
    for (int i = page * 20; i < n && i < page * 20 + 20; i++) {
        int k = i - page * 20, x = 8 + k / 10 * 156, y = RPG_MY + 2 + k % 10 * 17, w = count ? 122 : 146;
        const Font *f = text_w(&font_14, name[i]) <= w ? &font_14 : &font_11;
        text(f, x, y + (f == &font_11) * 2, name[i], RPG_WHITE);
        int tx = x + text_w(f, name[i]) + 5;
        if (kind && kind[i] && tx + text_w(&font_11, kind[i]) < x + w + 2) text(&font_11, tx, y + 3, kind[i], RPG_GREY);
        if (count) { snprintf(s, sizeof s, "%d", count[i]); text_r(&font_14, x + 146, y, s, RPG_YELLOW); }
    }
    if (pages > 1) { snprintf(s, sizeof s, "Page %d of %d, tap for more", page + 1, pages); text_c(&font_11, 160, PANEL_H - 9, s, RPG_GREY); }
    return pages;
}
const char *rpg_compass(int dx, int dy) {
    static const char *const n[9] = { "North-west", "North", "North-east", "West", "", "East", "South-west", "South", "South-east" };
    int ax = abs(dx), ay = abs(dy), x = ax * 5 < ay * 2 ? 1 : dx < 0 ? 0 : dx > 0 ? 2 : 1, y = ay * 5 < ax * 2 ? 1 : dy < 0 ? 0 : dy > 0 ? 2 : 1;
    return n[y * 3 + x];
}
