/* Dragonfly, 240 x 240. Included by app.c after the FM-1 drawing API.
   No frame buffer in the app. The largest band is 240 x 122. */
#pragma once

#define DF_BLACK  RGB(22, 28, 26)
#define DF_CREAM  RGB(245, 237, 207)
#define DF_RUST   RGB(188, 54, 17)
#define DF_GREY   RGB(69, 74, 64)
#define DF_REST   RGB(168, 168, 146)
#define DF_INK    RGB(7, 21, 24)
#define DF_MINT   RGB(100, 255, 197)
#define DF_BLUE   RGB(98, 206, 255)
#define DF_GOLD   RGB(255, 166, 82)
#define DF_PALE   RGB(225, 245, 239)
#define DF_DIM    RGB(164, 195, 195)

static const char *df_num(int n, char buf[12], const char *suffix)
{
    char *s = buf + 11;
    int neg = n < 0;
    *s = 0;
    if (*suffix) *--s = *suffix;
    if (neg) n = -n;
    do { *--s = (char)('0' + n % 10); n /= 10; } while (n);
    if (neg) *--s = '-';
    return s;
}

static const char *df_note(int midi, char buf[12])
{
    const char *s = flx_names[midi % 12];
    int n = 0;
    while (*s) buf[n++] = *s++;
    buf[n++] = (char)('0' + midi / 12 - 1);
    buf[n] = 0;
    return buf;
}

/* Measure the actual, proportional platform font before choosing a face.
   Bound the last resort too, including unknown device status messages. */
static void df_text(int x, int y, int w, const felucca_font_t *font,
                    const char *s, uint16_t colour, int right)
{
    char tmp[32];
    int width = text_w(font, s);
    if (width > w) { font = &FONT_B; width = text_w(font, s); }
    if (width > w) { font = &FONT_XS; width = text_w(font, s); }
    if (width > w) {
        int n = 0;
        while (*s && n < 30) {
            tmp[n++] = *s++; tmp[n] = 0;
            if (text_w(font, tmp) > w) { tmp[--n] = 0; break; }
        }
        s = tmp;
        width = text_w(font, s);
    }
    cv_text(right ? x + w - width : x, y, font, s, colour);
}

void app_say(const char *a, const char *b)
{
    int n = 0;
    while (a && *a && n < 30) flx_ui.message[n++] = *a++;
    if (b && *b && n && n < 30) flx_ui.message[n++] = ' ';
    while (b && *b && n < 30) flx_ui.message[n++] = *b++;
    flx_ui.message[n] = 0;
    flx_ui.alert = n > 0;
    flx_ui.alert_at = plat_ms();
    flx_ui.redraw |= DF_TITLE;
}

static void df_header(void)
{
    static const char *const names[] = {"LIVE", "FX", "ARP", "EDIT", "SEQ"};
    int seq = flx_ui.page == FLX_STEP;
    cv_begin(240, 30, seq ? DF_INK : DF_BLACK);
    if (flx_ui.alert) df_text(8, 7, 224, &FONT_B, flx_ui.message, DF_GOLD, 0);
    else {
        int y;
        df_text(8, 3, 112, &FONT_M, APP_NAME, seq ? DF_PALE : DF_CREAM, 0);
        df_text(122, 8, 48, &FONT_B, APP_TAGLINE, seq ? DF_DIM : DF_CREAM, 0);
        if (flx_play) {
            for (y = 0; y < 11; ++y)
                cv_rect(177, 9+y, 1 + (y < 6 ? y : 10-y)*2, 1, DF_MINT);
        } else cv_rect(178, 11, 8, 8, DF_DIM);
        df_text(192, 7, 40, &FONT_B, names[flx_ui.page], seq ? DF_MINT : DF_GOLD, 1);
    }
    cv_blit(0, 0);
}

/* Bold, chamfered figures stay legible in motion. Each figure is 36 x 54. */
static void df_digit(int x, int top, int n)
{
    static const uint8_t masks[10] = {119,36,93,109,46,107,123,37,127,111};
    int y, bits = masks[n];
    if (n == 1) {
        cv_rect(x+16,top,10,54,DF_BLACK);
        for (y=0; y<8; ++y) cv_rect(x+14-y,top+y,2+y,1,DF_BLACK);
        cv_rect(x+7,top+8,9,6,DF_BLACK);
        cv_rect(x+6,top+46,29,8,DF_BLACK);
        return;
    }
    /* Three horizontal strokes and two vertical pairs. */
    for (y=0;y<54;++y) {
        int row = top+y, edge = y < 27 ? y : 53-y;
        int inset = edge < 6 ? 6-edge : 0;
        int horiz = (y<9 && (bits&1)) || (y>=23 && y<31 && (bits&8)) ||
                    (y>=45 && (bits&64));
        if (horiz) {
            cv_rect(x+inset, row, 36-2*inset, 1, DF_BLACK);
        } else {
            if (bits & (y<27 ? 2 : 16)) cv_rect(x+inset,row,10-inset,1,DF_BLACK);
            if (bits & (y<27 ? 4 : 32)) cv_rect(x+26,row,10-inset,1,DF_BLACK);
        }
    }
}

/* Four faceted wings, a pair of eyes and a segmented tail. */
static void df_fly(void)
{
    int side, k, cx = 185;
    for (side=-1; side<=1; side+=2) {
        for (k=4;k<=45;++k) {
            int x=cx+side*k, y, t=k-4;
            int span=k<13 ? 3+t*2/3 : k>37 ? 10-(k-37) : 9;
            int top=40-t*2/5-span/2;
            int lower=44+(k*k)/130;
            /* Diagonal joints between four panels on each wing. */
            for (y=0;y<span;++y) {
                int cut=k-y/3;
                if (cut!=12 && cut!=23 && cut!=34)
                    cv_rect(x,top+y,1,1,k>36 && y<2 ? DF_RUST : DF_BLACK);
                cut=k+y/3;
                if (k<41 && cut!=14 && cut!=24 && cut!=34)
                    cv_rect(x,lower+y,1,1,k>34 && y<2 ? DF_RUST : DF_BLACK);
            }
        }
        cv_rect(cx+side*2-1,32,3,4,DF_RUST);
    }
    cv_rect(cx-2,37,5,10,DF_BLACK);
    cv_rect(cx-1,47,3,2,DF_RUST);
    for (k=0;k<7;++k) cv_rect(cx-1,50+4*k,3,3,DF_BLACK);
    cv_rect(cx-1,78,3,3,DF_RUST);
}

static void df_key(const FluxParams *p, int x, int y, int w, uint16_t colour)
{
    char t[20], name[12];
    const char *s = df_note(12*(p->octave+1)+p->root, name);
    int i=0;
    while (*s) t[i++]=*s++;
    t[i++]=' ';
    s=flx_modes[p->scale];
    while (*s) t[i++]=*s++;
    t[i]=0;
    df_text(x,y,w,&FONT_B,t,colour,1);
}

static void df_main(const FluxParams *p)
{
    char num[12];
    int live=flx_ui.page==FLX_LIVE;
    cv_begin(240,90,DF_CREAM);
    df_key(p,129,4,103,DF_BLACK);
    df_text(8,4,110,&FONT_B,live ? "DENSITY" : flx_ui.page==FLX_TONE ? "CUTOFF" :
            flx_ui.page==FLX_GEN ? "GENERATOR" : "TIMING",DF_GREY,0);
    if (live) {
        df_digit(9,25,p->density/10);
        df_digit(51,25,p->density%10);
        cv_text(92,57,&FONT_M,"/16",DF_GREY);
        df_fly();
    } else {
        int time=flx_ui.page==FLX_TIME;
        const char *name = flx_ui.page==FLX_TONE ? df_num(p->cutoff,num,"%") :
                           time ? "LOOP LENGTH" : flx_styles[p->style];
        df_text(8,27,224,&FONT_L,name,DF_BLACK,0);
        df_text(8,65,137,&FONT_B,time ? "STEPS" : "DENSITY",DF_GREY,0);
        df_text(150,59,82,&FONT_M,df_num(time ? p->length : p->density,num,""),DF_RUST,1);
    }
    cv_blit(0,30);
}

static void df_banks(const FluxParams *p)
{
    cv_begin(240,24,DF_CREAM);
    df_text(8,3,108,&FONT_B,flux_sound_names[p->sound],DF_BLACK,0);
    cv_rect(120,5,1,12,DF_REST);
    df_text(125,3,107,&FONT_B,flx_ui.generated ? "GENERATED" :
            flux_pattern_names[flx_ui.pattern],DF_GREY,1);
    cv_blit(0,120);
}

static int df_x(int i, int seq)
{
    return (seq ? 26 : 8) + i*(seq ? 13 : 14) + i/4;
}

static void df_rhythm(const FluxParams *p)
{
    int i;
    cv_begin(240,36,DF_CREAM);
    for (i=0;i<p->length;++i) {
        const FluxStep *s=&flx_view[i];
        int x=df_x(i,0), h=s->on ? (s->accent ? 31 : 21) : 5;
        cv_rect(x,34-h,11,h,s->on ? DF_BLACK : DF_REST);
        if (s->on && s->slide) cv_rect(x-4,29,4,3,DF_BLACK);
        if (s->on && s->ratchet>1) cv_rect(x+5,34-h,1,h-4,DF_CREAM);
    }
    cv_blit(0,144);
}

static void df_step_info(const FluxParams *p)
{
    int i=flx_ui.selected;
    const FluxStep *s=&flx_view[i];
    char index[8]="STEP 00";
    index[5]=(char)('0'+(i+1)/10);
    index[6]=(char)('0'+(i+1)%10);
    cv_begin(240,28,DF_INK);
    cv_rect(8,0,224,1,RGB(42,69,73));
    cv_text(8,7,&FONT_B,index,DF_PALE);
    df_text(72,7,54,&FONT_B,i>=p->length ? "OUT" : !s->on ? "REST" :
            s->accent ? "ACCENT" : "ON",DF_GOLD,0);
    df_key(p,129,7,103,DF_MINT);
    cv_blit(0,30);
}

/* Fold the grid to scale degrees. Eight rows in minor, six in pentatonic,
   thirteen in chromatic. The top row repeats the root an octave higher. */
static void df_roll(const FluxParams *p)
{
    int rows=p->scale==6 ? 13 : p->scale==3 ? 6 : 8;
    int r, i;
    cv_begin(240,122,DF_INK);
    for (r=0;r<rows;++r) {
        int note = r ? flux_scale[p->scale][rows-1-r] : 12;
        int y=r*120/rows, h=(r+1)*120/rows-y-1;
        const char *key=flx_names[(p->root+note)%12];
        const felucca_font_t *font = rows==13 ? &FONT_T : &FONT_XS;
        if (rows!=13 || r%2==0)
            cv_text(21-text_w(font,key),y+(rows==13?0:1),font,key,note%12?DF_DIM:DF_MINT);
        for (i=0;i<16;++i) {
            const FluxStep *s=&flx_view[i];
            int x=df_x(i,1), selected=i==flx_ui.selected;
            int hit = s->on && i<p->length && flx_pitch(p,s)==note;
            uint16_t bg = i>=p->length ? RGB(12,28,31) :
                selected ? RGB(70,82,73) : i%4 ? RGB(27,52,56) : RGB(39,72,76);
            cv_rect(x,y,11,h,hit ? (s->accent?DF_MINT:DF_BLUE) : bg);
            if (hit && s->accent) cv_rect(x+4,y+2,3,h-4,DF_INK);
            if (selected && flx_pitch(p,s)==note) {
                cv_rect(x,y,11,2,DF_GOLD);
                cv_rect(x,y+h-2,11,2,DF_GOLD);
            }
        }
    }
    cv_blit(0,58);
}

static void df_cursor(const FluxParams *p, int step, int seq)
{
    int i;
    cv_begin(240,7,seq ? DF_INK : DF_CREAM);
    for (i=0;i<p->length;++i) {
        int x=df_x(i,seq);
        if (i==step) cv_rect(x,0,11,6,seq ? DF_GOLD : DF_RUST);
        else if (!(i%4)) cv_rect(x,0,11,2,seq ? DF_DIM : DF_BLACK);
    }
    cv_blit(0,180);
}

static void df_value(int x, int w, const char *key, const char *value, int seq, int accent)
{
    df_text(x,6,w,&FONT_B,key,seq ? DF_DIM : DF_GREY,0);
    df_text(x,23,w,&FONT_M,value,seq ? DF_PALE : accent ? DF_RUST : DF_BLACK,0);
}

static void df_footer(const FluxParams *p)
{
    static const char *const feel[] = {"SPARSE","GROOVE","BUSY"};
    static const char *const drift[] = {"TIGHT","LOOSE","WILD"};
    static const char *const dir[] = {"FWD","REV","PING","RANDOM"};
    static const char *const rate[] = {"1/8","1/16","1/32"};
    const FluxStep *s=&flx_view[flx_ui.selected];
    int seq=flx_ui.page==FLX_STEP;
    char b[12];
    cv_begin(240,53,seq ? DF_INK : DF_CREAM);
    cv_rect(8,1,224,2,seq ? RGB(42,69,73) : DF_BLACK);
    switch (flx_ui.page) {
    case FLX_LIVE:
        df_value(8,68,"EVOLVE",df_num(p->evolve,b,"%"),0,0);
        df_value(87,68,"SWING",df_num(p->swing,b,"%"),0,0);
        df_value(168,64,"BPM",df_num(p->bpm,b,""),0,1);
        break;
    case FLX_STEP: {
        const char *lock=df_num(s->lock,b,"");
        if (s->lock>0) { --lock; b[lock-b]='+'; }
        df_value(180,52,"LOCK",lock,1,0);
        df_value(8,47,"PITCH",df_note(s->note,b),1,0);
        df_value(60,62,"CHANCE",df_num(s->chance,b,"%"),1,0);
        df_value(127,49,"RATCH",df_num(s->ratchet,b,"X"),1,0);
        break;
    }
    case FLX_GEN:
        df_value(8,53,"STYLE",flx_styles[p->style],0,0);
        df_value(65,52,"FEEL",feel[flx_feel(p->density)],0,0);
        df_value(122,52,"DRIFT",drift[p->drift],0,0);
        df_value(179,53,"SEED",df_num(p->seed,b,""),0,1);
        break;
    case FLX_TIME:
        df_value(8,53,"LENGTH",df_num(p->length,b,""),0,0);
        df_value(65,52,"DIR",dir[p->direction],0,0);
        df_value(122,52,"RATE",rate[p->rate],0,0);
        df_value(179,53,"GATE",df_num(p->gate,b,"%"),0,1);
        break;
    default:
        df_value(8,53,"CUTOFF",df_num(p->cutoff,b,""),0,0);
        df_value(65,52,"RES",df_num(p->resonance,b,""),0,0);
        df_value(122,52,"DECAY",df_num(p->decay,b,""),0,0);
        df_value(179,53,"DRIVE",df_num(p->drive,b,""),0,1);
        break;
    }
    cv_blit(0,187);
}

void app_ui_init(void)
{
    flx_ui.keys=flx_ui.buttons=0;
    flx_ui.page=FLX_LIVE;
    flx_ui.selected=flx_ui.armed=flx_ui.alert=0;
    flx_ui.redraw=DF_ALL;
    plat_glow(1);
}

void app_frame(void)
{
    uint32_t flags, bar;
    int step, seq, dirty;
    const FluxParams *p=&flx_params;
    flx_controls();
    flags=plat_lock();
    step=flx_play ? flx_engine.step : -1;
    bar=flx_engine.bar;
    plat_unlock(flags);
    seq=flx_ui.page==FLX_STEP;
    dirty=flx_ui.redraw;
    if (flx_ui.alert && plat_ms()-flx_ui.alert_at>=1350u) {
        flx_ui.alert=0;
        dirty|=DF_TITLE;
    }
    if (step!=flx_ui.step) dirty|=DF_CURSOR;
    if (bar!=flx_ui.bar && p->evolve) dirty|=DF_GRID;
    if (dirty&DF_GRID) {
        flux_pattern(p,bar,flx_view);
        if (seq) dirty|=DF_MAIN|DF_FOOT;
    }
    if (dirty&DF_TITLE) df_header();
    if (seq) {
        if (dirty&DF_MAIN) df_step_info(p);
        if (dirty&DF_GRID) df_roll(p);
    } else {
        if (dirty&DF_MAIN) df_main(p);
        else if (dirty&DF_DIGITS) {
            cv_begin(80,54,DF_CREAM);
            df_digit(1,0,p->density/10);
            df_digit(43,0,p->density%10);
            cv_blit(8,55);
        }
        if (dirty&DF_BANK) df_banks(p);
        if (dirty&DF_GRID) df_rhythm(p);
    }
    if (dirty&DF_CURSOR) df_cursor(p,step,seq);
    if (dirty&DF_FOOT) df_footer(p);
    flx_ui.step=step;
    flx_ui.bar=bar;
    flx_ui.redraw=0;
}
