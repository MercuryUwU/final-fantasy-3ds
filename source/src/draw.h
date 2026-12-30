/* Drawing for the touch screen: text, boxes, gauges, buttons, in the RPG ports' colours.
 * The picture is 320x240, kept the way the 3DS's screen has it (turned), so use bpix. */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "font.h"
typedef uint8_t u8;
typedef uint16_t u16;
#define PANEL_H 206                     /* a page's height; the bar with the buttons is below */
extern u16* bfb;
static inline u16 rgb(int r, int g, int b) { return (u16)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static inline void bpix(int x, int y, u16 c) { if ((unsigned)x < 320 && (unsigned)y < 240) bfb[x * 240 + 239 - y] = c; }
/* the colours: everything is a shade of navy; what is chosen or on is a lighter one */
#define BTN       44, 54, 104           /* a button, as r, g, b for button() */
#define BTN_ON    92, 116, 196
#define COL_BACK  rgb(12, 16, 40)
#define COL_BOX   rgb(20, 26, 62)
#define COL_EDGE  rgb(92, 104, 150)
#define COL_NEXT  rgb(16, 24, 56)
#define COL_NOBAR rgb(50, 54, 78)
void fill(int x, int y, int w, int h, u16 c);
void frame(int x, int y, int w, int h);
void bar(int x, int y, int w, int h, int v, int max, u16 c);
int text_w(const Font* f, const char* s);
void text(const Font* f, int x, int y, const char* s, u16 c);
void text_c(const Font* f, int cx, int cy, const char* s, u16 c);
void text_r(const Font* f, int x, int y, const char* s, u16 c);
void button(int x, int y, int w, int h, int r, int g, int b, const Font* f, const char* label, int down);
