#ifndef FONT_H
#define FONT_H
typedef struct { int h; const unsigned char *data; const unsigned short *off; const unsigned char *w; } Font;
extern const Font font_11, font_14, font_18;
#endif
