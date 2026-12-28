/* A version 9 snapshot at its shipped offsets, the MOTH voice before the limiter,
 * its envelope in the engine, and the wing impulse isolated from idle drift. */
#include "../core/internal.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void state(void)
{
    uint8_t raw[3345] = {0}, *v9 = raw + 1, meta[H1_META_N];
    uint8_t saved[sizeof(H1State)];
    uint32_t size;
    const void *blob;
    int i;
    memcpy(v9, "H1H1", 4);
    v9[4] = 9;
    v9[5] = 15;
    v9[456] = 16;
    for (i = 0; i < 16; i++) {
        v9[24 + 24*i + 4] = 7;
        v9[408 + 3*i] = 200+i;
        v9[1485 + 36*i + 28] = 70+i;
    }
    v9[461+511] = 61;
    v9[973+511] = v9[3085+15*16] = 143; /* PLUNK algorithm 8 on layer 16 */
    v9[2061+511] = 82;
    v9[2573+511] = 16;
    assert(h1_state_load(v9, 3344) == 0 && h1_instrument() == 15);
    for (i = 0; i < 16; i++) {
        assert(st.ip[i].algo == 7 && st.ink[i][0] == 200+i);
        assert(st.knob[i][7][0] == 70+i);
    }
    assert(st.steps[63][7] == 61 && st.step_part[63][7] == 143);
    assert(st.step_vel[63][7] == 82 && st.step_lay[63][7] == 16 && st.layer[15].part == 143);
    for (i = 0; i < 8; i++) assert(!memcmp(st.knob[16][i], inst_moth.def.knob0, 4));
    h1_control_set(H1_ENC_PRESET, 16);
    h1_control_set(H1_ENC_ALGO, 7);
    h1_control_set(H1_ENC_K1, 84);
    st.layer[15].part = st.step_part[63][7] = PART(16, 7);
    blob = h1_state(&size);
    assert(size == sizeof saved);
    memcpy(saved, blob, size);
    h1_init(44100);
    assert(!h1_state_load(saved, size));
    assert(h1_instrument() == 16 && h1_algorithm() == 7 && st.knob[16][7][0] == 84);
    const uint8_t loop[] = {
        'H','1','L','P', 2,0,2,0, 96,0,0,0,
        0,0,60,1,152,16,92,0, 48,0,60,0,152,16,0,0
    };
    assert(!h1_loop_load(loop, sizeof loop));
    blob = h1_loop_export(&size, meta);
    assert(size == sizeof loop && !memcmp(blob, loop, size));
    assert(meta[5] == 17 && meta[21] == 152 && st.step_part[63][7] == 152);
}

#define SAMPLES 4096
static float dry(int algo, int knob, float value, float *out)
{
    Blk b = {0};
    Voice v = {0};
    int i;
    b.algo = algo;
    b.sr = 44100;
    b.isr = 1 / b.sr;
    for (i = 0; i < 4; i++) b.k[i] = .01f * inst_moth.def.knob0[i];
    if (knob >= 0) b.k[knob] = value;
    v.pitch = 64;
    v.r1 = .75f;
    v.r2 = .33f;
    inst_moth.note(&v, &b);
    for (i = 0; i < SAMPLES; i += CTRL) {
        inst_moth.render(&v, &b, out+i, CTRL);
        v.age += CTRL*b.isr;
    }
    return v.pan;
}

static void audio(void)
{
    float x[SAMPLES], y[SAMPLES];
    int a, k, i;
    for (a = 0; a < 8; a++) {
        double energy = 0;
        dry(a, -1, 0, x);
        for (i = 0; i < SAMPLES; i++) {
            assert(isfinite(x[i]) && fabs(x[i]) <= 1.5);
            energy += x[i]*x[i];
        }
        assert(energy / SAMPLES > .01);
        /* Same note, phase and knobs. Only the algorithm changes. */
        for (int prev = 0; prev < a; prev++) {
            double diff = 0;
            dry(prev, -1, 0, y);
            for (i = 0; i < SAMPLES; i++) diff += fabs(x[i]-y[i]);
            assert(diff / SAMPLES > .02);
        }
        for (k = 0; k < 4; k++) {
            float left = dry(a, k, 0, x), right = dry(a, k, 1, y);
            double diff = 0, low = 0, high = 0;
            for (i = 1; i < SAMPLES; i++) {
                diff += fabs(y[i]-x[i]);
                low += fabs(x[i]-x[i-1]);
                high += fabs(y[i]-y[i-1]);
            }
            assert(diff / SAMPLES > .008);
            if (k == 1) assert(high > low * 1.15);
            if (k == 3) assert(left == 0 && fabs(right) > .3);
        }
    }
    int32_t lr[512], peak = 0;
    for (a = 0; a < 8; a++) {                    /* one note stays under the output's soft clip (half of full scale) */
        h1_init(44100);
        h1_control_set(H1_ENC_PRESET, 16);
        for (i = 0; i < 10; i++) h1_render(lr, 256);
        h1_control_set(H1_ENC_ALGO, a);
        h1_key(7, 1);
        for (i = 0; i < 700; i++) {
            h1_render(lr, 256);
            for (k = 0; k < 512; k++) if (abs(lr[k]) > peak) peak = abs(lr[k]);
        }
        h1_key(7, 0);
        assert(peak > 100000 && peak < 3774873);
    }
    h1_init(44100);
    h1_control_set(H1_ENC_PRESET, 16);
    for (i = 0; i < 10; i++) h1_render(lr, 256);
    h1_key(7, 1);
    for (i = 0; i < 90; i++) h1_render(lr, 256);
    assert(h1_voices_active());
    h1_key(7, 0);
    h1_render(lr, 256);
    assert(h1_voices_active());
    for (i = 0; i < 1600; i++) h1_render(lr, 256);
    assert(h1_silent());
}

static void pose(int strike, int frames)
{
    Vis v = {0};
    int i;
    v.dt = .02f;
    v.k[0] = v.k[1] = v.k[2] = v.k[3] = .5f;
    for (i = 0; i < frames; i++) {
        v.fresh = !i;
        v.notes = strike && i > 0;
        v.t += v.dt;
        g_clear();
        inst_moth.draw(&v);
    }
}

static int changed(int frames)
{
    uint8_t still[FB_W*FB_H];
    int i, different = 0;
    pose(0, frames);
    memcpy(still, g_fb, sizeof still);
    pose(1, frames);
    for (i = 0; i < (int)sizeof still; i++)
        if (absf((f32)still[i] - g_fb[i]) > 25) different++;
    return different;
}

int main(void)
{
    h1_init(44100);
    state();
    audio();
    Vis scene = {0};
    uint8_t still[FB_W * FB_H];
    scene.fresh = 1;
    g_clear();
    inst_moth.draw(&scene);
    memcpy(still, g_fb, sizeof still);
    for (int k = 0; k < 4; k++) {
        scene.k[k] = 1;
        g_clear();
        inst_moth.draw(&scene);
        assert(memcmp(still, g_fb, sizeof still) != 0);
        scene.k[k] = 0;
    }
    for (int a = 1; a < 8; a++) {
        scene.algo = a;
        g_clear();
        inst_moth.draw(&scene);
        assert(memcmp(still, g_fb, sizeof still) != 0);
    }
    assert(changed(4) > 400);
    assert(changed(100) < 10);
    puts("moth: state migration, export, controls, release and wing response passed");
    return 0;
}
