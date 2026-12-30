#pragma once
/* Optional FM1 Open V14 experiment. Include app/instrument.h first.
   Produce one melodic grid in caller-owned RAM. No sequencer or project
   writes. Pass a valid Dragonfly parameter set and a 16-cell destination. */
#include "../src/pattern.h"

static inline unsigned pod_open_cells(const FluxParams *p, uint32_t cycle,
                                      unsigned source, struct groove_step cells[16])
{
    FluxStep steps[16];
    unsigned i;
    if (!p || !cells || p->length < 1 || p->length > 16) return 0;
    if (source != GROOVE_303 && source != GROOVE_PLUCK &&
        source != GROOVE_DX7 && source != GROOVE_PSG) return 0;
    flux_pattern(p, cycle, steps);
    for (i = 0; i < 16; ++i) {
        const FluxStep *s = &steps[i];
        struct groove_step cell = {0};
        if (i < (unsigned)p->length && s->on) {
            unsigned probability = s->chance == 100 ? 0u : (unsigned)s->chance * 8u / 100u;
            cell.note = (uint8_t)s->note;
            cell.velocity = (uint8_t)(s->accent ? 127 : 96);
            /* V14 uses the drums field for melodic metadata. Probability
               occupies bits 9..11. Use the SDK default gate (50%). */
            cell.drums = (uint16_t)(probability << 9);
        }
        cells[i] = cell;
    }
    return (unsigned)p->length;
}
