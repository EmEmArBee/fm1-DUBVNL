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
| K1-K4, a DUB on | the DUB's four values; with both on, the knobs follow the last one turned on or held |
| K1-K4, FX mode | the effects' tone: filter, resonance, rate, depth |

The mixer keys F G A B C (drums, bass, accompaniment, lead, pad) keep muting (tap) and soloing (hold) on every screen.
F# (the end-of-section move) and G5 (the held stutter) are as in VNL-1 and work in the FX mode too.

### The effects (FX mode)

Keys from E (MI): white keys E F G A B C D E F, then the black keys C# D# F#.

| Key | Effect | What it does while held |
| --- | --- | --- |
| E | THROW | the mix thrown into the delay (a dub throw) |
| F | TIME | the delay's time halved (the tape bends) |
| G | SWELL | the reverb swells in |
| A | REVERB | a burst of reverb |
| B | WASH | the reverb drowns the mix, longer and darker |
| C | FREEZE | the reverb's tail held, nothing new fed in |
| D | LOWPASS | master low-pass, closing |
| E | HIGHPASS | master high-pass, opening |
| F | SWEEP | a resonant low-pass sweeping over two bars |
| C# | PHASER | a four-stage phaser |
| D# | GATE | a rhythmic chop on the 16ths |
| F# | DROP | everything but the drums and the bass out |

LOWPASS, HIGHPASS and SWEEP can be aimed at one part: hold the effect key, then hold a mixer key with it (F drums, G bass,
A accompaniment, B lead, C pad); let go of the mixer key and it goes back to the master. The other effects always act on the
master.

### The DUB delay and reverb

The delay is the lo-fi chain's tape delay (7.35 kHz, dark by design) with its controls open: K1 time (about 60 ms to 1 s),
K2 feedback (up to 110 %, past 85 % it saturates and sings without blowing up), K3 tone of the loop, K4 send (the whole mix
into the delay). The reverb is Rings' reverb with K1 decay, K2 damping, K3 send (the whole mix into it), K4 return level.

## What is not in it

GIO-1's Stutter (VNL-1 has its own on G5), Tape Stop, Octave and Roll are not ported: they lean on GIO-1's own engine or
need buffers the FM-1's RAM does not have to spare here.

## Credits

VNL-1 by pianomansam, on fm1-base and felucca-bsp (see CREDITS.md). The FX section's names and keys-held behaviour
follow GIO-1 (MPL-2.0); its code and DSP are written here for VNL-1's master. Licence as VNL-1: GPL-3.0-or-later source,
GPL-3.0-only binary.
