// MIT License - Copyright (c) fintonlabs.com
// Writes new progressions. It walks between harmonic functions (tonic, subdominant, dominant) with odds that differ per
// style, then colours and spices the result: sevenths and ninths, borrowed chords, secondary dominants, tritone
// substitutes. The same style, seed and settings always give the same progression.
#pragma once
#include "Harmony.h"
#include <vector>

namespace windscale {

struct StyleDef {
    const char* name;
    int scales[3];              // one is picked by the seed
    float move[3][3];           // from function (row) to function (column): tonic, subdominant, dominant
    float seventh, ninth, sus;  // how often a chord is coloured, at the default colour setting
    float borrow, secondary, tritone, split;   // spice, at the default setting
    bool majorFive;             // in a minor scale, make the dominant major
    bool turnaround;            // end on a chord that wants to go round again
    float beats;                // the usual length of a chord
};
// The order is saved in sessions: add to the end.
constexpr StyleDef kStyles[] = {
    { "Pop", { kMajor, kMajor, kMinor }, { { .15f, .5f, .35f }, { .35f, .15f, .5f }, { .7f, .25f, .05f } }, .1f, 0, .08f, .08f, .05f, 0, 0, false, true, 4 },
    { "Ballad", { kMajor, kMajor, kMinor }, { { .2f, .5f, .3f }, { .3f, .2f, .5f }, { .75f, .2f, .05f } }, .35f, .05f, .15f, .15f, .1f, 0, .1f, true, true, 4 },
    { "Rock", { kMixolydian, kMinor, kDorian }, { { .2f, .45f, .35f }, { .5f, .15f, .35f }, { .65f, .3f, .05f } }, 0, 0, .05f, .05f, 0, 0, 0, false, false, 4 },
    { "Jazz", { kMajor, kMajor, kHarmonicMinor }, { { .1f, .65f, .25f }, { .1f, .1f, .8f }, { .8f, .1f, .1f } }, .7f, .3f, .05f, .1f, .35f, .2f, .3f, true, true, 4 },
    { "Neo soul", { kMajor, kDorian, kMinor }, { { .15f, .6f, .25f }, { .25f, .2f, .55f }, { .65f, .25f, .1f } }, .45f, .55f, .1f, .2f, .25f, .25f, .15f, true, true, 4 },
    { "Lo-fi", { kMajor, kMajor, kDorian }, { { .15f, .6f, .25f }, { .3f, .2f, .5f }, { .7f, .2f, .1f } }, .7f, .3f, .05f, .12f, .15f, .08f, .05f, false, true, 4 },
    { "House", { kMinor, kDorian, kMajor }, { { .25f, .5f, .25f }, { .45f, .2f, .35f }, { .6f, .35f, .05f } }, .6f, .2f, .05f, .05f, 0, 0, 0, false, false, 4 },
    { "Trance", { kMinor, kMinor, kHarmonicMinor }, { { .2f, .45f, .35f }, { .35f, .15f, .5f }, { .7f, .25f, .05f } }, 0, 0, .12f, .05f, 0, 0, 0, false, false, 4 },
    { "Ambient", { kMajor, kLydian, kDorian }, { { .3f, .55f, .15f }, { .6f, .25f, .15f }, { .6f, .35f, .05f } }, .55f, .35f, .3f, .1f, 0, 0, 0, false, false, 8 },
    { "Cinematic", { kMinor, kHarmonicMinor, kLydian }, { { .25f, .45f, .3f }, { .4f, .2f, .4f }, { .6f, .3f, .1f } }, .05f, 0, .1f, .35f, .05f, 0, 0, true, false, 4 },
    { "Funk", { kDorian, kMixolydian, kMinor }, { { .35f, .5f, .15f }, { .6f, .15f, .25f }, { .7f, .25f, .05f } }, .6f, .4f, .05f, .05f, .1f, .1f, .1f, false, false, 4 },
    { "Dark", { kPhrygian, kHarmonicMinor, kMinor }, { { .35f, .45f, .2f }, { .55f, .15f, .3f }, { .7f, .25f, .05f } }, .1f, 0, .05f, .15f, 0, 0, 0, false, false, 8 },
};
constexpr int kNumStyles = (int) (sizeof kStyles / sizeof kStyles[0]);

struct Generated { int scale = 0; std::vector<Step> steps; };

namespace detail {
struct Dice {
    uint64_t state;
    explicit Dice(uint64_t seed) : state(seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
    uint64_t next() { uint64_t z = (state += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
    float unit() { return (float) (next() >> 40) / (float) (1 << 24); }
    bool chance(float p) { return unit() < p; }
    int below(int n) { return n <= 0 ? 0 : (int) (next() % (uint64_t) n); }
};
}

// colour and spice run 0 to 1, with 0.5 meaning "as the style usually is". bars is how many chords' worth of time.
inline Generated generateProgression(int style, uint32_t seed, int bars, float colour = 0.5f, float spice = 0.5f) {
    const auto& st = kStyles[std::clamp(style, 0, kNumStyles - 1)];
    detail::Dice dice(((uint64_t) (uint32_t) style << 32) ^ seed);
    Generated out; out.scale = st.scales[dice.below(3)];
    bars = std::clamp(bars, 2, kMaxSteps); const int key = 0, scale = out.scale, count = scaleDef(scale).count;
    const float more = colour * 2, hot = spice * 2;

    // Which degrees do which job in this scale.
    std::vector<int> pool[3];
    for (int d = 0; d < count; ++d) {
        const Chord c = diatonicChord(key, scale, d, kTriad);
        if (((c.has(6) && !c.has(7)) || c.has(8)) && d != 0 && st.seventh < 0.5f) continue;      // diminished and augmented triads only where sevenths soften them
        pool[functionOf(c, key)].push_back(d);
    }
    if (pool[kDominant].empty()) pool[kDominant] = pool[kSubdominant];
    if (pool[kSubdominant].empty()) pool[kSubdominant] = pool[kTonic];

    std::vector<int> degrees; std::vector<int> jobs; int job = kTonic, degree = 0;
    if (!dice.chance(0.7f)) { job = dice.chance(0.5f) ? (int) kSubdominant : (int) kTonic; degree = pool[job][(size_t) dice.below((int) pool[job].size())]; }
    degrees.push_back(degree); jobs.push_back(job);
    for (int i = 1; i < bars; ++i) {
        const float r = dice.unit(); const float* row = st.move[job];
        int next = r < row[0] ? kTonic : r < row[0] + row[1] ? kSubdominant : kDominant;
        if (i == bars - 1 && st.turnaround) next = kDominant;
        if (i == bars - 1 && !st.turnaround && next == kTonic) next = kSubdominant;      // the loop's first chord is the arrival
        int pick = degree;
        for (int tries = 0; tries < 8 && pick == degree; ++tries) {
            const auto& p = pool[next]; pick = p[(size_t) dice.below((int) p.size())];
            if (next == kTonic && dice.chance(0.45f)) pick = 0;
            if (next == kDominant && dice.chance(0.5f) && degreeOf(key, scale, 7) >= 0) pick = degreeOf(key, scale, 7);
        }
        degree = pick; job = next; degrees.push_back(degree); jobs.push_back(job);
    }

    for (int i = 0; i < bars; ++i) {
        const float r = dice.unit(); const float ninth = st.ninth * more, seventh = st.seventh * more;
        int kind = r < ninth ? kNinth : r < ninth + seventh ? kSeventh : kTriad;
        if (kind == kTriad && jobs[(size_t) i] != kTonic && dice.chance(st.sus * more)) kind = dice.chance(0.6f) ? kSus4 : kSus2;
        if (kind == kTriad && jobs[(size_t) i] == kTonic && dice.chance(st.sus * more * 0.5f)) kind = kAdd9;
        Step s; s.chord = diatonicChord(key, scale, degrees[(size_t) i], kind); s.beats = st.beats;
        const int rel = mod12(s.chord.root - key);
        if (st.majorFive && rel == 7 && s.chord.minorThird()) s.chord = makeChord(key + 7, kind == kTriad ? "" : "7");
        out.steps.push_back(s);
    }

    // Spice. Each change keeps the root movement that made the progression work.
    const bool minor = isMinorish(scale);
    for (size_t i = 1; i < out.steps.size(); ++i) {
        auto& s = out.steps[i]; const int rel = mod12(s.chord.root - key); const bool sevenths = s.chord.size() > 3;
        if (dice.chance(st.borrow * hot)) {
            if (!minor && rel == 5) s.chord = makeChord(key + 5, sevenths ? "m7" : "m");                    // iv
            else if (!minor && rel == 9) s.chord = makeChord(key + 8, sevenths ? "maj7" : "");             // bVI for vi
            else if (!minor && rel == 11) s.chord = makeChord(key + 10, sevenths ? "7" : "");              // bVII for vii
            else if (minor && rel == 5) s.chord = makeChord(key + 5, sevenths ? "7" : "");                 // IV
            else if (minor && rel == 2) s.chord = makeChord(key + 1, sevenths ? "maj7" : "");              // bII, the Neapolitan
        }
    }
    for (size_t i = 0; i + 1 < out.steps.size(); ++i) {
        auto& s = out.steps[i]; const auto& next = out.steps[i + 1];
        if (s.chord.dominant() && mod12(s.chord.root - next.chord.root) == 7 && dice.chance(st.tritone * hot)) s.chord = makeChord(s.chord.root + 6, "7");
    }
    // A chord splits in two, the second half a dominant that leads to whatever comes next.
    for (size_t i = 0; i + 1 < out.steps.size() && (int) out.steps.size() < kMaxSteps; ++i) {
        const auto next = out.steps[i + 1].chord; const int target = mod12(next.root - key);
        if (target == 0 || next.has(6) || out.steps[i].chord.dominant()) continue;
        if (dice.chance(st.split * hot)) {
            Step lead; lead.chord = makeChord(next.root + 7, "7"); lead.beats = out.steps[i].beats / 2; out.steps[i].beats /= 2;
            out.steps.insert(out.steps.begin() + (long) i + 1, lead); ++i;
        } else if (i > 0 && dice.chance(st.secondary * hot)) out.steps[i].chord = makeChord(next.root + 7, "7");
    }
    return out;
}

} // namespace windscale
