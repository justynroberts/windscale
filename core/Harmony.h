// MIT License - Copyright (c) fintonlabs.com
// What a chord does in a key, what could stand in for it, how to get from one key to another, and which key is being
// played. For the message thread: these return vectors and strings.
#pragma once
#include "Theory.h"
#include <vector>

namespace windscale {

// ---------------------------------------------------------------------------------------------------------------------
// Function: where a chord pulls. The window colours by it, and the generator walks between them.
enum Function { kTonic = 0, kSubdominant, kDominant };
inline int functionOf(const Chord& c, int key) {
    static const int byDistance[12] = { kTonic, kSubdominant, kSubdominant, kTonic, kTonic, kSubdominant, kDominant, kDominant, kSubdominant, kTonic, kDominant, kDominant };
    const int rel = mod12(c.root - key);
    if (c.dominant() && rel != 0 && rel != 5) return kDominant;       // any other dominant seventh is on its way somewhere
    return byDistance[rel];
}

// ---------------------------------------------------------------------------------------------------------------------
// Substitutions for one chord
struct Substitute { Chord chord; std::string label; bool before = false; };   // before: goes in front, not instead

inline std::vector<Substitute> substitutesFor(const Chord& c, int key, int scale) {
    std::vector<Substitute> out;
    auto add = [&](Chord x, const char* label, bool before = false) {
        x.bass = -1; if (x == c && !before) return;
        for (auto& o : out) if (o.chord == x && o.before == before) return;
        out.push_back({ x, label, before });
    };
    const bool seventh = c.has(10) || c.has(11);
    if (const int degree = degreeOf(key, scale, c.root); degree >= 0) {
        add(diatonicChord(key, scale, degree, kTriad), "Plain triad");
        add(diatonicChord(key, scale, degree, kSeventh), "Add the seventh");
        add(diatonicChord(key, scale, degree, kNinth), "Add the ninth");
        add(diatonicChord(key, scale, degree, kSus4), "Suspend the third (sus4)");
        add(diatonicChord(key, scale, degree, kSus2), "Suspend the third (sus2)");
        add(diatonicChord(key, scale, degree, kAdd9), "Add nine, no seventh");
        add(diatonicChord(key, scale, degree, kSixth), "Sixth");
    }
    if (c.has(4) && !c.dominant()) add(makeChord(c.root + 9, seventh ? "m7" : "m"), "Relative minor");
    if (c.minorThird() && c.has(7)) add(makeChord(c.root + 3, seventh ? "maj7" : ""), "Relative major");
    if (c.has(4) && !c.dominant()) add(makeChord(c.root + 4, seventh ? "m7" : "m"), "Mediant: shares two notes");
    if (c.has(4)) add(makeChord(c.root, c.has(10) ? "m7" : seventh ? "m(maj7)" : "m"), "Parallel minor: borrowed colour");
    if (c.minorThird()) add(makeChord(c.root, seventh ? "maj7" : ""), "Parallel major");
    if (c.dominant()) {
        add(makeChord(c.root + 6, "7"), "Tritone substitute");
        add(makeChord(c.root, "7b9"), "Flat nine: more pull");
        add(makeChord(c.root, "7sus4"), "Suspended dominant");
        add(makeChord(c.root + 7, "m7"), "Its two-chord", true);
    }
    add(makeChord(c.root + 7, "7"), "Secondary dominant", true);
    add(makeChord(c.root + 1, "7"), "Tritone approach", true);
    add(makeChord(c.root + 11, "dim7"), "Leading-note diminished", true);
    return out;
}

// ---------------------------------------------------------------------------------------------------------------------
// Chords from outside the scale that still belong: one row each in the window.
// Borrowed: the chord on the same degree of the parallel scale (minor for a major key, major for a minor one).
inline int parallelScale(int scale) { return isMinorish(scale) ? (int) kMajor : (int) kMinor; }
inline Chord borrowedChord(int key, int scale, int degree, bool sevenths) { return diatonicChord(key, parallelScale(scale), degree, sevenths ? kSeventh : kTriad); }
// Secondary dominant: the dominant seventh a fifth above the chord on this degree.
inline Chord secondaryDominant(int key, int scale, int degree) { return makeChord(key + scaleSemis(scale, degree) + 7, "7"); }

// ---------------------------------------------------------------------------------------------------------------------
// Modulation: a few ways to walk from one key into another. Each ends on the new tonic.
struct Route { std::string name, why; std::vector<Step> steps; };

inline std::vector<Route> modulationPaths(int fromKey, int fromScale, int toKey, int toScale) {
    std::vector<Route> out;
    const bool flats = useFlats(toKey, toScale), minor = isMinorish(toScale);
    const Chord home = diatonicChord(toKey, toScale, 0, kTriad);
    auto step = [](Chord c, float beats) { Step s; s.chord = c; s.beats = beats; return s; };
    const Chord five = makeChord(toKey + 7, minor ? "7b9" : "7");

    // A chord that lives in both keys, heard first as the old key and left as the new one.
    {
        int best = -1, bestScore = -1;
        for (int d = 0; d < scaleDef(fromScale).count; ++d) {
            const Chord c = diatonicChord(fromKey, fromScale, d, kTriad);
            if (!isDiatonic(c, toKey, toScale) || c.has(6)) continue;
            const int rel = mod12(c.root - toKey);
            const int score = rel == 2 || rel == 5 ? 5 : rel == 9 || rel == 8 ? 4 : rel == 4 || rel == 3 ? 3 : rel == 0 ? 1 : rel == 7 ? 0 : 2;
            if (score > bestScore) { bestScore = score; best = d; }
        }
        if (best >= 0 && bestScore > 0) {
            const Chord pivot = diatonicChord(fromKey, fromScale, best, kTriad);
            Route p; p.name = "Pivot chord";
            p.why = chordName(pivot, flats) + " is " + romanName(pivot, fromKey) + " here and " + romanName(pivot, toKey) + " there";
            p.steps = { step(pivot, 4), step(five, 4), step(home, 4) };
            out.push_back(p);
        }
    }
    { Route p; p.name = "Dominant"; p.why = "The new key's V7, straight in"; p.steps = { step(five, 4), step(home, 4) }; out.push_back(p); }
    { Route p; p.name = "Two-five-one"; p.why = minor ? "iim7b5 and V7b9 set up the minor tonic" : "ii7 and V7 set up the tonic";
      p.steps = { step(makeChord(toKey + 2, minor ? "m7b5" : "m7"), 2), step(five, 2), step(home, 4) }; out.push_back(p); }
    { Route p; p.name = "Tritone slide"; p.why = "bII7 falls a semitone onto the tonic"; p.steps = { step(makeChord(toKey + 1, "7"), 4), step(home, 4) }; out.push_back(p); }
    if (minor) { Route p; p.name = "Aeolian climb"; p.why = "bVI and bVII step up to the minor tonic";
        p.steps = { step(makeChord(toKey + 8, ""), 2), step(makeChord(toKey + 10, ""), 2), step(home, 4) }; out.push_back(p); }
    else { Route p; p.name = "Backdoor"; p.why = "iv7 and bVII7 arrive from the flat side";
        p.steps = { step(makeChord(toKey + 5, "m7"), 2), step(makeChord(toKey + 10, "7"), 2), step(home, 4) }; out.push_back(p); }
    { Route p; p.name = "Diminished"; p.why = "The leading-note diminished seventh resolves up a semitone";
      p.steps = { step(makeChord(toKey + 11, "dim7"), 4), step(home, 4) }; out.push_back(p); }
    return out;
}

// How far apart two keys are round the circle of fifths, 0 to 6, by their signatures.
inline int keyDistance(int fromKey, int fromScale, int toKey, int toScale) {
    const int a = mod12(fromKey + scaleDef(fromScale).parent), b = mod12(toKey + scaleDef(toScale).parent);
    const int fifths = mod12((b - a) * 7);
    return std::min(fifths, 12 - fifths);
}

// ---------------------------------------------------------------------------------------------------------------------
// Key detection from how often each pitch class was played.
struct KeyGuess { int key = 0, scale = 0; float score = 0; };
inline int detectKeys(const float* weight, KeyGuess* out, int max) {
    static const int candidates[] = { kMajor, kMinor, kDorian, kMixolydian, kLydian, kPhrygian, kHarmonicMinor, kMelodicMinor };
    static const float prior[] = { 0.06f, 0.05f, 0.02f, 0.02f, 0.0f, 0.0f, 0.03f, 0.0f };
    float total = 0, top = 0; for (int i = 0; i < 12; ++i) { total += weight[i]; top = std::max(top, weight[i]); }
    if (total <= 0) return 0;
    std::vector<KeyGuess> all;
    for (int key = 0; key < 12; ++key)
        for (size_t s = 0; s < sizeof candidates / sizeof candidates[0]; ++s) {
            float in = 0, miss = 0;
            for (int pc = 0; pc < 12; ++pc) (inScale(key, candidates[s], pc) ? in : miss) += weight[pc];
            const float fifth = weight[mod12(key + 7)], third = weight[mod12(key + (isMinorish(candidates[s]) ? 3 : 4))];
            all.push_back({ key, candidates[s], (in - 2 * miss) / total + 0.2f * weight[key] / top + 0.06f * (fifth + third) / top + prior[s] });
        }
    std::stable_sort(all.begin(), all.end(), [](const KeyGuess& a, const KeyGuess& b) { return a.score > b.score; });
    const int n = std::min(max, (int) all.size());
    for (int i = 0; i < n; ++i) out[i] = all[(size_t) i];
    return n;
}

} // namespace windscale
