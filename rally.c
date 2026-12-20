#include "app/userapp.h"
#include "store/name.h"
#include "store/calib.h"

#define APP_HOME 1
#define APP_VERSION "1.7"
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
static const ThemeFeature_t *theme;
static int ab;
static bool emergency, redraw, bar;
static enum { READY, WAIT_IDLE, RETRY, FAILED } save_state;
static uint32_t refused_at;
static char shown[13], draft[4];
static unsigned editing, count;
static KEY_Code_t pending;
static uint32_t started;
static uint16_t shown_color, status_bg;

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
    theme = SYS_Feature(SYS_FEATURE_THEME, 1);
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

enum { RADIO_BAR_Y = 80, CODES_BAR_Y = 114 };

static void draw_bar(void)
{
    int y = emergency ? CODES_BAR_Y : RADIO_BAR_Y;
    ST7735S_FillRect(0, y, 128, 128-y, ORANGE);
    for (unsigned i = 0; i < 2; ++i) {
        const char *label = i ? "POST" : "KP";
        const char *value = display_number(i ? saved.post : saved.kp);
        if (editing == i+1)
            value = save_state == FAILED ? "FOUT" : save_state == READY ? draft : "WACHT";
        if (emergency) {
            int x = i ? 127-6*(length(label)+1+length(value)) : 1;
            int end = UI_PrintString(label, x, y+3, BLACK, ORANGE, 1);
            UI_PrintString(value, end+6, y+3, BLACK, ORANGE, 1);
        } else {
            int center = i * 64 + 32;
            UI_PrintString(label, center-3*length(label), 87, BLACK, ORANGE, 1);
            UI_PrintString(value, center-6*length(value), 103, BLACK, ORANGE, 2);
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

// Open UV-5R Mini assets/icons, one 9-bit row per word. Apps cannot call UI_DrawIcon.
static void draw_icon(unsigned x, unsigned y, const uint16_t *icon, uint16_t color)
{
    uint16_t bg = y < UI_BAR_H ? status_bg : BLACK;
    ST7735S_SetWindow(x, y, 9, 9);
    for (unsigned row = 0; row < 9; ++row)
        for (unsigned bit = 0x100; bit; bit >>= 1)
            ST7735S_PushPixel(icon[row] & bit ? color : bg);
    ST7735S_End();
}

static void draw_status(bool full)
{
    static char device[NAME_LEN+1], last_side;
    char side = APP_Side();
    if (!emergency && (update_name(device, gRadioName, NAME_LEN) || full)) {
        if (!full) ST7735S_FillRect(1, 2, NAME_LEN*6, 8, status_bg);
        UI_PrintString(device, 1, 2, WHITE, status_bg, 1);
    }
    if (full || side != last_side) {
        static const uint16_t side_a[] = {0x0fe, 0x1c7, 0x1bb, 0x1bb, 0x1bb, 0x183, 0x1bb, 0x1bb, 0x0fe};
        static const uint16_t side_b[] = {0x0fe, 0x187, 0x1bb, 0x1bb, 0x187, 0x1bb, 0x1bb, 0x187, 0x0fe};
        draw_icon(2, emergency ? 1 : 16, side == 'B' ? side_b : side_a,
                  theme ? theme->get(THEME_ACCENT) : COLOR_ACCENT);
        last_side = side;
    }
    static int last_bars;
    static bool last_locked;
    int bars = BATTERY_Raw() ? (BATTERY_Percent() + 24) / 25 : -1;
    bool locked = menu && menu->keylock(-1);
    if (full || bars != last_bars) {
        // shortcut: approximate low battery at 25%, use BATTERY_Low() when exported.
        bool low = bars == 0 || bars == 1;
        uint16_t fill = theme ? theme->get(low ? THEME_TX : THEME_RX) : (low ? COLOR_TX : COLOR_RX);
        uint16_t frame = low ? fill : (theme ? theme->get(THEME_DIM) : COLOR_DIM);
        ST7735S_FillRect(110, 1, 15, 9, frame);
        ST7735S_FillRect(111, 2, 13, 7, status_bg);
        ST7735S_FillRect(125, 3, 2, 5, frame);
        if (bars < 0) UI_PrintString("?", 115, 2, WHITE, status_bg, 1);
        for (int i = 0; i < bars; ++i)
            ST7735S_FillRect(112+3*i, 3, 2, 5, fill);
        last_bars = bars;
    }
    if (full || locked != last_locked) {
        ST7735S_FillRect(99, 1, 7, 8, status_bg);
        if (locked) {
            ST7735S_FillRect(100, 1, 5, 3, WHITE);
            ST7735S_FillRect(101, 2, 3, 2, status_bg);
            ST7735S_FillRect(99, 4, 7, 5, WHITE);
            ST7735S_FillRect(102, 5, 1, 2, status_bg);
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
    if (p[-1] == '0') {
        --p;
        if (p[-1] == '0') --p;
    }
    *p = 0;
}

static unsigned tag(unsigned x, const char *text, uint16_t fill)
{
    unsigned width = 6*length(text)+3;
    ST7735S_FillRect(x+1, 64, width-2, 9, fill);
    ST7735S_FillRect(x, 65, width, 7, fill);
    UI_PrintString(text, x+2, 65, BLACK, fill, 1);
    ST7735S_FillRect(x+width-1, 72, 1, 1, BLACK);
    return x+width+3;
}

static void draw_tags(bool full, const Vfo_t *v)
{
    static unsigned previous;
    unsigned settings = v->squelch | (v->mod << 4) | (v->narrow << 8) |
                        (v->power << 9) | (v->rx_only << 10) | (v->wfm << 11);
    if (!full && previous == settings) return;
    previous = settings;
    static const char *const modes[] = {"AUTO","FM","AM","USB"};
    const char *mode = v->wfm ? "WFM" : (unsigned)v->mod < 4 ? modes[v->mod] : "--";
    ST7735S_FillRect(0, 64, 128, 9, BLACK);
    unsigned x = tag(2, mode, THEME_DEFAULT_INFO);
    if (v->wfm) return;
    x = tag(x, v->narrow ? "N" : "W", THEME_DEFAULT_INFO);
    bool high = !v->rx_only && v->power == POWER_HIGH;
    tag(x, v->rx_only ? "OFF" : high ? "H" : "L", high ? ORANGE : THEME_DEFAULT_INFO);
    char sql[] = "SQ0";
    sql[2] += v->squelch;
    tag(107, sql, WHITE);
}

static void draw_meter(bool full, RadioState_t state)
{
    static int last;
    static RadioState_t previous;
    // Match the stock meter's -125 dBm baseline and 9 dB steps.
    int bars = state == RADIO_TX ? UI_METER_BARS : 0;
    if (state != RADIO_TX && RADIO_Carrier()) {
        int dbm = (int)RADIO_Rssi()/2 - 160;
        bars = (dbm + 125)/9;
    }
    if (bars < 0) bars = 0;
    if (bars > UI_METER_BARS) bars = UI_METER_BARS;
    if (!full && bars == last && state == previous) return;
    last = bars;
    previous = state;
    for (int i = 0; i < UI_METER_BARS; ++i)
        ST7735S_FillRect(105+3*i, 23-i, 2, 3+i,
                         i >= bars ? THEME_DEFAULT_FAINT : state == RADIO_TX ? RED : GREEN);
}

static void draw_label(bool full, int channel, uint32_t freq)
{
    static int last_channel;
    static uint32_t last_freq;
    bool new_label = full || channel != last_channel;
    char text[11] = "VFO";
    if (new_label) {
        if (channel >= 0) UI_FormatDec(text, channel+1, 3);
        UI_PrintString(text, 14, 17, WHITE, BLACK, 1);
        last_channel = channel;
    }
    if (!new_label && (channel < 0 || freq == last_freq)) return;
    if (!full) ST7735S_FillRect(34, 17, 60, 8, BLACK);
    if (channel >= 0) {
        format_frequency(text, freq);
        UI_PrintString(text, 34, 17, WHITE, BLACK, 1);
        last_freq = freq;
    }
}

static void draw_activity(RadioState_t state, uint16_t color)
{
    static const uint16_t rx[] = {0x020, 0x064, 0x1e2, 0x1ea, 0x1ea, 0x1e2, 0x064, 0x020, 0x000};
    static const uint16_t tx[] = {0x082, 0x139, 0x129, 0x111, 0x092, 0x010, 0x010, 0x010, 0x038};
    unsigned x = emergency ? 84 : 95, y = emergency ? 1 : 17;
    if (state == RADIO_RX) {
        ST7735S_FillRect(x, y, 9, 9, emergency ? status_bg : BLACK);
        return;
    }
    const uint16_t *icon = state == RADIO_TX ? tx : rx;
    draw_icon(x, y, icon, color);
}

static void draw_name(uint16_t color)
{
    if (emergency) UI_PrintString(shown, 14, 2, color, status_bg, 1);
    else if (length(shown) <= 9) UI_PrintString(shown, 10, 38, color, BLACK, 2);
    else {
        unsigned mid = (length(shown)+1)/2, cut = mid, best = mid;
        for (unsigned i = 1; shown[i+1]; ++i) {
            unsigned distance = i > mid ? i-mid : mid-i;
            if (shown[i] == ' ' && distance < best) {
                best = distance;
                cut = i;
            }
        }
        char first[13];
        memcpy(first, shown, cut);
        first[cut] = 0;
        UI_PrintString(first, 10, 38, color, BLACK, 1);
        UI_PrintString(shown+cut+(shown[cut]==' '), 10, 46, color, BLACK, 1);
    }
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
    RadioState_t state = RADIO_State();
    const Vfo_t *vfo = APP_Vfo();
    uint32_t freq = state == RADIO_TX && vfo->tx_freq ? vfo->tx_freq : vfo->freq;
    int channel = APP_Channel();
    char frequency[11];
    const char *name = channel < 0 ? UI_FormatFreq(frequency, freq) : APP_ChannelName();
    if (!name || !*name) name = "--";
    bool changed = update_name(shown, name, emergency ? 10 : 12);
    if (full) {
        status_bg = theme ? theme->get(THEME_BAR) : COLOR_BAR;
        ST7735S_FillRect(0, 0, 128, UI_BAR_H, status_bg);
        ST7735S_FillRect(0, UI_BAR_H, 128, (emergency ? CODES_BAR_Y : RADIO_BAR_Y)-UI_BAR_H, BLACK);
        if (emergency) {
            ST7735S_FillRect(0, 12, 128, 1, THEME_DEFAULT_DIM);
            for (unsigned j = 0; j < sizeof codes / sizeof codes[0]; ++j) {
                unsigned y = 15 + 20*j;
                UI_PrintString(codes[j].code, 1, y, codes[j].color, BLACK, 1);
                UI_PrintString(codes[j].description, 31, y, WHITE, BLACK, 1);
                UI_PrintString(codes[j].instruction, 31, y+9, LIGHT, BLACK, 1);
            }
        }
    }
    uint16_t idle = channel < 0 ? WHITE : ORANGE;
    uint16_t color = state == RADIO_TX ? RED : state == RADIO_RX_OPEN ? GREEN : idle;
    if (full || shown_color != color) draw_activity(state, color);
    if (full || changed || shown_color != color) {
        if (!full && changed) {
            if (emergency) ST7735S_FillRect(14, 2, 60, 8, status_bg);
            else ST7735S_FillRect(1, 38, 127, 16, BLACK);
        }
        draw_name(color);
        shown_color = color;
    }
    if (!emergency) {
        draw_label(full, channel, freq);
        draw_tags(full, vfo);
        draw_meter(full, state);
    }
    draw_status(full);
    if (full || bar) draw_bar();
    return APPS_STAY;
}

static void leave(void) {}
static bool own_rx(void) { return true; }
USER_APP_FULL("RALLY HOME", enter, key, tick, leave, false, true,
              "MENU  WISSEL\nHOUD MENU  RADIOMENU\nEXIT  RADIO\nHOUD 1 KP / 2 POST\nMENU OK / EXIT STOP\nFOUT  MENU OPNIEUW", own_rx);
