/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DUB/VNL's panel: the FX mode, the DUB delay and reverb keys, the noise key, the FX screen. Part of the unity build
   (app.c includes it after nav.c, render.c and the command queue); nav.c calls dubui_key, dubui_button and dubui_press
   first, and each returns 1 when it took the control.

   ENV  the Mixer (it was FX's in VNL-1)
   FX   the FX mode on / off: the keys play the drop-in effects while held; K1-K4 the effects' tone
   keys in the FX mode  E F G A B C D E F (the white keys from MI) and C# D# F# (the black keys): the twelve effects.
                        An effect held with a mixer key (F G A B C): LowPass, HighPass, Sweep on that part only
   G# (any screen)  the DUB delay, A# the DUB reverb: a tap on / off, held 0.5 s: the knobs go to it
   D (any screen)   the noise (the bed) muted / back
   K1-K4 (any screen, a DUB on) the DUB's four values: delay time, feedback, tone, send; reverb decay, damping, send,
                        level. With both on, the knobs follow the last one touched */
#include "fastmath.h"
#define DU_LONG_MS 500u
enum { DU_DELAY_KEY = 3, DU_REVERB_KEY = 5, DU_NOISE_KEY = 9 };
enum { DU_FOCUS_NONE, DU_FOCUS_DELAY, DU_FOCUS_REVERB };

static uint8_t du_fx;                 /* the FX mode */
static uint8_t du_focus;              /* who has the knobs */
static uint8_t du_noise;              /* the noise key's mute */
static uint32_t du_t[UI_KEYS];        /* when G# / A# went down */
static uint32_t du_keys;              /* effect keys down (bit key) */
static uint32_t du_aim;               /* mixer keys taken as a bus aim (bit key) */
static int du_last = -1;              /* the effect pressed last and still held: the knobs shape it */
static uint32_t du_sig = 1, du_last_id = 0xFFFFFFFFu;

/* the effect each key plays in the FX mode, plus one (0: none) */
static const int8_t DU_KEYFX[UI_KEYS] = {
    [8] = DFX_PHASER + 1, [10] = DFX_GATE + 1, [11] = DFX_THROW + 1, [12] = DFX_TIME + 1, [13] = DFX_DROP + 1,
    [14] = DFX_SWELL + 1, [15] = DFX_STUTTER + 1, [16] = DFX_REVERB + 1, [17] = DFX_ROLL + 1, [18] = DFX_WASH + 1, [19] = DFX_FREEZE + 1, [20] = DFX_TAPESTOP + 1,
    [21] = DFX_LOWPASS + 1, [23] = DFX_HIGHPASS + 1, [24] = DFX_SWEEP + 1};

/* the mixer keys (F G A B C) as role bits */
static unsigned du_roles_of(int key)
{
    switch (key) {
    case 0: return 1u << V_KICK;
    case 2: return 1u << V_BASS;
    case 4: return 1u << V_CHORD;
    case 6: return 1u << V_LEAD | 1u << V_CANDY;
    case 7: return 1u << V_PAD;
    default: return 0u;
    }
}
static unsigned du_roles_all(void)
{
    unsigned r = 0;
    int k;
    for (k = 0; k < UI_KEYS; k++)
        if (du_aim >> k & 1u) r |= du_roles_of(k);
    return r;
}

static int du_itoa(char *d, int v)
{
    char t[12];
    int n = 0, k = 0;
    if (v < 0) { d[k++] = '-'; v = -v; }
    do t[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n) d[k++] = t[--n];
    d[k] = 0;
    return k;
}
static void du_cat(char *d, const char *s, int max)
{
    int k = 0;
    while (d[k]) k++;
    while (*s && k < max - 1) d[k++] = *s++;
    d[k] = 0;
}

static void du_release_all(void)
{
    int fx;
    int drop = dubfx_held() >> DFX_DROP & 1;
    for (fx = 0; fx < DFX_N; fx++)
        dubfx_hold(fx, 0);
    du_keys = du_aim = 0;
    du_last = -1;
    dubfx_aim(0);
    if (drop) post(C_DUB, 0, 0);
}

static void du_set_fx(ui_nav_t *n, int on)
{
    (void)n;
    if (on == du_fx) return;
    du_fx = (uint8_t)on;
    if (!on) du_release_all();
    du_last_id = 0xFFFFFFFFu;            /* (drawn in full on entering) */
}

/* a tap on G# / A#: on / off; held: the knobs to it (on, if it was off) */
static void du_tap(ui_nav_t *n, int which, int lng)
{
    int on = which == DU_FOCUS_DELAY ? dubfx_delay_is_on() : dubfx_reverb_is_on();
    const char *name = which == DU_FOCUS_DELAY ? "DUB DELAY" : "DUB REVERB";
    if (lng && on) {
        du_focus = (uint8_t)which;
        say(n, name, "KNOBS");
        return;
    }
    on = !on;
    if (which == DU_FOCUS_DELAY) dubfx_delay(on); else dubfx_reverb(on);
    if (on) du_focus = (uint8_t)which;
    else if (du_focus == which)
        du_focus = (uint8_t)(which == DU_FOCUS_DELAY ? (dubfx_reverb_is_on() ? DU_FOCUS_REVERB : DU_FOCUS_NONE)
                                                     : (dubfx_delay_is_on() ? DU_FOCUS_DELAY : DU_FOCUS_NONE));
    say(n, name, on ? "ON" : "OFF");
}

static int du_key_is_mute(ui_nav_t *n, int key)
{
    int ai = ui_control(nav_screen(n), UI_CTL_KEY(key));
    return ai && UI_ACTIONS[ai].kind == UA_MUTE;
}

static int dubui_key(ui_nav_t *n, int key, int down, uint32_t ms)
{
    int fxk;
    if (key < 0 || key >= UI_KEYS) return 0;
    n->now = ms;
    if (key == DU_DELAY_KEY || key == DU_REVERB_KEY) {          /* any screen */
        if (down) du_t[key] = ms;
        else du_tap(n, key == DU_DELAY_KEY ? DU_FOCUS_DELAY : DU_FOCUS_REVERB, ms - du_t[key] >= DU_LONG_MS);
        return 1;
    }
    if (key == DU_NOISE_KEY && nav_id(n) != US_SECTIONS) {      /* any screen but the Sections' (its keys jump) */
        if (down) {
            du_noise ^= 1u;
            post(C_DUB, 1, du_noise);
            say(n, "NOISE", du_noise ? "OFF" : "ON");
        }
        return 1;
    }
    if (!du_fx) return 0;
    if (du_roles_of(key)) {                                     /* a mixer key */
        if (down) {
            if (du_keys) {                                      /* an effect held: this key aims it */
                du_aim |= 1u << key;
                dubfx_aim(du_roles_all());
                return 1;
            }
            return du_key_is_mute(n, key) ? 0 : 1;              /* (not on the Sections' screen: no jump from here) */
        }
        if (du_aim >> key & 1u) {
            du_aim &= ~(1u << key);
            dubfx_aim(du_roles_all());
            return 1;
        }
        return 0;
    }
    fxk = DU_KEYFX[key];
    if (fxk) {
        int fx = fxk - 1;
        if (down) {
            du_keys |= 1u << key;
            du_last = fx;
        } else {
            int h = dubfx_held() & ~(1 << fx), b;
            du_keys &= ~(1u << key);
            if (du_last == fx) {                                /* the knobs go to another still held, if any */
                du_last = -1;
                for (b = DFX_N - 1; b >= 0; b--)
                    if (h >> b & 1) { du_last = b; break; }
            }
        }
        dubfx_hold(fx, down);
        if (fx == DFX_DROP) post(C_DUB, 0, 0);
        return 1;
    }
    return 0;
}

static int dubui_button(ui_nav_t *n, int button, int down, uint32_t ms)
{
    n->now = ms;
    if (button == B_FX) {                                       /* the FX mode */
        if (down) du_set_fx(n, !du_fx);
        return 1;
    }
    if (button == B_ENV) {                                      /* the Mixer: what FX did in VNL-1 */
        if (down) du_set_fx(n, 0);
        hold(n, UI_KEYS + B_FX, UI_CTL_BUTTON(B_FX), down, ms);
        return 1;
    }
    if (down && du_fx &&
        (button == B_HOME || button == B_SEL || button == B_ARP || button == B_GLO || button == B_EDIT || button == B_LFO))
        du_set_fx(n, 0);                                        /* a way out: the screen it asks for follows */
    return 0;
}

static const char *const DU_DL_NAME[4] = {"DLY TIME", "DLY FEEDBACK", "DLY TONE", "DLY SEND"};
static const char *const DU_RV_NAME[4] = {"REV DECAY", "REV DAMPING", "REV SEND", "REV LEVEL"};

static int dubui_press(ui_nav_t *n, int control, int detents)
{
    int k = control - UI_CTL_KNOB(0);
    char t[UI_MSG], head[UI_MSG];
    if (k < 0 || k > 3 || !detents) return 0;
    t[0] = head[0] = 0;
    if (du_fx && du_last >= 0) {                                /* an effect held: its own four values */
        const char *nm = dubfx_shape_name(du_last, k);
        du_cat(head, DFX_NAME[du_last], UI_MSG);
        du_cat(head, " ", UI_MSG);
        if (!nm) {
            du_cat(head, "-", UI_MSG);
            say(n, head, "NOT USED");
            return 1;
        }
        dubfx_shape(du_last, k, detents);
        du_cat(head, nm, UI_MSG);
        dubfx_shape_text(du_last, k, t, UI_MSG);
        if (du_last == DFX_DROP) post(C_DUB, 0, 0);
        say(n, head, t);
        return 1;
    }
    if (du_focus == DU_FOCUS_DELAY && dubfx_delay_is_on()) {
        dubfx_delay_knob(k, detents);
        if (k == 0) {   /* the time in ms: 60 ms * 2^(4.17 p / 100) */
            du_itoa(t, (int)(60.0f * fm_exp2f(4.17f * (float)dubfx_delay_val(0) / 100.0f)));
            du_cat(t, " MS", UI_MSG);
        } else {
            du_itoa(t, dubfx_delay_val(k));
            du_cat(t, k == 1 ? " %" : "", UI_MSG);
        }
        say(n, DU_DL_NAME[k], t);
        return 1;
    }
    if (du_focus == DU_FOCUS_REVERB && dubfx_reverb_is_on()) {
        dubfx_reverb_knob(k, detents);
        du_itoa(t, dubfx_reverb_val(k));
        say(n, DU_RV_NAME[k], t);
        return 1;
    }
    if (du_fx) {                                                /* nothing held: a hint, the knobs left alone */
        say(n, "HOLD AN EFFECT", "K1-K4 SHAPE IT");
        return 1;
    }
    return 0;
}

static int dubui_active(void) { return du_fx; }

/* the lights: G# and A# while their DUB is on, D while the noise plays; in the FX mode FX's button and the effect keys
   (the ones held blink) */
static void dubui_lights(uint32_t *on, uint32_t *blink, uint32_t *btn, int sections)
{
    int k;
    if (dubfx_delay_is_on()) *on |= 1u << DU_DELAY_KEY;
    if (dubfx_reverb_is_on()) *on |= 1u << DU_REVERB_KEY;
    if (!du_noise && !sections) *on |= 1u << DU_NOISE_KEY;
    if (du_fx) {
        *btn |= 1u << B_FX;
        for (k = 0; k < UI_KEYS; k++)
            if (DU_KEYFX[k]) {
                *on |= 1u << k;
                if (du_keys >> k & 1u) *blink |= 1u << k;
            }
    }
}

/* ------------------------------------------------------------------------------------------ the FX screen --- */
#define DU_COLS 5
static const uint8_t DU_GRID[15] = {DFX_THROW, DFX_TIME, DFX_SWELL, DFX_REVERB, DFX_WASH, DFX_FREEZE, DFX_LOWPASS,
                                    DFX_HIGHPASS, DFX_SWEEP, DFX_PHASER, DFX_GATE, DFX_DROP, DFX_STUTTER, DFX_ROLL,
                                    DFX_TAPESTOP};

static void du_text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static const char *du_target(char *t)
{
    unsigned r = du_roles_all();
    t[0] = 0;
    if (!r) { du_cat(t, "MASTER", 24); return t; }
    if (r >> V_KICK & 1u) du_cat(t, "DRUMS ", 24);
    if (r >> V_BASS & 1u) du_cat(t, "BASS ", 24);
    if (r >> V_CHORD & 1u) du_cat(t, "KEYS ", 24);
    if (r >> V_LEAD & 1u) du_cat(t, "LEAD ", 24);
    if (r >> V_PAD & 1u) du_cat(t, "PAD ", 24);
    return t;
}

static uint32_t du_signature(const ui_nav_t *n)
{
    uint32_t h = 2166136261u;
    uint32_t v[16];
    int i;
    v[0] = (uint32_t)dubfx_held();
    v[1] = du_roles_all();
    v[2] = (uint32_t)(dubfx_delay_is_on() | dubfx_reverb_is_on() << 1 | du_focus << 2 | (uint32_t)(du_last + 1) << 4);
    for (i = 0; i < 4; i++) {
        v[3 + i] = (uint32_t)dubfx_delay_val(i);
        v[7 + i] = (uint32_t)dubfx_reverb_val(i);
        v[11 + i] = (uint32_t)(du_last >= 0 ? dubfx_shape_val(du_last, i) : 0);
    }
    v[15] = n->msg_until && n->now < n->msg_until ? n->msg_until : 0u;
    for (i = 0; i < 16; i++)
        h = (h ^ v[i]) * 16777619u;
    return h;
}

/* a band of four labelled values: the DUB delay's, the DUB reverb's, or the held effect's (title, state word) */
static void du_draw_four(int y0, int h, const char *title, const char *state, int lit, int focus,
                         const char *(*lab)(int), void (*txt)(int, char *))
{
    int i;
    char t[16];
    uint16_t c = lit ? UI_COLORS[UC_HI] : UI_COLORS[UC_DIM];
    cv_begin(240, (uint32_t)h, UI_COLORS[UC_BLACK]);
    cv_rect(0, 0, 240, 1, UI_COLORS[UC_LINE]);
    cv_text(4, 4, &FONT_T, title, focus ? UI_COLORS[UC_WHITE] : c);
    cv_text(4 + text_w(&FONT_T, title) + 8, 4, &FONT_T, state, c);
    if (focus) cv_text(236 - text_w(&FONT_T, "KNOBS"), 4, &FONT_T, "KNOBS", UI_COLORS[UC_HI]);
    for (i = 0; i < 4; i++) {
        int32_t cx = 30 + 60 * i;
        const char *l = lab(i);
        if (!l) continue;
        du_text_c(cx, 20, &FONT_T, l, UI_COLORS[UC_DIM]);
        txt(i, t);
        du_text_c(cx, 34, &FONT_T, t, lit ? UI_COLORS[UC_WHITE] : UI_COLORS[UC_GRAY]);
    }
    ui_send((uint32_t)y0);
}

static const char *du_dl_lab(int k) { static const char *const L[4] = {"TIME", "FEEDBK", "TONE", "SEND"}; return L[k]; }
static const char *du_rv_lab(int k) { static const char *const L[4] = {"DECAY", "DAMP", "SEND", "LEVEL"}; return L[k]; }
static const char *du_fx_lab(int k) { return dubfx_shape_name(du_last, k); }
static void du_dl_txt(int k, char *t) { du_itoa(t, dubfx_delay_val(k)); }
static void du_rv_txt(int k, char *t) { du_itoa(t, dubfx_reverb_val(k)); }
static void du_fx_txt(int k, char *t) { dubfx_shape_text(du_last, k, t, 16); }

/* a redraw only when something changed (the panel's state or the message) or the screen was just entered */
static void dubui_draw(const ui_nav_t *n)
{
    uint32_t sig = du_signature(n);
    int i;
    char t[24];
    uint32_t held = (uint32_t)dubfx_held();
    if (du_last_id == 0xFFFFFFFEu && sig == du_sig) return;
    du_last_id = 0xFFFFFFFEu;
    du_sig = sig;
    /* the header: the title, the target, the message */
    cv_begin(240, 34, UI_COLORS[UC_BLACK]);
    cv_text(4, 8, &FONT_B, "FX", UI_COLORS[UC_WHITE]);
    du_target(t);
    cv_text(236 - text_w(&FONT_T, t), 4, &FONT_T, t, du_roles_all() ? UI_COLORS[UC_HI] : UI_COLORS[UC_DIM]);
    if (n->msg_until && n->now < n->msg_until) {
        cv_text(52, 4, &FONT_T, n->msg[0], UI_COLORS[UC_HI]);
        cv_text(52, 18, &FONT_T, n->msg[1], UI_COLORS[UC_WHITE]);
    }
    ui_send(0);
    /* the fifteen effects, five a row */
    cv_begin(240, 98, UI_COLORS[UC_BLACK]);
    for (i = 0; i < 15; i++) {
        int fx = DU_GRID[i], col = i % DU_COLS, row = i / DU_COLS, lit = held >> fx & 1u;
        int32_t x = 1 + col * 48, y = 2 + row * 32;
        cv_rect(x, y, 46, 30, lit ? UI_COLORS[UC_HI] : UI_COLORS[UC_LINE]);
        du_text_c(x + 23, y + 9, &FONT_T, DFX_NAME[fx], lit ? UI_COLORS[UC_BLACK] : UI_COLORS[UC_WHITE]);
    }
    ui_send(36);
    if (du_last >= 0) {                  /* an effect held: its four values take the two bands */
        du_draw_four(136, 104, DFX_NAME[du_last], "K1-K4", 1, 0, du_fx_lab, du_fx_txt);
    } else {
        du_draw_four(136, 52, "DUB DELAY", dubfx_delay_is_on() ? "ON" : "OFF", dubfx_delay_is_on(), du_focus == DU_FOCUS_DELAY,
                     du_dl_lab, du_dl_txt);
        du_draw_four(188, 52, "DUB REVERB", dubfx_reverb_is_on() ? "ON" : "OFF", dubfx_reverb_is_on(),
                     du_focus == DU_FOCUS_REVERB, du_rv_lab, du_rv_txt);
    }
}
