/* Compile against the matching FM1 Open app/instrument.h declarations.
   tools/check_open.py extracts just the public types to avoid target-only includes. */
#include <assert.h>
#include <stdio.h>
#include "open_types.h"
#include "../fm1-open/pod_cells.h"
#include "../src/banks.h"
int main(void) {
    FluxParams p = flux_defaults();
    struct groove_step out[16];
    FluxStep reference[16];
    const unsigned sources[] = {GROOVE_DX7, GROOVE_303, GROOVE_PLUCK, GROOVE_PSG};
    unsigned count=0, i, source, cycle;
    int m;
    assert(sizeof(struct groove_step)==4);
    for (m=0;m<FLUX_PATTERNS;m++) {
        flux_load_pattern(&p,m);
        for (cycle=0;cycle<8;cycle++) {
            p.edit[0].chance = (int)(cycle%4+1)*25;
            p.edit[0].on = 2;
            flux_pattern(&p,cycle,reference);
            for (source=0;source<4;source++) {
                assert(pod_open_cells(&p,cycle,sources[source],out)==(unsigned)p.length);
                for(i=0;i<16;i++){
                    if(i<(unsigned)p.length && reference[i].on){
                        unsigned q=(out[i].drums>>9)&7;
                        assert(out[i].note==reference[i].note);
                        assert(out[i].velocity==(reference[i].accent?127:96));
                        assert((int)(q?q*100/8:100)==reference[i].chance);
                        assert((out[i].drums & ~0xe00)==0);
                    } else assert(!out[i].velocity && !out[i].note && !out[i].drums);
                }
                count++;
            }
        }
    }
    assert(!pod_open_cells(&p,0,GROOVE_808,out));
    assert(!pod_open_cells(&p,0,GROOVE_SAMPLE,out));
    printf("%u FM1 Open melodic cell mappings passed. Drum and sampler sources rejected.\n",count);
    return 0;
}
