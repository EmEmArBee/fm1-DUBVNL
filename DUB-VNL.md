# DUB/VNL

DUB/VNL is a fork of [VNL-1](https://github.com/pianomansam/fm1-vnl) (a generative lo-fi groovebox for the M-VAVE FM-1, by
pianomansam) with a drop-in FX section after [GIO-1](https://github.com/GuinanNo1/fm1-gio) (Charles Vestal and Ian Guinan),
a DUB delay and a DUB reverb. Firmware identity `FM-1_95`. With nothing held and both DUBs off it plays exactly as VNL-1 does
(the same audio, bit for bit).

## Controls

| Control | Does |
| --- | --- |
| ENV | the Mixer (it was FX's in VNL-1) |
| FX | the FX mode on / off. Its screen shows the effects held, where they go (MASTER or a part) and both DUBs |
| keys in the FX mode | the effects play while the key is held, each easing in (30 ms) and out (250 ms) |
| G# (any screen) | the DUB delay on / off. Held 0.5 s: the knobs go to it |
| A# (any screen) | the DUB reverb on / off. Held 0.5 s: the knobs go to it |
| D (any screen but Sections) | the noise (the bed: surface noise and ambience) muted / back |
| mixer | the lowest step (-12) is silence now (it was -12 dB); the lead's ear candy follows the lead's level |
| K1-K4, a DUB on | the DUB's four values; with both on, the knobs follow the last one turned on or held |
| K1-K4, FX mode, an effect held | that effect's four values (below) |

The mixer keys F G A B C (drums, bass, accompaniment, lead, pad) keep muting (tap) and soloing (hold) on every screen.
F# (the end-of-section move) and G5 (the held stutter) are as in VNL-1 and work in the FX mode too.

### The effects (FX mode)

Keys from E (MI): the white keys E F G A B C D E F, then the black keys C# D# F# G# A# C#. D# (second group) and F# (top) are free.
Hold an effect and turn K1-K4: they shape that effect (the screen shows the four names and values).

| Key | Effect | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- |
| E | THROW (the mix thrown into the delay) | send | feedback | tone | reverb |
| F | TIME (the delay's time scaled, the repeats bend) | ratio | send | feedback | glide |
| G | SWELL (reverb swells in) | level | rise | decay | damping |
| A | REVERB | level | decay | damping | return |
| B | WASH (reverb drowns the mix) | level | decay | dark | duck |
| C | FREEZE (the mix is fed in, then the tank rings on) | fill | decay | dark | level |
| D | LOWPASS (closing; 2-pole) | cutoff | resonance | speed | mix |
| E | HIGHPASS (opening; 2-pole) | cutoff | resonance | speed | mix |
| F | SWEEP (resonant low-pass, two bars a turn) | range | resonance | rate | mix |
| C# | PHASER (six stages, stereo) | rate | depth | feedback | mix |
| D# | GATE (rhythmic chop) | rate 1/8-1/32 | duty | depth | smooth |
| F# | DROP | mode: drums+bass, drums, bass, no drums | | | |
| G# (2nd) | STUTTER (a slice caught at a 16th and repeated, fixed) | length 1/8-1/32 | tone | | |
| A# (2nd) | ROLL (the slice halves down to a 64th while the master swells) | start length | ramp | crescendo | tone |
| C# (2nd) | TAPESTOP (slows to a stop while held, spins up on release) | stop time | start time | curve | |

LOWPASS, HIGHPASS and SWEEP can be aimed at one part: hold the effect key, then hold a mixer key with it (F drums, G bass,
A accompaniment, B lead, C pad); let go of the mixer key and it goes back to the master. The other effects always act on the
master. G5 (VNL-1's own dynamic stutter) works as before; Stutter, Roll and Tape stop share the stutter's buffer, so they
wait for each other.

### The DUB delay and reverb

The delay is the lo-fi chain's tape delay (7.35 kHz, dark by design) with its controls open: K1 time (about 60 ms to 1 s),
K2 feedback (up to 110 %, past 85 % it saturates and sings without blowing up), K3 tone of the loop, K4 send (the whole mix
into the delay). The reverb is Rings' reverb with K1 decay, K2 damping, K3 send (the whole mix into it), K4 return level.

## What is not in it

GIO-1's Octave (a bass octave up) is not ported: it leans on GIO-1's own engine. Stutter, Roll and Tape stop are written
fresh on VNL-1's stutter buffer, not GIO-1's.

## Credits

VNL-1 by pianomansam, on fm1-base and felucca-bsp (see CREDITS.md). The FX section's names and keys-held behaviour
follow GIO-1 (MPL-2.0); its code and DSP are written here for VNL-1's master. Licence as VNL-1: GPL-3.0-or-later source,
GPL-3.0-only binary.
