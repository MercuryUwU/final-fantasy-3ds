/*
 * main_3ds.c -- Final Fantasy (NES) on the Nintendo 3DS: the picture, sound,
 * buttons and the touch screen around ff1-recomp's native C game code.
 * Nothing here interprets NES code.  The player's ROM is read from
 * sdmc:/3ds/FinalFantasy/ for the game's data only.
 */
#include <3ds.h>
#include <citro2d.h>
#include <dirent.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "apu.h"
#include "game.h"
#include "input.h"
#include "overworld_map.h"
#include "guide.h"
#include "panel.h"
#include "ppu.h"
#include "rom.h"
#include "romdata.h"
#include "skip.h"
#include "state.h"
#include "video.h"

#ifndef VERSION
#define VERSION "v0.1"
#endif
#define DIR_BASE "sdmc:/3ds/FinalFantasy"

u32 __stacksize__ = 256 * 1024;         /* (libctru's default is 32 KB) */

/* ---------------------------------------------------------------- log */
static FILE* logf_;
static void logmsg(const char* fmt, ...) {
    if (!logf_) return;
    va_list a;
    va_start(a, fmt);
    vfprintf(logf_, fmt, a);
    va_end(a);
    fputc('\n', logf_);
    fflush(logf_);
}

/* ---------------------------------------------------------------- sound */
#define RATE 32728                      /* the 3DS's own rate */
#define BUFS 8
#define PER_FRAME 547                   /* RATE / 59.83 */
static ndspWaveBuf wave[BUFS];
static int16_t* wave_mem;
static int wave_next, sound_on;

static void sound_init(void) {
    if (R_FAILED(ndspInit())) { logmsg("no sound: ndspInit failed (dspfirm.cdc missing?)"); return; }
    wave_mem = linearAlloc(BUFS * 1024 * sizeof(int16_t));
    if (!wave_mem) { ndspExit(); return; }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_NONE);
    ndspChnSetRate(0, RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0.8f, 0.8f };
    ndspChnSetMix(0, mix);
    for (int i = 0; i < BUFS; i++) {
        memset(&wave[i], 0, sizeof(wave[i]));
        wave[i].data_pcm16 = wave_mem + i * 1024;
        wave[i].status = NDSP_WBUF_DONE;
    }
    sound_on = 1;
}

/* One frame of sound.  The queue is steered to about 3 frames by making a
 * frame's buffer a few samples longer or shorter, so it neither runs dry nor
 * falls behind the picture. */
static void sound_frame(void) {
    static int16_t scrap[1024];
    int queued = 0;
    for (int i = 0; i < BUFS; i++)
        queued += wave[i].status == NDSP_WBUF_QUEUED || wave[i].status == NDSP_WBUF_PLAYING;
    ndspWaveBuf* w = &wave[wave_next];
    int free_ = sound_on && (w->status == NDSP_WBUF_DONE || w->status == NDSP_WBUF_FREE);
    int n = PER_FRAME + (queued < 3 ? 4 : queued > 3 ? -4 : 0);
    int16_t* out = free_ ? w->data_pcm16 : scrap;
    Apu_Render(out, n, RATE);           /* (always run: the music's clock) */
    if (!free_) return;
    DSP_FlushDataCache(out, n * sizeof(int16_t));
    w->nsamples = n;
    ndspChnWaveBufAdd(0, w);
    wave_next = (wave_next + 1) % BUFS;
}

/* ---------------------------------------------------------------- the game's state */
static GameContext* ctx;                /* (in game.o's memory, so save states hold it) */
extern GameContext ff_ctx;
static InputState input;
static char rom_path[300];
static PanelInfo panel = { .speed = 1, .speed_max = 4, .version = VERSION };     /* the touch screen; slot, speed */

static void slot_path(char* out, size_t n, int s) { snprintf(out, n, DIR_BASE "/state%d.bin", s + 1); }

static void check_slots(void) {
    char p[64];
    for (int i = 0; i < 3; i++) { slot_path(p, sizeof(p), i); panel.slot_state[i] = State_Check(p); }
}

static RomStatus find_rom(void) {
    RomStatus last = ROM_ERR_FILE;
    DIR* d = opendir(DIR_BASE);
    if (!d) return last;
    struct dirent* e;
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n < 5 || e->d_name[0] == '.' || strcasecmp(e->d_name + n - 4, ".nes") != 0) continue;
        snprintf(rom_path, sizeof(rom_path), DIR_BASE "/%s", e->d_name);
        last = RomData_Open(rom_path);
        logmsg("%s: %s", rom_path, Rom_StatusText(last));
        if (last == ROM_OK) break;
    }
    closedir(d);
    return last;
}

/* ---------------------------------------------------------------- settings */
enum { SIZE_PIXEL, SIZE_TV, SIZE_FULL, SIZE_COUNT };
static const char* const size_name[SIZE_COUNT] = { "Original", "TV shape", "Full" };
static int size_mode;

static void settings_load(void) {
    FILE* f = fopen(DIR_BASE "/settings.txt", "r");
    if (!f) return;
    int a = 0, b = 0, c = 0, d = 0, e = 0;      /* (v0.3 and older wrote only the first three) */
    if (fscanf(f, "size %d slot %d fast %d page %d zoom %d", &a, &b, &c, &d, &e) >= 2 && a >= 0 && a < SIZE_COUNT && b >= 0 && b < 3) {
        size_mode = a;
        panel.speed = c > 0 && c < panel.speed_max ? c + 1 : 1;
        (void)d; (void)e;       /* (b, d, e: the slot, page and zoom older versions were left on; it always opens on slot 1 and the map) */
    }
    fclose(f);
}

static void settings_save(void) {
    FILE* f = fopen(DIR_BASE "/settings.txt", "w");
    if (!f) return;
    fprintf(f, "size %d slot %d fast %d page %d zoom %d\n", size_mode, 0, panel.speed - 1, 0, 0);
    fclose(f);
}

/* ---------------------------------------------------------------- the touch screen */
static C2D_TextBuf textbuf;
static char note[64];                   /* a message over the page */
static int note_frames, redraw;

static void say(const char* s) { snprintf(note, sizeof(note), "%s", s); note_frames = 90; redraw = 1; }

static void text(const char* s, float x, float y, float size, u32 color) {     /* (the no-ROM screen) */
    C2D_Text t;
    C2D_TextParse(&t, textbuf, s);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor, x + 1, y + 1, 0.5f, size, size, C2D_Color32(0, 0, 0, 160));
    C2D_DrawText(&t, C2D_WithColor, x, y, 0.5f, size, size, color);
}

static void do_save(void) {
    char p[64];
    slot_path(p, sizeof(p), panel.slot);
    int r = State_Save(p);
    logmsg("save slot %d: %d", panel.slot + 1, r);
    say(r == STATE_OK ? "Saved." : "Could not save. SD card full?");
    check_slots();
}

static void do_load(void) {
    char p[64];
    slot_path(p, sizeof(p), panel.slot);
    int r = State_Load(p);
    logmsg("load slot %d: %d", panel.slot + 1, r);
    say(r == STATE_OK ? "Loaded." : r == STATE_NONE ? "This slot is empty."
        : r == STATE_OTHER_BUILD ? "From another version, can't load." : "This save is damaged.");
}

static void set_speed(int speed) {
    char m[24];
    panel.speed = speed;
    snprintf(m, sizeof(m), "Speed %dx", speed);
    say(m);
}

static void set_size(int size) {
    size_mode = size;
    say(size_name[size]);
}

static void touch(touchPosition t) {
    int value = 0;
    redraw = 1;
    switch (Panel_Touch(&panel, t.px, t.py, &value)) {
    case PANEL_NOTHING: case PANEL_REDRAW: return;      /* (the zoom is written with the next setting, or on quitting) */
    case PANEL_SAVE_STATE: do_save(); return;
    case PANEL_LOAD_STATE: do_load(); return;
    case PANEL_SLOT: panel.slot = value; break;
    case PANEL_SPEED: set_speed(value); break;
    case PANEL_SIZE: set_size((size_mode + 1) % SIZE_COUNT); break;
    }
    settings_save();
}

/* The panel's picture (turned, see panel.h) for the GPU: 320x240 in a 512x256 texture, in 8x8 tiles. */
static void panel_convert(const u16* src, u16* tex) {
    static u8 order[64];
    if (!order[63])
        for (int i = 0; i < 64; i++)            /* i: x * 8 + y */
            order[i] = (i >> 3 & 1) | (i & 1) << 1 | (i >> 4 & 1) << 2 | (i >> 1 & 1) << 3 | (i >> 5 & 1) << 4 | (i >> 2 & 1) << 5;
    for (int tx = 0; tx < PANEL_W / 8; tx++)
        for (int ty = 0; ty < 240 / 8; ty++) {
            const u16* s = src + tx * 8 * 240 + 239 - ty * 8;
            u16* d = tex + (ty * 64 + tx) * 64;
            for (int x = 0; x < 8; x++, s += 240)
                for (int y = 0; y < 8; y++) d[order[x * 8 + y]] = s[-y];
        }
}

/* ---------------------------------------------------------------- buttons */
static uint8_t read_buttons(void) {
    static int stick;                   /* the circle pad's direction, one at a time */
    u32 k = hidKeysHeld();
    uint8_t b = 0;
    if (k & KEY_DRIGHT) b |= BTN_RIGHT;
    else if (k & KEY_DLEFT) b |= BTN_LEFT;
    if (k & KEY_DDOWN) b |= BTN_DOWN;
    else if (k & KEY_DUP) b |= BTN_UP;
    if (!b) {
        circlePosition c;
        hidCircleRead(&c);
        int ax = abs(c.dx), ay = abs(c.dy);
        if (ax < 40 && ay < 40) stick = 0;
        else if (!stick || ax > ay + 20 || ay > ax + 20)     /* (no flicker on diagonals) */
            stick = ax > ay ? (c.dx > 0 ? BTN_RIGHT : BTN_LEFT) : (c.dy > 0 ? BTN_UP : BTN_DOWN);
        b |= stick;
    }
    if (k & KEY_A) b |= BTN_A;
    if (k & KEY_B) b |= BTN_B;
    if (k & KEY_SELECT) b |= BTN_SELECT;
    if (k & KEY_START) b |= BTN_START;
    return b;
}

static void frame_logic(void) {
    static uint8_t last;                /* the player's own buttons */
    uint8_t held = read_buttons(), changed = held ^ last;
    input.pressed = changed & held;
    input.released = changed & ~held;
    input.held = last = held;
    int skip = Skip_Buttons(&input), speed = skip ? 4 : panel.speed;
    if (skip != panel.skip) { panel.skip = skip; redraw = 1; }
    if (speed > 1) {                    /* faster: more game frames, without their sound, so the music keeps its pace */
        InputState same = { input.held, 0, 0 };
        if (!skip) Game_SetMusicHold(1);        /* (a skipped talk's jingle has to end, though) */
        for (int i = 0; i < speed - 1; i++) Game_Update(ctx, &same);
        Game_SetMusicHold(0);
    }
    Game_Update(ctx, &input);
    sound_frame();
}

/* ---------------------------------------------------------------- main */
static void missing_rom(C3D_RenderTarget* bottom, RomStatus st) {
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(textbuf);
        C2D_TargetClear(bottom, C2D_Color32(0x10, 0x14, 0x38, 255));
        C2D_SceneBegin(bottom);
        u32 w = C2D_Color32(255, 255, 255, 255);
        text("Final Fantasy " VERSION, 10, 10, 0.62f, C2D_Color32(0xff, 0xd8, 0x30, 255));
        text("Your ROM of Final Fantasy (USA) is needed.", 10, 50, 0.5f, w);
        text("Put the .nes file on the SD card in", 10, 75, 0.5f, w);
        text("/3ds/FinalFantasy/", 10, 95, 0.6f, C2D_Color32(0x80, 0xe0, 0xff, 255));
        text(rom_path[0] ? Rom_StatusText(st) : "No .nes file was found there.", 10, 130, 0.42f, w);
        text("START: quit", 10, 205, 0.5f, w);
        C3D_FrameEnd(0);
    }
}

int main(void) {
    osSetSpeedupEnable(true);
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textbuf = C2D_TextBufNew(1024);

    mkdir("sdmc:/3ds", 0777);
    mkdir(DIR_BASE, 0777);
    logf_ = fopen(DIR_BASE "/log.txt", "w");
    bool n3ds = false;
    APT_CheckNew3DS(&n3ds);
    logmsg("Final Fantasy " VERSION " (" BUILD_ID "), New 3DS: %d", n3ds);

    RomStatus st = find_rom();
    if (st != ROM_OK || OWMap_Init() != 0) {
        missing_rom(bottom, st);
        goto out;
    }
    settings_load();
    sound_init();
    Apu_Reset();
    Game_SetSavePath(DIR_BASE "/ff1.sav");
    ctx = &ff_ctx;
    Game_PowerOn(ctx);
    check_slots();

    static C3D_Tex tex[2];              /* the GPU may still read the last frame's */
    int cur = 0;
    for (int i = 0; i < 2; i++) {
        if (!C3D_TexInit(&tex[i], 256, 256, GPU_RGB565)) { logmsg("no texture memory"); goto out; }
        memset(tex[i].data, 0, tex[i].size);
    }
    static C3D_Tex ptex[2];             /* the touch screen's, drawn anew a few times a second */
    static u16 pfb[PANEL_W * 240];
    int pcur = 0, page_age = 0;
    for (int i = 0; i < 2; i++) {
        if (!C3D_TexInit(&ptex[i], 512, 256, GPU_RGB565)) { logmsg("no texture memory"); goto out; }
        memset(ptex[i].data, 0, ptex[i].size);
        C3D_TexSetFilter(&ptex[i], GPU_NEAREST, GPU_NEAREST);
    }
    static const Tex3DS_SubTexture psub = { PANEL_W, 240, 0.0f, 1.0f, PANEL_W / 512.0f, 1.0f - 240 / 256.0f };
    redraw = 1;
    static const Tex3DS_SubTexture sub = { 256, 240, 0.0f, 1.0f, 1.0f, 1.0f - 240.0f / 256.0f };

    u32 last = C3D_FrameCounter(0), shown = 0, late = 0, report = 1800;
    u64 busy = 0, worst = 0, worst_page = 0, pages = 0;
    u32 npages = 0;
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        touchPosition t;
        hidTouchRead(&t);
        if (down & KEY_TOUCH) touch(t);
        if (down & (KEY_L | KEY_R | KEY_ZL | KEY_ZR)) {
            int by = (down & (KEY_L | KEY_ZL)) ? SIZE_COUNT - 1 : 1;
            set_size((size_mode + by) % SIZE_COUNT);
            settings_save();
        }
        if (down & KEY_X) {
            set_speed(panel.speed % panel.speed_max + 1);
            settings_save();
        }
        if (note_frames && !--note_frames) redraw = 1;

        /* one step of the game per screen refresh; after a hitch, catch up a little */
        u32 now = C3D_FrameCounter(0), steps = now - last;
        last = now;
        if (steps > 1 && shown) late++;
        if (steps < 1) steps = 1;
        if (steps > 3) steps = 3;
        u64 t0 = svcGetSystemTick();
        while (steps--) frame_logic();
        Guide_Step(700);
        Game_Draw(ctx);
        cur ^= 1;
        Video_Convert(tex[cur].data);
        C3D_TexFlush(&tex[cur]);
        if (redraw || ++page_age >= 10) {       /* the touch screen, after the game's own work */
            redraw = page_age = 0;
            panel.note = note_frames ? note : NULL;
            panel.size_name = size_name[size_mode];
            pcur ^= 1;
            u64 t1 = svcGetSystemTick();
            Panel_Draw(pfb, &panel);
            panel_convert(pfb, ptex[pcur].data);
            C3D_TexFlush(&ptex[pcur]);
            t1 = svcGetSystemTick() - t1;
            pages += t1;
            npages++;
            if (t1 > worst_page) worst_page = t1;
        }
        u64 spent = svcGetSystemTick() - t0;
        busy += spent;
        if (spent > worst) worst = spent;

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(textbuf);
        C2D_TargetClear(top, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(top);
        float w = size_mode == SIZE_PIXEL ? 256 : size_mode == SIZE_TV ? 292 : 400;
        GPU_TEXTURE_FILTER_PARAM fil = size_mode == SIZE_PIXEL ? GPU_NEAREST : GPU_LINEAR;
        C3D_TexSetFilter(&tex[cur], fil, fil);
        C2D_DrawImageAt((C2D_Image){ &tex[cur], &sub }, (400 - w) / 2, 0, 0.5f, NULL, w / 256, 1);
        C2D_TargetClear(bottom, C2D_Color32(0x06, 0x08, 0x20, 255));    /* (its depth too: else old text stays) */
        C2D_SceneBegin(bottom);
        C2D_DrawImageAt((C2D_Image){ &ptex[pcur], &psub }, 0, 0, 0.5f, NULL, 1, 1);
        C3D_FrameEnd(0);

        if (++shown == report) {        /* after 30 s, then every 5 minutes: writing to the SD card takes time */
            logmsg("avg %.2f ms, worst %.2f ms of 16.7 per frame (touch screen %.2f, worst %.2f); %lu late frames",
                   busy / (double)report / CPU_TICKS_PER_MSEC, worst / CPU_TICKS_PER_MSEC,
                   npages ? pages / (double)npages / CPU_TICKS_PER_MSEC : 0, worst_page / CPU_TICKS_PER_MSEC, late);
            busy = worst = worst_page = pages = 0;
            npages = 0;
            shown = 1;
            report = 18000;
            late = 0;
        }
    }
    settings_save();
    Game_Shutdown();
out:
    if (sound_on) { ndspChnWaveBufClear(0); ndspExit(); }
    if (logf_) fclose(logf_);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
