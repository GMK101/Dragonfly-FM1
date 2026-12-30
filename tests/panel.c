/* Build this file by itself with PLAT_HOST and fm1-base/include on the path.
   Test the real app callbacks with a scripted panel and a bounds-only LCD.
   Text uses approximate cells. Real glyph metrics need the fm1-base preview. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/app.h"

#define CHECK(t) do { if (!(t)) { \
    fprintf(stderr, "%s:%d failed: %s\n", __FILE__, __LINE__, #t); exit(1); \
} } while (0)
#define BIT(n) (1u << (n))

static uint32_t keys_down, buttons_down, keys_lit, buttons_lit, now, locks;
static int deltas[NE];
uint32_t plat_ms(void) { return now; }
uint32_t plat_keys(void) { return keys_down; }
uint32_t plat_buttons(void) { return buttons_down; }
int32_t plat_enc(int role) {
    int d;
    CHECK(role >= 0 && role < NE);
    d = deltas[role];
    deltas[role] = 0;
    return d;
}
uint32_t plat_lock(void) { return locks++; }
void plat_unlock(uint32_t token) { CHECK(locks && token == locks - 1); --locks; }
void plat_glow(int on) { CHECK(on == 0 || on == 1); }
void plat_leds(uint32_t buttons, uint32_t keys) {
    CHECK(buttons < BIT(NB + 1) && keys < BIT(NKEYS));
    buttons_lit = buttons;
    keys_lit = keys;
}

#ifndef DRAGONFLY_LCD_TEST
#define RGB(r,g,b) (((r) >> 3) << 11 | ((g) >> 2) << 5 | ((b) >> 3))
typedef struct { int w, h; } felucca_font_t;
static const felucca_font_t FONT_T = {5, 12}, FONT_XS = {7, 15}, FONT_B = {8, 16}, FONT_M = {12, 24}, FONT_L = {16, 32};
static int cw, ch, blits, painted[240];
static void cv_begin(int w, int h, int color) {
    (void)color;
    CHECK(!locks && !cw && w > 0 && w <= 240 && h > 0 && w*h <= 240*144);
    cw = w;
    ch = h;
}
static void cv_rect(int x, int y, int w, int h, int color) {
    (void)color;
    CHECK(w > 0 && h > 0 && x >= 0 && y >= 0 && x <= cw - w && y <= ch - h);
}
static int text_w(const felucca_font_t *font, const char *s) {
    return font->w * (int)strlen(s);
}
static int cv_text(int x, int y, const felucca_font_t *font, const char *s, int color) {
    int w = text_w(font, s);
    if (w) cv_rect(x, y, w, font->h, color);
    return x + w;
}
static void cv_blit(int x, int y) {
    int row;
    CHECK(cw && x >= 0 && y >= 0 && x <= 240 - cw && y <= 240 - ch);
    for (row = y; row < y + ch; ++row) painted[row] += cw;
    cw = ch = 0;
    ++blits;
}

#endif
#include "../src/app.c"

static void frame(void) {
    app_frame();
    CHECK(!cw && !locks);
}
static void tap(int button) {
    int before = blits;
    buttons_down = BIT(button);
    app_input_only();
    CHECK(!locks && blits == before);
    frame();  /* still held, must not toggle twice */
    buttons_down = 0;
    frame();
}
static void knobs(int d) {
    deltas[EN_K1] = deltas[EN_K2] = deltas[EN_K3] = deltas[EN_K4] = d;
    frame();
}
static void turn(int role, int d) {
    deltas[role] = d;
    frame();
}
static void key(int i) {
    keys_down = BIT(i);
    frame();
    keys_down = 0;
    frame();
}
#ifndef DRAGONFLY_LCD_TEST
static void check_step_editor(void) {
    FluxStep original[16], edited[16];
    int i, root = flx_params.root;
    flux_pattern(&flx_params, 0, original);
    tap(B_SEQ);
    CHECK((buttons_lit & BIT(B_SEQ)) && !flx_ui.armed);
    for (i = 0; i < 16; ++i) {
        key(flx_keys[i]);
        CHECK(flx_ui.selected == i && !flx_params.edit[i].on && (keys_lit & BIT(flx_keys[i])));
        key(flx_keys[i]);
        tap(B_LFO);
        flux_pattern(&flx_params, 0, edited);
        CHECK(edited[i].on != original[i].on && edited[i].accent != original[i].accent);
    }
    key(1); /* a black key can't edit or change root in the step editor */
    CHECK(flx_ui.selected == 15 && flx_params.root == root);
    knobs(-200);
    CHECK(flx_params.edit[15].pitch == 1 && flx_params.edit[15].chance == 25 &&
          flx_params.edit[15].ratchet == 1 && flx_params.edit[15].lock == -80);
    turn(EN_K4, 2);
    flux_pattern(&flx_params, 0, edited);
    CHECK(flx_params.edit[15].lock && !edited[15].lock);
    knobs(200);
    CHECK(flx_params.edit[15].pitch == 13 && flx_params.edit[15].chance == 100 &&
          flx_params.edit[15].ratchet == 4 && flx_params.edit[15].lock == 80);
    tap(B_REC);
    CHECK(!flx_ui.armed);
    for (i = 0; i < 16; ++i) {
        FluxEdit e = flx_params.edit[i];
        CHECK(!e.on && !e.accent && !e.pitch && !e.chance && !e.ratchet && !e.lock);
    }
    tap(B_SEQ);
    CHECK(flx_ui.page == FLX_LIVE);
    tap(B_ENV);
    CHECK(flx_ui.page == FLX_STEP && !flx_ui.armed);
}
static void check_browsing(void) {
    FluxStep original[16] = {0}, selected[16] = {0}, after[16] = {0};
    int i, sound = flx_params.sound;
    flux_pattern(&flx_params, 0, original);
    turn(EN_ALGO, 1);
    flux_pattern(&flx_params, 0, selected);
    CHECK(memcmp(original, selected, sizeof original) != 0 && flx_params.sound == sound);
    for (i = 1; i <= FLUX_SOUNDS; ++i) {
        turn(EN_PRESET, 1);
        flux_pattern(&flx_params, 0, after);
        CHECK(memcmp(selected, after, sizeof selected) == 0);
        CHECK(flx_params.sound == (sound + i) % FLUX_SOUNDS);
    }
    for (i = 1; i < FLUX_PATTERNS; ++i) {
        turn(EN_ALGO, 1);
        CHECK(flx_params.sound == sound);
    }
    flux_pattern(&flx_params, 0, after);
    CHECK(memcmp(original, after, sizeof original) == 0);
}
static void check_live_and_roll(void) {
    int i, j, before;
    FluxParams initial = flx_params;
    const uint8_t whites[] = PLAT_WHITE_KEYS;
    CHECK(flx_ui.page == FLX_LIVE && (buttons_lit & BIT(B_GLO)));
    tap(B_PLAY);
    for (i = 0; i < 2; ++i) {
        memset(painted,0,sizeof painted);
        before = blits;
        flx_engine.step = 3+i;
        frame();
        CHECK(blits == before+1);
        for (j = 0; j < 240; ++j)
            CHECK(painted[j] == ((j >= 180 && j < 187) ? 240 : 0));
        tap(B_SEQ);
        CHECK(flx_play && flx_ui.page == (i ? FLX_LIVE : FLX_STEP));
    }
    CHECK(!memcmp(&initial,&flx_params,sizeof initial));
    tap(B_PLAY);
    tap(B_SEQ);
    for (i = 0; i < 7; ++i) {
        int count = flx_params.scale == 6 ? 12 : flx_params.scale == 3 ? 5 : 7;
        key(whites[i]);
        turn(EN_K1,-16);
        CHECK(flx_pitch(&flx_params,&flx_view[i]) == 0);
        for (j = 1; j <= count; ++j) {
            turn(EN_K1,1);
            CHECK(flx_pitch(&flx_params,&flx_view[i]) ==
                 (j==count ? 12 : flux_scale[flx_params.scale][j]));
        }
        turn(EN_SELECT,1);
    }
    tap(B_GLO);
    turn(EN_ALGO,FLUX_PATTERNS);
    CHECK(!memcmp(&initial,&flx_params,sizeof initial));
    before = blits;
    turn(EN_K4,1);
    CHECK(blits == before+1);
    turn(EN_K4,-1);
    for (i = 0; i < 17; ++i) {
        int n=0;
        turn(EN_K1,i-flx_params.density);
        for (j = 0; j < 16; ++j) n+=flx_view[j].on;
        CHECK(n == i);
    }
    turn(EN_K1,initial.density-16);
    CHECK(!memcmp(&initial,&flx_params,sizeof initial));
}
static int render(void) {
    int32_t samples[2 * APP_BLOCK + 2];
    unsigned i;
    int audible = 0;
    for (i = 0; i < 2 * APP_BLOCK + 2; ++i) samples[i] = INT32_MAX;
    app_render(samples + 1, APP_BLOCK, 4096);
    CHECK(samples[0] == INT32_MAX && samples[2 * APP_BLOCK + 1] == INT32_MAX);
    for (i = 1; i <= 2 * APP_BLOCK; i += 2) {
        CHECK(samples[i] == samples[i + 1]);
        CHECK(samples[i] >= -8388607 && samples[i] <= 8388607);
        audible |= samples[i] != 0;
    }
    return audible;
}

int main(void) {
    int i, before, sounded = 0;
    uint32_t seen = 0;
    app_init();
    app_ui_init();
    frame();
    for (i = 0; i < 240; ++i) CHECK(painted[i] == 240);
    before = blits;
    frame();
    CHECK(before == blits && !render());

    check_live_and_roll();
    check_browsing();
    for (i = 0; i < NKEYS; ++i) {
        key(i);
        CHECK(flx_params.root == (53 + i) % 12 && (keys_lit & BIT(i)));
    }
    tap(B_OCTDN);
    tap(B_OCTDN);
    CHECK(flx_params.octave == 1);
    tap(B_OCTUP);
    tap(B_OCTUP);
    tap(B_OCTUP);
    CHECK(flx_params.octave == 3);
    tap(B_OCTDN);
    tap(B_ARP);
    CHECK(buttons_lit & BIT(B_ARP));
    before = flx_params.scale;
    for (i = 1; i <= 7; ++i) {
        turn(EN_SELECT, -1);
        CHECK(flx_params.scale == (before + 7 - i) % 7);
    }
    before = flx_params.style;
    turn(EN_K1, -1);
    CHECK(flx_params.style == (before + 5) % 6);
    turn(EN_K2, -10);
    turn(EN_K3, -10);
    CHECK(flx_params.density == 5 && !flx_params.drift);
    turn(EN_K2, 10);
    turn(EN_K3, 10);
    CHECK(flx_params.density == 13 && flx_params.drift == 2);
    before = flx_params.seed;
    turn(EN_K4, 1);
    CHECK(flx_params.seed != before);
    before = flx_params.seed;
    tap(B_REC);
    CHECK(flx_params.seed != before && flx_ui.generated && !flx_play);

    tap(B_EDIT);
    CHECK(buttons_lit & BIT(B_EDIT));
    knobs(-201);
    CHECK(flx_params.length == 1 && flx_params.direction == 3 &&
          !flx_params.rate && flx_params.gate == 5);
    knobs(201);
    CHECK(flx_params.length == 16 && !flx_params.direction &&
          flx_params.rate == 2 && flx_params.gate == 100);
    turn(EN_K3, -1);
    check_step_editor();

    tap(B_FX);
    CHECK(buttons_lit & BIT(B_FX));
    knobs(-200);
    CHECK(!flx_params.cutoff && !flx_params.resonance && !flx_params.decay && !flx_params.drive);
    knobs(200);
    CHECK(flx_params.cutoff == 100 && flx_params.resonance == 100 &&
          flx_params.decay == 100 && flx_params.drive == 100);
    tap(B_GLO);
    CHECK(buttons_lit & BIT(B_GLO));
    knobs(-200);
    CHECK(!flx_params.density && !flx_params.evolve && !flx_params.swing && flx_params.bpm == 90);
    knobs(200);
    CHECK(flx_params.density == 16 && flx_params.evolve == 100 &&
          flx_params.swing == 100 && flx_params.bpm == 160);

    now = UINT32_MAX - 500;
    app_say("TEST", "A LONG MESSAGE THAT NEEDS TO BE SHORTENED");
    frame();
    CHECK(flx_ui.alert && flx_ui.message[sizeof flx_ui.message - 1] == 0);
    now += 1350;
    frame();
    CHECK(!flx_ui.alert);

    tap(B_PLAY);
    CHECK(flx_play && (buttons_lit & BIT(B_PLAY)));
    for (i = 0; i < 500 && flx_engine.bar == 0; ++i) {
        sounded |= render();
        frame();
        CHECK(flx_ui.step >= 0 && flx_ui.step < 16 && flx_ui.step == flx_engine.step);
        seen |= BIT(flx_ui.step);
    }
    CHECK(sounded && seen == 0xffffu && flx_ui.bar == 1);
    tap(B_HOME);
    render();
    frame();
    CHECK(flx_ui.bar == 0 && flx_ui.step == 0);
    app_panic();
    CHECK(!render());
    frame();
    CHECK(!flx_play && !(buttons_lit & BIT(B_PLAY)) && flx_ui.step == -1);
    puts("Panel, LCD strip bounds, transport and 16-step audio passed");
    return 0;
}
#endif
