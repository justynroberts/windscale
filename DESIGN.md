# Design

- **Palette:** Graphite Pro from the `uncodixfy` tables. Ground `#18181b`, side panels `#1c1c1f`, raised `#27272a`,
  line `#3a3a40`, text `#fafafa`, quiet text `#a1a1aa`.
- **Colour means harmonic function, and nothing else.** Teal `#14b8a6` is tonic, purple `#a855f7` is subdominant,
  pink `#ec4899` is dominant. A chord that is sounding is filled with its colour; one that is not carries a short bar
  of it. Controls (sliders, switches, buttons) are neutral, so the three colours are never spent on decoration. The
  one borrowed use: the key chosen on the circle is outlined in pink, since it is where the music is pulled next.
- **Typeface:** Hanken Grotesk, Regular and SemiBold, bundled in `assets/` with its licence (SIL OFL). It has no
  flat or sharp signs, so chords are spelled the lead-sheet way: `Bb`, `F#m7b5`.
- **Layout:** one fixed sheet of 1280 x 900, scaled as a whole. Three columns: where progressions come from (library,
  generator) on the left, the harmony (chords of the key, the progression, the keyboard) in the middle, how it is
  played and where it goes next (modulation) on the right. Nothing is behind a tab.
- **The one recognisable idea:** the chord grid. Every degree of the scale is a column, every colour of chord a row,
  and the pull of each chord is visible before it is played.
- **The picture at the top (0.2):** the band above the grid draws what is sounding. On the left the twelve notes in a
  circle, C at the top: the scale is a thin outline, the chord a shape filled with its function's colour, the root a
  white dot. On the right the pattern being played, sixteen steps for a rhythm (tall for the whole chord, short at the
  bottom for the bass note, upper part for the notes above it, white where accented) or one turn of the arpeggio as
  steps of height. Both are drawn from the engine's own tables (`kRhythms`, `Brain::arpIndex`).
- **The mark and the icon:** a major triad on the same circle of twelve, its three corners in the three function
  colours. `ui::drawMark` draws it in the top bar and, through `windscale_plugin_tests --icon assets/icon.png`, the
  app icon, so there is one drawing.
- **Motion:** one thing moves: the step of the pattern that is sounding is lit. With the system's Reduce Motion
  setting on, it is not shown. Everything else is a change of fill.
- Radius 4, hairlines, no shadows, no gradients. The About button is the `i` at the end of the top bar.
