#pragma once
#include <stdint.h>
/* The touch screen: four pages (map, party, items, save) drawn from the running
 * game's own memory, in the game's font and blue boxes.  Plain C, no 3DS calls. */
#define PANEL_W 320
#define PANEL_H 240

enum { PAGE_MAP, PAGE_PARTY, PAGE_ITEMS, PAGE_SAVE, PAGE_COUNT };

/* What a touch asks the program to do (the rest the panel does itself). */
enum { PANEL_NOTHING, PANEL_REDRAW, PANEL_SAVE_STATE, PANEL_LOAD_STATE, PANEL_SLOT, PANEL_SPEED, PANEL_SIZE };

typedef struct {
    int page, zoom;             /* the page shown; map: 1 close, 0 the whole map */
    int slot, slot_state[3];    /* STATE_* */
    int speed, speed_max;       /* 1 = normal */
    const char* size_name;      /* the top screen's size */
    const char* note;           /* a message, or NULL */
    const char* version;
} PanelInfo;

void Panel_Draw(uint16_t* rgb565, const PanelInfo* p);
/* A tap at x, y.  May change p->page and p->zoom; *value is the slot or speed asked for. */
int Panel_Touch(PanelInfo* p, int x, int y, int* value);
/* The next goal of the story from the save's flags; x, y: where on the world map. */
const char* Panel_Goal(int* x, int* y);
