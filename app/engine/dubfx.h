/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DUB/VNL: the FX section (after GIO-1's drop-in effects), the DUB delay and the DUB reverb.

   The drop-in effects work while their key is held, each easing in and out. LowPass, HighPass and Sweep may be aimed
   at one part's bus (an effect key held, then a mixer key held with it); every other effect acts on the master.
   The DUB delay is the lo-fi chain's tape delay (fx.c) with its time, feedback, tone and send under the knobs; the
   DUB reverb is Rings' reverb (rings_fx.c) with its decay, damping, send and level under them. With nothing held and
   both DUBs off, every value is the one VNL-1 always had: the mix is unchanged. */
#ifndef ENGINE_DUBFX_H
#define ENGINE_DUBFX_H
#include <stdint.h>

/* the drop-in effects, in the order of their names */
enum { DFX_THROW, DFX_TIME, DFX_SWELL, DFX_REVERB, DFX_WASH, DFX_FREEZE, DFX_LOWPASS, DFX_HIGHPASS, DFX_SWEEP,
       DFX_PHASER, DFX_GATE, DFX_DROP, DFX_STUTTER, DFX_ROLL, DFX_TAPESTOP, DFX_N };
extern const char *const DFX_NAME[DFX_N];

/* what the wet loop (fx.c) asks each block: 1 / 0 values when nothing is engaged */
typedef struct {
    float dl_time_s;      /* the delay's time in seconds, 0: the tempo's (a dotted 8th) */
    float dl_time_mul;    /* its factor (Time x2 halves it) */
    float dl_fb;          /* feedback; above 0.85 the loop saturates */
    float dl_lpk;         /* the loop's one-pole coefficient at the delay's rate */
    float dl_send;        /* the master mix into the delay (0: only the parts' own sends) */
    float dl_send_mul;    /* the parts' sends' factor */
    float dl_glide;       /* the time's glide factor (1: VNL-1's) */
    float dry_duck;       /* the dry mix's gain under the reverb (Wash ducks it; 1) */
    float rv_send;        /* the master mix into the reverb */
    float rv_send_mul;
    float rv_krt, rv_klp, rv_out, rv_in;   /* Rings' reverb: time, damping, return level, input gain factor */
} dubfx_wet_t;
void dubfx_wet(dubfx_wet_t *w);

/* the render's (voices.c, after the stutter): the master effects on a chunk; the 16th's tick (app.c): samples a
   16th, its place in the bar; the drop-in effects' amounts, for the lights */
void dubfx_block(float *l, float *r, uint32_t n);
void dubfx_step(float s16, int st);
unsigned dubfx_drop_mask(void);              /* the role bits (V_*) Drop mutes now, 0 when it is not held */

/* the panel's (ui/dubui.c, the main loop) */
void dubfx_init(void);
void dubfx_hold(int fx, int on);             /* an effect's key down / up */
void dubfx_aim(unsigned roles);              /* the mixer keys held with it: role bits (V_*), 0 the master */
void dubfx_shape(int fx, int k, int detents); /* K1-K4 while an effect is held: that effect's four values */
int dubfx_shape_val(int fx, int k);          /* 0..100 */
const char *dubfx_shape_name(int fx, int k); /* NULL: the knob does nothing for this effect */
int dubfx_shape_text(int fx, int k, char *out, int max);   /* its value as shown (Drop's mode in words) */
void dubfx_delay(int on);
void dubfx_reverb(int on);
int dubfx_delay_is_on(void);
int dubfx_reverb_is_on(void);
int dubfx_held(void);                        /* bit per effect held now */
void dubfx_delay_knob(int k, int detents);   /* K1-K4: time, feedback, tone, send */
void dubfx_reverb_knob(int k, int detents);  /* K1-K4: decay, damping, send, level */
int dubfx_delay_val(int k);                  /* 0..100 */
int dubfx_reverb_val(int k);

#endif
