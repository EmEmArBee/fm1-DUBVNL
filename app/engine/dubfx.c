/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DUB/VNL: the drop-in effects, the DUB delay and the DUB reverb (dubfx.h). The panel sets the state from the main
   loop; the render reads it. Every shared word is one aligned 32-bit (or smaller) value, so a read is never torn.
   The drop-in effects are after GIO-1's (MPL-2.0, Charles Vestal and Ian Guinan): the same names and keys held;
   each eases in over 30 ms and out over 250 ms; the filters, phaser, gate and sweep here are written for VNL-1's master. */
#include "dubfx.h"
#include <string.h>
#include "fastmath.h"
#include "voices.h"

#define SR 44100.0f
#define DR (SR / 6.0f)                    /* the tape delay's rate (fx.c) */

const char *const DFX_NAME[DFX_N] = {"THROW", "TIME", "SWELL", "REVERB", "WASH", "FREEZE", "LOWPASS", "HIGHPASS",
                                     "SWEEP", "PHASER", "GATE", "DROP"};

/* ------------------------------------------------------------------------------------------------ the panel's --- */
static volatile uint16_t held;            /* the effects held (bit DFX_*) */
static volatile unsigned aim;             /* the mixer keys held with them: role bits, 0 the master */
static volatile uint16_t master_mask;     /* the effects acting on the master now */
static volatile uint8_t dl_on, rv_on;
static volatile int16_t dl_p[4] = {45, 55, 50, 50};   /* time, feedback, tone, send (0..100) */
static volatile int16_t rv_p[4] = {50, 50, 50, 30};   /* decay, damping, send, level */
static volatile int16_t tone_p[4] = {40, 40, 50, 70}; /* filter, resonance, rate, depth */

static const uint8_t ROLES[6] = {V_CHORD, V_BASS, V_LEAD, V_CANDY, V_PAD, V_KICK};

/* an effect held with a mixer key: the filters go to that bus (Sweep: both filters part closed); the others always
   act on the master */
static void retarget(void)
{
    uint16_t h = held, m = h;
    unsigned a = aim;
    int k;
    if (a) m &= (uint16_t)~(1u << DFX_LOWPASS | 1u << DFX_HIGHPASS | 1u << DFX_SWEEP);
    master_mask = m;
    for (k = 0; k < 6; k++) {
        int on = a >> ROLES[k] & 1u;
        float lp = 0.0f, hp = 0.0f;
        if (on && (h >> DFX_LOWPASS & 1u)) lp = 0.85f;
        if (on && (h >> DFX_HIGHPASS & 1u)) hp = 0.75f;
        if (on && (h >> DFX_SWEEP & 1u)) {
            lp = lp > 0.6f ? lp : 0.6f;
            hp = hp > 0.5f ? hp : 0.5f;
        }
        vx_dub_filter(ROLES[k], lp, hp);
    }
}

void dubfx_init(void)
{
    held = 0;
    aim = 0;
    retarget();
    dl_on = rv_on = 0;
}

void dubfx_hold(int fx, int on)
{
    if (fx < 0 || fx >= DFX_N) return;
    held = (uint16_t)(on ? held | 1u << fx : held & ~(1u << fx));
    retarget();
}

void dubfx_aim(unsigned roles)
{
    aim = roles;
    retarget();
}

int dubfx_held(void) { return held; }

static int16_t step_val(int16_t v, int detents)
{
    v = (int16_t)(v + detents * 2);
    return v < 0 ? 0 : v > 100 ? 100 : v;
}

void dubfx_tone(int k, int detents)
{
    if (k >= 0 && k < 4) tone_p[k] = step_val(tone_p[k], detents);
}
void dubfx_delay(int on) { dl_on = (uint8_t)(on != 0); }
void dubfx_reverb(int on) { rv_on = (uint8_t)(on != 0); }
int dubfx_delay_is_on(void) { return dl_on; }
int dubfx_reverb_is_on(void) { return rv_on; }
void dubfx_delay_knob(int k, int detents)
{
    if (k >= 0 && k < 4) dl_p[k] = step_val(dl_p[k], detents);
}
void dubfx_reverb_knob(int k, int detents)
{
    if (k >= 0 && k < 4) rv_p[k] = step_val(rv_p[k], detents);
}
int dubfx_delay_val(int k) { return k >= 0 && k < 4 ? dl_p[k] : 0; }
int dubfx_reverb_val(int k) { return k >= 0 && k < 4 ? rv_p[k] : 0; }
int dubfx_tone_val(int k) { return k >= 0 && k < 4 ? tone_p[k] : 0; }

unsigned dubfx_drop_mask(void)
{
    return (held >> DFX_DROP & 1u) ? (1u << V_CHORD | 1u << V_LEAD | 1u << V_CANDY | 1u << V_PAD) : 0u;
}

/* ------------------------------------------------------------------------------------------------ the render's --- */
static float amt[DFX_N];                  /* each effect's amount now, 0..1, eased */
static float s16_len = 8269.0f;           /* samples a 16th (80 BPM until told) */
static uint32_t gate_n;                   /* samples into the gate's step */
static float gate_g = 1.0f;
static float lp_y[2], hp_z[2], sv_low[2], sv_band[2], ph_z[2][4], ph_fb[2];
static float sw_ph, phs_ph;

void dubfx_step(float s16, int st)
{
    if (s16 > 100.0f) s16_len = s16;
    if (tone_p[2] >= 34 || (st & 1) == 0) gate_n = 0;   /* the gate's step starts on the grid (8ths: on the even 16ths) */
}

static float pow2(float x) { return fm_exp2f(x); }

void dubfx_wet(dubfx_wet_t *w)
{
    float th = amt[DFX_THROW], tm = amt[DFX_TIME], sw = amt[DFX_SWELL], rvA = amt[DFX_REVERB], wa = amt[DFX_WASH],
          fr = amt[DFX_FREEZE];
    int dl = dl_on, rv = rv_on;
    float krt = 0.485f, klp = 0.788f, send;
    memset(w, 0, sizeof *w);
    /* the DUB delay: time 0.06 s to about 1.08 s, feedback up to 110 %, tone 300 Hz to 3.1 kHz, send */
    w->dl_time_s = dl ? 0.06f * pow2(4.17f * (float)dl_p[0] / 100.0f) : 0.0f;
    w->dl_time_mul = 1.0f - 0.5f * tm;
    w->dl_fb = (dl || th > 0.001f) ? fm_maxf(dl ? 1.1f * (float)dl_p[1] / 100.0f : 0.0f, 0.35f + 0.25f * th) : -1.0f;
    if (dl) {
        float fc = 300.0f * pow2(3.4f * (float)dl_p[2] / 100.0f);
        w->dl_lpk = 1.0f - fm_expf(-FM_TWO_PI * fc / DR);
    }
    w->dl_send = (dl ? 0.30f * (float)dl_p[3] / 100.0f : 0.0f) + 0.35f * th;
    w->dl_send_mul = dl ? 1.0f + 2.0f * (float)dl_p[3] / 100.0f : 1.0f;
    /* the DUB reverb and the effects that lean on it */
    if (rv) {
        krt = 0.40f + 0.52f * (float)rv_p[0] / 100.0f;
        klp = 0.95f - 0.70f * (float)rv_p[1] / 100.0f;
    }
    krt += 0.10f * sw;
    krt += (0.90f - krt) * wa * (krt < 0.90f ? 1.0f : 0.0f);
    krt += (0.985f - krt) * fr;
    klp += (0.45f - klp) * wa * (klp > 0.45f ? 1.0f : 0.0f);
    w->rv_krt = krt;
    w->rv_klp = klp;
    send = (rv ? 0.25f * (float)rv_p[2] / 100.0f : 0.0f) + 0.18f * rvA + 0.20f * sw + 0.35f * wa;
    w->rv_send = send;
    w->rv_send_mul = 1.0f;
    w->rv_out = rv ? 0.4f + 2.0f * (float)rv_p[3] / 100.0f : 1.0f;
    w->rv_in = 1.0f - fr;
}

static inline float ease_k(uint32_t n, float tau) { return 1.0f - fm_expf(-(float)n / (SR * tau)); }

void dubfx_block(float *l, float *r, uint32_t n)
{
    uint16_t m = master_mask;
    int i, active = 0;
    float filt, res, rate, depth;
    for (i = 0; i < DFX_N; i++) {
        float t = (float)(m >> i & 1u);
        amt[i] += (t - amt[i]) * ease_k(n, t > amt[i] ? 0.03f : 0.25f);
        if (amt[i] < 0.0005f && t == 0.0f) amt[i] = 0.0f;
    }
    if (amt[DFX_LOWPASS] + amt[DFX_HIGHPASS] + amt[DFX_SWEEP] + amt[DFX_PHASER] + amt[DFX_GATE] == 0.0f) {
        if (gate_g != 1.0f) gate_g = 1.0f;
        gate_n += n;
        return;
    }
    filt = (float)tone_p[0] / 100.0f;
    res = (float)tone_p[1] / 100.0f;
    rate = pow2(((float)tone_p[2] - 50.0f) / 25.0f);
    depth = (float)tone_p[3] / 100.0f;
    (void)active;
    {
        float aLP = amt[DFX_LOWPASS], aHP = amt[DFX_HIGHPASS], aSW = amt[DFX_SWEEP], aPH = amt[DFX_PHASER],
              aGT = amt[DFX_GATE];
        float kl = 0.0f, kh = 0.0f, sf = 0.0f, sq = 0.0f, pa = 0.0f, pfb = 0.0f;
        float gperiod = s16_len * (tone_p[2] < 34 ? 2.0f : tone_p[2] < 67 ? 1.0f : 0.5f);
        float gsm = 1.0f - fm_expf(-1.0f / (0.002f * SR));
        if (aLP > 0.0f) {                     /* 18 kHz down to the knob's cutoff, 200 Hz .. 12.8 kHz */
            float fc = 18000.0f * fm_expf(aLP * fm_logf((200.0f * pow2(6.0f * filt)) / 18000.0f));
            kl = 1.0f - fm_expf(-FM_TWO_PI * fc / SR);
        }
        if (aHP > 0.0f) {                     /* 20 Hz up to the knob's cutoff, 100 Hz .. 3.2 kHz */
            float fc = 20.0f * fm_expf(aHP * fm_logf((100.0f * pow2(5.0f * filt)) / 20.0f));
            kh = 1.0f - fm_expf(-FM_TWO_PI * fc / SR);
        }
        if (aSW > 0.0f) {                     /* a low-pass sweeping 250 Hz .. 6 kHz, two bars a turn */
            float fc, u;
            sw_ph += (float)n * rate / (32.0f * s16_len);
            sw_ph -= (float)(int)sw_ph;
            u = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * sw_ph);
            fc = 250.0f * fm_expf(3.178f * u);
            sf = 2.0f * fm_sinf(3.14159265f * fc / SR);
            sq = 1.8f - 1.65f * res;
        }
        if (aPH > 0.0f) {                     /* four all-passes a side, 300 Hz .. 2.4 kHz, a third of a hertz */
            float u, fc, wv;
            phs_ph += (float)n * 0.35f * rate / SR;
            phs_ph -= (float)(int)phs_ph;
            u = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * phs_ph);
            fc = 300.0f * fm_expf(2.079f * u);
            wv = fm_tanf(3.14159265f * fc / SR);
            pa = (1.0f - wv) / (1.0f + wv);
            pfb = 0.30f + 0.45f * depth;
        }
        for (i = 0; i < (int)n; i++) {
            float *ch[2];
            int c;
            float g = 1.0f;
            ch[0] = &l[i];
            ch[1] = &r[i];
            if (aGT > 0.0f) {
                float tg = (float)gate_n < 0.55f * gperiod ? 1.0f : (1.0f - 0.9f * depth);
                gate_g += (tg - gate_g) * gsm;
                g = 1.0f - aGT * (1.0f - gate_g);
                gate_n++;
                if ((float)gate_n >= gperiod) gate_n = (uint32_t)((float)gate_n - gperiod);
            }
            for (c = 0; c < 2; c++) {
                float x = *ch[c];
                if (kl > 0.0f) {
                    lp_y[c] = fm_flush(lp_y[c] + kl * (x - lp_y[c]));
                    x = lp_y[c];
                }
                if (kh > 0.0f) {
                    hp_z[c] = fm_flush(hp_z[c] + kh * (x - hp_z[c]));
                    x -= hp_z[c];
                }
                if (sf > 0.0f) {
                    float high, y;
                    sv_low[c] = fm_flush(sv_low[c] + sf * sv_band[c]);
                    high = x - sv_low[c] - sq * sv_band[c];
                    sv_band[c] = fm_flush(sv_band[c] + sf * high);
                    y = sv_low[c];
                    x += aSW * (y - x);
                    if (x > 1.5f) x = 1.5f;
                    else if (x < -1.5f) x = -1.5f;
                }
                if (pa != 0.0f) {
                    float in = x + pfb * ph_fb[c], y = in;
                    int s;
                    for (s = 0; s < 4; s++) {
                        float o = pa * y + ph_z[c][s];
                        ph_z[c][s] = fm_flush(y - pa * o);
                        y = o;
                    }
                    ph_fb[c] = fm_flush(y);
                    x += aPH * 0.5f * (y - x);
                }
                *ch[c] = x * g;
            }
        }
    }
}
