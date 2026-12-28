# Windscale

A chord workstation for writing music. Pick a key and every key of your keyboard plays a chord that belongs to it;
build a progression from the chords on offer, from a library of 197 progressions in 20 styles, or have one written for
you; then move to another key by a route that makes musical sense. It sends MIDI to whatever instrument you like, and
has a small sound of its own for trying things out. By Fintonlabs.

## What it does

- **Chords from every key.** In any of 20 scales, each key plays the chord built on that note: triads, sevenths,
  ninths, suspended, add 9, sixths or fifths. Keys outside the scale snap, play a passing diminished chord, or stay
  silent.
- **The chord grid.** Every chord of the key at once, with the chords borrowed from the parallel key and the dominant
  that leads to each degree. Colour shows function: tonic, subdominant, dominant.
- **Progressions.** Sixteen slots. Load one from the library, add to it, generate one in twelve styles with Colour and
  Spice, or save your own. Each chord has its own length, inversion and octave, and a list of substitutes.
- **Modulation.** Choose a key on the circle of fifths and get up to six routes there: pivot chord, dominant,
  two-five-one, tritone slide, backdoor and diminished.
- **Playing.** Seven voicings, voice leading, a bass note, latch; held chords, an arpeggio in ten orders or one of
  32 rhythm patterns (some split the chord into a bass note and the notes above it); strum, swing, humanise.
- **Key detection.** Play, and it tells you the key.
- **MIDI out.** Follows the host's transport, exports a MIDI file, or drag the progression straight into a track.
- **Pads.** In pad mode the keys from C1 play the progression's chords and the rest of the keyboard plays through.

## In a host

Load **Windscale** on an instrument track. To drive another instrument, route this track's MIDI output to it and
switch off Sound in the top bar. In Logic, use **Windscale MIDI FX** in the MIDI FX slot of the instrument.

## Build and test

```sh
cmake -B build                       # fetches JUCE 8.0.9, or pass -DWINDSCALE_JUCE_PATH=<checkout>
cmake --build build -j8
ctest --test-dir build --output-on-failure
```

- `-DWINDSCALE_INSTALL=ON` copies the plug-ins to `~/Library/Audio/Plug-Ins` after each build.
- `-DWINDSCALE_CLAP_PATH=<clap-juce-extensions checkout>` also builds a CLAP.
- The engine alone, in seconds: `clang++ -std=c++17 -O2 -Icore tests/engine_tests.cpp -o /tmp/et && /tmp/et`
- Pictures of the window: `build/windscale_plugin_tests_artefacts/Release/windscale_plugin_tests --snapshots shots`

It builds on macOS (VST3, AU, Standalone), Windows (VST3, Standalone) and Linux (VST3, Standalone).

## Licence

MIT. Built with [JUCE](https://juce.com), which has its own licence. The typeface is Hanken Grotesk, under the SIL
Open Font Licence (`assets/OFL-HankenGrotesk.txt`).
