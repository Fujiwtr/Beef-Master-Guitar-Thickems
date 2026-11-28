# BEEF MASTER

Low-CPU guitar tone enhancer: **4-band movable saturator**, **pure low octave**, **Clip Me Daddy** (1–3 clipping stages), and **Make Me Wet ;)** (mono-safe stereo widening), and **Fuck Me** (a double-tracking doubler).
The UI has a nightclub theme: mirror-ball knobs that glow hotter pink the further you turn them, neon signs, spotlights and a light-up dance floor.
Formats: VST3, AU (Mac), Standalone.

## Signal flow

```
In -> Gate -> Tight -+-> 4-Band Saturator -> Clip Me Daddy (0-3 stages) -> Fizz Cut -> Make Room --+
                     |                                                                             +-> Make Me Wet ;) + Fuck Me doubler -> Output
                     +-> Octave tracker -> Pure Octave ---------------------------------------------+
                                     (or into the clippers when "Octave into clipper" is on)
```

## Controls

| Section | Control | What it does |
|---|---|---|
| **Input** | Input | Gain into the plugin (±24 dB) |
| | Gate | Noise gate threshold with hysteresis. Fully left = off |
| | Tight | Highpass (20–400 Hz) before everything else. Cuts flub before it gets saturated |
| **4-Band Saturator** | Low / Low Mid / High Mid / High **Drive** | Saturation per band (0–24 dB), with automatic level compensation |
| | … **Lvl** | Output level per band (−24 to +12 dB) |
| | Split 1 / 2 / 3 | Crossover points. The bands can be moved anywhere and they never overlap |
| | Shift | Moves all three splits together, ±1 octave |
| | Character | 0 % = symmetric/tape-like, 100 % = asymmetric/tube-like (more even harmonics) |
| | Mix | Parallel blend of clean and saturated signal |
| **Pure Low Octave** | Blend | How much of the sub-octave is mixed in |
| | Growl | Adds bass-amp grind around 950 Hz so the sub has definition on small speakers |
| | Octave into clipper | Off (default) keeps the sub clean. On sends it through Clip Me Daddy too, which glues it in |
| **Clip Me Daddy** | Stages | Off / 1 / 2 / 3 clippers in series |
| | Mode (per stage) | Soft (cubic knee), Hard (brickwall), Diode (asymmetric) |
| | Drive | Gain pushed into the clipper. This is what makes it louder and hotter |
| | Ceiling | Where the clipper flattens the signal |
| | Trim | Level after the stage |
| **Make Me Wet ;)** | Wetness | Stereo width |
| | Size | Size of the space (6–22 ms decorrelation) |
| **Fuck Me** | Curtain button | Click the curtains open to switch on the doubler. A flashing neon lips + "FUCK ME" sign lights up behind them |
| | Blend | Doubler amount. Defaults to 100 % when you switch it on |
| **Output** | *(both knobs)* | Party-balloon knobs: the balloon lies flat at minimum and rises and inflates as you turn up |
| | Fizz Cut | Lowpass (2–20 kHz) to tame fizz after the distortion stages |
| | Output | Final level |

### Why it sits in a mix
- **Make Me Wet ;)** builds width as mid/side: L = M + S, R = M − S. When the mix is folded to mono the side signal cancels completely (tested: −150 dB error), so you get no comb filtering and nothing vanishes in mono.
- The side signal is band-limited to about 320 Hz–7 kHz. Lows stay centred and the extreme highs don't fizz out wide.
- The width ducks a little on pick attacks, so transients stay centred and punchy and the sustain spreads wide.

### What Fuck Me does
- It adds two extra "takes" of your part at about 11.5 ms and 18.5 ms. Each one drifts in timing and pitch on two slow LFOs at unrelated rates, so it sounds like you tracked the part again instead of like a chorus.
- The doubles sit mostly in the sides, with everything below 170 Hz and above 6.5 kHz filtered out. The centre stays tight and the doubles don't add fizz.
- It ducks a little on pick attacks, so your note always hits first. Tested in mono: the level changes by only +0.23 dB, with no cancellation or smear.

### Why the octave sounds like a bass, not mush
- It's an OC-2-style divider that flips exactly at zero crossings, so it doesn't click.
- A **pitch-tracking 24 dB/oct lowpass** follows the note you play and strips the divider's buzzy harmonics. Measured: the 150–400 Hz "wool" zone is about 19 dB below the sub fundamental.
- There's a fixed dip at 230 Hz against boominess, plus a 2:1 leveller for even, bass-like sustain.
- **Make Room:** as you raise Blend, the guitar's own lows below ~130 Hz step aside, the way a guitar and bass split the low end in a band mix.
- Like any analog-style octaver it's **monophonic**. Single notes and riffs track well. Chords will glitch, the same as a real OC-2.

## Low CPU
- The core runs in mono (a guitar is mono). Stereo only happens at the final widener.
- There's no oversampling. Every saturator and clipper uses 1st-order antiderivative anti-aliasing (ADAA) to keep aliasing down.
- Filter coefficients update every 32 samples, not every sample.
- **Benchmark:** with everything maxed (gate, 4 bands driven 12 dB, octave, 3 clip stages, widener), it uses about **0.7 % of one CPU core** at 48 kHz (≈150 ns per sample, ~138× realtime).

## Building

### Easiest: let GitHub build it
1. Make a new GitHub repo and push this folder to it.
2. Open the **Actions** tab. The *Build Beef Master* workflow runs automatically.
3. Download **BeefMaster-Windows** or **BeefMaster-macOS** from the finished run's artifacts.

### Locally
You need CMake 3.22+ and a C++17 compiler (Visual Studio 2022 on Windows, Xcode on Mac). JUCE downloads automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
The plugins end up in `build/BeefMaster_artefacts/Release/`.

### Install
- **Windows VST3:** copy `Beef Master.vst3` to `C:\Program Files\Common Files\VST3\`
- **Mac VST3:** `~/Library/Audio/Plug-Ins/VST3/` · **AU:** `~/Library/Audio/Plug-Ins/Components/`
- Unsigned Mac builds: if macOS blocks the plugin, run `xattr -cr ~/Library/Audio/Plug-Ins/Components/Beef\ Master.component` (and the same for the .vst3).

### DSP test / benchmark (no JUCE needed)
```bash
g++ -O2 -std=c++17 tests/bench.cpp -o bench && ./bench
```
