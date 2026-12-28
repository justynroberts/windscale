// MIT License - Copyright (c) fintonlabs.com
// Checks the theory, the generator, the performer and the built-in sound. No JUCE:
//   clang++ -std=c++17 -O2 -Icore tests/engine_tests.cpp -o /tmp/et && /tmp/et
#include "Brain.h"
#include "Generator.h"
#include "Harmony.h"
#include "Library.h"
#include "Synth.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>
using namespace windscale;

static int checks = 0, failures = 0;
static void check(bool ok, const std::string& what) { ++checks; if (!ok) ++failures; std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str()); }
static void checkValue(bool ok, const char* what, double got) { ++checks; if (!ok) ++failures; std::printf("%s %s (%.3f)\n", ok ? "ok:  " : "FAIL:", what, got); }

static std::string names(int key, int scale, int colour) {
    std::string s; for (int d = 0; d < scaleDef(scale).count; ++d) { if (d) s += " "; s += chordName(diatonicChord(key, scale, d, colour), useFlats(key, scale)); } return s;
}
static std::string romans(const char* text, int key, bool flats) {
    Step steps[kMaxSteps]; const int n = parseProgression(text, key, steps); std::string s;
    for (int i = 0; i < n; ++i) { if (i) s += " "; s += chordName(steps[i].chord, flats); } return n < 0 ? "?" : s;
}

// Follows the output as an instrument would: no note may start twice or stop without having started.
struct Listener {
    int on[128] = {}; int errors = 0, ons = 0, lastSample = 0; bool ordered = true; std::vector<NoteEvent> all;
    void take(const NoteEvent* e, int n, int count, long long base = 0) {
        int previous = 0;
        for (int i = 0; i < n; ++i) {
            if (e[i].sample < 0 || e[i].sample >= count || e[i].sample < previous) ordered = false;
            previous = e[i].sample;
            if (e[i].on) { if (on[e[i].note]++) ++errors; ++ons; } else if (--on[e[i].note] < 0) { ++errors; on[e[i].note] = 0; }
            auto copy = e[i]; copy.sample += (int) base; all.push_back(copy);
        }
    }
    int sounding() const { int n = 0; for (int v : on) n += v; return n; }
    std::string held() const { std::string s; for (int i = 0; i < 128; ++i) if (on[i]) s += (s.empty() ? "" : " ") + std::to_string(i); return s; }
};

struct Rig {
    Brain brain; Live live; Sequence seq; Listener heard; Transport t; long long done = 0; NoteEvent out[Brain::kMaxOut];
    std::vector<NoteEvent> in;
    Rig() { brain.prepare(48000); }
    void key(int note, bool on, int sample = 0, int velocity = 100) { in.push_back({ sample, (uint8_t) note, (uint8_t) velocity, on }); }
    void run(int count) {
        const int n = brain.process(in.data(), (int) in.size(), nullptr, 0, count, t, live, seq, out);
        heard.take(out, n, count, done); in.clear(); done += count;
        if (t.playing) t.beat += count * t.bpm / 60.0 / 48000.0;
    }
    void runFor(int samples, int block = 256) { for (int left = samples; left > 0; left -= block) run(std::min(block, left)); }
};

static void theory() {
    { std::set<uint16_t> seen; bool unique = true; for (int q = 0; q < kNumQualities; ++q) unique = unique && seen.insert(qualityMask(q)).second;
      check(unique, "every chord quality is a different set of notes (" + std::to_string(kNumQualities) + " of them)"); }
    check(names(0, kMajor, kTriad) == "C Dm Em F G Am Bdim", "C major triads: " + names(0, kMajor, kTriad));
    check(names(0, kMajor, kSeventh) == "Cmaj7 Dm7 Em7 Fmaj7 G7 Am7 Bm7b5", "C major sevenths: " + names(0, kMajor, kSeventh));
    check(names(9, kHarmonicMinor, kSeventh) == "Am(maj7) Bm7b5 Cmaj7#5 Dm7 E7 Fmaj7 G#dim7", "A harmonic minor sevenths: " + names(9, kHarmonicMinor, kSeventh));
    check(names(5, kMajor, kTriad) == "F Gm Am Bb C Dm Edim", "F major is spelled with flats: " + names(5, kMajor, kTriad));
    check(names(2, kDorian, kNinth) == "Dm9 Em7 Fmaj9 G9 Am9 Bm7b5 Cmaj9", "D dorian ninths, plainer where the ninth would be flat: " + names(2, kDorian, kNinth));
    check(names(0, kMajor, kSus4) == "Csus4 Dsus4 Esus4 Fsus2 Gsus4 Asus4 Bdim", "sus4 chords stay in the scale, and step aside for a tritone: " + names(0, kMajor, kSus4));
    { std::string r; for (int d = 0; d < 7; ++d) r += (d ? " " : "") + romanName(diatonicChord(0, kMajor, d, kSeventh), 0);
      check(r == "Imaj7 ii7 iii7 IVmaj7 V7 vi7 vii7b5", "Roman numerals: " + r); }
    check(romanName(makeChord(0, ""), 9) == "bIII" && romanName(makeChord(11, "dim"), 0) == "viio", "numerals are measured against the major scale");
    check(spellChord(makeChord(3, ""), 0, kMajor) == "Eb" && spellChord(makeChord(6, "7"), 0, kMajor) == "F#7" && spellChord(makeChord(6, "dim"), 7, kMajor) == "F#dim" && spellChord(makeChord(10, ""), 7, kMajor) == "Bb" && spellChord(makeChord(6, "7"), 8, kHarmonicMinor) == "F#7" && spellChord(makeChord(6, "m"), 9, kMinor) == "F#m" && spellChord(makeChord(8, "dim"), 9, kMinor) == "G#dim" && spellChord(makeChord(8, ""), 0, kMinor) == "Ab",
          "chords from outside the key are spelled as flats, the raised fourth as a sharp");

    bool sound = true; int built = 0;
    for (int scale = 0; scale < kNumScales; ++scale) for (int key = 0; key < 12; ++key) for (int d = 0; d < scaleDef(scale).count; ++d) for (int c = 0; c < kNumColours; ++c) {
        const Chord ch = diatonicChord(key, scale, d, c); ++built;
        sound = sound && (ch.mask & 1) && ch.size() >= 2 && isDiatonic(ch, key, scale) && !chordName(ch, false).empty();
    }
    check(sound, "every scale, key, degree and colour gives a chord inside its scale (" + std::to_string(built) + " built)");

    check(romans("I V vi IV", 0, false) == "C G Am F", "I V vi IV in C: " + romans("I V vi IV", 0, false));
    check(romans("ii7 V7 Imaj7:8", 10, true) == "Cm7 F7 Bbmaj7", "ii7 V7 Imaj7 in Bb: " + romans("ii7 V7 Imaj7:8", 10, true));
    check(romans("V7/vi iim7b5 bVII i7 #IVdim7 I6/9 imaj7", 0, true) == "E7 Dm7b5 Bb Cm7 Gbdim7 C6/9 Cm(maj7)", "secondary, borrowed and altered numerals: " + romans("V7/vi iim7b5 bVII i7 #IVdim7 I6/9 imaj7", 0, true));
    { Step s[kMaxSteps]; check(parseProgression("I V wrong IV", 0, s) < 0 && parseProgression("I Vq", 0, s) < 0, "a line that cannot be read is refused"); }
    { Step s[kMaxSteps]; parseProgression("ii7:2 V7", 0, s); check(s[0].beats == 2 && s[1].beats == 4, "lengths are read, four beats when left out"); }

    int bad = 0, longest = 0; std::set<std::string> categories;
    for (const auto& p : kLibrary) { Step s[kMaxSteps]; const int n = parseProgression(p.chords, 0, s); if (n < 2) { ++bad; std::printf("      cannot read %s / %s: %s\n", p.category, p.name, p.chords); } longest = std::max(longest, n); categories.insert(p.category); }
    check(bad == 0, "every library progression can be read (" + std::to_string(kLibrarySize) + " in " + std::to_string(categories.size()) + " styles, longest " + std::to_string(longest) + " chords)");

    uint8_t v[kMaxVoices]; auto list = [&](int n) { std::string s; for (int i = 0; i < n; ++i) s += (i ? " " : "") + std::to_string(v[i]); return s; };
    int n = voiceChord(makeChord(0, ""), {}, 48, nullptr, 0, v); check(list(n) == "48 52 55", "C in close position: " + list(n));
    n = voiceChord(makeChord(0, ""), { kClose, 1 }, 48, nullptr, 0, v); check(list(n) == "52 55 60", "first inversion: " + list(n));
    n = voiceChord(makeChord(0, "maj7"), { kDrop2 }, 48, nullptr, 0, v); check(list(n) == "43 48 52 59", "drop 2: " + list(n));
    n = voiceChord(makeChord(0, "9"), { kRootless }, 48, nullptr, 0, v); check(list(n) == "52 55 58 62", "rootless ninth: " + list(n));
    n = voiceChord(makeChord(0, "maj7"), { kShell }, 48, nullptr, 0, v); check(list(n) == "48 52 59", "shell: " + list(n));
    n = voiceChord(makeChord(0, ""), { kClose, 0, 0, true }, 48, nullptr, 0, v); check(list(n) == "36 48 52 55", "with a bass note: " + list(n));
    { Chord slash = makeChord(0, ""); slash.bass = 4; n = voiceChord(slash, {}, 48, nullptr, 0, v); check(v[0] % 12 == 4 && chordName(slash, false) == "C/E", "a slash chord puts its bass underneath: " + list(n)); }
    { uint8_t c[3] = { 48, 52, 55 }; n = voiceChord(makeChord(5, ""), { kClose, 0, 0, false, true }, 53, c, 3, v);
      check(list(n) == "48 53 57", "voice leading takes C to F by the shortest way: " + list(n)); }

    bool fine = true; int voiced = 0;
    for (int q = 0; q < kNumQualities; ++q) for (int style = 0; style < kNumVoicings; ++style) for (int inv = -2; inv <= 4; ++inv) for (int root = 0; root < 12; root += 5) for (int lead = 0; lead < 2; ++lead) {
        Chord c; c.root = (int8_t) root; c.mask = qualityMask(q); uint8_t prev[3] = { 50, 57, 65 };
        const int count = voiceChord(c, { style, inv, inv % 2, lead == 1, lead == 1 }, 48 + root, prev, lead ? 3 : 0, v); ++voiced;
        fine = fine && count >= 2 && count <= kMaxVoices;
        for (int i = 0; i < count; ++i) fine = fine && v[i] <= 127 && c.has(v[i] - root) && (i == 0 || v[i] > v[i - 1]);
    }
    check(fine, "every chord, voicing and inversion gives sorted notes that belong to the chord (" + std::to_string(voiced) + " voiced)");
}

static void harmony() {
    check(functionOf(makeChord(7, "7"), 0) == kDominant && functionOf(makeChord(5, ""), 0) == kSubdominant && functionOf(makeChord(9, "m"), 0) == kTonic, "G7, F and Am do their jobs in C");
    { bool tritone = false, relative = false; for (auto& s : substitutesFor(makeChord(7, "7"), 0, kMajor)) tritone = tritone || (s.chord == makeChord(1, "7") && !s.before);
      for (auto& s : substitutesFor(makeChord(0, ""), 0, kMajor)) relative = relative || s.chord == makeChord(9, "m");
      check(tritone && relative, "substitutes: Db7 for G7, Am for C"); }
    check(borrowedChord(0, kMajor, 3, false) == makeChord(5, "m") && secondaryDominant(0, kMajor, 5) == makeChord(4, "7"), "borrowed iv is Fm, the dominant of vi is E7");
    bool arrive = true; int paths = 0, pivots = 0;
    for (int from = 0; from < 12; ++from) for (int to = 0; to < 12; ++to) for (int scale : { (int) kMajor, (int) kMinor }) {
        const auto all = modulationPaths(from, kMajor, to, scale);
        for (auto& p : all) { ++paths; pivots += p.name == "Pivot chord"; arrive = arrive && !p.steps.empty() && p.steps.back().chord.root == to && !p.why.empty(); }
        arrive = arrive && all.size() >= 5;
    }
    check(arrive, "every modulation ends on the new tonic (" + std::to_string(paths) + " routes, " + std::to_string(pivots) + " through a pivot chord)");
    { const auto p = modulationPaths(0, kMajor, 7, kMajor); check(p[0].name == "Pivot chord" && isDiatonic(p[0].steps[0].chord, 0, kMajor) && isDiatonic(p[0].steps[0].chord, 7, kMajor), "C to G: " + p[0].why); }
    check(keyDistance(0, kMajor, 9, kMinor) == 0 && keyDistance(0, kMajor, 7, kMajor) == 1 && keyDistance(0, kMajor, 6, kMajor) == 6, "relative keys are no distance apart, the tritone is furthest");
    { float w[12] = {}; for (int n : { 0, 2, 4, 5, 7, 9, 11 }) w[n] = 1; w[0] = 3; w[7] = 2; KeyGuess g[3]; detectKeys(w, g, 3);
      check(g[0].key == 0 && g[0].scale == kMajor, std::string("notes of C major around C are heard as C major: ") + kKeyNames[g[0].key] + " " + kScales[g[0].scale].name);
      w[0] = 1; w[7] = 1; w[9] = 3; w[4] = 2; detectKeys(w, g, 3);
      check(g[0].key == 9 && g[0].scale == kMinor, std::string("the same notes around A are heard as A minor: ") + kKeyNames[g[0].key] + " " + kScales[g[0].scale].name);
      float e[12] = {}; e[4] = 3; e[6] = 1; e[7] = 2; e[9] = 1; e[11] = 2; e[1] = 1; e[2] = 1; detectKeys(e, g, 3);
      check(g[0].key == 4 && g[0].scale == kDorian, std::string("E F# G A B C# D is E dorian: ") + kKeyNames[g[0].key] + " " + kScales[g[0].scale].name); }
}

static void generator() {
    bool sane = true, lengths = true; int made = 0; std::set<std::string> different;
    for (int style = 0; style < kNumStyles; ++style) for (uint32_t seed = 1; seed <= 60; ++seed) for (int bars : { 4, 8, 16 }) {
        const auto g = generateProgression(style, seed, bars, 0.5f + 0.5f * (float) (seed % 3) / 2, (float) (seed % 5) / 4); ++made;
        float beats = 0; std::string text;
        for (auto& s : g.steps) { beats += s.beats; sane = sane && (s.chord.mask & 1) && s.chord.size() >= 2 && s.beats >= 1; text += chordName(s.chord, false) + " "; sane = sane && text.find('*') == std::string::npos; }
        lengths = lengths && (int) g.steps.size() >= 2 && (int) g.steps.size() <= kMaxSteps && std::abs(beats - (float) bars * kStyles[style].beats) < 0.01f;
        if (bars == 8) different.insert(text);
        const auto again = generateProgression(style, seed, bars, 0.5f + 0.5f * (float) (seed % 3) / 2, (float) (seed % 5) / 4);
        sane = sane && again.steps.size() == g.steps.size() && again.scale == g.scale; for (size_t i = 0; i < g.steps.size() && sane; ++i) sane = again.steps[i].chord == g.steps[i].chord;
    }
    check(sane, "generated progressions are real chords and the same seed gives the same one (" + std::to_string(made) + " made)");
    check(lengths, "they fit the length asked for and the sixteen slots");
    checkValue(different.size() > (size_t) (kNumStyles * 60 * 0.8), "and different seeds give different progressions, out of 720", (double) different.size());
    bool plain = true;
    for (uint32_t seed = 1; seed <= 40; ++seed) { const auto g = generateProgression(0, seed, 8, 0, 0); for (auto& s : g.steps) plain = plain && s.chord.size() == 3 && isDiatonic(s.chord, 0, g.scale); }
    check(plain, "with colour and spice at zero, Pop stays on plain triads inside the scale");
    for (int style = 0; style < kNumStyles; ++style) {
        const auto g = generateProgression(style, 3, 8); std::string text;
        for (auto& s : g.steps) text += romanName(s.chord, 0) + (s.beats != 4 ? ":" + std::to_string((int) s.beats) : "") + " ";
        std::printf("      %-10s %-16s %s\n", kStyles[style].name, kScales[g.scale].name, text.c_str());
    }
}

static void performer() {
    { Rig r; r.key(48, true, 10); r.run(256); check(r.heard.held() == "48 52 55" && r.heard.all[0].sample == 10, "C3 in C major plays C E G, on the sample it arrived: " + r.heard.held());
      r.key(48, false, 5); r.run(256); check(r.heard.sounding() == 0, "and letting go stops it");
      r.live.colour = kSeventh; r.live.voiceLead = false; r.key(50, true); r.run(64); check(r.heard.held() == "50 53 57 60", "D with sevenths plays Dm7: " + r.heard.held());
      r.key(55, true); r.run(64); check(r.heard.held() == "55 59 62 65", "a second key takes over: " + r.heard.held());
      r.key(55, false); r.run(64); check(r.heard.held() == "50 53 57 60", "and letting it go returns to the key still held: " + r.heard.held());
      r.key(50, false); r.run(64); check(r.heard.sounding() == 0 && r.heard.errors == 0, "nothing is left sounding"); }
    { Rig r; r.live.voiceLead = false; r.key(49, true); r.run(64); const auto snap = r.heard.held(); r.key(49, false); r.run(64);
      r.live.outside = kPassing; r.key(49, true); r.run(64); const auto passing = r.heard.held(); r.key(49, false); r.run(64);
      r.live.outside = kSilent; r.key(49, true); r.run(64); const auto silent = r.heard.held(); r.key(49, false); r.run(64);
      check(snap == "48 52 55" && passing == "49 52 55 58" && silent.empty(), "a key outside the scale snaps (" + snap + "), plays the passing diminished (" + passing + ") or stays silent"); }
    { Rig r; r.live.latch = true; r.key(48, true); r.key(48, false, 20); r.run(256); const bool stays = r.heard.sounding() == 3;
      r.key(53, true); r.key(53, false, 30); r.run(256); const bool moved = r.heard.sounding() == 3 && r.heard.on[53 - 5] + r.heard.on[53] > 0;
      r.live.latch = false; r.run(64); check(stays && moved && r.heard.sounding() == 0 && r.heard.errors == 0, "latch holds the chord after the key is let go, and releases when switched off"); }
    { Rig r; r.live.input = kPads; r.seq.count = parseProgression("I V vi IV", 0, r.seq.steps); r.live.voiceLead = false;
      r.key(kPadBase + 1, true); r.run(64); const auto pad = r.heard.held(); const int step = r.brain.uiStep.load(); r.key(kPadBase + 1, false); r.run(64);
      r.key(72, true); r.run(64); const auto thru = r.heard.held(); r.key(72, false); r.run(64);
      check(pad == "55 59 62" && step == 1 && thru == "72" && r.heard.sounding() == 0, "in pad mode the second low key plays the second chord (" + pad + ") and high keys pass through"); }

    // Arpeggio: eighth notes at 120 BPM are 12000 samples apart.
    auto arp = [](int block, int order, float swing) {
        Rig r; r.live.play = kArp; r.live.order = order; r.live.rate = 1; r.live.swing = swing; r.live.gate = 0.5f; r.live.voiceLead = false; r.t.playing = true;
        r.key(48, true); r.runFor(48000 * 2, block); r.key(48, false); r.runFor(4800, block); return r.heard;
    };
    { const auto h = arp(256, kUp, 0); std::string notes, times;
      for (auto& e : h.all) if (e.on) { notes += std::to_string(e.note) + " "; times += std::to_string(e.sample) + " "; }
      check(notes.rfind("48 52 55 48 52 55 48 52 ", 0) == 0 && times.rfind("0 12000 24000 36000 ", 0) == 0, "arpeggio up, in time: " + notes.substr(0, 24) + "at " + times.substr(0, 20));
      check(h.errors == 0 && h.sounding() == 0 && h.ordered, "every arpeggio note ends");
      const auto small = arp(37, kUp, 0), big = arp(1024, kUp, 0); bool same = small.all.size() == big.all.size();
      for (size_t i = 0; i < small.all.size() && same; ++i) same = small.all[i].note == big.all[i].note && small.all[i].on == big.all[i].on && std::abs(small.all[i].sample - big.all[i].sample) <= 1;
      check(same, "the host's block size makes no difference to the arpeggio (" + std::to_string(small.all.size()) + " events)");
      const auto swung = arp(256, kDown, 1.0f); std::string st, sn; for (auto& e : swung.all) if (e.on) { st += std::to_string(e.sample) + " "; sn += std::to_string(e.note) + " "; }
      check(st.rfind("0 16000 24000 40000 ", 0) == 0 && sn.rfind("55 52 48 ", 0) == 0, "full swing moves the off-beat to the triplet, and Down runs down: " + st.substr(0, 20)); }
    { Rig r; r.live.play = kArp; r.live.rate = 3; r.key(48, true, 100); r.run(256); check(r.heard.ons == 1 && r.heard.all[0].sample == 100, "with the host stopped the arpeggio starts on the key");
      r.runFor(48000); const int ons = r.heard.ons; r.key(48, false); r.runFor(48000); check(ons == 9 && r.heard.sounding() == 0 && r.heard.errors == 0, "and keeps time by itself: " + std::to_string(ons) + " notes in a second of sixteenths"); }
    { Rig r; r.live.play = kRhythm; r.live.rhythm = 2; r.live.rate = 3; r.t.playing = true; r.key(48, true); r.runFor(48000 * 2); r.key(48, false); r.runFor(24000); std::string times; int last = -1;
      for (auto& e : r.heard.all) if (e.on && e.sample != last) { times += std::to_string(e.sample / 6000) + " "; last = e.sample; }
      check(times == "0 3 6 8 11 14 " && r.heard.errors == 0 && r.heard.sounding() == 0, "the tresillo rhythm strikes on sixteenths " + times); }
    // The patterns added in 0.2.
    { std::set<std::string> seen; bool sound = true; for (auto& r : kRhythms) { sound = sound && (r.hits | r.bass | r.top) != 0 && !(r.hits & r.bass) && !(r.hits & r.top) && !(r.bass & r.top) && !(r.accent & ~(r.hits | r.bass | r.top)); seen.insert(r.name); }
      check(sound && (int) seen.size() == kNumRhythms && kNumRhythms >= 32, std::to_string(kNumRhythms) + " rhythm patterns, each with a name of its own and at least one step");
      check(kRhythms[0].hits == 0xFFFF && kRhythms[2].hits == 0x4949 && kRhythms[5].hits == 0x1449 && kRhythms[7].hits == 0x0481 && std::string(kRhythms[7].name) == "Stabs" && kRhythms[7].accent == 0 && kRhythms[7].bass == 0, "the first eight rhythms are as they were saved"); }
    { int at = 0; for (int i = 0; i < kNumRhythms; ++i) if (std::string(kRhythms[i].name) == "Oom-pah") at = i;
      Rig r; r.live.play = kRhythm; r.live.rhythm = at; r.live.rate = 3; r.live.voiceLead = false; r.t.playing = true; r.key(48, true); r.runFor(48000 * 2); r.key(48, false); r.runFor(24000); std::string got;
      for (auto& e : r.heard.all) if (e.on && e.sample < 96000) got += std::to_string(e.sample / 6000) + ":" + std::to_string(e.note) + " ";
      check(got == "0:48 4:52 4:55 8:48 12:52 12:55 " && r.heard.errors == 0 && r.heard.sounding() == 0, "oom-pah plays the bass note, then the notes above it: " + got); }
    { int at = 0; for (int i = 0; i < kNumRhythms; ++i) if (std::string(kRhythms[i].name) == "Rock eighths") at = i;
      Rig r; r.live.play = kRhythm; r.live.rhythm = at; r.live.rate = 3; r.t.playing = true; r.key(48, true); r.runFor(24000); r.key(48, false); r.runFor(24000); int loud = 0, soft = 0;
      for (auto& e : r.heard.all) if (e.on && e.note == 48) { if (e.sample == 0) loud = e.velocity; if (e.sample == 12000) soft = e.velocity; }
      check(loud == 114 && soft == 88, "an accented step is louder than the ones around it: " + std::to_string(loud) + " and " + std::to_string(soft)); }
    { bool inside = true, all = true, round = true;
      for (int order = 0; order < kNumOrders; ++order) for (int span = 1; span <= 24; ++span) {
          std::set<int> used; const int period = Brain::arpPeriod(order, span);
          for (int n = 0; n < 200; ++n) { const int i = Brain::arpIndex(order, n, span, n); inside = inside && i >= 0 && i < span; used.insert(i); if (order != kRandom) round = round && i == Brain::arpIndex(order, n + period, span, n); }
          if (order != kRandom) all = all && (int) used.size() == span;
      }
      check(inside && all && round, "every arpeggio order stays inside the chord, reaches every note and comes round when it says");
      std::string thumb, skip, down; for (int n = 0; n < 6; ++n) { thumb += std::to_string(Brain::arpIndex(kThumb, n, 4)); skip += std::to_string(Brain::arpIndex(kSkip, n, 5)); down += std::to_string(Brain::arpIndex(kDownUp, n, 4)); }
      check(thumb == "010203" && skip == "021324" && down == "321012", "thumb returns to the lowest note, skip leaps a note, down and up turns at the bottom: " + thumb + " " + skip + " " + down); }
    { Rig r; r.live.strumMs = 20; r.key(48, true); r.runFor(4800); std::string times; for (auto& e : r.heard.all) if (e.on) times += std::to_string(e.sample) + " ";
      check(times == "0 960 1920 ", "a 20 ms strum spreads the notes: " + times); r.key(48, false); r.run(64); check(r.heard.sounding() == 0, "and a strum cut short leaves nothing behind"); }

    // The progression following the host.
    { Rig r; r.live.follow = true; r.live.voiceLead = false; r.seq.count = parseProgression("I V vi IV", 0, r.seq.steps); r.t.playing = true; r.runFor(48000 * 8, 512);
      std::string starts; int last = -1; for (auto& e : r.heard.all) if (e.on && e.sample != last) { starts += std::to_string(e.sample) + " "; last = e.sample; }
      check(starts == "0 96000 192000 288000 " && r.heard.errors == 0, "with the host playing, the chords change on their beats: " + starts);
      r.t.playing = false; r.run(256); check(r.heard.sounding() == 0, "and stop when the host stops");
      r.t.playing = true; r.t.beat = 15.5; r.runFor(11000); const int before = r.brain.uiStep.load(); r.runFor(2000); const int after = r.brain.uiStep.load();
      check(before == 3 && after == 0 && r.heard.errors == 0, "the progression loops round to its first chord");
      r.t.beat = 9; r.run(256); check(r.brain.uiStep.load() == 2, "and a jump lands on the chord that belongs there");
      r.t.bpm = 87; r.runFor(48000 * 3); r.t.bpm = 163; r.runFor(48000 * 3); r.t.playing = false; r.run(64); check(r.heard.errors == 0 && r.heard.sounding() == 0, "tempo changes leave no note hanging"); }
    { Rig r; r.seq.count = parseProgression("ii7:2 V7:2 Imaj7", 0, r.seq.steps); r.brain.setPreview(true); r.runFor(48000 * 8 - 64); int changes = 0, last = -1;
      for (auto& e : r.heard.all) if (e.on && e.sample != last) { ++changes; last = e.sample; }
      r.brain.setPreview(false); r.run(64); check(changes == 6 && r.heard.sounding() == 0 && r.heard.errors == 0, "Play runs the progression with the host stopped: " + std::to_string(changes) + " chords in sixteen beats"); }
    { Sequence s; s.count = parseProgression("I V vi IV", 0, s.steps); Live l; l.play = kArp; l.rate = 3; const auto e = renderSequence(s, l, 120); Listener h; h.take(e.data(), (int) e.size(), 1 << 30);
      check(h.ons == 64 && h.errors == 0 && h.sounding() == 0, "a rendered progression holds every note it should: " + std::to_string(h.ons) + " arpeggio notes in sixteen beats"); }

    // Anything at all, for a long time: no note may be left on, started twice or stopped twice.
    { Rig r; std::mt19937 rng(11); auto pick = [&](int n) { return (int) (rng() % (unsigned) n); }; r.seq.count = parseProgression("I7 IV7 ii7:2 V7:2 Imaj7:8", 0, r.seq.steps); bool down[128] = {};
      for (int i = 0; i < 6000; ++i) {
          const int count = 1 + pick(700);
          if (pick(4) == 0) { r.live.play = pick(3); r.live.order = pick(kNumOrders); r.live.rate = pick(kNumRates); r.live.rhythm = pick(kNumRhythms); r.live.octaves = 1 + pick(3); }
          if (pick(5) == 0) { r.live.input = pick(3); r.live.colour = pick(kNumColours); r.live.outside = pick(3); r.live.voicing = pick(kNumVoicings); r.live.key = pick(12); r.live.scale = pick(kNumScales); r.live.inversion = pick(4); r.live.octave = pick(5) - 2; }
          if (pick(6) == 0) { r.live.latch = pick(3) == 0; r.live.follow = pick(2) == 0; r.live.bass = pick(2) == 0; r.live.voiceLead = pick(2) == 0; r.live.strumMs = (float) pick(100); r.live.humanize = (float) pick(100) / 100; r.live.swing = (float) pick(100) / 100; r.live.gate = 0.1f + (float) pick(190) / 100; }
          if (pick(9) == 0) { r.t.playing = !r.t.playing; r.t.beat = pick(40) - 4; } if (pick(15) == 0) r.t.beat = pick(64); if (pick(12) == 0) r.t.bpm = 40 + pick(200);
          if (pick(40) == 0) r.brain.setPreview(!r.brain.previewing()); if (pick(30) == 0) r.seq.count = pick(kMaxSteps + 1) % 6;
          int at = 0; for (int k = pick(4); k > 0; --k) { const int note = 30 + pick(60); at = std::min(count - 1, at + pick(count)); down[note] = !down[note]; r.key(note, down[note], at, 1 + pick(127)); }
          r.run(count);
      }
      for (int n = 0; n < 128; ++n) if (down[n]) r.key(n, false);
      r.live.latch = false; r.live.follow = false; r.brain.setPreview(false); r.t.playing = false; r.run(64); r.run(64);
      check(r.heard.errors == 0 && r.heard.ordered, "six thousand random blocks: no note started or stopped twice, all in time order (" + std::to_string(r.heard.ons) + " notes)");
      check(r.heard.sounding() == 0, "and nothing left sounding at the end: " + r.heard.held()); }
}

struct Audio { std::vector<float> l, r; };
static void play(Synth& s, Audio& out, int count, int sound, int block = 256) {
    out.l.reserve(out.l.size() + (size_t) count); out.r.reserve(out.r.size() + (size_t) count);
    for (int done = 0; done < count; done += block) { const int n = std::min(block, count - done); std::vector<float> l((size_t) n), r((size_t) n); s.process(l.data(), r.data(), n, sound, 1.0f); out.l.insert(out.l.end(), l.begin(), l.end()); out.r.insert(out.r.end(), r.begin(), r.end()); }
}
static double peak(const Audio& s) { double p = 0; for (auto* v : { &s.l, &s.r }) for (float x : *v) { if (!std::isfinite(x)) return 1e9; p = std::max(p, (double) std::abs(x)); } return p; }
// The loudest tenth of a second, so a pluck and a slow pad are judged alike.
static double level(const Audio& s) {
    double best = 0; const size_t w = 4800;
    for (size_t i = 0; i + w <= s.l.size(); i += w / 2) { double a = 0; for (size_t k = i; k < i + w; ++k) a += (double) s.l[k] * s.l[k]; best = std::max(best, a / (double) w); }
    return 10 * std::log10(best + 1e-12);
}

static void sound() {
    double lowest = 1e9, highest = -1e9, loudest = 0;
    for (int i = 0; i < kNumSounds; ++i) {
        Synth s; s.prepare(48000); for (int n : { 45, 57, 60, 64, 67 }) s.noteOn(n, 0.8f); Audio a; play(s, a, 96000, i); const double db = level(a);
        std::printf("      %-12s %6.1f dB, peak %.2f\n", kSounds[i].name, db, peak(a));
        lowest = std::min(lowest, db); highest = std::max(highest, db); loudest = std::max(loudest, peak(a));
    }
    checkValue(lowest > -45, "every sound can be heard", lowest);
    checkValue(loudest < 1, "none reaches clipping", loudest);
    checkValue(highest - lowest < 4, "and they sit within 4 dB of each other", highest - lowest);
    { Synth a, b; a.prepare(48000); b.prepare(48000); for (auto* s : { &a, &b }) for (int n : { 48, 55, 64 }) s->noteOn(n, 0.7f); Audio x, y; play(a, x, 9600, 1, 64); play(b, y, 9600, 1, 480);
      double d = 0; for (size_t i = 0; i < x.l.size(); ++i) d = std::max(d, (double) std::abs(x.l[i] - y.l[i])); checkValue(d < 1e-4, "the host's block size makes no difference to the sound", d); }
    { Synth s; s.prepare(48000); s.noteOn(60, 1); Audio a; play(s, a, 4800, 0); s.noteOff(60); Audio tail; play(s, tail, 48000 * 6, 1); Audio end; play(s, end, 4800, 1);
      checkValue(s.sounding() == 0 && peak(end) < 1e-3, "a released note dies away and frees its voice", peak(end)); }
    { std::mt19937 rng(7); std::uniform_real_distribution<float> u(0, 1); double worst = 0; const double rates[] = { 192000, 44100, 96000, 22050, 48000 }; Synth s;
      for (int i = 0; i < 400; ++i) { if (i % 6 == 0) s.prepare(rates[(i / 6) % 5]); s.noteOn(24 + (int) (u(rng) * 84), u(rng)); if (i % 3 == 0) s.allNotesOff(); if (i % 5 == 0) s.noteOff(24 + (int) (u(rng) * 84));
        Audio a; play(s, a, 1500, (int) (u(rng) * kNumSounds), 1 + (int) (u(rng) * 512)); worst = std::max(worst, peak(a)); }
      checkValue(worst <= 1, "random notes, sounds and falling sample rates stay sane", worst); }
    // The limit: 35% of one core at 48 kHz with every voice sounding, about 10% for an ordinary chord. Best of three.
    double heavy = 1e9, usual = 1e9;
    for (int k = 0; k < 3; ++k) {
        { Synth s; s.prepare(48000); for (int n = 36; n < 68; ++n) s.noteOn(n, 1); Audio a; const auto t0 = std::chrono::steady_clock::now(); play(s, a, 240000, 5); heavy = std::min(heavy, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 5 * 100); }
        { Synth s; s.prepare(48000); for (int n : { 36, 48, 52, 55, 59, 62 }) s.noteOn(n, 1); Audio a; const auto t0 = std::chrono::steady_clock::now(); play(s, a, 240000, 1); usual = std::min(usual, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 5 * 100); }
    }
    checkValue(heavy < 35, "all 32 voices use under 35% of one core", heavy);
    checkValue(usual < 10, "a six-note chord uses under 10%", usual);
    { Brain b; b.prepare(48000); Live l; l.play = kArp; l.rate = 5; l.octaves = 3; l.colour = kNinth; l.humanize = 1; Sequence q; q.count = parseProgression("I V vi IV", 0, q.steps); l.follow = true; Transport t; t.playing = true; NoteEvent out[Brain::kMaxOut];
      const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 48000 * 20 / 64; ++i) { t.beat = i * 64 * 2.0 / 48000; b.process(nullptr, 0, nullptr, 0, 64, t, l, q, out); }
      checkValue(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 20 * 100 < 1, "the performer itself uses under 1%", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 20 * 100); }
}

int main() {
    theory(); harmony(); generator(); performer(); sound();
    std::printf("%d checks, %d failed\n", checks, failures); return failures != 0;
}
