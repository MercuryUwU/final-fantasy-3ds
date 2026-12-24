/* PC checks of the 3DS parts that don't need a 3DS (see BUILD.txt):
 *   test_apu:   apu_fast.c gives the samples of ff1-recomp's apu.c
 * Built twice, once per sound chip, with a fixed stream of register writes;
 * the two outputs are compared by host/compare.py. */
#include <stdio.h>
#include <stdlib.h>
#include "apu.h"
int main(int argc, char** argv) {
    static int16_t buf[1024];
    static const uint16_t regs[] = { 0x4000,0x4001,0x4002,0x4003,0x4004,0x4005,0x4006,0x4007,0x4008,0x400A,0x400B,0x400C,0x400E,0x400F,0x4015,0x4017 };
    FILE* f = argc > 1 ? fopen(argv[1], "wb") : NULL;
    if (!f) return 1;
    uint32_t r = 12345;
    Apu_Reset();
    Apu_Write(0x4015, 15);
    for (int frame = 0; frame < 6000; frame++) {
        for (int k = 0; k < 4; k++) {
            r = r * 1664525u + 1013904223u;
            uint16_t a = regs[(r >> 20) & 15];
            uint8_t v = r >> 8;
            if (a == 0x4015) v |= 15;
            if (frame % 3 == 0) Apu_Write(a, v);
        }
        int n = 543 + frame % 9;
        Apu_Render(buf, n, 32728);
        fwrite(buf, 2, n, f);
    }
    return fclose(f) != 0;
}
