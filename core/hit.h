/* h1 - one recorded drum hit, played from flash: 4-bit IMA ADPCM, read between its samples (PLUNK's kits and
 * BONK's SLAM; tools/samples/drums.py writes the tables). It keeps its place in the voice's q[0..2], u[1] and
 * s[0..3]. */
#pragma once
#include "internal.h"
#include "plunk_data.h"

typedef struct HitR {
    uint32_t idx, frac, step;                    /* the next stored sample; how far between two, in 1/65536; the decoder's step */
    int32_t pred;                                /* and its value */
    f32 a, b, c, e;                              /* the last four decoded */
} HitR;

static inline void hit_start(Voice *v, const PlunkZone *z)
{
    v->q[0] = v->q[1] = v->u[1] = 0;
    v->q[2] = z->idx0;
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0.0f;
}

static inline void hit_open(HitR *h, const Voice *v)
{
    h->idx = v->q[0];
    h->pred = (int32_t)v->q[1];
    h->step = v->q[2] > 88u ? 88u : v->q[2];
    h->frac = v->u[1] & 0xFFFFu;
    h->a = v->s[0]; h->b = v->s[1]; h->c = v->s[2]; h->e = v->s[3];
    if (h->pred > 32767 || h->pred < -32768)
        h->pred = 0;
}

static inline void hit_close(const HitR *h, Voice *v)
{
    v->q[0] = h->idx; v->q[1] = (uint32_t)h->pred; v->q[2] = h->step;
    v->u[1] = h->frac;
    v->s[0] = h->a; v->s[1] = h->b; v->s[2] = h->c; v->s[3] = h->e;
}

/* how far it moves on a sample, in 1/65536 of a stored one (six at most) */
static inline uint32_t hit_inc(const PlunkZone *z, f32 ratio, f32 isr)
{
    uint32_t inc = (uint32_t)(ratio * (f32)z->rate * isr * 65536.0f);
    return inc > (6u << 16) ? 6u << 16 : inc;
}

/* the next sample; d: the zone's data */
static inline __attribute__((always_inline)) f32 hit_next(HitR *h, const PlunkZone *z, const uint8_t *d, uint32_t inc)
{
    f32 t;
    h->frac += inc;
    while (h->frac >= 65536u) {                  /* take up the next stored sample */
        h->frac -= 65536u;
        h->a = h->b;
        h->b = h->c;
        h->c = h->e;
        if (h->idx >= z->len && z->loop < z->len) {      /* a ringing hit goes round, the decoder as it was there */
            h->idx = z->loop;
            h->pred = z->lpred;
            h->step = z->lidx > 88u ? 88u : z->lidx;
        }
        if (h->idx < z->len) {
            uint32_t nib = (d[h->idx >> 1] >> ((h->idx & 1u) << 2)) & 15u, sz = plunk_steps[h->step];
            int32_t q = (int32_t)(sz >> 3);
            if (nib & 4u) q += (int32_t)sz;
            if (nib & 2u) q += (int32_t)(sz >> 1);
            if (nib & 1u) q += (int32_t)(sz >> 2);
            h->pred = iclamp(nib & 8u ? h->pred - q : h->pred + q, -32768, 32767);
            h->step = (uint32_t)iclamp((int32_t)h->step + ((nib & 4u) ? (int32_t)((nib & 3u) * 2u + 2u) : -1), 0, 88);
            h->idx++;
            h->e = (f32)h->pred * (1.0f / 32768.0f);
        } else
            h->e = 0.0f;
    }
    t = (f32)h->frac * (1.0f / 65536.0f);
    return h->b + 0.5f * t * (h->c - h->a + t * (2.0f * h->a - 5.0f * h->b + 4.0f * h->c - h->e + t * (3.0f * (h->b - h->c) + h->e - h->a)));
}
