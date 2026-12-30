/* Host tests. No platform or audio device required. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/engine.h"

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "%s:%d failed: %s\n", __FILE__, __LINE__, #test); exit(1); \
} } while (0)

static int in_scale(const FluxParams *p, int note) {
    int i;
    int scale = p->scale == 6 ? 0 : p->scale;
    for (i = 0; i < (scale == 3 ? 5 : 7); ++i)
        if ((note - p->root) % 12 == flux_scale[scale][i]) return 1;
    return 0;
}

/* Plain numeric output, one row per case, consumed by parity.js. */
static void emit(FluxParams p, uint32_t bar, const FluxStep *a) {
    int i;
    printf("%d %d %d %d %d %d %d %d %d %u %d", p.root, p.scale, p.style, p.seed,
           p.density, p.evolve, p.drift, p.octave, p.length, (unsigned)bar, !!p.edit[0].on);
    for (i = 0; i < 16; ++i)
        printf(" %d %d %d %d %d %d %d %d", a[i].on, a[i].note, a[i].accent, a[i].slide,
               a[i].gate, a[i].chance, a[i].ratchet, a[i].lock);
    putchar('\n');
}

static void patterns(int vectors) {
    FluxParams p = flux_defaults();
    FluxStep a[16], prev[16], first[16];
    int i, trial, count = 0, slides = 0, changes = 0;
    if (vectors) {
        flux_pattern(&p, 0, a);
        emit(p, 0, a);
    }
    for (p.style = 0; p.style < 6; ++p.style)
    for (p.root = 0; p.root < 12; ++p.root)
    for (p.scale = 0; p.scale < 7; ++p.scale)
    for (trial = 0; trial < 16; ++trial) {
        uint32_t key = flux_hash((uint32_t)(trial + 16 * (p.scale + 7 * (p.root + 12 * p.style))));
        uint32_t bar = trial == 0 ? 0 : trial == 1 ? UINT32_MAX : flux_hash(key);
        p.drift = (int)(key % 3u);
        p.octave = 1 + (int)((key >> 4) % 3u);
        p.length = 1 + (int)((key >> 10) % 16u);
        p.seed = trial == 1 ? 999 : (int)(key % 999u) + 1;
        p.evolve = trial % 4 == 0 ? 0 : trial % 4 == 1 ? 100 : (int)((key >> 8) % 101u);
        for (p.density = 0; p.density <= 16; ++p.density) {
            int hits = 0, changed = 0;
            flux_pattern(&p, bar, a);
            flux_pattern(&p, 0, first);
            if (vectors && trial == p.density % 16) emit(p, bar, a);
            for (i = 0; i < 16; ++i) {
                FluxStep s = a[i], b = first[i];
                CHECK(s.note >= 24 && s.note <= 72 && in_scale(&p, s.note));
                CHECK(s.chance >= 25 && s.chance <= 100 && s.chance%25 == 0);
                CHECK(s.ratchet == 1 || s.ratchet == 2);
                CHECK(!s.lock || (p.drift == 2 && abs(s.lock) <= 80 && s.lock%40 == 0));
                CHECK((s.on == 0 || s.on == 1) && s.gate > 0 && s.gate <= 110);
                CHECK(!p.density || (s.on >= prev[i].on && s.note == prev[i].note));
                if (s.slide) {
                    CHECK(i && s.on && a[i-1].on && a[i-1].note != s.note && a[i-1].gate == 110);
                    ++slides;
                }
                hits += s.on;
                changed |= s.on != b.on || s.note != b.note || s.accent != b.accent ||
                           s.slide != b.slide || s.gate != b.gate || s.lock != b.lock ||
                           s.chance != b.chance || s.ratchet != b.ratchet;
                prev[i] = s;
            }
            CHECK(hits == p.density);
            if (!p.evolve || !bar) CHECK(!changed);
            if (p.density >= 2) {
                int k = p.style == 1 || p.style == 3 ? 2 : 0;
                CHECK(a[k].on && a[k+8].on && a[k].accent && a[k+8].accent);
                CHECK(a[k].note % 12 == p.root && a[k+8].note % 12 == p.root);
                CHECK(a[k].chance == 100 && a[k+8].chance == 100 && a[k].ratchet == 1 && a[k+8].ratchet == 1);
            }
            changes += changed;
            ++count;
        }
        if (trial == 2) {
            FluxParams edited = p;
            static const int locks[5] = {1,40,80,-80,-40};
            edited.density = 8;
            for (i = 0; i < 16; ++i) {
                FluxEdit e = {1+i%2, 1+i%13, 25*(1+i%4), 1+i%4, 2-i%2, locks[i%5]};
                edited.edit[i] = e;
            }
            flux_pattern(&edited, bar, a);
            for (i = 0; i < 16; ++i) {
                int offset = a[i].note - 12*(p.octave+1) - p.root;
                CHECK(a[i].on == i%2 && a[i].accent == 1-i%2 && !a[i].slide);
                CHECK(a[i].chance == 25*(1+i%4) && a[i].ratchet == 1+i%4);
                CHECK(a[i].lock == (i%5 ? locks[i%5] : 0));
                CHECK(offset >= 0 && offset <= 12 && abs(offset-i%13) <= (p.scale == 6 ? 0 : 1));
                CHECK(p.scale == 6 || in_scale(&p, a[i].note));
            }
            if (vectors) emit(edited, bar, a);
        }
    }
    CHECK(slides > 0 && changes > 0);
    if (!vectors) printf("%d patterns passed, including %d slides\n", count, slides);
}

static void clock_test(int rate, int bpm, int swing) {
    FluxEngine e;
    FluxParams p = flux_defaults();
    int32_t lr[512], start[512];
    int k, i, audible = 0, elapsed = 0;
    flux_engine_init(&e, rate);
    p.bpm = bpm; p.swing = swing; p.density = 16;
    /* Compare every onset with the absolute frame, independently of block size. */
    for (k = 0; k < 64; ++k) {
        int64_t numerator = (int64_t)rate * 15 * (200 * ((k+1)/2) + ((k+1)%2)*(100+swing/2));
        int end = (int)((numerator + bpm * 100 - 1) / (bpm * 100));
        int onset = elapsed;
        while (elapsed < end) {
            int n = elapsed == onset ? 1 : end - elapsed > 256 ? 256 : end - elapsed;
            flux_block(&e, &p, 1, lr, (uint32_t)n, 4096);
            CHECK(e.step == k % 16 && e.bar == (uint32_t)(k/16));
            if (elapsed < 256) {
                int frames = n < 256-elapsed ? n : 256-elapsed;
                memcpy(start + 2 * elapsed, lr, (size_t)frames * 2 * sizeof *lr);
            }
            for (i = 0; i < n*2; i += 2) {
                CHECK(lr[i] == lr[i+1] && lr[i] >= -8388607 && lr[i] <= 8388607);
                audible |= lr[i] != 0;
            }
            elapsed += n;
        }
    }
    CHECK(audible);
    for (i = 0; i < 10; ++i) flux_block(&e, &p, 0, lr, 256, 4096);
    CHECK(e.step == -1 && e.bar == 0);
    for (i = 0; i < 512; ++i) CHECK(!lr[i]);
    flux_block(&e, &p, 1, lr, 256, 4096);
    CHECK(!memcmp(start, lr, sizeof start));
    flux_restart(&e);
    flux_block(&e, &p, 1, lr, 256, 4096);
    CHECK(!memcmp(start, lr, sizeof start));
    p.density = 0;
    for (i = 0; i < 10; ++i) flux_block(&e, &p, 1, lr, 256, 4096);
    for (i = 0; i < 512; ++i) CHECK(!lr[i]);
}

static void voice_test(int rate) {
    FluxVoice v;
    int i, k;
    flux_init(&v, rate);
    CHECK(flux_sample(&v) == 0.0f);
    for (k = 0; k < 256; ++k) {
        float peak = 0.0f;
        float old = v.step;
        flux_tone(&v, 100 * (k&1), 100 * ((k>>1)&1), 100 * ((k>>2)&1), 100 * ((k>>3)&1));
        flux_trigger(&v, (k&1) ? 72 : 24, (k>>4)&1, (k>>5)&1, 1600);
        if (k & 32) CHECK(v.step == old && v.pitch != old);
        for (i = 0; i < 1536; ++i) {
            float x = flux_sample(&v);
            CHECK(x >= -0.68f && x <= 0.68f);
            if (x > peak) peak = x;
            if (i == 0 && (k & 32)) CHECK(v.step != old && v.step != v.pitch);
        }
        CHECK(peak > 0.001f);
    }
    for (i = 0; i < rate/4; ++i) (void)flux_sample(&v);
    CHECK(flux_sample(&v) == 0.0f);
}

int main(int argc, char **argv) {
    int vectors = argc == 2 && !strcmp(argv[1], "--vectors");
    if (argc == 2 && !strcmp(argv[1], "--factory")) {
        int n, scale, pass;
        FluxParams p = flux_defaults();
        FluxStep a[16];
        for (n=0;n<FLUX_PATTERNS;++n) {
            flux_load_pattern(&p,n);
            for (scale=0;scale<7;++scale) for (pass=0;pass<3;++pass) {
                p.scale=scale;
                p.evolve=pass*50;
                flux_pattern(&p,(uint32_t)pass,a);
                emit(p,(uint32_t)pass,a);
            }
        }
        return 0;
    }
    patterns(vectors);
    if (vectors) return 0;
    clock_test(44100, 132, 16);
    clock_test(44100, 127, 0);
    clock_test(48000, 139, 100);
    voice_test(44100);
    voice_test(48000);
    puts("Clock, transport and voice passed at 44100 and 48000 Hz");
    return 0;
}
