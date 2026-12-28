# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Windscale is an audio plug-in (JUCE 8, C++17) that turns keys into chords: scale chords, a progression library and
generator, modulation routes, an arpeggiator. Its output is MIDI. By Fintonlabs. Load the `vst-plugin` skill before
changing it, and `uncodixfy` plus `house-style` before touching the window.

Read `ARCHITECTURE.md` first (layers, the rules that are easy to break, what is saved for ever) and `DESIGN.md` before
any change to the look.

## Commands

```sh
# The engine alone: no JUCE, a few seconds. Work here first.
clang++ -std=c++17 -O2 -Wall -Wextra -Icore tests/engine_tests.cpp -o /tmp/et && /tmp/et

# Everything. A local JUCE checkout avoids fetching it; the CLAP path is optional.
cmake -B build -DWINDSCALE_JUCE_PATH=$HOME/work/vst-2026/chordblueprint/external/JUCE \
               -DWINDSCALE_CLAP_PATH=$HOME/work/vst-2026/chordblueprint/external/clap-juce-extensions
cmake --build build -j8
ctest --test-dir build --output-on-failure

# Only the plug-in tests (the real processor and window, no DAW), and pictures of the window in every state.
cmake --build build -j8 --target windscale_plugin_tests
build/windscale_plugin_tests_artefacts/Release/windscale_plugin_tests
build/windscale_plugin_tests_artefacts/Release/windscale_plugin_tests --snapshots shots   # then read the PNGs
build/windscale_plugin_tests_artefacts/Release/windscale_plugin_tests --icon assets/icon.png   # redraw the icon after changing ui::drawMark

# Load it as a host does (pluginval and auval). auval tests the INSTALLED component, so install and sign first.
~/.claude/skills/vst-plugin/reference/validate-mac.sh build/Windscale_artefacts/Release/VST3/Windscale.vst3 aumu Wnds Fntl
auval -v aumi Wndx Fntl
```

There is no way to run one test: each test program is a single `main` that prints one line per check and a count at
the end. Both exit non-zero on any failure. To narrow down, read the `FAIL:` lines.

`-DWINDSCALE_INSTALL=ON` copies the plug-ins to `~/Library/Audio/Plug-Ins` after a build. Ableton keeps the old copy
until it is quit and reopened.

## Shape

- `core/` is header-only and has no JUCE: `Theory.h` (scales, chords, voicing), `Harmony.h` (function, substitutes,
  modulation, key detection), `Library.h` (progressions as Roman numerals), `Generator.h`, `Brain.h` (the real-time
  performer), `Synth.h` (the built-in sound).
- `plugin/Processor.*` owns the parameters, the progression (`Sequence`), undo, state and MIDI export.
  `plugin/Editor.*` is the window: one fixed 1280 x 900 sheet scaled as a whole, positions written out in
  `Content::Content`.
- Two targets from one processor: `Windscale` (instrument with MIDI out) and `WindscaleFX` (AU MIDI effect, Apple only).

## Things to know before editing

- `core/` names live in `namespace windscale` and `Editor.cpp` uses both that and `juce`. A core type named like a
  JUCE one (`Colour`, `Path`) will not compile there: that is why they are `ChordColour` and `Route`.
- Chord names are ASCII (`Bb`, `F#m7b5`): the bundled typeface has no flat or sharp glyphs. Use `spellChord` for
  anything shown, so chords from outside the key get the right accidental.
- Adding a progression: one line in `kLibrary` (`core/Library.h`). The engine test parses every entry; a small
  numeral is minor, so `ii7` is a minor seventh and `i7` is the way to write a minor seventh on the tonic.
- Adding a scale, colour, voicing, style, sound, rhythm or parameter: add to the END of its list. Sessions save the
  index.
- A rhythm pattern is one `pattern("Name", "x...b...t...X...")` line at the end of `kRhythms` (`core/Brain.h`); an arpeggio
  order needs a case in both `Brain::arpIndex` and `Brain::arpPeriod`. The window's pattern picture reads the same tables.
- A new sound needs its `trimDb` set from the levels the engine test prints, so all sounds sit within 4 dB.
- Anything that emits notes must go through `Brain::soundOn` / `soundOff` / `later`, or the "no note started or
  stopped twice" test will fail and notes will hang in a host.
- No release, signing or publishing without being asked in that message.
