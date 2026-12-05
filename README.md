# Wildpanel

A semi-modular VST3/AU instrument whose modules recreate the *function* of a
classic Serge-format panel, patched with cables in a clean, flat patcher.
Names and graphics are original.

## Modules

| Panel | Recreates | What it does |
|---|---|---|
| **Timbral Osc** | NTO | 1V/oct VCO, second pitch input with portamento, CV with amount, through-zero linear FM with VCA depth, exp FM, hard sync. Outputs sine (Timbre folds it, Phase adds asymmetry), triangle, band-limited saw and square. |
| **Mixer 3** | 3-ch mixer | Three inputs with gain up to 1.5x, normal and inverted outputs. |
| **Wave Multiplier** | Wave Multipliers | A: linear VCA (or rounded squarer with "Hi"). B: sine wavefolder that sweeps odd harmonics. C: full-wave rectifier crossfade (even harmonics) plus a squared-up copy. |
| **Smooth / Stepped** | SSG | Smooth: linear slew with rate CV, Hold, Cycle (becomes a triangle LFO). Stepped: sample & hold with slew. Coupler comparator between the two (and inverted). |
| **Noise x3** | Noise source | White, pink, coloured (dark-to-bright knob), random S&H voltages (external or internal clock) and slewed random. |
| **Dual Slope** | DUSG | Two rise/fall generators: trigger = AR envelope, gate into "In" = ASR/slew, Cycle = LFO. 1V/oct and variable CV (to rise, fall or both), END outputs, Max(A,B). |
| **Slope Filter** | VCFS | Two crossfaded inputs, simultaneous low/band/high. Slope knob: 6 dB/oct at minimum, 12 dB/oct at centre, rising resonance above. |
| **Q Filter** | VCFQ | State-variable filter with low/band/high/notch, level-compensated and overdrive inputs, Q with CV, ping input, self-oscillates at full Q. |
| **Comparator / Divider** | NCOM | Comparator with threshold, divide-by-N (1–31, CV) clocked by an input or by the comparator, N-step staircase in whole tones. |
| **Crossfade Proc** | Active Processor | Linear A/B crossfader with CV, plus scale (-2..2, so also an inverter) and offset section. With nothing patched into Scale In, Scaled is a constant voltage source. |
| **Stereo Out** | Stereo mixer | Four channels with level, pan and pan CV, master. Feeds the plugin output. |
| **MIDI** | — | Pitch (last-note priority, glide, bend), gate, trigger, velocity, mod wheel, pressure, bend. "Scale Tuning" maps keys through the loaded .scl. |
| **Scala Quantizer** | — | Quantises a voltage to the loaded .scl scale (any period), root transpose, optional trigger to sample, "Changed" trigger output. |
| **Matrix 4x4** | Matrix mixer | Four inputs to four outputs with bipolar gains, for audio or modulation. |
| **Audio In** | — | The host's audio input, so Wildpanel can also be used as an effect. |

Signals follow modular conventions: audio and bipolar CV about ±5 V, gates 0/5 V,
pitch 1 V/oct with 0 V = middle C. Module outputs clip at ±12 V like hardware rails.
Feedback patches are allowed: a cable that goes "backwards" in processing
order has a one-sample delay.

## Patching

* Drag from any output jack to any input jack (or the other way round).
* Inputs sum all their cables.
* Each cable has a dot at its midpoint: drag it up/down to set the amount
  (-2..2, Shift for fine, snaps at -1/0/1). Negative cables are dashed.
  Double-click the dot to remove the cable; right-click for presets.
* Right-click a jack to remove its cables.
* "Default patch" restores a playable mono voice:
  MIDI → Timbral Osc saw → Q Filter → Wave Multiplier A (VCA) → Stereo Out,
  with Dual Slope A as an envelope on the filter and VCA.

Scala files: use **Load .scl** in the header. Example scales are in `scales/`.

## Building on macOS

Requirements: Xcode command line tools (`xcode-select --install`) and CMake 3.22+
(`brew install cmake`).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DWP_COPY_PLUGIN=ON
cmake --build build --config Release --target Wildpanel_VST3 Wildpanel_AU Wildpanel_Standalone -j8
```

With `WP_COPY_PLUGIN=ON` the build installs to `~/Library/Audio/Plug-Ins/VST3`
and `~/Library/Audio/Plug-Ins/Components`. JUCE 8.0.9 is downloaded on the first
configure; pass `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE` to use a local copy.

## Tests

```sh
cmake -S . -B build-core -DWP_BUILD_PLUGIN=OFF && cmake --build build-core && ./build-core/wp_tests
```

The core tests check oscillator tuning, slope timing, the divider, the
quantizer, filter slopes, self-oscillation, Scala parsing, and run random
patches to make sure everything stays finite. `-DWP_BUILD_HOSTTEST=ON` builds a
small VST3 host that loads the built plugin and checks playback and state.

## Layout

* `core/` JUCE-free DSP engine and modules (`wp::Engine`)
* `plugin/` JUCE processor, editor and patcher UI
* `tests/` core tests, `tools/hosttest/` VST3 host test
* `scales/` example Scala files
