#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "state.h"
#include "game.h"
#include "ppu.h"
#include "../data/generated/chr_data.h"
#include "../data/generated/rom_banks.h"

extern char ff_data_begin[], ff_data_end[], ff_bss_begin[], ff_bss_end[];

#ifndef BUILD_ID
#define BUILD_ID "dev"
#endif

typedef struct {
    char magic[8];
    char build[48];
    uint32_t addr[5];                   /* where the game's memory was: data, bss, code, tables (one unused) */
    uint32_t data_size, bss_size, sum;
} Header;

static void fill(Header* h) {
    memset(h, 0, sizeof(*h));
    memcpy(h->magic, "FF1ST01", 8);
    snprintf(h->build, sizeof(h->build), "%s", BUILD_ID);
    h->addr[0] = (uint32_t)(uintptr_t)ff_data_begin;
    h->addr[1] = (uint32_t)(uintptr_t)ff_bss_begin;
    h->addr[2] = (uint32_t)(uintptr_t)&Game_Update;
    h->addr[3] = (uint32_t)(uintptr_t)chr_bank_02;
    h->data_size = (uint32_t)(ff_data_end - ff_data_begin);
    h->bss_size = (uint32_t)(ff_bss_end - ff_bss_begin);
}

/* BUILD_ID names the game code (game.o).  v0.1 to v0.3 have the same code as this
 * build, but their name also covered this file. */
static int same_game(const char* build) {
    static const char old[] = "v0.1-0edd9a52bada", old_game[] = "v0.1-d48677ad01c8";
    return !strcmp(build, BUILD_ID) || (!strcmp(BUILD_ID, old_game) && !strcmp(build, old));
}

static uint32_t sum(uint32_t s, const void* p, size_t n) {      /* FNV-1a */
    const uint8_t* b = p;
    while (n--) s = (s ^ *b++) * 16777619u;
    return s;
}

int State_Save(const char* path) {
    char tmp[256];
    Header h;
    fill(&h);
    h.sum = sum(sum(2166136261u, ff_data_begin, h.data_size), ff_bss_begin, h.bss_size);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE* f = fopen(tmp, "wb");
    if (!f) return STATE_ERROR;
    int ok = fwrite(&h, sizeof(h), 1, f) == 1
          && fwrite(ff_data_begin, h.data_size, 1, f) == 1
          && fwrite(ff_bss_begin, h.bss_size, 1, f) == 1;
    ok = fclose(f) == 0 && ok;
    if (!ok) { remove(tmp); return STATE_ERROR; }
    remove(path);
    return rename(tmp, path) == 0 ? STATE_OK : STATE_ERROR;
}

static int open_state(const char* path, FILE** out, Header* got) {
    Header want;
    FILE* f = fopen(path, "rb");
    if (!f) return STATE_NONE;
    int r = STATE_OK;
    fill(&want);
    if (fread(got, sizeof(*got), 1, f) != 1) r = STATE_ERROR;
    else {
        got->build[sizeof(got->build) - 1] = 0;
        if (memcmp(want.magic, got->magic, 8) != 0 || !same_game(got->build)
            || got->data_size != want.data_size || got->bss_size != want.bss_size) r = STATE_OTHER_BUILD;
    }
    if (r == STATE_OK && out) *out = f;
    else fclose(f);
    return r;
}

int State_Check(const char* path) {
    Header h;
    return open_state(path, NULL, &h);
}

/* The pointers the game keeps in its memory (the Makefile makes these names of
 * game.o visible).  Another version of this program has the same game code but may
 * have it elsewhere, so a loaded state's pointers are moved to where things are now. */
typedef struct { const uint8_t* data; int tiles; } ChrEntry;
extern ChrEntry g_chr[CHR_BANK_COUNT];                  /* ppu.c */
extern const uint8_t *g_bank00, *g_bank_maps;           /* sm_map.c */
extern char* g_save;                                    /* menu.c */
extern struct { int on_sm; uint8_t tileprop; char* objs; } ff_menu;             /* menu.c: M (its start) */
extern struct { int shop_id, type; uint8_t item_box[6]; char* dlg; } ff_shop;   /* shop.c: S (its start) */

static char* moved(const void* ptr, const Header* h) {
    uintptr_t p = (uintptr_t)ptr;
    if (p - h->addr[0] < h->data_size) return ff_data_begin + (p - h->addr[0]);
    if (p - h->addr[1] < h->bss_size) return ff_bss_begin + (p - h->addr[1]);
    return p ? (char*)chr_bank_02 + ((intptr_t)p - (intptr_t)h->addr[3]) : NULL;    /* the ROM's tables */
}

static void move_pointers(const Header* h) {
    for (int i = 0; i < CHR_BANK_COUNT; i++) g_chr[i].data = (const uint8_t*)moved(g_chr[i].data, h);
    g_bank00 = g_bank00 ? rom_bank_00 : NULL;
    g_bank_maps = g_bank_maps ? rom_sm_maps : NULL;
    g_save = moved(g_save, h);
    ff_menu.objs = moved(ff_menu.objs, h);
    ff_shop.dlg = moved(ff_shop.dlg, h);
}

int State_Load(const char* path) {
    FILE* f = NULL;
    Header h;
    int r = open_state(path, &f, &h);
    if (r != STATE_OK) return r;
    size_t n = h.data_size + h.bss_size;
    uint8_t* buf = malloc(n);
    if (!buf || fread(buf, n, 1, f) != 1 || sum(2166136261u, buf, n) != h.sum) r = STATE_ERROR;
    fclose(f);
    if (r == STATE_OK) {                   /* nothing is touched until the file is known good */
        memcpy(ff_data_begin, buf, h.data_size);
        memcpy(ff_bss_begin, buf + h.data_size, h.bss_size);
        move_pointers(&h);
    }
    free(buf);
    return r;
}
