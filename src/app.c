/* fm1-base includes this file after the panel, display and audio drivers. */
#include "app.h"
#include "engine.h"

static FluxEngine flx_engine;
static FluxParams flx_params;
static int flx_play;

enum { FLX_LIVE, FLX_TONE, FLX_GEN, FLX_TIME, FLX_STEP };
enum { DF_TITLE=1, DF_MAIN=2, DF_BANK=4, DF_GRID=8, DF_CURSOR=16,
       DF_FOOT=32, DF_ALL=63, DF_DIGITS=64 };
static const int flx_page_button[] = { B_GLO, B_FX, B_ARP, B_EDIT, B_SEQ };
static const uint8_t flx_keys[16] = PLAT_WHITE_KEYS;
static FluxStep flx_view[16];   /* UI scratch, separate from the interrupt's pattern */
static struct {
    uint32_t keys, buttons, bar, alert_at;
    int page, pattern, generated, redraw, step, alert, selected, armed;
    char message[31];
} flx_ui;

static const char *const flx_names[] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
static const char *const flx_modes[] = {
    "MINOR", "DORIAN", "PHRYGIAN", "MIN PENT", "HARM MIN", "MAJOR", "CHROMATIC"
};
static const char *const flx_styles[] = {
    "TECHNO", "T HOUSE", "ACID", "MINIMAL", "ELECTRO", "MELODIC"
};

static int flx_feel(int density)
{
    return density < 7 ? 0 : (density <= 10 ? 1 : 2);
}

void app_init(void)
{
    flx_params = flux_defaults();
    flux_sound(&flx_params, 0);
    flux_load_pattern(&flx_params, 0);
    flx_ui.pattern = flx_ui.generated = 0;
    flx_play = 0;
    flux_engine_init(&flx_engine, 44100);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    flux_block(&flx_engine, &flx_params, flx_play, lr, n, master_q12);
}

void app_panic(void)
{
    uint32_t flags = plat_lock();
    flx_play = 0;
    flux_restart(&flx_engine);
    plat_unlock(flags);
    flx_ui.redraw |= DF_TITLE | DF_CURSOR;
}

static int flx_limit(int x, int lo, int hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static int flx_wrap(int x, int range)
{
    int r = x % range;
    return r < 0 ? r + range : r;
}

static void flx_bank_label(char kind, int index, const char *name)
{
    char tag[4];
    tag[0]=kind;
    tag[1]=(char)('0'+(index+1)/10);
    tag[2]=(char)('0'+(index+1)%10);
    tag[3]=0;
    app_say(tag,name);
}

static int flx_pitch(const FluxParams *p, const FluxStep *s)
{
    return flx_limit(s->note - 12 * (p->octave + 1) - p->root, 0, 12);
}

static void flx_edit_step(FluxParams *p, uint32_t pressed, uint32_t hit, const int d[NE])
{
    int i, toggle = 0;
    FluxEdit *edit;
    FluxStep *s;
    uint32_t flags, bar;
    for (i = 0; i < 16; ++i) {
        if (!(pressed & (1u << flx_keys[i]))) continue;
        toggle = flx_ui.armed && flx_ui.selected == i;
        flx_ui.selected = i;
        flx_ui.armed = 1;
        break;
    }
    if (!toggle && !(hit & (1u << B_LFO)) && !d[EN_K1] && !d[EN_K2] &&
        !d[EN_K3] && !d[EN_K4]) return;
    flags = plat_lock();
    bar = flx_engine.bar;
    plat_unlock(flags);
    flux_pattern(p, bar, flx_view);
    s = &flx_view[flx_ui.selected];
    edit = &p->edit[flx_ui.selected];
    if (toggle) edit->on = s->on ? 1 : 2;
    if (hit & (1u << B_LFO)) edit->accent = s->accent ? 1 : 2;
    if (d[EN_K1]) {
        /* One detent is one visible scale row, even after a scale change. */
        int count = p->scale == 6 ? 12 : p->scale == 3 ? 5 : 7;
        int pitch = flx_pitch(p, s), degree = 0;
        while (degree < count && flux_scale[p->scale][degree] < pitch) ++degree;
        degree = flx_limit(degree + d[EN_K1], 0, count);
        edit->pitch = (degree == count ? 12 : flux_scale[p->scale][degree]) + 1;
    }
    if (d[EN_K2]) edit->chance = 25 * flx_limit(s->chance / 25 + d[EN_K2], 1, 4);
    if (d[EN_K3]) edit->ratchet = flx_limit(s->ratchet + d[EN_K3], 1, 4);
    if (d[EN_K4]) {
        int offset = 40 * flx_limit(s->lock / 40 + d[EN_K4], -2, 2);
        edit->lock = offset ? offset : 1;
    }
}

static void flx_controls(void)
{
    uint32_t buttons = plat_buttons(), keys = plat_keys();
    uint32_t hit = buttons & ~flx_ui.buttons, pressed = keys & ~flx_ui.keys;
    int i, d[NE], changed = 0;
    int restart = (hit & (1u << B_HOME)) != 0;
    int play = flx_play;
    flx_ui.keys = keys;
    flx_ui.buttons = buttons;
    for (i = 0; i < NE; ++i) {
        d[i] = plat_enc(i);
        if (d[i]) changed = 1;
    }
    if (pressed || hit || changed) {
        /* Stage edits outside the audio interrupt. Keep the step bank off
           the main stack and skip its copy during ordinary polling. */
        static FluxParams p;
        int old_page = flx_ui.page, dirty = 0;
        p = flx_params;
        if (d[EN_ALGO]) {
            flx_ui.pattern = flx_wrap(flx_ui.pattern + d[EN_ALGO], FLUX_PATTERNS);
            flux_load_pattern(&p, flx_ui.pattern);
            flx_bank_label('P',flx_ui.pattern,flux_pattern_names[flx_ui.pattern]);
            flx_ui.generated = 0;
            flx_ui.armed = 0;
        }
        if (d[EN_PRESET]) {
            flux_sound(&p, flx_wrap(p.sound + d[EN_PRESET], FLUX_SOUNDS));
            flx_bank_label('S',p.sound,flux_sound_names[p.sound]);
        }
        for (i = FLX_LIVE; i <= FLX_STEP; ++i) {
            if (hit & (1u << flx_page_button[i])) {
                flx_ui.page = (i == FLX_STEP && old_page == FLX_STEP) ? FLX_LIVE : i;
                flx_ui.armed = 0;
            }
        }
        if (hit & (1u << B_ENV)) {
            flx_ui.page = FLX_STEP; /* Earlier project shortcut. */
            flx_ui.armed = 0;
        }
        if (flx_ui.page != FLX_STEP)
            for (i = 0; i < NKEYS; ++i)
                if (pressed & (1u << i)) p.root = (53 + i) % 12;  /* bottom key F3 */
        if (hit & (1u << B_PLAY)) play = !play;
        if (hit & (1u << B_OCTDN)) p.octave = flx_limit(p.octave - 1, 1, 3);
        if (hit & (1u << B_OCTUP)) p.octave = flx_limit(p.octave + 1, 1, 3);
        p.scale = flx_wrap(p.scale + d[EN_SELECT], 7);
        if (flx_ui.page == FLX_TONE) {
            p.cutoff = flx_limit(p.cutoff + d[EN_K1], 0, 100);
            p.resonance = flx_limit(p.resonance + d[EN_K2], 0, 100);
            p.decay = flx_limit(p.decay + d[EN_K3], 0, 100);
            p.drive = flx_limit(p.drive + d[EN_K4], 0, 100);
        } else if (flx_ui.page == FLX_GEN) {
            static const int density[] = {5, 8, 13};
            if (d[EN_K1] || d[EN_K4]) {
                p.groove = 0;
                flx_ui.generated = 1;
                dirty |= DF_BANK;
            }
            p.style = flx_wrap(p.style + d[EN_K1], 6);
            if (d[EN_K2]) p.density = density[flx_limit(flx_feel(p.density) + d[EN_K2], 0, 2)];
            p.drift = flx_limit(p.drift + d[EN_K3], 0, 2);
            p.seed = 1 + flx_wrap(p.seed - 1 + d[EN_K4], 9999);
        } else if (flx_ui.page == FLX_TIME) {
            p.length = flx_limit(p.length + d[EN_K1], 1, 16);
            p.direction = flx_wrap(p.direction + d[EN_K2], 4);
            p.rate = flx_limit(p.rate + d[EN_K3], 0, 2);
            p.gate = flx_limit(p.gate + d[EN_K4], 5, 100);
        } else if (flx_ui.page == FLX_STEP) {
            flx_edit_step(&p, pressed, hit, d);
        } else {
            p.density = flx_limit(p.density + d[EN_K1], 0, 16);
            p.evolve = flx_limit(p.evolve + d[EN_K2], 0, 100);
            p.swing = flx_limit(p.swing + d[EN_K3], 0, 100);
            p.bpm = flx_limit(p.bpm + d[EN_K4], 90, 160);
        }
        if (hit & (1u << B_REC)) {
            flux_generate(&p);
            flx_ui.generated = 1;
            flx_ui.armed = 0;
        }
        /* Accumulate dirty regions across input polls. Drawing happens only
           on app_frame, outside the audio lock. */
        if (old_page != flx_ui.page) dirty = DF_ALL;
        if (play != flx_play || restart) dirty |= DF_TITLE | DF_CURSOR;
        if (d[EN_PRESET]) {
            dirty |= DF_BANK;
            if (flx_ui.page == FLX_TONE) dirty |= DF_MAIN | DF_FOOT;
        }
        if (d[EN_ALGO] || d[EN_SELECT] || (hit & (1u << B_REC)) ||
            pressed || p.octave != flx_params.octave)
            dirty |= DF_MAIN | DF_BANK | DF_GRID | DF_FOOT | DF_CURSOR;
        if (d[EN_K1] || d[EN_K2] || d[EN_K3] || d[EN_K4] || (hit & (1u << B_LFO))) {
            if (flx_ui.page != FLX_LIVE || d[EN_K2] || d[EN_K3] || d[EN_K4])
                dirty |= DF_FOOT;
            if (flx_ui.page == FLX_STEP || flx_ui.page == FLX_GEN || p.length != flx_params.length)
                dirty |= DF_MAIN | DF_GRID;
            if (flx_ui.page == FLX_LIVE && p.density != flx_params.density)
                dirty |= DF_DIGITS | DF_GRID;
            if (p.evolve != flx_params.evolve) dirty |= DF_GRID;
            if (flx_ui.page == FLX_TONE && d[EN_K1]) dirty |= DF_MAIN;
            if (flx_ui.page == FLX_TIME) dirty |= DF_CURSOR;
        }
        /* Commit a coherent panel state between audio blocks. */
        {
            uint32_t flags = plat_lock();
            flx_params = p;
            flx_play = play;
            if (restart) flux_restart(&flx_engine);
            plat_unlock(flags);
        }
        flx_ui.redraw |= dirty;
    }
    buttons |= 1u << flx_page_button[flx_ui.page];
    if (play) buttons |= 1u << B_PLAY;
    if (flx_ui.page == FLX_STEP) keys |= 1u << flx_keys[flx_ui.selected];
    else for (i = 0; i < NKEYS; ++i)
        if ((53 + i) % 12 == flx_params.root) keys |= 1u << i;
    plat_leds(buttons, keys);
}

void app_input_only(void) { flx_controls(); }

#include "display.h"
