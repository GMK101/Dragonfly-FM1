/* Capture the app through fm1-base's software renderer at native LCD size.
   Build with PLAT_HOST, and include paths for fm1-base/include, fm1-base/device
   and the directory with the generated felucca_font.h. Run from an empty
   output folder. Only the panel and the final LCD transfer are simulated. */
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "../src/app.h"

#define DRAGONFLY_LCD_TEST 1
enum { LCD_SIZE = 240 };
static uint16_t lcd[LCD_SIZE][LCD_SIZE];
static unsigned char covered[LCD_SIZE][LCD_SIZE];
static int blits, cw;
static void lcd_sync(void) { cw = 1; }
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px);

/* The embedded array's section attribute is specific to the device linker. */
#if defined(_MSC_VER) || defined(__APPLE__)
#define __attribute__(attr)
#endif
#include "gfx.c"
#if defined(_MSC_VER) || defined(__APPLE__)
#undef __attribute__
#endif
static int32_t checked_text(int32_t x,int32_t y,const felucca_font_t *f,const char *s,uint16_t colour)
{
    if (x<0 || y<0 || (uint32_t)(x+text_w(f,s))>cv_w || (uint32_t)(y+f->h)>cv_h) {
        fprintf(stderr,"text outside %ux%u at %d,%d: %s\n",cv_w,cv_h,x,y,s);
        exit(2);
    }
    return cv_text(x,y,f,s,colour);
}
#define cv_text checked_text
#include "panel.c"
#undef cv_text

static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t row;
    CHECK(!locks && !cv_cuts && w && h && w <= LCD_SIZE && h <= LCD_SIZE);
    CHECK(x <= LCD_SIZE - w && y <= LCD_SIZE - h);
    for (row = 0; row < h; ++row) {
        memcpy(&lcd[y + row][x], px + row * w, w * sizeof(*px));
        memset(&covered[y + row][x], 1, w);
    }
    cw = 0;
    ++blits;
}

static void capture(const char *name)
{
    FILE *out;
    int y, x;
    CHECK(!cv_cuts && !cw && !locks && blits);
    out = fopen(name, "wb");
    CHECK(out);
    CHECK(fprintf(out, "P6\n%d %d\n255\n", LCD_SIZE, LCD_SIZE) > 0);
    for (y = 0; y < LCD_SIZE; ++y) {
        unsigned char rgb[LCD_SIZE * 3];
        for (x = 0; x < LCD_SIZE; ++x) {
            uint16_t c = swap16(lcd[y][x]);
            CHECK(covered[y][x]);
            rgb[3*x]   = (unsigned char)(((c >> 11) * 255u + 15u) / 31u);
            rgb[3*x+1] = (unsigned char)((((c >> 5) & 63u) * 255u + 31u) / 63u);
            rgb[3*x+2] = (unsigned char)(((c & 31u) * 255u + 15u) / 31u);
        }
        CHECK(fwrite(rgb, 1, sizeof rgb, out) == sizeof rgb);
    }
    CHECK(!fclose(out));
    printf("%s (%d LCD transfers total)\n", name, blits);
}

/* For each changed state the partial transfers must have the same result
   as drawing every band from scratch. This also checks the tallest fonts. */
static void compare_frame(void)
{
    static uint16_t partial[240][240];
    memcpy(partial,lcd,sizeof lcd);
    memset(covered,0,sizeof covered);
    flx_ui.redraw=DF_ALL;
    frame();
    CHECK(!memcmp(partial,lcd,sizeof lcd));
    CHECK(!memchr(covered,0,sizeof covered));
}

static void stress(void)
{
    int i;
    static const uint8_t pages[]={B_GLO,B_SEQ,B_FX,B_ARP,B_EDIT};
    for (i=0;i<1200;i++) {
        uint32_t v=flux_hash((uint32_t)i+1u);
        int move=(v&1u) ? 1 : -1;
        switch ((v>>1)%12) {
        case 0: tap(pages[(v>>6)%5]); break;
        case 1: turn(EN_SELECT,move); break;
        case 2: turn(EN_ALGO,move); break;
        case 3: turn(EN_PRESET,move); break;
        case 4: key(flx_keys[(v>>8)%16]); break;
        case 5: knobs(200*move); break;
        case 6: tap(B_LFO); break;
        case 7: tap(B_REC); break;
        case 8: flx_engine.bar++; frame(); break;
        default: turn(EN_K1+(int)((v>>12)%4),move); break;
        }
        compare_frame();
    }
    puts("1200 LCD changes matched full redraws");
}

int main(void)
{
    int index;
    for (index=0;index<FLUX_SOUNDS;index++) {
        const char *s=flux_sound_names[index];
        if (text_w(&FONT_XS,s)>108) fprintf(stderr,"Sound too long: %s\n",s);
        CHECK(text_w(&FONT_XS,s)<=108);
    }
    for (index=0;index<FLUX_PATTERNS;index++) {
        const char *s=flux_pattern_names[index];
        if (text_w(&FONT_XS,s)>107) fprintf(stderr,"Pattern too long: %s\n",s);
        CHECK(text_w(&FONT_XS,s)<=107);
    }
    app_init();
    app_ui_init();
    frame();
    CHECK(!flx_play && flx_ui.page == FLX_LIVE);
    capture("lcd-live-stopped.ppm");

    tap(B_PLAY);
    flx_engine.step = 5;
    frame();
    CHECK(flx_play && flx_ui.step == 5);
    capture("lcd-live.ppm");
    tap(B_SEQ);
    key(9);  /* sixth white key */
    CHECK(flx_ui.page == FLX_STEP && flx_ui.selected == 5);
    capture("lcd-seq.ppm");
    tap(B_LFO);
    capture("lcd-seq-accent.ppm");
    tap(B_PLAY);
    CHECK(!flx_play);
    capture("lcd-seq-stopped.ppm");

    tap(B_GLO);
    CHECK(flx_ui.page == FLX_LIVE);
    capture("lcd-return.ppm");
    tap(B_FX);
    CHECK(flx_ui.page == FLX_TONE);
    capture("lcd-fx.ppm");
    tap(B_ARP);
    CHECK(flx_ui.page == FLX_GEN);
    capture("lcd-arp.ppm");
    tap(B_EDIT);
    CHECK(flx_ui.page == FLX_TIME);
    capture("lcd-edit.ppm");
    tap(B_GLO);
    turn(EN_PRESET,12);
    capture("lcd-sound.ppm");
    turn(EN_ALGO,12);
    capture("lcd-pattern.ppm");
    stress();
    return 0;
}
