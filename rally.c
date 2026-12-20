#include "app/userapp.h"
#include "store/name.h"
#include "store/calib.h"

#define APP_HOME 1
#define APP_VERSION "1.5"
#define RECORD 0x4C515201u
enum { BLACK=0, WHITE=0xffff, YELLOW=0xffe0, LIGHT=0xc618,
       GREEN=0x07e0, RED=0xf800, ORANGE=0xfc00 };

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
static bool emergency, redraw, bar;
static enum { READY, WAIT_IDLE, RETRY, FAILED } save_state;
static uint32_t refused_at;
static char shown[11], draft[4];
static unsigned editing, count;
static KEY_Code_t pending;
static uint32_t started;
static uint16_t shown_color;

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

static void pad_number(char *s, unsigned n, unsigned width)
{
    for (; n < width; ++n) {
        for (unsigned i = n; i > 0; --i) s[i] = s[i-1];
        s[0] = '0';
    }
    s[width] = 0;
}

static void confirm(void)
{
    if (!count) return;
    unsigned width = editing == 1 ? 2 : 3;
    pad_number(draft, count, width);
    count = width;
    Settings next = saved;
    char *dst = editing == 1 ? next.kp : next.post;
    bool changed = false;
    for (unsigned i = 0; i <= count; ++i) {
        if (dst[i] != draft[i]) changed = true;
        dst[i] = draft[i];
    }
    if (changed) {
        if (!store) {
            save_state = FAILED;
            return;
        }
        if (RADIO_State() != RADIO_RX) {
            save_state = WAIT_IDLE;
            return;
        }
        if (store->save(RECORD, &next, sizeof next) != sizeof next) {
            save_state = save_state == RETRY ? FAILED : RETRY;
            refused_at = gAppsUptimeMs;
            return;
        }
    }
    save_state = READY;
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
    if (!store || store->load(RECORD, &saved, sizeof saved) != sizeof saved)
        saved = (Settings){"00", "000"};
    if (!digits(saved.kp, 2, 2)) memcpy(saved.kp, "00", 3);
    // Keep the original record size and pad shorter legacy posts without writing flash.
    if (!digits(saved.post, 1, 3)) memcpy(saved.post, "000", 4);
    pad_number(saved.post, length(saved.post), 3);
    emergency = false;
    editing = 0;
    pending = KEY_INVALID;
    redraw = true;
}

// The app callback receives base keys only. Observe holds without claiming contacts.
static AppsResult_t poll_press(void)
{
    if (pending == KEY_INVALID) return APPS_STAY;
    bool held = gAppsUptimeMs - started >= KEY_LONG_MS;
    if (menu && menu->keylock(-1)) {
        pending = KEY_INVALID;
        return APPS_STAY;
    }
    if (!held && input && (input->down() & INPUT_BIT(pending))) return APPS_STAY;
    KEY_Code_t pressed = pending;
    pending = KEY_INVALID;
    if (pressed == KEY_ACT_MENU) {
        if (held) return APPS_EXIT;
        emergency = !emergency;
        redraw = true;
    } else if (held) {
        editing = pressed == KEY_1 ? 1 : 2;
        count = 0;
        memcpy(draft, editing == 1 ? "__" : "___", editing + 2);
        save_state = READY;
        bar = true;
    }
    return APPS_STAY;
}

static AppsResult_t key(KEY_Code_t k)
{
    if (poll_press() == APPS_EXIT) return APPS_EXIT;
    if (k == KEY_EQUALS && menu) menu->monitor();
    else if (editing) {
        int d = KEY_Digit(k);
        if (k == KEY_ACT_EXIT) editing = 0;
        else if (save_state == RETRY || save_state == WAIT_IDLE) return APPS_STAY;
        else if (k == KEY_ACT_MENU) confirm();
        else if (d >= 0 && count < (editing == 1 ? 2u : 3u)) {
            draft[count++] = '0' + d;
            save_state = READY;
        }
        bar = true;
    } else if (k == KEY_ACT_EXIT) {
        if (!input) return APPS_EXIT;
        redraw |= emergency;
        emergency = false;
    } else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) APP_Step(k == KEY_ACT_UP ? 1 : -1);
    else if (k == KEY_ACT_VM) APP_SetChannelMode(!APP_ChannelMode());
    else if (k == KEY_ACT_AB && ab >= 0) menu->put(ab, APP_Side() == 'A' ? "1" : "0");
    else if (k == KEY_ACT_MENU || k == KEY_1 || k == KEY_2) {
        pending = k;
        started = gAppsUptimeMs;
        if (!input) return poll_press();
    }
    return APPS_STAY;
}

static const char *display_number(const char *s)
{
    while (*s == '0' && s[1]) ++s;
    return s;
}

static void draw_bar(void)
{
    int y = emergency ? 10 : 80;
    ST7735S_FillRect(0, y, 128, emergency ? 14 : 48, YELLOW);
    for (unsigned i = 0; i < 2; ++i) {
        const char *label = i ? "POST" : "KP";
        const char *value = display_number(i ? saved.post : saved.kp);
        if (editing == i+1)
            value = save_state == FAILED ? "FOUT" : save_state == READY ? draft : "WACHT";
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

static bool update_name(char *dest, const char *name, unsigned limit)
{
    bool changed = false;
    for (unsigned j = 0; j <= limit; ++j) {
        char c = j < limit ? name[j] : 0;
        if (dest[j] != c) changed = true;
        dest[j] = c;
        if (!c) break;
    }
    return changed;
}

static void draw_status(bool full)
{
    static char device[NAME_LEN+1], last_side;
    char side[2] = {APP_Side(), 0};
    if (!emergency && (update_name(device, gRadioName, NAME_LEN) || full)) {
        if (!full) ST7735S_FillRect(1, 1, NAME_LEN*6, 8, BLACK);
        UI_PrintString(device, 1, 1, WHITE, BLACK, 1);
    }
    if (full || side[0] != last_side) {
        ST7735S_FillRect(84, 0, 10, 10, WHITE);
        UI_PrintString(side, 86, 1, BLACK, WHITE, 1);
        last_side = side[0];
    }
    static int last_bars;
    static bool last_locked;
    int bars = BATTERY_Raw() ? (BATTERY_Percent() + 24) / 25 : -1;
    bool locked = menu && menu->keylock(-1);
    if (full || bars != last_bars) {
        ST7735S_FillRect(110, 1, 15, 8, WHITE);
        ST7735S_FillRect(111, 2, 13, 6, BLACK);
        ST7735S_FillRect(125, 3, 2, 4, WHITE);
        if (bars < 0) UI_PrintString("?", 115, 1, WHITE, BLACK, 1);
        for (int i = 0; i < bars; ++i)
            ST7735S_FillRect(112+3*i, 3, 2, 4, WHITE);
        last_bars = bars;
    }
    if (full || locked != last_locked) {
        ST7735S_FillRect(99, 1, 7, 8, BLACK);
        if (locked) {
            ST7735S_FillRect(100, 1, 5, 3, WHITE);
            ST7735S_FillRect(101, 2, 3, 2, BLACK);
            ST7735S_FillRect(99, 4, 7, 5, WHITE);
            ST7735S_FillRect(102, 5, 1, 2, BLACK);
        }
        last_locked = locked;
    }
}

// APPS_FormatMhz rounds to kHz. Keep the firmware's full 10 Hz resolution.
static void format_frequency(char *text, uint32_t freq)
{
    char *p = APPS_PutInt(text, freq / 100000u);
    *p++ = '.';
    for (unsigned place = 10000; place; place /= 10)
        *p++ = '0' + freq / place % 10;
    memcpy(p, " MHZ", 5);
}

static const char *mode_text(const Vfo_t *vfo)
{
    if (vfo->wfm) return "WFM ";
    switch (vfo->mod) {
    case MOD_FM: return vfo->narrow ? "NFM " : "FM  ";
    case MOD_AM: return "AM  ";
    case MOD_USB: return "USB ";
    case MOD_AUTO: return "AUTO";
    default: return "--  ";
    }
}

static void draw_channel_info(bool full, RadioState_t state)
{
    static uint32_t previous;
    const Vfo_t *vfo = APP_Vfo();
    static const char *last_power, *last_mode;
    static uint8_t last_sql;
    const char *power = vfo->rx_only ? "OFF " : vfo->power == POWER_LOW ? "LOW " : "HIGH";
    const char *mode = mode_text(vfo);
    if (full || power != last_power || mode != last_mode || vfo->squelch != last_sql) {
        char sql[] = "SQL 0";
        sql[4] += vfo->squelch;
        UI_PrintString(power, 10, 65, LIGHT, BLACK, 1);
        UI_PrintString(mode, 49, 65, LIGHT, BLACK, 1);
        UI_PrintString(sql, 88, 65, LIGHT, BLACK, 1);
        last_power = power;
        last_mode = mode;
        last_sql = vfo->squelch;
    }
    uint32_t freq = state == RADIO_TX && vfo->tx_freq ? vfo->tx_freq : vfo->freq;
    if (!full && freq == previous) return;
    previous = freq;
    char text[16];
    format_frequency(text, freq);
    if (!full) ST7735S_FillRect(0, 47, 128, 8, BLACK);
    UI_PrintString(text, 64-3*length(text), 47, LIGHT, BLACK, 1);
}

static AppsResult_t tick(bool full)
{
    if (poll_press() == APPS_EXIT) return APPS_EXIT;
    // Firmware rounds the five-second write deadline up to the next whole second.
    if (editing && (save_state == WAIT_IDLE ||
        (save_state == RETRY && gAppsUptimeMs - refused_at >= APPDATA_GAP_MS + 1000u)) &&
        RADIO_State() == RADIO_RX) {
        confirm();
        bar = true;
    }
    full |= redraw;
    redraw = false;
    const char *name = APP_ChannelMode() ? APP_ChannelName() : "VFO";
    if (!name || !*name) name = "--";
    bool changed = update_name(shown, name, 10);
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
    RadioState_t state = RADIO_State();
    uint16_t color = state == RADIO_TX ? RED : state == RADIO_RX_OPEN ? GREEN : YELLOW;
    if (full || changed || shown_color != color) {
        unsigned scale = emergency ? 1 : 2;
        unsigned y = emergency ? 1 : 23;
        if (!full && changed) ST7735S_FillRect(emergency ? 1 : 0, y, emergency ? 60 : 128, 8*scale, BLACK);
        UI_PrintString(shown, emergency ? 1 : 64-3*scale*length(shown), y, color, BLACK, scale);
        shown_color = color;
    }
    if (!emergency) draw_channel_info(full, state);
    draw_status(full);
    if (full || bar) draw_bar();
    return APPS_STAY;
}

static void leave(void) {}
static bool own_rx(void) { return true; }
USER_APP_FULL("RALLY HOME", enter, key, tick, leave, false, true,
              "MENU  WISSEL\nHOUD MENU  RADIOMENU\nEXIT  RADIO\nHOUD 1 KP / 2 POST\nMENU OK / EXIT STOP\nFOUT  MENU OPNIEUW", own_rx);
