#include "app/userapp.h"

#define APP_HOME 1
#define APP_VERSION "1.0"
#define RECORD 0x4C515201u
enum { BLACK=0, WHITE=0xffff, YELLOW=0xffe0, GREY=0x8410, LIGHT=0xc618,
       RED=0xf800, ORANGE=0xfc00 };

// Provisional wording only. Verify with rally officials before use.
static const struct { const char *code, *description, *instruction; uint16_t color; } codes[] = {
    {"0", "DEELS OP PROEF", "NOG GEEN HULP", WHITE},
    {"10", "PROEF VERSPERD", "WACHT OP BERICHT", YELLOW},
    {"100", "ONGEVAL LETSEL", "HULP VERLENEN", ORANGE},
    {"1000", "ERNSTIG LETSEL", "ABSOLUUT HELPEN", RED},
    {"BRAVO", "BRAND/BEKNELD", "TOEVOEGEN CODE", RED}
};

typedef struct { char kp[3], post[5]; } Settings;
static Settings saved;
static const StorageFeature_t *store;
static const MenuFeature_t *menu;
static const InputFeature_t *input;
static int ab;
static bool emergency, redraw, bar, failed;
static char names[2][11], draft[5];
static unsigned editing, count;
static KEY_Code_t pending;
static uint32_t started;
static uint16_t colors[2];

static unsigned length(const char *s)
{
    unsigned n = 0;
    while (s[n]) ++n;
    return n;
}

static bool digits(const char *s, unsigned min, unsigned max)
{
    unsigned n = 0;
    while (n < max && s[n] >= '0' && s[n] <= '9') ++n;
    return n >= min && !s[n];
}

static void confirm(void)
{
    if (!count || (editing == 1 && count != 2)) return;
    Settings next = saved;
    char *dst = editing == 1 ? next.kp : next.post;
    bool changed = false;
    for (unsigned i = 0; i <= count; ++i) {
        if (dst[i] != draft[i]) changed = true;
        dst[i] = draft[i];
    }
    if (changed && (!store || RADIO_State() != RADIO_RX ||
        store->save(RECORD, &next, sizeof next) != sizeof next)) {
        failed = true;
        return;
    }
    saved = next;
    editing = 0;
}

static int find_ab(void)
{
    if (!menu) return -1;
    for (int s = 0; s < menu->sections(); ++s) {
        int id;
        for (int r = 0; (id = menu->row(s, r)) >= 0; ++r) {
            SetRow_t row;
            if (menu->get(id, &row) && row.kind == SETK_LIST && row.a == 2 &&
                row.name[0]=='A' && row.name[1]=='/' && row.name[2]=='B' && !row.name[3])
                return id;
        }
    }
    return -1;
}

static void enter(void)
{
    store = SYS_Feature(SYS_FEATURE_STORE, 1);
    menu = SYS_Feature(SYS_FEATURE_MENU, 1);
    input = SYS_Feature(SYS_FEATURE_INPUT, 1);
    ab = find_ab();
    if (!store || store->load(RECORD, &saved, sizeof saved) != sizeof saved ||
        !digits(saved.kp, 2, 2) || !digits(saved.post, 1, 4))
        saved = (Settings){"00", "0"};
    memset(names, 0, sizeof names);
    emergency = false;
    editing = 0;
    pending = KEY_INVALID;
    redraw = true;
}

// The app callback receives base keys only. Observe holds without claiming contacts.
static void finish_press(bool held)
{
    if (pending == KEY_ACT_EXIT) {
        emergency = !held && !emergency;
        redraw = true;
    } else if (held) {
        editing = pending == KEY_1 ? 1 : 2;
        draft[0] = count = 0;
        failed = false;
        bar = true;
    }
    pending = KEY_INVALID;
}

static void poll_press(void)
{
    if (pending == KEY_INVALID) return;
    bool held = gAppsUptimeMs - started >= KEY_LONG_MS;
    if (menu && menu->keylock(-1)) pending = KEY_INVALID;
    else if (held || !(input->down() & INPUT_BIT(pending))) finish_press(held);
}

static AppsResult_t key(KEY_Code_t k)
{
    poll_press();
    if (k == KEY_EQUALS && menu) menu->monitor();
    else if (editing) {
        int d = KEY_Digit(k);
        if (k == KEY_ACT_EXIT) editing = 0;
        else if (k == KEY_ACT_MENU) confirm();
        else if (d >= 0 && count < (editing == 1 ? 2u : 4u)) {
            draft[count++] = '0' + d;
            draft[count] = 0;
            failed = false;
        }
        bar = true;
    } else if (k == KEY_ACT_MENU) return APPS_EXIT;
    else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) APP_Step(k == KEY_ACT_UP ? 1 : -1);
    else if (k == KEY_ACT_VM) APP_SetChannelMode(!APP_ChannelMode());
    else if (k == KEY_ACT_AB && ab >= 0) menu->put(ab, APP_Side() == 'A' ? "1" : "0");
    else if (k == KEY_ACT_EXIT || k == KEY_1 || k == KEY_2) {
        pending = k;
        started = gAppsUptimeMs;
        if (!input) finish_press(false);
    }
    return APPS_STAY;
}

static void draw_bar(void)
{
    int y = emergency ? 10 : 80;
    ST7735S_FillRect(0, y, 128, emergency ? 14 : 48, YELLOW);
    for (unsigned i = 0; i < 2; ++i) {
        const char *label = i ? "POST" : "KP";
        const char *value = i ? saved.post : saved.kp;
        if (editing == i+1) value = failed ? "FOUT" : count ? draft : i ? "____" : "__";
        int x = i * 64;
        if (emergency) {
            UI_PrintString(label, x+3, 13, BLACK, YELLOW, 1);
            UI_PrintString(value, x+(i ? 61 : 45)-6*length(value), 13, BLACK, YELLOW, 1);
        } else {
            UI_PrintString(label, x+32-3*length(label), 87, BLACK, YELLOW, 1);
            UI_PrintString(value, x+32-6*length(value), 103, BLACK, YELLOW, 2);
        }
    }
    bar = false;
}

static AppsResult_t tick(bool full)
{
    poll_press();
    full |= redraw;
    redraw = false;
    unsigned side = APP_Side() == 'B';
    const char *name = APP_ChannelMode() ? APP_ChannelName() : "VFO";
    if (!name || !*name) name = "--";
    bool changed = false;
    for (unsigned j = 0; j <= 10; ++j) {
        char c = j < 10 ? name[j] : 0;
        if (names[side][j] != c) changed = true;
        names[side][j] = c;
        if (!c) break;
    }
    if (full) {
        ST7735S_FillRect(0, 0, 128, emergency ? 10 : 80, BLACK);
        if (emergency) {
            ST7735S_FillRect(0, 24, 128, 104, BLACK);
            for (unsigned j = 0; j < sizeof codes / sizeof codes[0]; ++j) {
                unsigned y = 26 + 20*j;
                UI_PrintString(codes[j].code, 1, y, codes[j].color, BLACK, 1);
                UI_PrintString(codes[j].description, 31, y, WHITE, BLACK, 1);
                UI_PrintString(codes[j].instruction, 31, y+9, LIGHT, BLACK, 1);
            }
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        uint16_t color = i != side ? GREY : RADIO_State() == RADIO_TX ? RED : YELLOW;
        bool rename = i == side && changed;
        if (!full && !rename && colors[i] == color) continue;
        colors[i] = color;
        const char *s = names[i][0] ? names[i] : "--";
        int y = emergency ? 1 : 12+40*i;
        if (!full && rename)
            ST7735S_FillRect(emergency ? 64*i : 0, y, emergency ? 64 : 128, emergency ? 8 : 16, BLACK);
        int x = emergency ? (i ? 127-6*length(s) : 1) : 4;
        UI_PrintString(s, x, y, color, BLACK, emergency ? 1 : 2);
    }
    if (full || bar) draw_bar();
    return APPS_STAY;
}

static void leave(void) {}
static bool own_rx(void) { return true; }
USER_APP_FULL("RALLY HOME", enter, key, tick, leave, false, true,
              "EXIT  WISSEL\nHOUD EXIT  RADIO\nHOUD 1 KP / 2 POST\nMENU OK / EXIT STOP\nFOUT  PROBEER NA 5S", own_rx);
