#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/font.h"
#include "rally.c"

char gRadioName[16]="POSTWAGEN 01";
uint32_t gAppsUptimeMs;
static uint32_t keys;
static int active, writes, steps, draws;
static RadioState_t state;
static bool refuse, missing, rate_limit;
static uint32_t next_save;
static Settings flash;
static const char *channels[] = {"KNAF 1", "RAC TWENTE"};
static uint16_t screen[128][128];

static Vfo_t vfo={.freq=14551250,.mod=MOD_FM,.squelch=3};
const Vfo_t *APP_Vfo(void) { return &vfo; }
char *APPS_PutInt(char *b,int n) { return b+sprintf(b,"%d",n); }
static bool memory=true;
int APP_Channel(void) { return memory ? active : -1; }
bool RADIO_Carrier(void) { return state==RADIO_RX_OPEN; }
uint16_t RADIO_Rssi(void) { return 142; }
char *UI_FormatDec(char *b,uint32_t n,uint8_t digits) {
    sprintf(b,"%0*u",digits,n);
    return b;
}
char APP_Side(void) { return active ? 'B' : 'A'; }
const char *APP_ChannelName(void) { return channels[active]; }
bool APP_ChannelMode(void) { return memory; }
void APP_SetChannelMode(bool mr) { memory=mr; }
void APP_Step(int dir) { steps += dir; }
RadioState_t RADIO_State(void) { return state; }
static uint32_t down(void) { return keys; }
static int sections(void) { return 1; }
static int row(int s,int r) { return s || r ? -1 : 7; }
static bool get(int id,SetRow_t *o) {
    *o = (SetRow_t){.name="A/B",.kind=SETK_LIST,.a=2};
    return id==7;
}
static const char *put(int id,const char *v) {
    assert(id==7);
    active = *v-'0';
    return NULL;
}
static bool locked;
static int battery=87;
static uint16_t theme_rx=COLOR_RX, theme_bar=COLOR_BAR, theme_text=WHITE;
static uint16_t theme_color(unsigned role) {
    switch (role) {
        case THEME_ACCENT: return THEME_DEFAULT_ACCENT;
        case THEME_RX: return theme_rx;
        case THEME_TX: return THEME_DEFAULT_TX;
        case THEME_DIM: return THEME_DEFAULT_DIM;
        case THEME_BAR: return theme_bar;
        case THEME_TEXT: return theme_text;
        default: assert(0);
    }
}
uint8_t BATTERY_Raw(void) { return battery>=0; }
uint8_t BATTERY_Percent(void) { return battery; }
static int lock(int n) { assert(n==-1); return locked; }
static uint32_t load(uint32_t k,void *b,uint32_t n) {
    assert(k==RECORD && n==sizeof flash);
    memcpy(b,&flash,n);
    return n;
}
static uint32_t save(uint32_t k,const void *b,uint32_t n) {
    assert(k==RECORD && n==sizeof flash);
    if (refuse || (rate_limit && gAppsUptimeMs < next_save)) return 0;
    next_save = ((gAppsUptimeMs + APPDATA_GAP_MS + 999u) / 1000u) * 1000u;
    memcpy(&flash,b,n);
    writes++;
    return n;
}
const void *SYS_Feature(uint16_t id,uint16_t rev) {
    static const ThemeFeature_t theme={.get=theme_color};
    static const InputFeature_t in={.down=down};
    static const MenuFeature_t m={.sections=sections,.row=row,.get=get,.put=put,.keylock=lock};
    static const StorageFeature_t st={.load=load,.save=save};
    assert(rev==1);
    if (missing) return NULL;
    if (id==SYS_FEATURE_THEME) return &theme;
    if (id==SYS_FEATURE_INPUT) return &in;
    if (id==SYS_FEATURE_MENU) return &m;
    assert(id==SYS_FEATURE_STORE);
    return &st;
}
void ST7735S_FillRect(uint8_t x,uint8_t y,uint8_t w,uint8_t h,uint16_t c) {
    assert(x+w<=128 && y+h<=128);
    ++draws;
    for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) screen[j][i]=c;
}
static int icon_x, icon_y, pixel;
void ST7735S_SetWindow(uint8_t x,uint8_t y,uint8_t w,uint8_t h) {
    assert(w==9 && h==9 && x+w<=128 && y+h<=128);
    ++draws;
    icon_x=x;
    icon_y=y;
    pixel=0;
}
void ST7735S_PushPixel(uint16_t color) {
    assert(pixel<81);
    screen[icon_y+pixel/9][icon_x+pixel%9]=color;
    ++pixel;
}
void ST7735S_End(void) { assert(pixel==81); }
uint8_t UI_PrintString(const char *s,uint8_t x,uint8_t y,uint16_t fg,uint16_t bg,uint8_t z) {
    assert(x+strlen(s)*6*z<=128 && y+8*z<=128);
    while (*s) {
        int c=*s++;
        if(c>='a' && c<='z') c-=32;
        if(c<FONT_FIRST || c>FONT_LAST) c='?';
        ST7735S_FillRect(x,y,6*z,8*z,bg);
        for(int i=0;i<5;i++) for(int j=0;j<7;j++)
            if(gFont5x7[c-FONT_FIRST][i] & (1<<j))
                ST7735S_FillRect(x+i*z,y+j*z,z,z,fg);
        x+=6*z;
    }
    return x;
}
static void preview(const char *path) {
    FILE *f=fopen(path,"wb");
    assert(f);
    fprintf(f,"P6\n128 128\n255\n");
    for(int y=0;y<128;y++) for(int x=0;x<128;x++) {
        unsigned c=screen[y][x];
        fputc((c>>11)*255/31,f);
        fputc(((c>>5)&63)*255/63,f);
        fputc((c&31)*255/31,f);
    }
    assert(!fclose(f));
}
static void hold(KEY_Code_t k) {
    keys=INPUT_BIT(k);
    key(k);
    gAppsUptimeMs+=501;
    tick(false);
    keys=0;
}
static void check_status(void) {
    for(unsigned y=0;y<UI_BAR_H;y++) for(int x=0;x<128;x++)
        assert(screen[y][x]!=BLACK);
    for(int x=0;x<128;x++)
        assert(screen[0][x]==theme_bar && screen[UI_BAR_H][x]==BLACK);
}
static void check_badge(void) {
    check_status();
    const Icon_t *side=active ? &ICON_SIDE_B : &ICON_SIDE_A;
    for(int y=0;y<side->h;y++) for(int x=0;x<side->w;x++) {
        bool on=side->bits[y*2+x/8] & (0x80 >> (x%8));
        assert(screen[(emergency ? 1 : 16)+y][2+x]==(on ? COLOR_ACCENT : (emergency ? theme_bar : BLACK)));
    }
}
static void check_footer(const char *left, const char *right) {
    uint16_t actual[14][128];
    memcpy(actual,screen+114,sizeof actual);
    ST7735S_FillRect(0,114,128,14,ORANGE);
    UI_PrintString(left,1,117,BLACK,ORANGE,1);
    UI_PrintString(right,127-6*strlen(right),117,BLACK,ORANGE,1);
    assert(!memcmp(actual,screen+114,sizeof actual));
}
static void activity_test(bool page) {
    uint16_t before[128][128];
    memcpy(before,screen,sizeof screen);
    draws=0;
    tick(false);
    assert(!draws);
    RadioState_t activity[] = {RADIO_RX_OPEN, RADIO_TX};
    for (int i=0;i<2;i++) {
        state=activity[i];
        tick(false);
        uint16_t expected=state==RADIO_TX ? RED : GREEN;
        assert(shown_color==expected && emergency==page);
        const Icon_t *icon=state==RADIO_TX ? &ICON_STATE_TX : &ICON_STATE_RX;
        int left=page ? 84 : 95, top=page ? 1 : 17;
        int first=page ? 2 : 38, end=page ? 10 : 54;
        int start_x=page ? 14 : 10, end_x=page ? 74 : 128;
        int pixels=0;
        for(int y=0;y<128;y++) for(int x=0;x<128;x++) {
            if(!page && y>=17 && y<26 && x>=105) continue;
            int row=y-top, col=x-left;
            if(row>=0 && row<icon->h && col>=0 && col<icon->w) {
                bool on=icon->bits[row*2+col/8] & (0x80 >> (col%8));
                assert(screen[y][x]==(on ? expected : (page ? theme_bar : BLACK)));
            } else if(y>=first && y<end && x>=start_x && x<end_x &&
                      before[y][x]==(memory ? theme_text : WHITE)) {
                assert(screen[y][x]==expected);
                ++pixels;
            } else assert(screen[y][x]==before[y][x]);
        }
        assert(pixels);
        if(!page) {
            assert(screen[25][105]==expected);
            assert(screen[25][123]==(state==RADIO_TX ? RED : THEME_DEFAULT_FAINT));
        }
        if(memory && !active && !page && state==RADIO_RX_OPEN) preview("radio-rx.ppm");
        if(memory && !active && page && state==RADIO_TX) preview("codes-tx.ppm");
        state=RADIO_RX;
        tick(false);
        assert(!memcmp(before,screen,sizeof screen));
    }
}
static void vfo_test(void) {
    uint16_t before[128][128];
    memcpy(before,screen,sizeof screen);
    key(KEY_VM); tick(false);
    assert(!memory && !strcmp(shown,"145.51250"));
    if (!emergency) {
        for(int y=17;y<25;y++) for(int x=34;x<94;x++) assert(screen[y][x]==BLACK);
        assert(screen[38][14]==WHITE);
    }
    check_badge();
    preview(emergency ? "codes-vfo.ppm" : "radio-vfo.ppm");
    activity_test(emergency);
    vfo.freq=129650000; tick(false); assert(!strcmp(shown,"1296.5000"));
    vfo.freq=14551250; key(KEY_VM); tick(false);
    assert(memory && !memcmp(before,screen,sizeof screen));
}
int main(void) {
    assert(!strcmp(display_number("04"),"4"));
    assert(!strcmp(display_number("007"),"7"));
    assert(!strcmp(display_number("000"),"0"));
    assert(!strcmp(display_number("105"),"105"));
    memset(&flash,'9',sizeof flash);
    enter(); tick(true);
    assert(!emergency && !strcmp(saved.kp,"00") && !strcmp(saved.post,"000"));
    flash=(Settings){"12","7"}; enter(); assert(!strcmp(saved.post,"007"));
    flash=(Settings){"12","75"}; enter(); assert(!strcmp(saved.post,"075"));
    flash=(Settings){"12","1234"}; enter();
    assert(!strcmp(saved.post,"000") && !strcmp(saved.kp,"12") && !writes);
    hold(KEY_1); key(KEY_MENU); assert(!writes && editing);
    key(KEY_4); key(KEY_MENU);
    assert(!editing && !strcmp(saved.kp,"04"));
    hold(KEY_2); key(KEY_MENU); assert(editing && writes==1);
    key(KEY_4); key(KEY_7);
    assert(editing && !strcmp(draft,"47_") && writes==1);
    key(KEY_5);
    refuse=true; key(KEY_MENU); assert(save_state==RETRY && writes==1);
    gAppsUptimeMs+=6000; tick(false); assert(save_state==FAILED && writes==1);
    refuse=false; key(KEY_MENU);
    hold(KEY_1); key(KEY_0); key(KEY_4); key(KEY_MENU);
    hold(KEY_2); key(KEY_9); key(KEY_EXIT);
    assert(writes==2);
    enter(); tick(true);
    assert(!strcmp(saved.kp,"04") && !strcmp(saved.post,"475"));
    assert(screen[2][1]==WHITE);
    check_badge();
    key(KEY_UP); assert(steps==1);
    key(KEY_AB); tick(false);
    assert(active && !strcmp(shown,channels[1]));
    check_badge();
    vfo_test();
    vfo.freq=130000001; tick(false);
    activity_test(false);
    vfo.freq=14551250;
    key(KEY_AB); tick(false);
    assert(!active && !strcmp(shown,channels[0]) && shown_color==theme_text);
    channels[0]="ABCDEFGHIJKL"; tick(false);
    assert(!strcmp(shown,channels[0]) && screen[46][11]==theme_text);
    channels[0]="KNAF 1"; tick(false);
    assert(screen[80][0]==ORANGE && screen[65][32]==ORANGE);
    preview("radio.ppm"); activity_test(false);
    uint16_t settings[8][128];
    memcpy(settings,screen+65,sizeof settings);
    vfo.narrow=true; tick(false);
    assert(memcmp(settings,screen+65,sizeof settings));
    vfo.narrow=false; vfo.power=POWER_LOW; tick(false);
    assert(memcmp(settings,screen+65,sizeof settings));
    vfo.power=POWER_HIGH; vfo.squelch=9; tick(false);
    assert(memcmp(settings,screen+65,sizeof settings));
    vfo.squelch=3; vfo.rx_only=true; tick(false);
    assert(memcmp(settings,screen+65,sizeof settings));
    vfo.rx_only=false; tick(false);
    assert(!memcmp(settings,screen+65,sizeof settings));
    char text[16];
    format_frequency(text,14551250); assert(!strcmp(text,"145.5125"));
    format_frequency(text,130000001); assert(!strcmp(text,"1300.00001"));
    uint16_t rx[8][128];
    memcpy(rx,screen+17,sizeof rx);
    vfo.tx_freq=14501250; state=RADIO_TX; tick(false);
    int freq_changed=0;
    for(int y=0;y<8;y++) freq_changed |= memcmp(rx[y]+34,screen[y+17]+34,60*sizeof(uint16_t));
    assert(freq_changed);
    state=RADIO_RX; tick(false); assert(!memcmp(rx,screen+17,sizeof rx));
    keys=INPUT_BIT(KEY_MENU);
    key(KEY_MENU); tick(false); assert(!emergency);
    keys=0; tick(false); assert(emergency);
    locked=true; battery=100; tick(false);
    assert(screen[4][99]==WHITE && screen[3][121]==COLOR_RX);
    assert(screen[2][14]==theme_text && screen[2][74]==COLOR_BAR);
    check_badge();
    for(int y=UI_BAR_H;y<15;y++) for(int x=0;x<128;x++)
        assert(screen[y][x]==BLACK);
    assert(codes[1].color==YELLOW && codes[2].color==ORANGE);
    assert(screen[113][0]==BLACK && screen[114][0]==ORANGE && screen[127][127]==ORANGE);
    check_footer("KP 4","POST 475");
    preview("codes.ppm"); activity_test(true);
    channels[0]="ABCDEFGHIJKL"; tick(false);
    assert(screen[4][99]==WHITE && screen[3][121]==COLOR_RX);
    check_badge();
    channels[0]="KNAF 1";
    locked=false; battery=-1; tick(false);
    assert(screen[4][99]==COLOR_BAR && screen[3][112]==COLOR_BAR);
    for (battery=0;battery<=100;battery++) {
        tick(false);
        assert(screen[1][110]==(battery<=25 ? COLOR_TX : COLOR_DIM));
        uint16_t fill=battery<=25 ? COLOR_TX : COLOR_RX;
        for(int i=0;i<4;i++) assert(screen[3][112+3*i]==(battery>25*i ? fill : COLOR_BAR));
    }
    theme_bar=0x2910; tick(true);
    check_badge();
    assert(screen[2][74]==theme_bar && screen[4][99]==theme_bar);
    theme_bar=COLOR_BAR; tick(true);
    theme_rx=0x07ff; battery=67; tick(false);
    assert(screen[3][112]==theme_rx);
    theme_rx=COLOR_RX; battery=87; tick(false);
    hold(KEY_2); key(KEY_7); state=RADIO_RX_OPEN; key(KEY_MENU); tick(false);
    check_footer("KP 4","POST WACHT");
    key(KEY_EXIT); state=RADIO_RX; tick(false);
    check_footer("KP 4","POST 475");
    key(KEY_DOWN); assert(!steps);
    key(KEY_AB); tick(false); assert(active && !strcmp(shown,channels[1]));
    check_badge();
    vfo.tx_freq=0; vfo_test();
    activity_test(true);
    key(KEY_AB); tick(false); assert(!active && !strcmp(shown,channels[0]));
    channels[0]="123456789012"; tick(false);
    assert(!strcmp(shown,"1234567890"));
    channels[0]=""; tick(false); assert(!strcmp(shown,"--"));
    hold(KEY_2); key(KEY_1); key(KEY_2); key(KEY_3); key(KEY_4); key(KEY_5); key(KEY_MENU);
    assert(!strcmp(saved.post,"123"));
    hold(KEY_EXIT); assert(!emergency);
    hold(KEY_EXIT); assert(!emergency);
    key(KEY_MENU); tick(false); assert(emergency);
    key(KEY_MENU); tick(false); assert(!emergency);
    keys=INPUT_BIT(KEY_MENU); assert(key(KEY_MENU)==APPS_STAY);
    gAppsUptimeMs+=500; assert(tick(false)==APPS_EXIT && !emergency);
    keys=0;
    enter();
    hold(KEY_2); key(KEY_7); key(KEY_MENU);
    assert(!editing && !strcmp(flash.post,"007"));
    enter(); assert(!strcmp(display_number(saved.post),"7"));
    hold(KEY_2); key(KEY_4); key(KEY_2); key(KEY_MENU);
    assert(!editing && !strcmp(flash.post,"042"));
    enter(); assert(!strcmp(display_number(saved.post),"42"));
    int previous=writes;
    hold(KEY_2); key(KEY_0); key(KEY_4); key(KEY_2); key(KEY_MENU);
    assert(!editing && writes==previous);
    rate_limit=true;
    gAppsUptimeMs=next_save;
    hold(KEY_1); key(KEY_5); key(KEY_MENU);
    hold(KEY_2); key(KEY_5); key(KEY_MENU);
    tick(false);
    assert(editing && writes==previous+1);
    state=RADIO_RX_OPEN;
    gAppsUptimeMs+=6000; tick(false); assert(writes==previous+1);
    state=RADIO_RX; tick(false);
    assert(!editing && writes==previous+2);
    enter();
    assert(!strcmp(saved.kp,"05") && !strcmp(saved.post,"005"));
    gAppsUptimeMs=next_save;
    hold(KEY_2); key(KEY_4); key(KEY_2); key(KEY_MENU);
    hold(KEY_1); key(KEY_4); key(KEY_2); key(KEY_MENU);
    tick(false); key(KEY_EXIT);
    gAppsUptimeMs+=6000; tick(false);
    enter(); assert(!strcmp(saved.kp,"05") && !strcmp(saved.post,"042"));
    hold(KEY_1); key(KEY_4); key(KEY_2); key(KEY_MENU);
    enter(); assert(!strcmp(saved.kp,"42") && !strcmp(saved.post,"042"));
    gAppsUptimeMs=next_save;
    hold(KEY_2); key(KEY_8); state=RADIO_TX; key(KEY_MENU);
    assert(save_state==WAIT_IDLE && !strcmp(flash.post,"042"));
    state=RADIO_RX; tick(false); assert(!editing && !strcmp(flash.post,"008"));
    missing=true; enter(); key(KEY_MENU); tick(false); assert(emergency);
    assert(screen[3][112]==COLOR_RX);
    check_status();
    check_footer("KP 0","POST 0");
    assert(key(KEY_EXIT)==APPS_EXIT);
    puts("Host checks passed");
}
