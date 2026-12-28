/* MOTH: a folded sine, a detuned companion and one floating partial. */
#include "internal.h"
#include "dsp.h"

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

/* The whole screen is the moth, seen from above. A wing is a fan of cells between veins, crossed by
 * bands, so a place on it is (along the rim, out from the root), and each knob owns one thing:
 *   MORPH    folds the bands and scallops the rim, by the fold the sound is making
 *   BRIGHT   lights the bands one after another from the body out, and opens the eyespots
 *   FLUTTER  the wingbeat: how fast, how deep, and the after-images behind it
 *   WIDTH    swings the wings from folded back over the body to spread across the screen
 * The twelve cells of a side are the twelve notes, C by the tail up to B at the wingtip. */
enum { SILK, COCOON, LUNA, GLASS, EMBER, HALO, DUST, DUSK };
#define SUB 3                    /* rim points a cell */
#define FORE 7                   /* cells in the forewing, then the hindwing */
#define HIND 5
#define RIM (FORE*SUB+1)

/* A species: how far each vein reaches (forewing from the wingtip down, then the hindwing), the bands
 * it wears, its eyespots' size on each wing, and how deep MORPH cuts its rim. */
static const struct { uint8_t reach[FORE+1+HIND+1], bands, eye[2], cut; } moths[] = {
    {{122,131,124,113,103, 95, 86, 72,   78, 90, 95, 93, 84, 62}, 7, { 5, 4},  7},   /* SILK */
    {{104,116,114,106, 98, 90, 80, 66,   70, 80, 84, 82, 74, 56}, 5, { 4, 0},  9},   /* COCOON */
    {{128,134,118,101, 92, 88, 82, 70,   76, 85, 88, 92, 98, 70}, 4, { 6, 5},  7},   /* LUNA */
    {{126,133,121,106, 94, 84, 74, 60,   62, 72, 76, 74, 66, 50}, 1, { 0, 0}, 10},   /* GLASS */
    {{124,133,108,117, 92,101, 78, 72,   72, 93, 78, 96, 76, 62}, 5, { 4, 4}, 22},   /* EMBER */
    {{118,130,128,120,110,100, 90, 74,   80, 94,100, 98, 88, 64}, 4, {10,11}, 12},   /* HALO */
    {{120,130,123,112,102, 94, 84, 70,   76, 88, 92, 90, 80, 60}, 7, { 0, 5},  9},   /* DUST */
    {{128,132,119,107, 98, 91, 82, 68,   70, 82, 87, 84, 75, 56}, 4, { 6, 0}, 15},   /* DUSK */
};

typedef struct Wing {
    f32 rim[RIM][2];             /* from the root, before the beat */
    int cells;
    f32 bow;                     /* how far the leading edge bulges */
} Wing;
static f32 span, bank;           /* this frame's beat (across) and roll */
static f32 tall;                 /* the stretch down the screen that makes this moth fill it (fit) */

static void wing_at(const Wing *w, int side, int i, f32 u, f32 *xy)
{
    f32 x = u*w->rim[i][0]*span;
    xy[0] = side*x;
    xy[1] = tall*(u*w->rim[i][1] - w->bow*4*u*(1-u)*(1-(f32)i/(w->cells*SUB))) + side*bank*x;
}

/* The rim through the vein tips (Catmull-Rom), from angle a0 to a1 in turns, cut in at each vein by `cut`. */
static SMALL void wing_make(Wing *w, const uint8_t *reach, int cells, f32 a0, f32 a1, f32 bow, f32 cut)
{
    int i;
    w->cells = cells;
    w->bow = bow;
    for (i = 0; i <= cells*SUB; i++) {
        int c = imin(i/SUB, cells-1);
        f32 f = (f32)(i-c*SUB)/SUB, a = lerpf(a0, a1, (f32)i/(cells*SUB));
        f32 p0 = reach[imax(c-1,0)], p1 = reach[c], p2 = reach[c+1], p3 = reach[imin(c+2,cells)];
        f32 r = p1 + .5f*f*(p2-p0 + f*(2*p0-5*p1+4*p2-p3 + f*(3*(p1-p2)+p3-p0)));
        r *= 1 - cut*absf(1-2*f);
        w->rim[i][0] = r*cos_turns(a);
        w->rim[i][1] = r*sin_turns(a);
    }
}

/* Sets `tall` so that whatever shape the knobs and the species make runs from 14 to 226. Returns the root's row.
 * Everything down the screen is in units of `tall`: the antennae reach up 36, the body down 50. */
static SMALL f32 fit(const Wing *wing, int algo)
{
    f32 top = algo == COCOON ? -42 : -36, end = algo == COCOON ? 71 : 50;
    int i, w;
    for (w = 0; w < 2; w++)
        for (i = 0; i <= wing[w].cells*SUB; i++) {
            top = minf(top, wing[w].rim[i][1]);
            end = maxf(end, wing[w].rim[i][1] + (algo == LUNA && !w ? 22 : 0));
        }
    tall = 212/(end-top);
    return 14 - top*tall;
}

/* One cell, from the root to the rim. */
static SMALL void cell(const Wing *w, int side, int c, f32 a)
{
    f32 xy[2*(SUB+3)] = {0};
    int i;
    wing_at(w, side, c*SUB, .5f, xy+2);            /* two pieces: a bowed cell is not convex in one */
    wing_at(w, side, (c+1)*SUB, .5f, xy+4);
    g_fill(xy, 3, a);
    wing_at(w, side, (c+1)*SUB, .48f, xy);
    wing_at(w, side, c*SUB, .48f, xy+2);
    for (i = 0; i <= SUB; i++) wing_at(w, side, c*SUB+i, 1, xy+4+2*i);
    g_fill(xy, SUB+3, a);
}

/* The line across a wing at u. fold > 0 bends it as the oscillator's folded sine bends (moth_render). */
static SMALL void band(const Wing *w, int side, f32 u, f32 fold, f32 ratio, f32 ph, f32 width, f32 a, int dots)
{
    f32 p[2] = {0}, q[2];
    int i;
    for (i = 0; i <= w->cells*SUB; i++) {
        f32 x = ph + i*(.25f/SUB);
        f32 d = fold > 0 ? fold*sin_turns(x + 2.4f*fold*sin_turns(x*ratio)) : 0;
        wing_at(w, side, i, u + d, q);
        if (dots) g_disc(q[0], q[1], .5f+width*.5f, a);
        else if (i) g_line(p[0], p[1], q[0], q[1], width, a);
        p[0] = q[0]; p[1] = q[1];
    }
}

static SMALL void eyespot(int algo, f32 x, f32 y, f32 r, f32 light, f32 pulse)
{
    f32 rx = r*minf(1, .25f+.75f*span);            /* foreshortened with the wing */
    g_mode(G_PAINT);
    g_ellipse(x, y, rx+3, r+3, 0, 0);
    g_mode(G_MAX);
    if (algo == HALO) {
        g_ellipse(x, y, rx+2, r+2, 1.6f, light);
        g_ellipse(x, y, rx*.68f, r*.68f, 1.1f, light*.7f);
        g_ellipse(x, y, (rx+5)*(1+.5f*pulse), (r+5)*(1+.5f*pulse), .9f, light*.6f);
        g_disc(x, y, r*(.18f+.2f*pulse), 1);
    } else if (algo == LUNA) {
        g_ellipse(x, y, rx, r, 0, light);
        g_mode(G_PAINT);
        g_ellipse(x+rx*.35f, y-r*.25f, rx*.8f, r*.8f, 0, 0);
        g_mode(G_MAX);
    } else {
        g_ellipse(x, y, rx, r, 1.5f, light);
        g_disc(x, y, r*(.35f+.25f*pulse), light);
    }
}

static SMALL void body(f32 light, f32 lift, f32 t)
{
    f32 k = tall;
    int i, j, s;
    g_mode(G_PAINT);
    g_beam(0, -13*k, 0, 50*k, 24, 9, 0, 0, 0);
    g_mode(G_MAX);
    for (i = 0; i < 8; i++)                        /* the abdomen, a ring at a time */
        g_ellipse(0, (13+4.8f*i)*k, 7-.62f*i, 1.9f*k, 0, .9f-.055f*i);
    g_ellipse(0, 0, 8.5f, 10*k, 0, .95f);
    g_mode(G_PAINT);                               /* its collar, and the parting of the fur */
    g_ellipse(0, -8*k, 8, 2*k, 1.5f, 0);
    for (s = -1; s <= 1; s += 2) g_line(2.2f*s, -1*k, 4*s, 7*k, 1.3f, 0);
    g_mode(G_MAX);
    for (s = -1; s <= 1; s += 2) {
        f32 x = 2.f*s, y = -14*k, sway = 1.5f*sin_turns(t*.23f+.2f*s) + 5*lift;
        for (i = 1; i <= 9; i++) {                 /* a feathered antenna */
            f32 u = i/9.f, nx = s*(2+38*u-9*u*u), ny = (-14-30*u+9*u*u)*k - sway*u;
            f32 h = 9*sin_turns(.06f+.42f*u);
            g_line(x, y, nx, ny, 1.6f, light);
            for (j = -1; j <= 1; j += 2)
                g_line(nx, ny, nx+s*h*(j > 0 ? .95f : -.1f), ny-h*(j > 0 ? .05f : .95f), .9f, light*.62f);
            x = nx; y = ny;
        }
    }
    g_ellipse(0, -12.5f*k, 5.6f, 3*k, 0, 1);
}

/* The night behind it: a moon that BRIGHT lights, stars, and a note's ripple gone on past the wings. The moon
 * and the stars stand still, so they cost the panel nothing. */
static SMALL void night(f32 bright, f32 ripple)
{
    static const uint8_t star[][2] = {{14,40},{31,14},{66,9},{9,96},{20,158},{11,205},{44,226},{82,233},
                                      {158,7},{205,18},{229,52},{233,118},{221,170},{230,214},{190,231},{150,234}};
    int i;
    g_disc(120, 120, 98, .11f+.1f*bright);
    g_ring(120, 120, 104, 1, .12f+.14f*bright);
    for (i = 0; i < 16; i++) g_disc(star[i][0], star[i][1], i%3 ? .8f : 1.4f, .3f+.1f*(i%4));
    if (ripple > .8f && ripple < 1.7f)
        g_ring(120, 120, 98*ripple, 1.4f, .5f*(1.7f-ripple));
}

static SMALL void moth_draw(const Vis *v)
{
    static f32 phase, lift, velocity, travel, speed, tilt, aim, ripple, drift;
    static uint32_t notes;
    int a = v->algo & 7, i, j, s, w;
    f32 t = v->t, morph = v->k[0], bright = v->k[1], flutter = v->k[2], width = v->k[3], env = 0;
    f32 lit[12] = {0};
    Wing wing[2];                                  /* the hindwing, then the forewing over it */
    if (v->fresh) {
        notes = v->notes;
        phase = lift = velocity = travel = speed = tilt = aim = drift = 0;
        ripple = 9;
    }
    for (i = 0; i < NVOICE; i++)
        if (v->v[i].on) {
            int pc = v->v[i].note % 12;
            env = maxf(env, v->v[i].env);
            lit[pc] = maxf(lit[pc], v->v[i].env);
        }
    if (notes != v->notes) {
        notes = v->notes;
        velocity = 11;
        ripple = 0;
        aim = clampf((v->last_pitch-60)/24, -1, 1);
    }
    spring_z(&lift, &velocity, 0, 13, .4f, v->dt);
    spring(&travel, &speed, env, 7, v->dt);
    tilt += (aim*travel-tilt)*minf(1, 6*v->dt);
    phase = fractf(phase + v->dt*(.25f+2.6f*flutter));
    drift = fractf(drift + v->dt*.22f*travel);
    ripple = minf(9, ripple + v->dt*2.2f);

    f32 pulse = sat(travel*.5f+absf(lift)), depth = .02f+.36f*flutter;
    f32 open = a == COCOON ? width*(.3f+.7f*travel) : width;
    f32 full = (.62f+.36f*open)*(1-.1f*absf(lift))*(a == COCOON ? .6f+.4f*travel : 1);
    f32 cut = .015f+.01f*moths[a].cut*morph;
    int bands = moths[a].bands;
    bank = .035f*sin_turns(t*.09f) + .1f*tilt;
    wing_make(&wing[0], moths[a].reach+FORE+1, HIND, lerpf(.135f,.012f,open), lerpf(.236f,.215f,open), 0, cut);
    wing_make(&wing[1], moths[a].reach, FORE, lerpf(.075f,-.105f,open), lerpf(.215f,.035f,open), 9, cut);
    night(bright, ripple);
    g_origin(120, fit(wing, a) - 5*lift + 2*sin_turns(t*.13f));

    /* where the wings just were */
    if (flutter > .03f)
        for (i = 2; i; i--) {
            span = full*(1-depth*(.5f-.5f*cos_turns(phase-.13f*i)));
            for (s = -1; s <= 1; s += 2)
                for (w = 0; w < 2; w++)
                    band(&wing[w], s, 1, 0, 1, 0, 1, minf(1, flutter*1.6f)*(.5f-.16f*i), 0);
        }
    span = full*(1-depth*(.5f-.5f*cos_turns(phase)));

    for (w = 0; w < 2; w++)
        for (s = -1; s <= 1; s += 2) {
            const Wing *g = &wing[w];
            f32 p[2], q[2], r;
            g_mode(G_PAINT);
            for (i = 0; i < g->cells; i++) {       /* the notes; painted, so what is behind the wing is gone */
                f32 e = lit[w ? 11-i : HIND-1-i];
                f32 base = a == GLASS ? 0 : a == DUSK ? .2f+.4f*bright : .05f+.07f*bright;
                if (base+e > .01f) cell(g, s, i, base + e*(.62f-.5f*base));   /* GLASS: the moon shows through */
            }
            g_mode(G_MAX);
            for (i = 0; i <= g->cells; i++) {      /* the veins, the leading edge the strongest */
                f32 ink = i ? .2f+.25f*bright+(a == GLASS ? .3f : 0) : .85f;
                wing_at(g, s, i*SUB, .5f, p);
                g_line(0, 0, p[0], p[1], i ? 1 : 2.4f, ink);
                wing_at(g, s, i*SUB, 1, q);
                g_line(p[0], p[1], q[0], q[1], i ? 1 : 2.2f, ink);
            }
            for (j = 1; j <= bands; j++) {
                f32 u = .22f+.7f*j/(bands+.4f), on = smooth01(bright*(bands+1)-j+.5f);
                f32 wave = sat(1-absf(u-ripple)*5);
                band(g, s, u, .004f+.075f*morph, tones[a].fold, drift+j*.07f, 1+on*.7f+wave,
                     .13f+.62f*on+.3f*wave, a == DUST);
            }
            band(g, s, 1, 0, 1, 0, 1.8f+sat(1-absf(1-ripple)*4), .6f+.4f*bright, 0);
            r = moths[a].eye[!w];
            if (r > 0) {
                wing_at(g, s, w ? 9 : 10, .64f, p);
                eyespot(a, p[0], p[1], 1.3f*r*(.55f+.75f*bright+.25f*pulse), .55f+.45f*bright, pulse);
            }
            if (a == LUNA && !w) {                 /* its tails, trailing the bank */
                f32 sway = 5*sin_turns(t*.17f+s*.1f)-60*bank;
                wing_at(g, s, 4*SUB, .93f, p);
                for (i = 1; i <= 7; i++) {
                    f32 u = i/7.f, n = 6+7*(2*u-1)*(2*u-1);
                    q[0] = p[0]+s*(9*u*u-3*u)+sway*u*u; q[1] = p[1]+2.7f*tall;
                    g_line(p[0], p[1], q[0], q[1], n, .45f+.3f*bright);
                    p[0] = q[0]; p[1] = q[1];
                }
            }
            if (a == EMBER || a == DUST)           /* what comes off the rim: sparks rise, scales fall */
                for (i = 0; i < 7; i++) {
                    f32 u = fractf(t*(a == EMBER ? .5f : .22f)+i*.618f+w*.3f+s*.17f);
                    wing_at(g, s, (i*5+3)%(g->cells*SUB), 1, p);
                    g_disc(p[0]+6*sin_turns(u+i*.3f), p[1]+(a == EMBER ? -34 : 40)*u,
                           1.7f-1.1f*u, (1-u)*(.35f+.65f*pulse));
                }
        }
    body(.6f+.4f*bright, lift, t);
    if (a == COCOON)                               /* the silk it comes out of, wound both ways */
        for (i = 0; i < 22; i++) {                 /* each thread ends on the pod's outline */
            f32 h = (i/2-5)/6.f, x = (40+34*width)*sqrtfx(1-h*h)*(1+.6f*travel), sag = i&1 ? 8 : -5;
            f32 px = -x, py = (12+58*h)*tall;
            for (j = -2; j <= 3; j++) {
                f32 u = j/3.f, nx = x*u, ny = (12+58*h)*tall+sag*(1-u*u);
                g_line(px, py, nx, ny, 1.2f, (1-.85f*travel)*(.3f+.5f*bright));
                px = nx; py = ny;
            }
        }
    g_origin(0, 0);
}

const InstDef inst_moth = {
    "MOTH", {207,190,255},
    {"MORPH","BRIGHT","FLUTTER","WIDTH"},
    {"SILK","COCOON","LUNA","GLASS","EMBER","HALO","DUST","DUSK"},
    {{44,58,24,68}, 0, {26,48,82,46}, {0,38,0,0}, {0,3,14,55}, {0,3,1,60}, {0,0,0}},
    .59f, moth_block, moth_note, moth_render, 0, moth_draw
};
