#pragma once
#include "banks.h"
#include "voice.h"

/* The clock follows the absolute number of elapsed steps. Looping 15
   steps never resets swing or moves the beat. No work runs on a UI timer. */
typedef struct {
    FluxVoice voice;
    FluxStep steps[16], hit;
    int rate, step, running, reset, limit, phase, stride, unit;
    int event_frame, duration, repeats, next_repeat, offset, active;
    uint32_t bar, count;
    float level;
} FluxEngine;

static inline void flux_engine_init(FluxEngine *e, int rate) {
    FluxEngine fresh = {0};
    *e = fresh;
    e->rate = rate;
    e->step = -1;
    flux_init(&e->voice, rate);
}
static inline void flux_restart(FluxEngine *e) { e->reset = 1; }
static inline int flux_order(const FluxParams *p, uint32_t n) {
    int len = p->length, k = (int)(n % (uint32_t)len);
    if (p->direction == 1) return len-1-k;
    if (p->direction == 2 && len > 1) {
        int span = 2*len-2, t = (int)(n%(uint32_t)span);
        return t < len ? t : span-t;
    }
    if (p->direction == 3) return (int)(flux_hash(n + (uint32_t)p->seed*71u) % (uint32_t)len);
    return k;
}
static inline void flux_colour(FluxEngine *e, const FluxParams *p) {
    int c = p->cutoff + e->offset/2;
    e->voice.shape = (unsigned)p->sound < FLUX_SOUNDS ? flux_sound_data[p->sound][4] : 0;
    flux_tone(&e->voice, c<0?0:c>100?100:c, p->resonance, p->decay, p->drive);
}
static inline void flux_next(FluxEngine *e, const FluxParams *p) {
    uint32_t n = e->count++, roll;
    int span = p->direction == 2 && p->length>1 ? 2*p->length-2 : p->length;
    e->bar = n/(uint32_t)span;
    e->step = flux_order(p,n);
    flux_pattern(p,e->bar,e->steps);
    e->hit = e->steps[e->step];
    if (!(n & 1u)) {
        e->stride = p->bpm * (p->rate == 2 ? 200 : 100);
        e->unit = e->rate * (p->rate == 0 ? 30 : 15);
        e->limit = e->unit * (100 + p->swing/2);
    } else e->limit = e->unit * 200 - e->limit;
    e->duration = e->limit / e->stride;
    roll = flux_hash(n*79u + (uint32_t)p->seed*373u) % 100u;
    e->active = e->hit.on && roll < (uint32_t)e->hit.chance;
    e->offset = e->active ? e->hit.lock : 0;
    flux_colour(e,p);
    e->repeats = e->active ? e->hit.ratchet : 0;
    e->event_frame = e->next_repeat = 0;
}
static inline void flux_block(FluxEngine *e, const FluxParams *p, int playing,
                              int32_t *lr, uint32_t n, uint32_t master_q12) {
    uint32_t i;
    float level;
    int audible = p->density;
    if (!audible) for (i=0;i<16;++i) audible |= p->edit[i].on == 2;
    level = playing && audible ? (float)master_q12 * (1.0f/4096.0f) : 0.0f;
    if (e->reset || (playing && !e->running)) flux_engine_init(e, e->rate);
    e->running = playing;
    if (!playing) { e->step = -1; e->bar = 0; }
    flux_colour(e,p);
    for (i = 0; i < n; ++i) {
        float x;
        int32_t sample;
        if (playing) {
            if (e->phase >= e->limit) {
                e->phase -= e->limit;
                flux_next(e,p);
            }
            if (e->next_repeat < e->repeats &&
                e->event_frame*e->repeats >= e->duration * e->next_repeat) {
                int k = e->next_repeat++;
                int gate = e->duration*p->gate/(100*e->repeats);
                flux_trigger(&e->voice,e->hit.note,e->hit.accent && !k,e->hit.slide && !k,gate);
                e->voice.velocity = (e->hit.accent ? 1.0f : 0.76f) * (1.0f-0.16f*(float)k);
            }
            ++e->event_frame;
            e->phase += e->stride;
        }
        e->level += (level - e->level) * 0.008f;
        if (!level && e->level < 0.00001f) e->level = 0;
        x = e->level * flux_sample(&e->voice);
        x = x > 1 ? 1 : x < -1 ? -1 : x;
        sample = (int32_t)(8388607.0f * x);
        lr[i*2] = lr[i*2+1] = sample;
    }
}
