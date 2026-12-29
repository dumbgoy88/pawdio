# Surround, effects and what they really do

Everything runs in 32-bit float inside PipeWire's filter graph at the graph's own sample rate;
Pawdio adds no resampling.

## Channel handling

- Streams with **more than two channels** skip the upmixer and reach their own speakers unchanged.
  5.1 with side channels and 5.1 with rear channels are matched by PipeWire at 0 dB.
- Streams with **one or two channels** go through the upmixer when a mode is chosen. "Front speakers
  only" is PipeWire's default: nothing is copied anywhere.
- Both can play at the same time; they meet in the main chain.

## Upmix modes

For left `L` and right `R`, with *e* = Voice focus, *s* = Ambience, and *g* the level knobs:

```
Front left   = g_front · (L − e·(L+R)/2)        Front right  = g_front · (R − e·(L+R)/2)
Center       = g_center · (L+R)/2
Rear left    = g_rear · (L − s·R)                Rear right   = ± g_rear · (R − s·L)
Subwoofer    = g_sub · (L+R)/2, 4th-order Butterworth low-pass
Rears then pass a 2nd-order low-pass ("Rear treble") and a delay ("Rear delay").
```

On 7.1, rear and side pairs play the same signal, each 3 dB lower. This is a **passive matrix**. It
is not a decoder for Dolby or DTS material and does not separate sources. "All speakers" is plain
copying and is labelled that way.

| Mode | Front | Center | e | Rear | s | Delay | Rear treble | Sub | Sub below |
|---|---|---|---|---|---|---|---|---|---|
| All speakers | −3 | −6 | 0 | −3 | 0 | 0 | full | −9 | 80 Hz |
| Surround | −1 | −6 | 0.3 | −3 | 1 | 12 ms | 7 kHz | −9 | 80 Hz |
| Music | −3 | −9 | 0 | −9 | 0.35 | 12 ms | 14 kHz | −12 | 80 Hz |
| Cinema | −3 | −3 | 0.7 | −4 | 0.9 | 20 ms | 7 kHz | −8 | 100 Hz |
| Rear speakers only | off | off | 0 | 0 | 0 | 0 | full | off | – |

"Custom matrix" edits the two gains per speaker directly.

## Downmix on stereo devices

Off: PipeWire's standard downmix. On: `L = FL + c·FC + r·RL + b·LFE` (same for the right).
"Prevent clipping" divides by `1 + c + r + b`, so full-scale input can never exceed full scale.
7.1 streams are first folded to 5.1 by PipeWire.

## Speakers

Level, delay, polarity, mute and "swap with" apply to all processed sound, after the effects. Bass
redirection splits each speaker with a 4th-order Linkwitz-Riley crossover and adds the low part to
the subwoofer. Leave it off if your receiver does this.

The speaker test plays noise from about 500 Hz to 2 kHz (45 Hz for the subwoofer) that never
exceeds −18 dBFS, at the device's current volume.

## Effects

| Effect | Implementation | Package |
|---|---|---|
| Equalizer, tone, high/low-pass | PipeWire biquads (RBJ formulas, minimum phase) | – |
| Preamp, width, balance, mono, delay, crossfeed | PipeWire mixers, delays, filters | – |
| Convolver | PipeWire's FFT convolver; WAV, FLAC, AIFF up to 10 s | – |
| Compressor, limiter, gate, auto gain, loudness | LSP Plugins (LV2) | `lsp-plugins-lv2` |
| Reverb, de-esser, bass enhancer | Calf (LV2) | `calf` |
| Noise suppression | RNNoise through Pawdio's LADSPA wrapper, 48 kHz only | `rnnoise` |

- Plugins work on speaker pairs, linked left to right. Center and subwoofer have their own
  instance, so a compressor does not link across pairs.
- Equalizer bands skip the subwoofer channel unless they are at 200 Hz or below.
- "Crossfeed" is a delayed, low-passed copy to the other ear, not an HRTF.
- "Loudness" applies the ISO 226 contour while keeping 1 kHz at the same level. You set the
  amount; it does not follow the volume knob.
- **Protection** is a look-ahead limiter at −0.3 dBFS after everything else. Without LSP Plugins it
  is a hard clamp at −0.26 dBFS.

## Latency

Processing runs inside the same PipeWire cycle, so only look-ahead adds delay: 3 ms for protection,
the look-ahead you set for a limiter, 10 ms for noise suppression.

## Importing equalizer presets

| Source | Supported | Not supported (you are told) |
|---|---|---|
| AutoEQ `ParametricEQ.txt` | everything | – |
| Equalizer APO | Preamp, PK, LS/HS (and C, Q forms), LP, HP, NO, BP, AP, `Channel: L/R` | Include, Convolution, Copy, IIR |
| Equalizer APO / AutoEQ GraphicEQ | approximated with 31 bands | exact FIR curve |
| EasyEffects JSON | equalizer, compressor, limiter | other effects, steep slopes, FFT modes |
