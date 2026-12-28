# Architecture

Windscale turns keys into chords. Its real output is MIDI; the built-in sound is only there so it can be heard alone.

```
core/      header-only C++17, no JUCE. All the music.
plugin/    JUCE wrapper: Processor (parameters, state, MIDI in and out) and Editor (the window).
tests/     engine_tests.cpp (no JUCE) and plugin_tests.cpp (the real processor and window, no DAW)
assets/    the typeface and its licence
```

## core

- `Theory.h`: scales, chords, names, Roman numerals, voicing. A chord is a root and a 12-bit set of intervals
  (`Chord::mask`), not an index into a table, so whatever a scale stacks has a home and sessions do not depend on the
  order of the quality table. `diatonicChord` builds the chord on a degree; `parseRoman` reads `ii7 V7 Imaj7:8`;
  `voiceChord` turns a chord into notes and never allocates.
- `Harmony.h`: harmonic function, substitutes, borrowed chords, secondary dominants, modulation routes, key detection.
- `Library.h`: the progression library, plain data in Roman numerals. A test reads every line.
- `Generator.h`: writes progressions by walking between functions with per-style odds. Same style, seed and settings
  always give the same result.
- `Brain.h`: the performer, on the audio thread. Keys in, notes out: scale chords, pads, arpeggio, rhythm, strum,
  latch, and the progression following the host.
- `Synth.h`: the built-in sound.

## Rules that are easy to break

- **Time comes from the host's song position.** Arpeggio steps and chord changes are computed from the beat, never
  from a running counter, so a loop, a jump or a tempo change lands in the right place. Stopped, the Brain runs its own
  clock from the moment a key goes down.
- **Every note that starts is stopped.** Each sounding note carries an id (`gen[]`); a note-off only acts if its id
  still owns the note. The random test in `engine_tests.cpp` fails on any note started or stopped twice.
- **Nothing allocates or locks in `processBlock`.** The progression reaches the audio thread by a try-lock copy
  (`shared` to `playingSong`); clicks in the window arrive through a lock-free queue.
- **Settings are parameters, the progression is not.** Everything in `Live` is read from the parameters each block, so
  automation works. The progression is saved as text in the session (`stepsToText`).
- **Saved for ever:** parameter IDs, the order of every choice list (scales, colours, voicings, styles, sounds,
  rhythms), `PLUGIN_CODE` (`Wnds`, and `Wndx` for the MIDI effect), the maker code `Fntl` and the bundle IDs. Add to
  the end; never reorder.
- **Chords are spelled in ASCII** (`Bb`, `F#m7b5`): the typeface has no flat or sharp signs.

## Two plug-ins, one processor

`Windscale` is an instrument with MIDI out (VST3, AU, Standalone, CLAP). `Windscale MIDI FX` is an Audio Unit MIDI
effect for Logic. `WINDSCALE_MIDI_FX` switches the bus layout and hides the sound controls.
