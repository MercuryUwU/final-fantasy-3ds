#pragma once
#include <stdint.h>
/* The touch screen: a map with the party beside it and where to go next (the enemies during
 * a battle), the items, and saving; drawn from the running game's own memory.  Plain C, no
 * 3DS calls.  The picture is 320x240, turned as the 3DS's screen is: x, y at x * 240 + 239 - y. */
#define PANEL_W 320

enum { PAGE_MAP, PAGE_ITEMS, PAGE_SAVE, PAGE_COUNT };

/* What a touch asks the program to do (the rest the panel does itself). */
enum { PANEL_NOTHING, PANEL_REDRAW, PANEL_SAVE_STATE, PANEL_LOAD_STATE, PANEL_SLOT, PANEL_SPEED, PANEL_SIZE };

typedef struct {
    int page, zoom;             /* the page shown; map: 1 all of it, 0 as near as it goes */
    int slot, slot_state[3];    /* STATE_* */
    int speed, speed_max;       /* 1 = normal */
    int skip;                   /* START is skipping a talk */
    const char* size_name;      /* the top screen's size */
    const char* note;           /* a message, or NULL */
    const char* version;
} PanelInfo;

void Panel_Draw(uint16_t* rgb565, const PanelInfo* p);
/* A tap at x, y.  May change p->page and p->zoom; *value is the slot or speed asked for. */
int Panel_Touch(PanelInfo* p, int x, int y, int* value);
