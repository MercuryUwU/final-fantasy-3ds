#include "skip.h"
#include "game.h"
#include "story.h"
extern GameContext ff_ctx;

int Skip_Buttons(InputState* in) {
    static int on, eat, quiet, tick, fading;
    int talk = ff_ctx.state == GS_DIALOGUE || (ff_ctx.state == GS_STORY && !Story_Finished());
    uint8_t fresh = in->pressed;
    if (!on && talk && fresh & BTN_START) { on = eat = 1; quiet = 0; }
    else if (on && (fresh || (!talk && ff_ctx.state != GS_FX && ff_ctx.state != GS_WALK) || quiet > (ff_ctx.state == GS_WALK ? 4 : 240))) {
        on = 0;                         /* another button, a battle, a shop, or nothing more to skip */
        if (fresh & BTN_START) eat = 1;
    }
    if (!(in->held & BTN_START)) eat = 0;
    if (eat) { in->pressed &= (uint8_t)~BTN_START; in->held &= (uint8_t)~BTN_START; }
    if (!on) return 0;
    if (talk || (ff_ctx.state == GS_FX) != fading) quiet = 0;
    else quiet++;
    fading = ff_ctx.state == GS_FX;
    in->held = 0;
    in->pressed = talk && !(tick++ & 1) ? BTN_A : 0;
    return 1;
}
