/*
 * apu_fast.c -- the NES sound chip for the 3DS build.
 *
 * Same chip as ff1-recomp's src/apu.c (MIT, dr-pepper-408), which steps it one
 * CPU cycle at a time.  That costs a large part of the 3DS's processor, so this
 * version jumps from one change of the output to the next instead.  The samples
 * are the same (see host/test_host.c).
 */
#include <string.h>
#include "apu.h"

#define CPU_HZ 1789773

static const uint8_t length_table[32] = {
    10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14,
    12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30,
};
static const uint8_t duty_table[4][8] = {
    { 0, 1, 0, 0, 0, 0, 0, 0 }, { 0, 1, 1, 0, 0, 0, 0, 0 },
    { 0, 1, 1, 1, 1, 0, 0, 0 }, { 1, 0, 0, 1, 1, 1, 1, 1 },
};
static const uint16_t noise_periods[16] = {
    4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068,
};

typedef struct { int start, divider, decay, loop, constant, volume; } Envelope;
typedef struct {
    int enabled, duty, seq;
    Envelope env;
    int sweep_on, sweep_period, sweep_neg, sweep_shift, sweep_reload, sweep_div;
    int period, timer, length;
    int ones_complement;
} Pulse;
typedef struct {
    int enabled, control, linear_reload, linear, reload_flag;
    int period, timer, seq, length;
} Triangle;
typedef struct {
    int enabled;
    Envelope env;
    int mode, period, timer;
    uint16_t lfsr;
    int length;
} Noise;

static Pulse pulse[2];
static Triangle tri;
static Noise noise;
static int five_step, frame_cycle;
static int cycle_rest;                  /* cycles left over, in 1/sample_rate */
static float hp1_prev_in, hp1_prev_out, hp2_prev_in, hp2_prev_out;
static float pulse_mix[31], tnd_mix[16][16];

static void mix_tables(void) {
    for (int i = 1; i < 31; i++) pulse_mix[i] = (float)(95.88 / (8128.0 / i + 100.0));
    for (int t = 0; t < 16; t++)
        for (int n = 0; n < 16; n++) {
            double in = t / 8227.0 + n / 12241.0;
            tnd_mix[t][n] = in > 0 ? (float)(159.79 / (1.0 / in + 100.0)) : 0.0f;
        }
}

void Apu_Reset(void) {
    memset(pulse, 0, sizeof(pulse));
    memset(&tri, 0, sizeof(tri));
    memset(&noise, 0, sizeof(noise));
    mix_tables();
    pulse[0].ones_complement = 1;
    noise.lfsr = 1;
    five_step = 0;
    frame_cycle = 0;
    cycle_rest = 0;
    hp1_prev_in = tnd_mix[15][0];          /* the idle triangle rests at 15: no pop */
    hp1_prev_out = hp2_prev_in = hp2_prev_out = 0;
}

static void env_clock(Envelope* e) {
    if (e->start) { e->start = 0; e->decay = 15; e->divider = e->volume; }
    else if (e->divider) e->divider--;
    else {
        e->divider = e->volume;
        if (e->decay) e->decay--;
        else if (e->loop) e->decay = 15;
    }
}

static int env_output(const Envelope* e) { return e->constant ? e->volume : e->decay; }

static int sweep_target(const Pulse* p) {
    int change = p->period >> p->sweep_shift;
    return p->sweep_neg ? p->period - change - p->ones_complement : p->period + change;
}

static int pulse_muted(const Pulse* p) { return p->period < 8 || sweep_target(p) > 0x7FF; }

static void sweep_clock(Pulse* p) {
    if (p->sweep_div == 0 && p->sweep_on && p->sweep_shift && !pulse_muted(p)) {
        int t = sweep_target(p);
        p->period = t < 0 ? 0 : t;
    }
    if (p->sweep_div == 0 || p->sweep_reload) { p->sweep_div = p->sweep_period; p->sweep_reload = 0; }
    else p->sweep_div--;
}

static void quarter_frame(void) {
    env_clock(&pulse[0].env);
    env_clock(&pulse[1].env);
    env_clock(&noise.env);
    if (tri.reload_flag) tri.linear = tri.linear_reload;
    else if (tri.linear) tri.linear--;
    if (!tri.control) tri.reload_flag = 0;
}

static void half_frame(void) {
    for (int i = 0; i < 2; i++) {
        if (pulse[i].length && !pulse[i].env.loop) pulse[i].length--;
        sweep_clock(&pulse[i]);
    }
    if (tri.length && !tri.control) tri.length--;
    if (noise.length && !noise.env.loop) noise.length--;
}

void Apu_Write(uint16_t addr, uint8_t v) {
    if (addr >= 0x4000 && addr <= 0x4007) {
        Pulse* p = &pulse[(addr - 0x4000) >> 2];
        switch (addr & 3) {
        case 0:
            p->duty = v >> 6;
            p->env.loop = (v >> 5) & 1;
            p->env.constant = (v >> 4) & 1;
            p->env.volume = v & 0x0F;
            break;
        case 1:
            p->sweep_on = v >> 7;
            p->sweep_period = (v >> 4) & 7;
            p->sweep_neg = (v >> 3) & 1;
            p->sweep_shift = v & 7;
            p->sweep_reload = 1;
            break;
        case 2:
            p->period = (p->period & 0x700) | v;
            break;
        case 3:
            p->period = (p->period & 0xFF) | ((v & 7) << 8);
            if (p->enabled) p->length = length_table[v >> 3];
            p->seq = 0;
            p->env.start = 1;
            break;
        }
        return;
    }
    switch (addr) {
    case 0x4008: tri.control = v >> 7; tri.linear_reload = v & 0x7F; break;
    case 0x400A: tri.period = (tri.period & 0x700) | v; break;
    case 0x400B:
        tri.period = (tri.period & 0xFF) | ((v & 7) << 8);
        if (tri.enabled) tri.length = length_table[v >> 3];
        tri.reload_flag = 1;
        break;
    case 0x400C:
        noise.env.loop = (v >> 5) & 1;
        noise.env.constant = (v >> 4) & 1;
        noise.env.volume = v & 0x0F;
        break;
    case 0x400E: noise.mode = v >> 7; noise.period = noise_periods[v & 0x0F]; break;
    case 0x400F:
        if (noise.enabled) noise.length = length_table[v >> 3];
        noise.env.start = 1;
        break;
    case 0x4015:
        pulse[0].enabled = v & 1;
        pulse[1].enabled = (v >> 1) & 1;
        tri.enabled = (v >> 2) & 1;
        noise.enabled = (v >> 3) & 1;
        if (!pulse[0].enabled) pulse[0].length = 0;
        if (!pulse[1].enabled) pulse[1].length = 0;
        if (!tri.enabled) tri.length = 0;
        if (!noise.enabled) noise.length = 0;
        break;
    case 0x4017:
        five_step = v >> 7;
        frame_cycle = 0;
        if (five_step) { quarter_frame(); half_frame(); }
        break;
    }
}

/* The mixer's output for the channels as they stand. */
static float level(void) {
    int p = 0;
    for (int i = 0; i < 2; i++) {
        const Pulse* q = &pulse[i];
        if (q->length && duty_table[q->duty][q->seq] && !pulse_muted(q)) p += env_output(&q->env);
    }
    int t = tri.seq < 16 ? 15 - tri.seq : tri.seq - 16;
    int n = (noise.length && !(noise.lfsr & 1)) ? env_output(&noise.env) : 0;
    return pulse_mix[p] + tnd_mix[t][n];
}

/* Cycles until the next one in which anything can change (at least 1). */
static int next_event(void) {
    int fc = frame_cycle;
    int edge = fc < 7457 ? 7457 : fc < 14913 ? 14913 : fc < 22371 ? 22371 : five_step ? 37281 : 29829;
    int k = edge - fc;
    int odd = (fc & 1) ? 2 : 1;            /* pulse timers count on odd cycles */
    for (int i = 0; i < 2; i++)
        if (odd + 2 * pulse[i].timer < k) k = odd + 2 * pulse[i].timer;
    if (tri.timer + 1 < k) k = tri.timer + 1;
    if (noise.timer + 1 < k) k = noise.timer + 1;
    return k < 1 ? 1 : k;
}

/* `k` cycles in which nothing but the timers moves. */
static void skip(int k) {
    int odds = ((frame_cycle + k + 1) >> 1) - ((frame_cycle + 1) >> 1);
    frame_cycle += k;
    pulse[0].timer -= odds;
    pulse[1].timer -= odds;
    tri.timer -= k;
    noise.timer -= k;
}

/* One CPU cycle, as src/apu.c's step(). */
static void step(void) {
    frame_cycle++;
    if (frame_cycle == 7457 || frame_cycle == 22371) quarter_frame();
    else if (frame_cycle == 14913) { quarter_frame(); half_frame(); }
    else if (frame_cycle >= (five_step ? 37281 : 29829)) {
        quarter_frame(); half_frame();
        frame_cycle = 0;
    }
    if (frame_cycle & 1)
        for (int i = 0; i < 2; i++) {
            Pulse* p = &pulse[i];
            if (p->timer) p->timer--;
            else { p->timer = p->period; p->seq = (p->seq + 1) & 7; }
        }
    if (tri.timer) tri.timer--;
    else {
        tri.timer = tri.period;
        if (tri.length && tri.linear) tri.seq = (tri.seq + 1) & 31;
    }
    if (noise.timer) noise.timer--;
    else {
        noise.timer = noise.period;
        int bit = (noise.lfsr ^ (noise.lfsr >> (noise.mode ? 6 : 1))) & 1;
        noise.lfsr = (uint16_t)((noise.lfsr >> 1) | (bit << 14));
    }
}

void Apu_Render(int16_t* out, int count, int sample_rate) {
    const float a1 = (float)(1.0 / (1.0 + 2 * 3.14159265 * 90.0 / sample_rate));
    const float a2 = (float)(1.0 / (1.0 + 2 * 3.14159265 * 440.0 / sample_rate));
    float lv = level();                    /* (registers may have been written) */
    int ev = next_event();
    for (int i = 0; i < count; i++) {
        cycle_rest += CPU_HZ;
        int n = cycle_rest / sample_rate;
        cycle_rest -= n * sample_rate;
        float sum = 0;
        for (int left = n; left > 0;) {
            if (ev > left) { skip(left); ev -= left; sum += lv * left; break; }
            if (ev > 1) { skip(ev - 1); sum += lv * (ev - 1); left -= ev - 1; }
            step();
            lv = level();
            ev = next_event();
            sum += lv;
            left--;
        }
        float x = n ? sum / n : 0;
        float y1 = a1 * (hp1_prev_out + x - hp1_prev_in);
        hp1_prev_in = x; hp1_prev_out = y1;
        float y2 = a2 * (hp2_prev_out + y1 - hp2_prev_in);
        hp2_prev_in = y1; hp2_prev_out = y2;
        float s = y2 * 40000.0f;
        out[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
    }
}
