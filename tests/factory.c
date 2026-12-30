/* Standalone C11 host test. Render to memory only. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/engine.h"

_Static_assert(FLUX_SOUNDS == 32 && FLUX_PATTERNS == 32, "Expected the 32 x 32 factory bank");
_Static_assert(sizeof flux_sound_data[0] == 5 * sizeof(int), "Expected four controls and shape");

static int sound, pattern, hz;
#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "%s:%d: sound %d, pattern %d, %d Hz: %s\n", \
            __FILE__, __LINE__, sound + 1, pattern + 1, hz, #test); \
    exit(EXIT_FAILURE); \
} } while (0)

static int same_sequence(const FluxParams *a, const FluxParams *b)
{
    int i;
    if (a->root != b->root || a->scale != b->scale || a->style != b->style ||
        a->seed != b->seed || a->density != b->density || a->evolve != b->evolve ||
        a->swing != b->swing || a->drift != b->drift || a->gate != b->gate ||
        a->length != b->length || a->direction != b->direction || a->rate != b->rate ||
        a->octave != b->octave || a->groove != b->groove || a->bpm != b->bpm)
        return 0;
    for (i = 0; i < 16; ++i) {
        const FluxEdit *x = &a->edit[i], *y = &b->edit[i];
        if (x->on != y->on || x->pitch != y->pitch || x->accent != y->accent ||
            x->chance != y->chance || x->ratchet != y->ratchet || x->lock != y->lock)
            return 0;
    }
    return 1;
}

static void recall(FluxParams *p)
{
    const int *tone = flux_sound_data[sound];
    FluxParams edited, clean;
    int i;
    *p = flux_defaults();
    p->bpm = 149;
    flux_load_pattern(p, pattern);
    CHECK(p->bpm == 149 && p->length >= 1 && p->length <= 16);
    clean = *p;
    for (i = 0; i < 16; ++i) {
        const FluxEdit blank = {0};
        const FluxEdit edit = {1 + i%2, 1 + i%13, 25*(1 + i%4), 1 + i%4, 2 - i%2, i%2 ? 80 : -40};
        clean.edit[i] = blank;
        p->edit[i] = edit;
    }
    edited = *p;
    flux_sound(p, sound);
    CHECK(same_sequence(p, &edited));
    CHECK(p->sound == sound && p->cutoff == tone[0] && p->resonance == tone[1] &&
          p->decay == tone[2] && p->drive == tone[3]);

    /* A pattern recall must keep even unsaved knob changes. */
    p->cutoff = (p->cutoff + 1) % 101;
    p->resonance = (p->resonance + 2) % 101;
    p->decay = (p->decay + 3) % 101;
    p->drive = (p->drive + 4) % 101;
    edited = *p;
    flux_load_pattern(p, pattern);
    CHECK(same_sequence(p, &clean));  /* all 16 overrides cleared */
    CHECK(p->sound == edited.sound && p->cutoff == edited.cutoff &&
          p->resonance == edited.resonance && p->decay == edited.decay &&
          p->drive == edited.drive);
    flux_sound(p, sound);
    CHECK(same_sequence(p, &clean));
}

/* A repeatable comparison within this run, independent of host byte order. */
static uint64_t mix(uint64_t h, int32_t value)
{
    return (h ^ (uint32_t)value) * UINT64_C(1099511628211);
}

static int cycle_steps(const FluxParams *p)
{
    return p->direction == 2 && p->length > 1 ? 2 * p->length - 2 : p->length;
}

/* Fingerprint two cycles in playback order. No names, indices, seeds,
   tone parameters or unused pitches on rests enter this comparison. */
static uint64_t events(const FluxParams *p)
{
    FluxStep steps[16];
    int i, span = cycle_steps(p);
    uint64_t h = mix(UINT64_C(14695981039346656037), span);
    h = mix(mix(mix(h, p->rate), p->swing), p->gate);
    for (i = 0; i < 2 * span; ++i) {
        const FluxStep *s;
        int pos = flux_order(p, (uint32_t)i);
        CHECK(pos >= 0 && pos < p->length);
        if (i % span == 0) flux_pattern(p, (uint32_t)(i / span), steps);
        s = &steps[pos];
        h = mix(h, s->on);
        if (s->on) {
            h = mix(mix(mix(h, s->note), s->accent), s->slide);
            h = mix(mix(mix(h, s->chance), s->ratchet), s->lock);
        }
    }
    return h;
}

static uint64_t render(const FluxParams *p)
{
    FluxEngine engine;
    int32_t lr[512];
    int block, i, audible = 0;
    uint64_t h = UINT64_C(14695981039346656037);
    flux_engine_init(&engine, hz);
    /* Compare every sound on a complete common phrase. Other pairs
       need only a short audible window, allowing for initial rests. */
    for (block = 0; block < 16 * hz / 256; ++block) {
        flux_block(&engine, p, 1, lr, 256, 4096);
        CHECK(engine.voice.shape == flux_sound_data[sound][4]);
        for (i = 0; i < 512; i += 2) {
            CHECK(lr[i] == lr[i+1] && lr[i] >= -8388607 && lr[i] <= 8388607);
            if (lr[i] != 0) ++audible;
            if (pattern == 0) h = mix(h, lr[i]);
        }
        if (pattern == 0 ? engine.bar > 0 : audible >= 2048) break;
    }
    CHECK(audible > 0);
    CHECK(pattern != 0 || engine.bar > 0);
    return h;
}

int main(void)
{
    static const int rates[] = {44100, 48000};
    uint64_t sounds[FLUX_SOUNDS], sequences[FLUX_PATTERNS];
    int i, j, cases = 0;
    for (i = 0; i < 2; ++i) {
        hz = rates[i];
        for (pattern = 0; pattern < FLUX_PATTERNS; ++pattern) {
            for (sound = 0; sound < FLUX_SOUNDS; ++sound) {
                FluxParams p;
                uint64_t sequence, audio;
                recall(&p);
                sequence = events(&p);
                if (!i && !sound) {
                    for (j = 0; j < pattern; ++j) CHECK(sequence != sequences[j]);
                    sequences[pattern] = sequence;
                }
                CHECK(sequence == sequences[pattern]);
                audio = render(&p);
                if (!pattern) {
                    for (j = 0; j < sound; ++j) CHECK(audio != sounds[j]);
                    sounds[sound] = audio;
                }
                ++cases;
            }
        }
    }
    printf("%d sound, pattern and rate combinations passed across 44100 and 48000 Hz. "
           "32 distinct rendered sounds and 32 distinct sequences.\n", cases);
    return 0;
}
