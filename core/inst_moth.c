/* MOTH: a folded sine, a detuned companion and one floating partial. */
#include "internal.h"
#include "dsp.h"

const uint8_t moth_knobs[NALGO][4] = {
    {44, 58, 24, 68}, {27, 38, 13, 51}, {62, 73, 38, 80}, {35, 82, 16, 43},
    {72, 48, 52, 70}, {53, 65, 29, 86}, {30, 71, 64, 54}, {68, 34, 20, 92},
    {44, 58, 24, 68}
};

/* Companion interval, upper partial, fold ratio and how much the upper partial fades after attack. */
static const struct { f32 companion, upper, fold, decay; } tones[] = {
    {1, 3, 2, .15f}, {.5f, 2, 1, .2f}, {1.5f, 4, 3, .3f}, {2, 5.02f, 2, .85f},
    {1, 3, 4, .45f}, {1.5f, 6, 1, .15f}, {2, 7, 3, .7f}, {.5f, 1.5f, 2, .4f}
};

static void moth_block(const Blk *b) { (void)b; } /* all changing state belongs to the voice */

static void moth_note(Voice *v, const Blk *b)
{
    (void)b;
    v->ph[0] = 0;
    v->ph[1] = v->r1 * .25f;
    v->ph[2] = v->ph[3] = v->r2;
}

static void moth_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int i, a = b->algo;
    f32 morph = b->k[0], bright = b->k[1], flutter = b->k[2], width = b->k[3];
    f32 rate = 1.7f + 4.8f * flutter;
    f32 wave = tsin(v->ph[3]);
    f32 step = minf(.43f, mtof(v->pitch + b->bend) * b->isr * (1 + .0035f * flutter * wave));
    f32 companion = tones[a].companion * (1 + width * .004f);
    f32 p = v->ph[0], q = v->ph[1], r = v->ph[2];
    f32 fold = (.018f + .17f * morph) * (.2f + bright) * sat(1 - step * (2 + tones[a].fold) * 2);
    f32 air = (.05f + .42f * bright * bright) * sat((.5f - step * tones[a].upper) * 12)
              * (1 - tones[a].decay * (1 - exp2fx(-v->age * 3)));
    f32 mix = (.17f + .23f * morph) * sat((.5f - step * companion) * 12);
    f32 gain = 1 - .085f * flutter * (1 - wave);
    v->pan = (2 * v->r1 - 1) * width * .78f;
    for (i = 0; i < n; i++) {
        out[i] = gain * (.62f * tsin(p + fold * tsin(p * tones[a].fold))
                         + mix * tsin(q) + air * tsin(r));
        p += step; if (p >= 1) p -= 1;
        q += step * companion; if (q >= 1) q -= 1;
        r += step * tones[a].upper; r -= (int)r;
    }
    v->ph[0] = p; v->ph[1] = q; v->ph[2] = r;
    v->ph[3] = fractf(v->ph[3] + rate * (f32)n * b->isr);
}

/* Wing coordinates relative to the thorax. Shearing by the distance from the hinge keeps
 * veins, markings and both wing roots attached through the whole stroke. */
static const int8_t upper[][2] = {{2,-2},{49,-35},{85,-41},{77,-18},{62,4},{43,12},{3,6}};
static const int8_t lower[][2] = {{3,6},{47,20},{55,38},{44,46},{18,35}};
static const int8_t eye[][2] = {{64,-30},{67,-27},{64,-24},{61,-27}};
static const int8_t spot[][2] = {{45,34},{48,37},{45,40},{42,37}};
static const int8_t chevron[][2] = {{56,-9},{59,-12},{62,-9}};
static const int8_t vein[][2] = {{19,-2},{32,-10},{47,-16},{61,-19}};
static const int8_t vein2[][2] = {{18,3},{34,-3},{49,-6}};
static const int8_t vein3[][2] = {{13,14},{27,24},{40,32}};

static SMALL void stroke(const int8_t points[][2], int n, int closed, f32 sx, f32 y, f32 tilt, f32 w, f32 ink)
{
    f32 xy[14];
    int i;
    for (i = 0; i < n; i++) {
        xy[2*i] = 120 + sx * points[i][0];
        xy[2*i+1] = y + points[i][1] + tilt * points[i][0];
    }
    g_poly(xy, n, closed, w, ink);
}

static SMALL void moth_draw(const Vis *v)
{
    static f32 lift, velocity, phase;
    static uint32_t notes;
    f32 env = 0, y, beat, vein_ink;
    int i, side;
    if (v->fresh) {
        notes = v->notes;
        lift = velocity = phase = 0;
    }
    for (i = 0; i < NVOICE; i++)
        if (v->v[i].on) env = maxf(env, v->v[i].env);
    if (v->notes != notes) {
        velocity = 24;
        notes = v->notes;
    }
    spring_z(&lift, &velocity, 0, 13, .32f, v->dt);
    phase = fractf(phase + v->dt * (.35f + v->k[2] * 2.8f));
    beat = lift + (.045f + env * .44f) * sin_turns(phase);
    y = 132 + 1.3f * sin_turns(v->t * .16f) - 2 * env;
    vein_ink = .21f + .66f * v->k[1];
    for (i = 0; i < 13; i++) {
        f32 t = fractf(i * .38197f - v->t * (.009f + (i % 3) * .002f));
        f32 x = 14 + (i * 73 % 211) + 3 * sin_turns(t + i * .23f);
        g_disc(x, 49 + 158 * t, .65f, .54f * sat(t * (1-t) * 12));
    }
    for (side = -1; side <= 1; side += 2) {
        f32 sx = side * (.86f + .28f * v->k[3] - .10f * beat);
        f32 tilt = .10f * side + .20f * (.5f - v->k[0]) - .34f * beat;
        f32 hind = tilt * .55f;
        stroke(upper, 7, 1, sx * .98f, y, tilt - .048f, 1, .23f);
        stroke(lower, 5, 1, sx * 1.05f, y, hind - .038f, 1, .20f);
        stroke(upper, 7, 1, sx, y, tilt, 1.05f, .96f);
        stroke(lower, 5, 1, sx, y, hind, 1, .92f);
        stroke(eye, 4, 1, sx, y, tilt, .75f, .85f);
        stroke(spot, 4, 1, sx, y, hind, .75f, .8f);
        stroke(chevron, 3, 0, sx, y, tilt, .7f, .8f);
        stroke(chevron, 3, 0, sx, y+2, tilt, .7f, .8f);
        stroke(vein, 4, 0, sx, y, tilt, .75f, vein_ink);
        stroke(vein2, 3, 0, sx, y, tilt, .72f, vein_ink);
        stroke(vein3, 3, 0, sx, y, hind, .72f, vein_ink);
        const f32 antenna[] = {120+side, y-7, 120+side*5, y-21, 120+side*12, y-33, 120+side*18, y-37};
        g_poly(antenna, 4, 0, .85f, .9f);
    }
    const f32 body[] = {120,y-9, 123,y-5, 123,y+9, 122,y+16, 120,y+22,
                        118,y+16, 117,y+9, 117,y-5};
    g_poly(body, 8, 1, 1, 1);
    for (i = -4; i <= 14; i += 4) {
        f32 w = i > 9 ? 2 : 3;
        g_line(120-w,y+i,120+w,y+i,.65f,.7f);
    }
}

const InstDef inst_moth = {
    "MOTH", {207,190,255},
    {"MORPH","BRIGHT","FLUTTER","WIDTH"},
    {"SILK","COCOON","LUNA","GLASS","EMBER","HALO","DUST","DUSK"},
    {{44,58,24,68}, 0, {26,48,82,46}, {0,38,0,0}, {0,3,14,55}, {0,3,1,60}, {0,0,0}},
    .59f, moth_block, moth_note, moth_render, 0, moth_draw
};
