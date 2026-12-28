// MIT License - Copyright (c) fintonlabs.com
// Notes, scales, chords, their names and their voicings. No JUCE, no allocation outside the functions that return strings.
// A chord is a root and a set of intervals, so anything a scale can stack has a home even when it has no tidy name.
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace windscale {

inline int mod12(int x) { return ((x % 12) + 12) % 12; }

constexpr const char* kSharpNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
constexpr const char* kFlatNames[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
constexpr const char* kKeyNames[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

// ---------------------------------------------------------------------------------------------------------------------
// Scales. The order is saved in sessions: add to the end, never reorder.
struct ScaleDef {
    const char* name;
    int count;
    int steps[8];   // semitones above the tonic
    int parent;     // semitones up to the major key with the same signature, for choosing flats or sharps
};
constexpr ScaleDef kScales[] = {
    { "Major", 7, { 0, 2, 4, 5, 7, 9, 11 }, 0 },
    { "Minor", 7, { 0, 2, 3, 5, 7, 8, 10 }, 3 },
    { "Dorian", 7, { 0, 2, 3, 5, 7, 9, 10 }, 10 },
    { "Phrygian", 7, { 0, 1, 3, 5, 7, 8, 10 }, 8 },
    { "Lydian", 7, { 0, 2, 4, 6, 7, 9, 11 }, 7 },
    { "Mixolydian", 7, { 0, 2, 4, 5, 7, 9, 10 }, 5 },
    { "Locrian", 7, { 0, 1, 3, 5, 6, 8, 10 }, 1 },
    { "Harmonic Minor", 7, { 0, 2, 3, 5, 7, 8, 11 }, 3 },
    { "Melodic Minor", 7, { 0, 2, 3, 5, 7, 9, 11 }, 3 },
    { "Phrygian Dominant", 7, { 0, 1, 4, 5, 7, 8, 10 }, 8 },
    { "Lydian Dominant", 7, { 0, 2, 4, 6, 7, 9, 10 }, 7 },
    { "Altered", 7, { 0, 1, 3, 4, 6, 8, 10 }, 1 },
    { "Harmonic Major", 7, { 0, 2, 4, 5, 7, 8, 11 }, 0 },
    { "Double Harmonic", 7, { 0, 1, 4, 5, 7, 8, 11 }, 0 },
    { "Hungarian Minor", 7, { 0, 2, 3, 6, 7, 8, 11 }, 3 },
    { "Major Pentatonic", 5, { 0, 2, 4, 7, 9 }, 0 },
    { "Minor Pentatonic", 5, { 0, 3, 5, 7, 10 }, 3 },
    { "Blues", 6, { 0, 3, 5, 6, 7, 10 }, 3 },
    { "Whole Tone", 6, { 0, 2, 4, 6, 8, 10 }, 0 },
    { "Diminished", 8, { 0, 2, 3, 5, 6, 8, 9, 11 }, 3 },
};
constexpr int kNumScales = (int) (sizeof kScales / sizeof kScales[0]);
enum ScaleId { kMajor = 0, kMinor, kDorian, kPhrygian, kLydian, kMixolydian, kLocrian, kHarmonicMinor, kMelodicMinor, kPhrygianDominant };

inline const ScaleDef& scaleDef(int scale) { return kScales[std::clamp(scale, 0, kNumScales - 1)]; }
inline bool useFlats(int key, int scale) {
    const int parent = mod12(key + scaleDef(scale).parent);
    return parent == 5 || parent == 10 || parent == 3 || parent == 8 || parent == 1;
}
inline const char* noteName(int pitchClass, bool flats) { return (flats ? kFlatNames : kSharpNames)[mod12(pitchClass)]; }
inline uint16_t scaleMask(int scale) { uint16_t m = 0; const auto& s = scaleDef(scale); for (int i = 0; i < s.count; ++i) m = (uint16_t) (m | (1u << s.steps[i])); return m; }
inline bool inScale(int key, int scale, int pitchClass) { return (scaleMask(scale) >> mod12(pitchClass - key)) & 1u; }
inline bool isMinorish(int scale) { return (scaleMask(scale) & 0x8u) != 0 && (scaleMask(scale) & 0x10u) == 0; }   // a minor third and no major one
// Which degree of the scale a pitch class is, or -1.
inline int degreeOf(int key, int scale, int pitchClass) {
    const auto& s = scaleDef(scale); const int rel = mod12(pitchClass - key);
    for (int i = 0; i < s.count; ++i) if (s.steps[i] == rel) return i;
    return -1;
}
// Semitones above the tonic for any degree, running on into higher octaves.
inline int scaleSemis(int scale, int degree) {
    const auto& s = scaleDef(scale); int octave = 0;
    while (degree < 0) { degree += s.count; --octave; }
    return s.steps[degree % s.count] + 12 * (degree / s.count + octave);
}

// ---------------------------------------------------------------------------------------------------------------------
// Chords
struct Chord {
    int8_t root = 0;          // pitch class
    uint16_t mask = 0x91;     // bit n set: the note n semitones above the root is in the chord. Bit 0 is always set.
    int8_t bass = -1;         // pitch class of a slash bass, or -1
    bool operator==(const Chord& o) const { return root == o.root && mask == o.mask && bass == o.bass; }
    bool operator!=(const Chord& o) const { return !(*this == o); }
    bool has(int interval) const { return (mask >> mod12(interval)) & 1u; }
    bool minorThird() const { return has(3) && !has(4); }
    bool dominant() const { return has(4) && has(10); }
    int size() const { int n = 0; for (int i = 0; i < 12; ++i) n += (mask >> i) & 1; return n; }
};

struct Quality { const char* symbol; int count; int tones[7]; };
// Every set of pitch classes here is different (a test checks), so a chord has one name.
constexpr Quality kQualities[] = {
    { "", 3, { 0, 4, 7 } }, { "m", 3, { 0, 3, 7 } }, { "dim", 3, { 0, 3, 6 } }, { "aug", 3, { 0, 4, 8 } },
    { "sus2", 3, { 0, 2, 7 } }, { "sus4", 3, { 0, 5, 7 } }, { "5", 2, { 0, 7 } },
    { "6", 4, { 0, 4, 7, 9 } }, { "m6", 4, { 0, 3, 7, 9 } },
    { "maj7", 4, { 0, 4, 7, 11 } }, { "7", 4, { 0, 4, 7, 10 } }, { "m7", 4, { 0, 3, 7, 10 } },
    { "m7b5", 4, { 0, 3, 6, 10 } }, { "dim7", 4, { 0, 3, 6, 9 } }, { "m(maj7)", 4, { 0, 3, 7, 11 } },
    { "maj7#5", 4, { 0, 4, 8, 11 } }, { "7#5", 4, { 0, 4, 8, 10 } }, { "7b5", 4, { 0, 4, 6, 10 } },
    { "7sus4", 4, { 0, 5, 7, 10 } }, { "7sus2", 4, { 0, 2, 7, 10 } }, { "dim(maj7)", 4, { 0, 3, 6, 11 } },
    { "add9", 4, { 0, 4, 7, 14 } }, { "m(add9)", 4, { 0, 3, 7, 14 } },
    { "6/9", 5, { 0, 4, 7, 9, 14 } }, { "m6/9", 5, { 0, 3, 7, 9, 14 } },
    { "maj9", 5, { 0, 4, 7, 11, 14 } }, { "9", 5, { 0, 4, 7, 10, 14 } }, { "m9", 5, { 0, 3, 7, 10, 14 } },
    { "m(maj9)", 5, { 0, 3, 7, 11, 14 } }, { "9sus4", 5, { 0, 5, 7, 10, 14 } },
    { "7b9", 5, { 0, 4, 7, 10, 13 } }, { "7#9", 5, { 0, 4, 7, 10, 15 } }, { "7#11", 5, { 0, 4, 7, 10, 18 } },
    { "7b13", 5, { 0, 4, 7, 10, 20 } }, { "maj7#11", 5, { 0, 4, 7, 11, 18 } }, { "7alt", 5, { 0, 4, 10, 13, 20 } },
    { "m7b9", 5, { 0, 3, 7, 10, 13 } }, { "m9b5", 5, { 0, 3, 6, 10, 14 } }, { "maj9#5", 5, { 0, 4, 8, 11, 14 } },
    { "m11", 6, { 0, 3, 7, 10, 14, 17 } }, { "13", 6, { 0, 4, 7, 10, 14, 21 } }, { "maj13", 6, { 0, 4, 7, 11, 14, 21 } },
    { "m13", 6, { 0, 3, 7, 10, 14, 21 } }, { "9#11", 6, { 0, 4, 7, 10, 14, 18 } }, { "maj9#11", 6, { 0, 4, 7, 11, 14, 18 } },
};
constexpr int kNumQualities = (int) (sizeof kQualities / sizeof kQualities[0]);

inline uint16_t qualityMask(int q) { uint16_t m = 0; for (int i = 0; i < kQualities[q].count; ++i) m = (uint16_t) (m | (1u << (kQualities[q].tones[i] % 12))); return m; }
inline int qualityOf(uint16_t mask) { for (int q = 0; q < kNumQualities; ++q) if (qualityMask(q) == mask) return q; return -1; }
inline int qualityNamed(const char* symbol) { for (int q = 0; q < kNumQualities; ++q) if (std::strcmp(kQualities[q].symbol, symbol) == 0) return q; return -1; }
inline Chord makeChord(int root, const char* symbol) { Chord c; c.root = (int8_t) mod12(root); const int q = qualityNamed(symbol); c.mask = qualityMask(q < 0 ? 0 : q); return c; }

// The chord's notes as semitones above the root, stacked in thirds, lowest first. Returns how many (at most 12).
inline int chordTones(const Chord& c, int* out) {
    if (const int q = qualityOf(c.mask); q >= 0) { for (int i = 0; i < kQualities[q].count; ++i) out[i] = kQualities[q].tones[i]; return kQualities[q].count; }
    bool used[12] = {}; int n = 0; out[n++] = 0; used[0] = true;
    auto take = [&](std::initializer_list<int> choices) { for (int i : choices) if (c.has(i) && !used[i]) { out[n++] = i; used[i] = true; return true; } return false; };
    const bool third = take({ 4, 3 }); if (!third) take({ 5, 2 });
    take({ 7, 6, 8 });
    const bool seventh = take({ 10, 11 });
    for (int i = 1; i < 12; ++i) if (c.has(i) && !used[i]) out[n++] = (i == 9 && !seventh) ? 9 : i + 12;
    std::sort(out, out + n);
    return n;
}

// "F#m7b5/A". Lead sheet spelling, plain ASCII.
inline std::string chordName(const Chord& c, bool flats) {
    std::string s = noteName(c.root, flats);
    if (const int q = qualityOf(c.mask); q >= 0) s += kQualities[q].symbol;
    else {
        int best = 0, bestSize = 0;       // the largest named chord inside this one, then what is left over
        for (int q2 = 0; q2 < kNumQualities; ++q2) { const uint16_t m = qualityMask(q2); if ((m & c.mask) == m && kQualities[q2].count > bestSize) { best = q2; bestSize = kQualities[q2].count; } }
        s += kQualities[best].symbol;
        const uint16_t rest = (uint16_t) (c.mask & ~qualityMask(best)); const bool seventh = c.has(10) || c.has(11);
        static const char* names[12] = { "", "b9", "9", "#9", "3", "11", "#11", "5", "b13", "13", "7", "maj7" };
        std::string extra;
        for (int i = 1; i < 12; ++i) if ((rest >> i) & 1u) { if (!extra.empty()) extra += ","; extra += names[i]; }
        if (!extra.empty()) s += std::string(seventh ? "(" : "(add") + extra + ")";
    }
    if (c.bass >= 0 && c.bass != c.root) { s += "/"; s += noteName(c.bass, flats); }
    return s;
}

// "ii7", "bVII", "V7". Always measured against the major scale, so C in A minor is bIII.
inline std::string romanName(const Chord& c, int key) {
    static const char* upper[12] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    static const char* lower[12] = { "i", "bii", "ii", "biii", "iii", "iv", "#iv", "v", "bvi", "vi", "bvii", "vii" };
    const int rel = mod12(c.root - key); const bool small = c.has(3) && !c.has(4);
    std::string s = (small ? lower : upper)[rel];
    const int q = qualityOf(c.mask); std::string symbol = q >= 0 ? kQualities[q].symbol : "*";
    if (symbol == "dim") symbol = "o"; else if (symbol == "dim7") symbol = "o7";
    else if (symbol.rfind("maj", 0) != 0 && !symbol.empty() && symbol[0] == 'm') symbol.erase(0, 1);
    return s + symbol;
}

// ---------------------------------------------------------------------------------------------------------------------
// Chords from a scale: what each key of the keyboard plays. The order of Colour is saved in sessions.
enum ChordColour { kTriad = 0, kSeventh, kNinth, kSus2, kSus4, kAdd9, kSixth, kPower, kNumColours };
constexpr const char* kColourNames[kNumColours] = { "Triads", "Sevenths", "Ninths", "Sus2", "Sus4", "Add9", "Sixths", "Fifths" };

inline Chord diatonicChord(int key, int scale, int degree, int colour) {
    static const int shapes[kNumColours][6] = {
        { 3, 0, 2, 4 }, { 4, 0, 2, 4, 6 }, { 5, 0, 2, 4, 6, 8 }, { 3, 0, 1, 4 }, { 3, 0, 3, 4 }, { 4, 0, 2, 4, 8 }, { 4, 0, 2, 4, 5 }, { 2, 0, 4 } };
    // Scales that are not seven notes long still stack every other note, which is how their own harmony is built.
    const int base = scaleSemis(scale, degree);
    auto build = [&](int kind) {
        const auto& shape = shapes[kind]; Chord c; c.root = (int8_t) mod12(key + base); c.mask = 1;
        for (int i = 1; i <= shape[0]; ++i) c.mask = (uint16_t) (c.mask | (1u << mod12(scaleSemis(scale, degree + shape[i]) - base)));
        return c;
    };
    colour = std::clamp(colour, 0, (int) kNumColours - 1);
    const Chord c = build(colour), sus2 = build(kSus2), sus4 = build(kSus4);
    // Where the scale puts a harsh note in a colour (a sus4 with a tritone, a flat ninth on a minor chord), the plainer
    // chord on that degree is used instead: what a player would do.
    const bool two = sus2.has(2) && sus2.has(7), four = sus4.has(5) && sus4.has(7);
    switch (colour) {
        case kSus4: return four ? c : two ? sus2 : build(kTriad);
        case kSus2: return two ? c : four ? sus4 : build(kTriad);
        case kAdd9: return c.has(2) && c.has(7) ? c : build(kTriad);
        case kSixth: return c.has(9) && c.has(7) ? c : build(kTriad);
        case kNinth: return c.has(2) || c.dominant() ? c : build(kSeventh);
        case kPower: return c.has(7) ? c : build(kTriad);
        default: return c;
    }
}
// A chord's name as it should be spelled in a key: notes of the scale or of its key signature follow the signature, and
// notes from outside both are flattened (bIII, bVI, bVII) except the raised fourth and, in a minor key, the major third,
// sixth and seventh borrowed from the major (C#m, F#m and G#dim in A minor).
inline std::string spellChord(const Chord& c, int key, int scale) {
    const bool signature = inScale(key, scale, c.root) || inScale(key + scaleDef(scale).parent, kMajor, c.root);
    const int rel = mod12(c.root - key); const bool raised = rel == 6 || (isMinorish(scale) && (rel == 4 || rel == 9 || rel == 11));
    return chordName(c, signature ? useFlats(key, scale) : !raised);
}
inline bool isDiatonic(const Chord& c, int key, int scale) {
    for (int i = 0; i < 12; ++i) if (c.has(i) && !inScale(key, scale, c.root + i)) return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Progressions are written as Roman numerals: "ii7 V7 Imaj7:8", "bVII", "V7/vi", "iim7b5", "#IVdim7".
// A small numeral is minor, so "ii7" is a minor seventh. ":8" is a length in beats (4 when left out).
constexpr int kMaxSteps = 16;
struct Step { Chord chord; float beats = 4; int8_t inversion = 0; int8_t octave = 0; };

namespace detail {
inline bool numeral(const char*& p, int& semis, bool& small) {
    int accidental = 0; while (*p == 'b') { --accidental; ++p; } while (*p == '#') { ++accidental; ++p; }
    static const char* names[7] = { "I", "II", "III", "IV", "V", "VI", "VII" }; static const int semi[7] = { 0, 2, 4, 5, 7, 9, 11 };
    char up[4] = {}; int n = 0; small = std::islower((unsigned char) *p) != 0;
    while (n < 3 && (*p == 'I' || *p == 'V' || *p == 'i' || *p == 'v')) { if ((std::islower((unsigned char) *p) != 0) != small) return false; up[n++] = (char) std::toupper((unsigned char) *p++); }
    // "VII" is the longest, so back off when a longer run was not a numeral ("IV" is read whole, not as I then V).
    for (int i = 6; i >= 0; --i) if (std::strcmp(up, names[i]) == 0) { semis = semi[i] + accidental; return true; }
    return false;
}
}

inline bool parseRoman(const std::string& token, int key, Step& out) {
    std::string t = token; float beats = 4;
    if (const auto colon = t.rfind(':'); colon != std::string::npos) { beats = (float) std::atof(t.c_str() + colon + 1); t.erase(colon); if (beats <= 0 || beats > 64) return false; }
    int target = 0;      // "V7/vi": the chord is counted from the sixth degree, not the tonic
    if (const auto slash = t.rfind('/'); slash != std::string::npos) {
        const char* p = t.c_str() + slash + 1; int semis = 0; bool small = false;
        if (detail::numeral(p, semis, small) && *p == 0) { target = semis; t.erase(slash); }
    }
    const char* p = t.c_str(); int semis = 0; bool small = false;
    if (!detail::numeral(p, semis, small)) return false;
    std::string suffix = p;
    if (suffix == "o") suffix = "dim"; else if (suffix == "o7") suffix = "dim7";
    if (small) {
        const bool own = suffix.rfind("dim", 0) == 0 || suffix.rfind("m7b5", 0) == 0 || suffix.rfind("m9b5", 0) == 0 || suffix.rfind("sus", 0) == 0 || suffix == "5";
        if (suffix.rfind("maj", 0) == 0 || suffix.rfind("add", 0) == 0) suffix = "m(" + suffix + ")";
        else if (!own) suffix = "m" + suffix;
    }
    const int q = qualityNamed(suffix.c_str());
    if (q < 0) return false;
    out = {}; out.chord.root = (int8_t) mod12(key + target + semis); out.chord.mask = qualityMask(q); out.beats = beats;
    return true;
}

// Fills steps from a whole line. Returns how many, or -1 when a token cannot be read.
inline int parseProgression(const char* text, int key, Step* out, int max = kMaxSteps) {
    int n = 0; std::string token;
    for (const char* p = text;; ++p) {
        if (*p && *p != ' ') { token += *p; continue; }
        if (!token.empty()) { if (n >= max || !parseRoman(token, key, out[n])) return -1; ++n; token.clear(); }
        if (!*p) break;
    }
    return n;
}

// ---------------------------------------------------------------------------------------------------------------------
// Voicing: which actual notes a chord becomes. The order of Voicing is saved in sessions.
enum Voicing { kClose = 0, kOpen, kDrop2, kDrop3, kSpread, kShell, kRootless, kNumVoicings };
constexpr const char* kVoicingNames[kNumVoicings] = { "Close", "Open", "Drop 2", "Drop 3", "Spread", "Shell", "Rootless" };
struct VoiceSpec { int style = kClose, inversion = 0, octave = 0; bool bass = false, lead = false; };
constexpr int kMaxVoices = 12;

// anchor is the MIDI note the root sits on before inversion. With lead on, the inversion that moves least from the
// previous chord is chosen instead of the one asked for. Never allocates: it runs on the audio thread.
inline int voiceChord(const Chord& c, const VoiceSpec& spec, int anchor, const uint8_t* previous, int previousCount, uint8_t* out) {
    int tones[12]; int n = chordTones(c, tones);
    if (spec.style == kShell && n > 3) {
        int third = tones[1], seventh = tones[n - 1];
        for (int i = 0; i < n; ++i) if (tones[i] == 9 || tones[i] == 10 || tones[i] == 11) seventh = tones[i];
        tones[0] = 0; tones[1] = third; tones[2] = seventh; n = 3;
    } else if (spec.style == kRootless && n > 3) { for (int i = 1; i < n; ++i) tones[i - 1] = tones[i]; --n; }

    auto build = [&](int inversion, int shift, int* notes) {
        for (int i = 0; i < n; ++i) notes[i] = tones[i];
        for (int k = 0; k < inversion; ++k) { notes[0] += 12; std::sort(notes, notes + n); }
        for (int k = 0; k > inversion; --k) { notes[n - 1] -= 12; std::sort(notes, notes + n); }
        for (int i = 0; i < n; ++i) notes[i] += anchor + shift + 12 * spec.octave;
    };
    int notes[kMaxVoices + 2]; int inversion = n > 0 ? ((spec.inversion % n) + n) % n : 0; if (spec.inversion < 0 && inversion != 0) inversion -= n;
    build(inversion, 0, notes);
    if (spec.lead && previousCount > 0 && n > 0) {
        int best = 1 << 30, trial[kMaxVoices + 2];
        for (int shift = -12; shift <= 0; shift += 12)
            for (int k = 0; k < n; ++k) {
                build(k, shift, trial); int cost = 0, centre = 0;
                for (int i = 0; i < n; ++i) {
                    int nearest = 127; for (int j = 0; j < previousCount; ++j) nearest = std::min(nearest, std::abs(trial[i] - (int) previous[j]));
                    cost += nearest * 8; centre += trial[i];
                }
                int was = 0; for (int j = 0; j < previousCount; ++j) was += previous[j];
                cost += std::abs(centre / n - was / previousCount);          // and do not drift away from where the hands were
                if (cost < best) { best = cost; for (int i = 0; i < n; ++i) notes[i] = trial[i]; }
            }
    }
    std::sort(notes, notes + n);
    if (spec.style == kDrop2 && n >= 3) notes[n - 2] -= 12;
    else if (spec.style == kDrop3 && n >= 4) notes[n - 3] -= 12;
    else if (spec.style == kOpen) { for (int i = 1; i < n; i += 2) notes[i] += 12; }
    else if (spec.style == kSpread && n >= 3) { notes[0] -= 12; for (int i = 1; i < n; ++i) if (i != 2) notes[i] += 12; }
    std::sort(notes, notes + n);

    const int bassClass = c.bass >= 0 ? c.bass : c.root;
    if (n > 0 && (spec.bass || c.bass >= 0)) {
        int low = spec.bass ? 36 + bassClass + 12 * spec.octave : notes[0] - mod12(notes[0] - bassClass);
        while (low >= notes[0] && spec.bass) low -= 12;
        if (low != notes[0]) { for (int i = n; i > 0; --i) notes[i] = notes[i - 1]; notes[0] = low; ++n; }
    }
    int count = 0;
    for (int i = 0; i < n && count < kMaxVoices; ++i) {
        int v = notes[i]; while (v < 12) v += 12; while (v > 115) v -= 12;
        bool repeat = false; for (int j = 0; j < count; ++j) repeat = repeat || out[j] == v;
        if (!repeat) out[count++] = (uint8_t) v;
    }
    std::sort(out, out + count);
    return count;
}

} // namespace windscale
