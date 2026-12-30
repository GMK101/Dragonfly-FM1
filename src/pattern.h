/* A pure function of the panel and bar. Caller validates the control ranges. */
#pragma once
#include <stdint.h>
#include "grooves.h"

/* Zero means automatic. Toggle values 1/2 force off/on. A pitch is a
   semitone index plus one. A lock of 1 explicitly clears the offset. */
typedef struct { int on, pitch, chance, ratchet, accent, lock; } FluxEdit;
typedef struct {
    int root, scale, style, seed;
    int density, evolve, swing, bpm;
    int cutoff, resonance, decay, drive;
    int drift, gate, length, direction, rate, octave, sound, groove;
    FluxEdit edit[16];
} FluxParams;
typedef struct { int on, note, accent, slide, gate, chance, ratchet, lock; } FluxStep;

static inline FluxParams flux_defaults(void) {
    FluxParams p = {5, 0, 0, 307, 8, 0, 16, 132, 45, 50, 52, 38,
                    1, 60, 16, 0, 1, 2, 0, 0, {{0}}};
    return p;
}

static const uint8_t flux_scale[7][12] = {
    {0,2,3,5,7,8,10}, {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10},
    {0,3,5,7,10}, {0,2,3,5,7,8,11}, {0,2,4,5,7,9,11},
    {0,1,2,3,4,5,6,7,8,9,10,11}
};
static inline int flux_snap(int scale, int semitone) {
    int k, near = 0, d = semitone;
    if (scale == 6 || semitone == 12) return semitone;
    for (k = 1; k < (scale == 3 ? 5 : 7); ++k) {
        int x = flux_scale[scale][k] - semitone;
        if (x < 0) x = -x;
        if (x < d) { d = x; near = flux_scale[scale][k]; }
    }
    return 12 - semitone < d ? 12 : near;
}
/* Independent integer keys keep pitch stable when density changes. */
static inline uint32_t flux_hash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
static inline void flux_pattern(const FluxParams *p, uint32_t bar, FluxStep out[16]) {
    /* Rank the pulse independently from pitch. Two accents always outrank
       the rest, even when the bar evolves. */
    static const uint8_t weights[6][16] = {
        {180,8,32,66,15,26,58,15,149,61,22,16,50,13,46,55},
        {12,38,180,26,4,52,76,36,8,45,149,30,5,74,58,32},
        {180,50,16,63,35,47,19,60,149,23,53,57,14,48,22,64},
        {16,4,180,15,31,8,12,63,6,15,149,4,47,10,17,40},
        {180,21,49,64,13,19,75,15,149,28,60,26,8,70,35,19},
        {180,21,60,14,68,25,50,11,149,12,56,34,65,15,72,22}
    };
    static const int roots[] = {44,35,22,60,31,16};
    static const int accents[] = {22,28,36,10,28,14};
    static const int slides[] = {15,22,45,6,11,20};
    static const int offsets[] = {-80,-40,40,80};
    int rank[16], order[16], i, j, degree = 0;
    const int mode = p->style, scale = p->scale == 6 ? 0 : p->scale;
    const int size = scale == 3 ? 5 : 7, drift = p->drift;
    const uint32_t key = (uint32_t)p->seed * 131u + (uint32_t)mode * 11003u;
    const int tonic = 12 * (p->octave + 1) + p->root;
    for (i = 0; i < 16; ++i) {
        const int w = weights[mode][i], anchor = w >= 149, weak = w < 50;
        const uint32_t h = flux_hash(key + (uint32_t)i);
        const uint32_t turn = flux_hash(h ^ (bar * 0x9e3779b9u));
        const int mutate = !anchor && bar != 0 && turn % 100u < (uint32_t)p->evolve;
        const uint32_t r = mutate ? flux_hash(turn + 41u) : h;
        const uint32_t lane = flux_hash(r ^ 0x76ea3b9du);
        const int choice = (int)((r >> 8) % 100u) + (drift - 1) * 12;
        const int left = p->length - i;
        FluxStep *s = &out[i];
        /* Chord tones, neighbouring degrees and a two-step approach to the root. */
        if (anchor) degree = 0;
        else if (left == 1 || left == 2)
            degree = (drift && (key & 1u)) ? size - left : left;
        else if (choice < roots[mode]) degree = 0;
        else if (choice < roots[mode]+20) degree = size == 5 ? 3 : 4;
        else if (choice < roots[mode]+31) degree = size == 5 ? 1 : 2;
        else if (drift == 2 && choice > 90) degree = (int)((r >> 16) % (uint32_t)(size+1));
        else {
            degree += (r & 0x20000u) ? 1 : -1;
            if (degree < 0) degree = 1;
            if (degree > size) degree = size-1;
        }
        s->note = tonic + (degree == size ? 12 : flux_scale[scale][degree]);
        s->accent = anchor || (int)((r >> 19) % 100u) < accents[mode];
        s->slide = !anchor && (int)((r >> 24) % 100u) < slides[mode];
        s->gate = (mode == 1 ? 39 : 48) + (int)((r >> 15) % 42u);
        s->chance = weak && !s->accent && lane%100u < 24u ? 25*(1+(int)((lane>>12)%3u)) : 100;
        s->ratchet = weak && ((lane>>8)%100u) < 9u ? 2 : 1;
        s->lock = drift == 2 && !anchor && ((lane>>20)%100u) < 24u ? offsets[lane&3u] : 0;
        s->on = 0;
        rank[i] = w + (anchor ? 0 : (int)(r % 64u));
        /* Scored accents lead the density order. A rest remains available
           for generated fills. Mutated cells use the ordinary generator. */
        if (p->groove && !mutate) {
            int cell = flux_grooves[p->groove][i];
            if (cell) {
                static const uint8_t pent[8] = {0,1,1,2,3,4,4,5};
                degree = (cell-1)&7;
                if (size == 5) degree = pent[degree];
                s->note = tonic + (degree == size ? 12 : flux_scale[scale][degree]);
                s->accent = cell > 8;
                s->chance = 100;
                s->ratchet = 1;
                if (mode != 2) s->slide = 0;
                rank[i] += s->accent ? 512 : 256;
            }
        }
        j = i;
        while (j > 0 && rank[order[j-1]] < rank[i]) {
            order[j] = order[j-1]; --j;
        }
        order[j] = i;
    }
    for (i = 0; i < p->density; ++i) out[order[i]].on = 1;
    for (i = 0; i < 16; ++i) {
        const FluxEdit *e = &p->edit[i];
        FluxStep *s = &out[i];
        if (e->on) s->on = e->on == 2;
        if (e->pitch) s->note = tonic + flux_snap(p->scale, e->pitch-1);
        if (e->accent) s->accent = e->accent == 2;
        if (e->chance) s->chance = e->chance;
        if (e->ratchet) s->ratchet = e->ratchet;
        if (e->lock) s->lock = e->lock == 1 ? 0 : e->lock;
        if (!i || !s->on || !out[i-1].on || out[i-1].note == s->note)
            s->slide = 0;
        if (s->slide) out[i-1].gate = 110;
    }
}
