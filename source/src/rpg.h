// The look all the role-playing games share: a title line, the map with the party beside it, the enemies in place of the
// map during a battle, and the guide ("NEXT") under the map. A game's panel.c finds the data, these functions draw it.
//
//   y 0-17     rpg_title      where the party is, and the money on the right
//   x 0-200    the map (RPG_MW wide), or rpg_enemies during a battle; rpg_next takes the lower 44 lines of it
//   x 203-319  rpg_party
//
// games/ff2/panel.c is the example.
#ifndef RPG_H_
#define RPG_H_
#include "draw.h"

#define RPG_YELLOW rgb(255, 214, 60)
#define RPG_WHITE  rgb(240, 242, 255)
#define RPG_GREY   rgb(160, 168, 196)
#define RPG_GREEN  rgb(90, 210, 100)
#define RPG_BLUE   rgb(90, 150, 250)
#define RPG_RED    rgb(240, 90, 80)

#define RPG_MY 18                           // the map starts at this line
#define RPG_MW 201                          // and is this wide
#define RPG_MH 142                          // height with the NEXT box under it
#define RPG_MH_FULL 188                     // height without

typedef struct {
    const char *name;
    int lv, hp, hpmax, mp, mpmax;           // mpmax < 0: a character without MP, no gauge
    const char *state;                      // "Poison" ... shown in place of the level (which turns red if the word does not fit); NULL or "" when well
    const u16 *face; int fw, fh;            // screen colours, fw * fh, row by row; any size (32 x 32 is best); NULL: none
} RpgMember;
typedef struct { const char *name; int hp, hpmax; } RpgEnemy;

void rpg_title(const char *place, const char *money);       // either may be ""
void rpg_party(const RpgMember *m, int n);                  // up to 5
void rpg_enemies(const RpgEnemy *e, int n);                 // up to 9, in the place of the map
void rpg_next(const char *what, const char *where);         // "Go to the Misty Cave", "North-west of Baron"; what "" = nothing

// ---- the map. The game draws its picture, then the marks; everything here is cut off at the edges of the map.
// Either give a whole picture and let rpg_map put it, or draw into the area yourself and say so with rpg_area.
typedef struct { int x0, y0, num, den; } RpgView;           // map point p is at screen (p - x0) * num / den
RpgView rpg_map(const u16 *pix, int w, int h, int stride, int x, int y, int height);  // picture, and the point to keep in view
RpgView rpg_map_goal(const u16 *pix, int w, int h, int stride, int x, int y, int gx, int gy, int height);  // and shows the goal too if it can
void rpg_area(int height);                                  // RPG_MH or RPG_MH_FULL; clears it and sets where the marks are cut
void rpg_mpix(int x, int y, u16 c);                         // a point, only inside the map area
int  rpg_vx(RpgView v, int x);                              // map point to screen
int  rpg_vy(RpgView v, int y);
void rpg_you(int x, int y);                                 // the player, a white dot (blinks)
// The guide shows ONE red dot and nothing else (Mercury's wish: no words beside it, no pin, no arrow, no line, no route marks): on the
// person or place when the goal is on this map, else on the door or way out to take. Outside the area the dot sits at the edge, on the
// side where the goal is. The box NEXT has the words. Call it after rpg_you. When the guide is not sure, do not call it at all: a
// missing dot is better than a wrong one. what is not shown any more.
void rpg_goal(int x, int y, const char *what);              // x, y: the middle of the place
void rpg_pin(int x, int y, const char *label);              // old names, all draw rpg_goal; rpg_dot and rpg_route draw nothing
void rpg_route(int x0, int y0, int x1, int y1);
void rpg_dot(int x, int y);
void rpg_leave(int x, int y, const char *label);
void rpg_arrow(int x, int y, int dir, const char *label);
void rpg_place(int x, int y);                               // a small yellow square; do not use it on the map: only the red dot marks a place there
void rpg_label(int x, int y, const char *s, u16 c);         // small text with a dark edge, moved to stay inside the map area

// ---- a list over the whole page: two columns of ten. Returns the number of pages; page wraps around
int rpg_list(const char *const *name, const char *const *kind, const int *count, int n, int page, const char *empty);
const char *rpg_compass(int dx, int dy);                    // "North-west" ... y grows downwards; "" when both are 0
#endif
