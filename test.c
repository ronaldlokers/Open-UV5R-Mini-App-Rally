#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/font.h"
#include "rally.c"

uint32_t gAppsUptimeMs;
static uint32_t keys;
static int active, writes, steps, draws;
static RadioState_t state;
static bool refuse, missing;
static Settings flash;
static const char *channels[] = {"KNAF 1", "RAC TWENTE"};
static uint16_t screen[128][128];

char APP_Side(void) { return active ? 'B' : 'A'; }
const char *APP_ChannelName(void) { return channels[active]; }
bool APP_ChannelMode(void) { return true; }
void APP_SetChannelMode(bool mr) { (void)mr; }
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
static int lock(int n) { assert(n==-1); return 0; }
static uint32_t load(uint32_t k,void *b,uint32_t n) {
    assert(k==RECORD && n==sizeof flash);
    memcpy(b,&flash,n);
    return n;
}
static uint32_t save(uint32_t k,const void *b,uint32_t n) {
    assert(k==RECORD && n==sizeof flash);
    if (refuse) return 0;
    memcpy(&flash,b,n);
    writes++;
    return n;
}
const void *SYS_Feature(uint16_t id,uint16_t rev) {
    static const InputFeature_t in={.down=down};
    static const MenuFeature_t m={.sections=sections,.row=row,.get=get,.put=put,.keylock=lock};
    static const StorageFeature_t st={.load=load,.save=save};
    assert(rev==1);
    if (missing) return NULL;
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
static void tx_test(bool page) {
    uint16_t before[128][128];
    memcpy(before,screen,sizeof screen);
    draws=0;
    state=RADIO_RX_OPEN;
    tick(false);
    assert(!draws);
    state=RADIO_TX;
    tick(false);
    assert(colors[active]==RED && emergency==page);
    assert(!memcmp(before+80,screen+80,48*sizeof screen[0]));
    if(page) assert(!memcmp(before+10,screen+10,118*sizeof screen[0]));
    state=RADIO_RX;
    tick(false);
    assert(!memcmp(before,screen,sizeof screen));
}
int main(void) {
    memset(&flash,'9',sizeof flash);
    enter(); tick(true);
    assert(!emergency && !strcmp(saved.kp,"00") && !strcmp(saved.post,"0"));
    hold(KEY_1); key(KEY_0); key(KEY_MENU); assert(!writes && editing);
    key(KEY_4); key(KEY_MENU);
    hold(KEY_2); key(KEY_4); key(KEY_7); key(KEY_5);
    refuse=true; key(KEY_MENU); assert(failed && writes==1);
    refuse=false; key(KEY_MENU);
    hold(KEY_1); key(KEY_0); key(KEY_4); key(KEY_MENU);
    hold(KEY_2); key(KEY_9); key(KEY_EXIT);
    assert(writes==2);
    enter(); tick(true);
    assert(!strcmp(saved.kp,"04") && !strcmp(saved.post,"475"));
    key(KEY_UP); assert(steps==1);
    key(KEY_AB); tick(false); key(KEY_AB); tick(false);
    assert(!strcmp(names[0],channels[0]) && !strcmp(names[1],channels[1]));
    assert(colors[0]==YELLOW && colors[1]==GREY);
    preview("radio.ppm"); tx_test(false);
    key(KEY_EXIT); tick(false); assert(emergency);
    preview("codes.ppm"); tx_test(true);
    key(KEY_DOWN); assert(!steps);
    key(KEY_AB); tick(false); tx_test(true);
    channels[1]="ABCDEFGHIJKL"; tick(false);
    key(KEY_AB); channels[0]="123456789012"; tick(false);
    assert(!strcmp(names[0],"1234567890") && !strcmp(names[1],"ABCDEFGHIJ"));
    channels[0]=""; tick(false); assert(!strcmp(names[0],"--"));
    hold(KEY_2); key(KEY_1); key(KEY_2); key(KEY_3); key(KEY_4); key(KEY_5); key(KEY_MENU);
    assert(!strcmp(saved.post,"1234"));
    hold(KEY_EXIT); assert(!emergency);
    hold(KEY_EXIT); assert(!emergency);
    assert(key(KEY_MENU)==APPS_EXIT);
    missing=true; enter(); key(KEY_EXIT); tick(false); assert(emergency);
    puts("Host checks passed");
}
