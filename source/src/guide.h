#pragma once
/* The way to the story's next goal.  A search over every tile of every map by the game's own
 * rules (walls, doors and keys, stairs, warps, the canoe, ship and airship), in small pieces. */
typedef struct {
    const char* what;           /* "Beat Garland" */
    const char* where;          /* "Temple of Fiends" */
    int id;                     /* a number for each goal */
    int kind, arg;              /* G_* and which */
    int x, y;                   /* the place on the world map, for when there is no known way */
} Goal;
enum { G_OBJ, G_CHEST, G_TILE, G_WORLD, G_NOWHERE };       /* a person, a chest's item, an orb's altar (SM_TP_SPEC_*), a kind of world map tile, something to do anywhere */
enum { VIA_SHIP = 1, VIA_AIRSHIP = 2 };         /* to be boarded on the way */

const Goal* Guide_Goal(void);
/* Every frame: search on, looking at no more than `tiles` tiles. */
void Guide_Step(int tiles);
/* The tile of the present map to go to: the goal, or the door or stairs to take.
 * 0: not known (yet).  *here: it is the goal itself. */
int Guide_Dot(int* x, int* y, int* here, int* via);
