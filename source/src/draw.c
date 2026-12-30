/* See draw.h.  From the drawing of the SNES ports' touch screen. */
#include "draw.h"
u16* bfb;

static void bmix(int x, int y, u16 c, int a) {
    if ((unsigned)x >= 320 || (unsigned)y >= 240 || a <= 0) return;
    u16 *p = &bfb[x * 240 + 239 - y];
    int r = ((*p >> 11) * (255 - a) + (c >> 11) * a) / 255, g = ((*p >> 5 & 63) * (255 - a) + (c >> 5 & 63) * a) / 255, b = ((*p & 31) * (255 - a) + (c & 31) * a) / 255;
    *p = (u16)(r << 11 | g << 5 | b);
}
void fill(int x, int y, int w, int h, u16 c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 320) w = 320 - x;
    if (y + h > 240) h = 240 - y;
    for (int i = 0; i < w; i++) { u16 *p = &bfb[(x + i) * 240 + 240 - y - h]; for (int k = 0; k < h; k++) p[k] = c; }
}
void frame(int x, int y, int w, int h) {
    u16 e = COL_EDGE;
    fill(x + 1, y + 1, w - 2, h - 2, COL_BOX);
    fill(x + 1, y, w - 2, 1, e); fill(x + 1, y + h - 1, w - 2, 1, e); fill(x, y + 1, 1, h - 2, e); fill(x + w - 1, y + 1, 1, h - 2, e);
}
void bar(int x, int y, int w, int h, int v, int max, u16 c) {
    int k = max > 0 ? (v >= max ? w : v * w / max) : 0;
    if (v > 0 && k < 1) k = 1;
    fill(x, y, k, h, c); fill(x + k, y, w - k, h, COL_NOBAR);
}
int text_w(const Font *f, const char *s) { int w = 0; for (; *s; s++) w += f->w[(*s < 32 || *s > 126 ? '?' : *s) - 32]; return w; }
void text(const Font *f, int x, int y, const char *s, u16 c) {
    for (; *s; s++) {
        int g = (*s < 32 || *s > 126 ? '?' : *s) - 32, w = f->w[g];
        const u8 *p = f->data + f->off[g];
        for (int yy = 0; yy < f->h; yy++) for (int xx = 0; xx < w; xx++) if (p[yy * w + xx]) bmix(x + xx, y + yy, c, p[yy * w + xx]);
        x += w;
    }
}
void text_c(const Font *f, int cx, int cy, const char *s, u16 c) {
    int x = cx - text_w(f, s) / 2, y = cy - f->h / 2;
    text(f, x, y + 1, s, rgb(0, 0, 0)); text(f, x, y, s, c);
}
void text_r(const Font *f, int x, int y, const char *s, u16 c) { text(f, x - text_w(f, s), y, s, c); }
void button(int x, int y, int w, int h, int r, int g, int b, const Font *f, const char *label, int down) {
    const int R = 5;
    if (down) { r = r * 3 / 5; g = g * 3 / 5; b = b * 3 / 5; }
    for (int yy = 0; yy < h; yy++) {
        int k = 270 - yy * 90 / h;                          // light at the top
        #define SH(v) ((v) * k / 256 > 255 ? 255 : (v) * k / 256)
        u16 c = yy == 0 ? rgb(SH(r) + (255 - SH(r)) / 3, SH(g) + (255 - SH(g)) / 3, SH(b) + (255 - SH(b)) / 3) : rgb(SH(r), SH(g), SH(b));
        int cut = 0, d = yy < R ? R - yy : yy >= h - R ? yy - (h - R - 1) : 0;
        while (cut < R && (R - cut) * (R - cut) + d * d > R * R + 2 && d) cut++;
        for (int xx = cut; xx < w - cut; xx++) bpix(x + xx, y + yy, c);
    }
    text_c(f, x + w / 2, y + h / 2, label, rgb(255, 255, 255));
}
