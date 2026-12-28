// MIT License - Copyright (c) fintonlabs.com
// The part that plays. Keys come in; chords, arpeggios and rhythms go out, in time with the host.
// Everything here runs on the audio thread: fixed arrays, no allocation, no locks. Time comes from the host's song
// position while it plays, so a loop, a jump or a tempo change lands where it should; stopped, an own clock runs on.
#pragma once
#include "Theory.h"
#include <atomic>
#include <cmath>
#include <vector>

namespace windscale {

struct NoteEvent { int sample = 0; uint8_t note = 0, velocity = 0; bool on = false; };
struct Transport { double bpm = 120, beat = 0; bool playing = false; };

// The order of each of these is saved in sessions: add to the end.
enum InputMode { kScaleChords = 0, kPads, kThru, kNumInputModes };
constexpr const char* kInputNames[kNumInputModes] = { "Every key plays a scale chord", "Low keys play the progression", "Off: notes pass through" };
enum Outside { kSnap = 0, kPassing, kSilent, kNumOutside };
constexpr const char* kOutsideNames[kNumOutside] = { "Snap to scale", "Passing diminished", "Silent" };
enum PlayStyle { kSustain = 0, kArp, kRhythm, kNumPlayStyles };
constexpr const char* kPlayNames[kNumPlayStyles] = { "Chords", "Arpeggio", "Rhythm" };
enum ArpOrder { kUp = 0, kDown, kUpDown, kConverge, kRandom, kDownUp, kInsideOut, kThumb, kPinky, kSkip, kNumOrders };
constexpr const char* kOrderNames[kNumOrders] = { "Up", "Down", "Up and down", "Outside in", "Random", "Down and up", "Inside out", "Thumb", "Pinky", "Skip" };
constexpr int kNumRates = 6;
constexpr const char* kRateNames[kNumRates] = { "1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32" };
constexpr double kRateBeats[kNumRates] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
enum StrumDirection { kStrumUp = 0, kStrumDown, kStrumAlternate, kNumStrums };
constexpr const char* kStrumNames[kNumStrums] = { "Up", "Down", "Alternate" };
// A pattern of sixteen steps. Bit n of hits: the whole chord is struck on step n. Of bass: only its lowest note. Of top:
// every note but the lowest. Of accent: that step is louder, and the other steps of a pattern with accents a little softer.
struct RhythmDef { const char* name; uint16_t hits, bass, top, accent; };
// Written out as sixteen letters: x the chord, b the bass note, t the notes above it, capitals accented, anything else a rest.
constexpr RhythmDef pattern(const char* name, const char* steps) {
    RhythmDef r { name, 0, 0, 0, 0 };
    for (int i = 0; i < 16 && steps[i] != 0; ++i) {
        const char c = steps[i]; const uint16_t bit = (uint16_t) (1u << i);
        if (c == 'x' || c == 'X') r.hits = (uint16_t) (r.hits | bit);
        if (c == 'b' || c == 'B') r.bass = (uint16_t) (r.bass | bit);
        if (c == 't' || c == 'T') r.top = (uint16_t) (r.top | bit);
        if (c == 'X' || c == 'B' || c == 'T') r.accent = (uint16_t) (r.accent | bit);
    }
    return r;
}
constexpr RhythmDef kRhythms[] = {
    { "Pulse", 0xFFFF, 0, 0, 0 }, { "Offbeat", 0x4444, 0, 0, 0 }, { "Tresillo", 0x4949, 0, 0, 0 }, { "Charleston", 0x0041, 0, 0, 0 },
    { "Push", 0x0909, 0, 0, 0 }, { "Clave", 0x1449, 0, 0, 0 }, { "Gallop", 0xDDDD, 0, 0, 0 }, { "Stabs", 0x0481, 0, 0, 0 },
    // Added in 0.2. New ones go at the end: sessions save the number.
    pattern("Four on the floor", "x...x...x...x..."), pattern("Backbeat",       "....x.......x..."),
    pattern("Rock eighths",      "X.x.x.x.X.x.x.x."), pattern("Sixteenths",     "XxxxXxxxXxxxXxxx"),
    pattern("Anthem",            "X...x.x.X...x.x."), pattern("Heartbeat",      "X.x.....X.x....."),
    pattern("Dotted",            "x..x..x..x..x..x"), pattern("Habanera",       "X..xx.x.X..xx.x."),
    pattern("Rumba clave",       "x..x...x..x.x..."), pattern("Bossa",          "b..t..t.b.t..t.."),
    pattern("House piano",       "X..x..x...x..x.."), pattern("Two step",       "x......x..x....."),
    pattern("Reverse gallop",    "xx.xxx.xxx.xxx.x"), pattern("Late",           "...x...x...x...x"),
    pattern("Push pull",         "x.....x.x.....x."), pattern("Funk",           "X..x.x..x.xX..x."),
    pattern("Oom-pah",           "b...t...b...t..."), pattern("Boom chick",     "b...t...b.t.t..."),
    pattern("Stride",            "B...t.t.b...t.t."), pattern("Ballad",         "B...t...t.t.t..."),
    pattern("Upstroke",          "..t...t...t...t."), pattern("Bubble",         "b.t.b.t.b.t.b.t."),
    pattern("Pedal bass",        "X.b.b.b.x.b.b.b."), pattern("Driving",        "B.bbt.bbb.bbt.bb"),
};
constexpr int kNumRhythms = (int) (sizeof kRhythms / sizeof kRhythms[0]);
constexpr int kPadBase = 36;      // C1: in pad mode this key and the ones above it play the progression's chords

// Settings that follow the host's parameters, read afresh every block.
struct Live {
    int key = 0, scale = 0, input = kScaleChords, colour = kTriad, outside = kSnap;
    int voicing = kClose, inversion = 0, octave = 0;
    bool voiceLead = true, bass = false, latch = false, follow = false;
    int play = kSustain, order = kUp, rate = 1, octaves = 1, rhythm = 0, strumDirection = kStrumUp;
    float gate = 0.8f, swing = 0, strumMs = 0, humanize = 0, dynamics = 1;
};
struct Sequence { int count = 0; Step steps[kMaxSteps]; };
struct Audition { Step step; int index = -1; bool on = false; };       // a chord clicked in the window

class Brain {
public:
    static constexpr int kMaxOut = 512;

    void prepare(double sampleRate) { rate = sampleRate; reset(); }
    void reset() {
        heldCount = 0; active = false; noteCount = 0; previousCount = 0; source = kNone; queueCount = 0; genCounter = 0;
        for (auto& g : gen) g = 0; for (auto& t : thruHeld) t = false;
        now = 0; expected = 0; wasPlaying = false; freeBeat = 0; lastFired = kNever; arpCounter = 0; strumFlip = false;
        seqStep = -1; seqCycle = kNever; previewBeat = 0; wasPreview = false; lastLatch = false; lastPlay = -1;
        uiStep = -1; uiChord = 0; keysLow = 0; keysHigh = 0; uiTick = -1;
    }
    void setPreview(bool on) { preview = on; }       // play the progression without the host: any thread
    bool previewing() const { return preview.load(); }

    // in must be in time order. Returns how many events were written to out (room for kMaxOut).
    int process(const NoteEvent* in, int inCount, const Audition* clicks, int clickCount, int count, const Transport& t, const Live& live, const Sequence& seq, NoteEvent* out) {
        outBuffer = out; outCount = 0; blockStart = now; lv = &live; sq = &seq;
        bps = std::max(20.0, std::min(999.0, t.bpm)) / 60.0 / rate; hostRuns = t.playing;
        if (hostRuns) {
            const bool carriesOn = wasPlaying && std::abs(t.beat - expected) < 1e-4;
            blockBeat = carriesOn ? expected : t.beat;
            if (!carriesOn) { lastFired = kNever; seqStep = -1; seqCycle = kNever; }       // started, looped or jumped
        } else blockBeat = freeBeat;
        const bool previewNow = preview.load();
        if (hostRuns != wasPlaying && !hostRuns) { lastFired = kNever; seqStep = -1; seqCycle = kNever; }
        if (previewNow && !wasPreview) { previewBeat = 0; seqStep = -1; seqCycle = kNever; }
        const bool hostSeq = live.follow && hostRuns;
        seqOn = (hostSeq || previewNow) && seq.count > 0; seqBeat = hostSeq ? blockBeat : previewBeat;
        if (!seqOn && source == kSeq) release(0);
        if (!seqOn) { seqStep = -1; seqCycle = kNever; }
        if (!live.latch && lastLatch && heldCount == 0 && source != kSeq) release(0);
        if (lastPlay != live.play) { if (lastPlay >= 0) { silence(0); if (active && live.play == kSustain) strike(0, -1); } lastPlay = live.play; arpCounter = 0; }
        if (source == kKeys && live.input == kThru) release(0);

        int cursor = 0;
        for (int i = 0; i < clickCount; ++i) audition(clicks[i]);
        for (int i = 0; i < inCount; ++i) {
            const int s = std::max(cursor, std::min(count - 1, in[i].sample));
            advance(cursor, s); cursor = s;
            if (in[i].on) keyDown(in[i].note, in[i].velocity, s); else keyUp(in[i].note, s);
        }
        advance(cursor, count);

        if (hostRuns) expected = blockBeat + count * bps; else freeBeat = blockBeat + count * bps;
        if (previewNow) previewBeat += count * bps;
        wasPlaying = hostRuns; wasPreview = previewNow; lastLatch = live.latch; now += count;
        uint64_t low = 0, high = 0;
        for (int n = 0; n < 128; ++n) if (gen[n] || thruHeld[n]) (n < 64 ? low : high) |= 1ull << (n & 63);
        keysLow = low; keysHigh = high;
        return outCount;
    }

    // Everything off, now. The offs go to out (room for 128).
    int panic(NoteEvent* out) {
        outBuffer = out; outCount = 0; blockStart = now; release(0);
        for (int n = 0; n < 128; ++n) if (thruHeld[n]) { push(n, 0, false, 0); thruHeld[n] = false; }
        heldCount = 0; keysLow = 0; keysHigh = 0;
        return outCount;
    }

    // For the window. Written on the audio thread, read anywhere.
    std::atomic<int> uiStep { -1 };                      // which step of the progression is sounding, or -1
    std::atomic<uint32_t> uiChord { 0 };                 // the sounding chord, packed by pack(); 0 when silent
    std::atomic<uint64_t> keysLow { 0 }, keysHigh { 0 }; // the notes sounding, one bit each
    std::atomic<uint32_t> heard[12] {};                  // how many times each pitch class has been played, for key detection
    std::atomic<int> uiTick { -1 };                      // the step of the rhythm (0 to 15) or of the arpeggio (counted from the chord's start) last played, or -1
    std::atomic<int> uiNotes { 3 };                      // how many notes the last chord had

    // Which of an arpeggio's notes (0 the lowest, span of them) is played on its nth step. The window draws from this too.
    static int arpIndex(int order, int64_t n, int span, int64_t step = 0) {
        if (span <= 1) return 0;
        const int c = (int) (n % (2 * span - 2)), i = (int) (n % span);
        switch (order) {
            case kDown: return span - 1 - i;
            case kUpDown: return c < span ? c : 2 * span - 2 - c;
            case kConverge: return (i & 1) ? span - 1 - i / 2 : i / 2;
            case kRandom: return (int) (hash((uint64_t) step, (uint64_t) n + 7) * (float) span) % span;
            case kDownUp: return span - 1 - (c < span ? c : 2 * span - 2 - c);
            case kInsideOut: { const int j = span - 1 - i; return (j & 1) ? span - 1 - j / 2 : j / 2; }
            case kThumb: return (c & 1) ? 1 + c / 2 : 0;
            case kPinky: return (c & 1) ? c / 2 : span - 1;
            case kSkip: { if (span < 3) return i; if (span == 3) return (i * 2) % 3; const int j = (int) (n % (2 * span - 4)); return (j & 1) ? j / 2 + 2 : j / 2; }
            default: return i;
        }
    }
    // How many steps an arpeggio takes to come round again.
    static int arpPeriod(int order, int span) {
        if (span <= 1) return 1;
        switch (order) { case kUpDown: case kDownUp: case kThumb: case kPinky: return 2 * span - 2; case kSkip: return span < 4 ? span : 2 * span - 4; default: return span; }
    }

    static uint32_t pack(const Chord& c) { return 1u | ((uint32_t) (uint8_t) c.root << 1) | ((uint32_t) c.mask << 5) | ((uint32_t) (c.bass + 1) << 17); }
    static bool unpack(uint32_t v, Chord& c) { if (!(v & 1u)) return false; c.root = (int8_t) ((v >> 1) & 15); c.mask = (uint16_t) ((v >> 5) & 0xFFF); c.bass = (int8_t) ((int) ((v >> 17) & 15) - 1); return true; }

private:
    enum Source { kNone, kKeys, kUi, kSeq };
    static constexpr int64_t kNever = INT64_MIN;
    struct Held { uint8_t note, velocity; };
    struct Pending { int64_t due; uint32_t id; uint8_t note, velocity; bool on; };

    static float hash(uint64_t a, uint64_t b) {
        uint64_t z = a * 0x9E3779B97F4A7C15ull ^ (b + 0x632BE59BD9B4E019ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
        return (float) (z >> 40) / (float) (1 << 24);
    }

    bool push(int note, int vel, bool on, int sample) {
        if (outCount >= kMaxOut || (on && outCount >= kMaxOut - 140)) return false;    // room is always kept for the offs
        outBuffer[outCount++] = { std::max(0, sample), (uint8_t) note, (uint8_t) vel, on }; return true;
    }
    int offsetOf(int64_t due) const { return (int) std::max<int64_t>(0, due - blockStart); }
    void soundOn(int note, int vel, uint32_t id, int64_t due) {
        if (thruHeld[note]) return;                                                  // already sounding by hand
        if (gen[note]) push(note, 0, false, offsetOf(due));
        gen[note] = push(note, vel, true, offsetOf(due)) ? id : 0;              // an on that did not fit has nothing to turn off later
    }
    void soundOff(int note, uint32_t id, int64_t due) { if (gen[note] == id && id != 0) { push(note, 0, false, offsetOf(due)); gen[note] = 0; } }
    void later(int64_t due, int note, int vel, bool on, uint32_t id) {
        if (queueCount >= (int) (sizeof queue / sizeof queue[0])) { if (!on) soundOff(note, id, blockStart); return; }
        queue[queueCount++] = { due, id, (uint8_t) note, (uint8_t) vel, on };
    }
    // Plays out whatever is due before the given moment, earliest first.
    void flush(int64_t until) {
        for (;;) {
            int best = -1;
            for (int i = 0; i < queueCount; ++i) if (queue[i].due < until && (best < 0 || queue[i].due < queue[best].due)) best = i;
            if (best < 0) return;
            const Pending p = queue[best]; queue[best] = queue[--queueCount];
            if (p.on) soundOn(p.note, p.velocity, p.id, p.due); else soundOff(p.note, p.id, p.due);
        }
    }
    void silence(int sample) { queueCount = 0; for (int n = 0; n < 128; ++n) if (gen[n]) { push(n, 0, false, sample); gen[n] = 0; } }
    void release(int sample) { silence(sample); active = false; source = kNone; uiStep = -1; uiChord = 0; uiTick = -1; }

    int velocityFor(uint64_t salt) const {
        float v = 100.0f + ((float) velocity - 100.0f) * lv->dynamics;
        v += (hash(salt, 11) - 0.5f) * 36.0f * lv->humanize;
        return (int) std::max(1.0f, std::min(127.0f, v));
    }
    int64_t lateBy(uint64_t salt) const { return (int64_t) (hash(salt, 23) * lv->humanize * 0.014 * rate); }

    // The chord's notes from one to another (all of them unless told), spread by the strum. gate < 0 holds them until the
    // chord is let go. louder is added to how hard they are struck.
    void strike(int sample, int64_t gate, int from = 0, int to = kMaxVoices, int louder = 0) {
        const double stepSamples = kRateBeats[lv->rate] / bps;
        double strum = (double) lv->strumMs * 0.001 * rate;
        to = std::min(to, noteCount); const int span = to - from;
        if (gate >= 0 && span > 1) strum = std::min(strum, stepSamples * 0.5 / (span - 1));
        const bool down = lv->strumDirection == kStrumDown || (lv->strumDirection == kStrumAlternate && strumFlip);
        strumFlip = !strumFlip;
        for (int i = 0; i < span; ++i) {
            const int note = notes[down ? to - 1 - i : from + i]; const uint32_t id = ++genCounter;
            const int64_t due = blockStart + sample + (int64_t) (i * strum) + lateBy(id);
            const int v = std::max(1, std::min(127, velocityFor(id) + louder));
            if (due <= blockStart + sample) soundOn(note, v, id, due); else later(due, note, v, true, id);
            if (gate >= 0) later(due + std::max<int64_t>(32, gate), note, 0, false, id);
        }
    }

    // One step of the arpeggio or the rhythm.
    void fire(int64_t k, int sample) {
        const double stepSamples = kRateBeats[lv->rate] / bps;
        if (lv->play == kRhythm) {
            const RhythmDef& r = kRhythms[std::max(0, std::min(kNumRhythms - 1, lv->rhythm))]; const int at = (int) (((k % 16) + 16) % 16);
            const uint16_t any = (uint16_t) (r.hits | r.bass | r.top), bit = (uint16_t) (1u << at);
            if (any & bit) {
                int gap = 1; while (gap < 16 && !((any >> ((at + gap) % 16)) & 1u)) ++gap;
                const int64_t gate = (int64_t) (gap * stepSamples * lv->gate); const int louder = r.accent == 0 ? 0 : (r.accent & bit) ? 14 : -12;
                // With one note there is no bass and top to tell apart: it plays on both.
                if (r.hits & bit) strike(sample, gate, 0, kMaxVoices, louder);
                else if (r.bass & bit) strike(sample, gate, 0, 1, louder);
                else strike(sample, gate, noteCount > 1 ? 1 : 0, kMaxVoices, louder);
            }
            uiTick = at;
        } else if (noteCount > 0) {
            const int span = noteCount * std::max(1, std::min(4, lv->octaves)); const int at = arpIndex(lv->order, arpCounter, span, k);
            uiTick = (int) (arpCounter % arpPeriod(lv->order, span));
            int note = notes[at % noteCount] + 12 * (at / noteCount); while (note > 127) note -= 12;
            const uint32_t id = ++genCounter; const int64_t due = blockStart + sample + lateBy(id); const int v = velocityFor(id);
            if (due <= blockStart + sample) soundOn(note, v, id, due); else later(due, note, v, true, id);
            later(due + std::max<int64_t>(32, (int64_t) (stepSamples * lv->gate)), note, 0, false, id);
        }
        ++arpCounter;
    }
    double stepTime(int64_t k) const {
        const double length = kRateBeats[lv->rate]; const bool straight = lv->rate == 1 || lv->rate == 3 || lv->rate == 5;
        return (double) k * length + ((k & 1) && straight ? (double) lv->swing * length / 3.0 : 0.0);
    }

    // Arpeggio steps and queued notes between two samples of this block, in time order.
    void runClock(int a, int b) {
        if (lv->play != kSustain && active) {
            const double length = kRateBeats[lv->rate], beatA = blockBeat + a * bps, beatB = blockBeat + b * bps, edge = bps * 1e-3;
            for (int64_t k = (int64_t) std::floor(beatA / length) - 1;; ++k) {
                const double at = stepTime(k);
                // A step within a whisker of the block's edge belongs to the next block, so rounding cannot fire it early or lose it.
                if (at >= beatB - edge) break;
                if (at < beatA - edge || (lastFired != kNever && k <= lastFired)) continue;
                const int s = std::max(a, std::min(b - 1, a + (int) std::ceil((at - beatA) / bps - 1e-6)));    // the first sample at or after the step
                flush(blockStart + s); fire(k, s); lastFired = k;
            }
        }
        flush(blockStart + b);
    }

    // Moves time on from sample a to b, changing chord wherever the progression does.
    void advance(int a, int b) {
        while (a < b) {
            int cut = b;
            if (seqOn) {
                double total = 0; for (int i = 0; i < sq->count; ++i) total += std::max(0.25f, sq->steps[i].beats);
                const double beat = seqBeat + a * bps + bps * 1e-3; const int64_t cycle = (int64_t) std::floor(beat / total);      // a whisker on, so rounding cannot leave it just short of the change
                const double pos = beat - (double) cycle * total; double end = 0; int index = sq->count - 1;
                for (int i = 0; i < sq->count; ++i) { end += std::max(0.25f, sq->steps[i].beats); if (pos < end) { index = i; break; } }
                if (index != seqStep || cycle != seqCycle) { seqStep = index; seqCycle = cycle; playStep(index, a, kSeq, 100); }
                const int left = std::max(1, (int) std::ceil((end - pos) / bps - 1e-3));
                if (a + left < b) cut = a + left;
            }
            runClock(a, cut); a = cut;
        }
    }

    void sound(const Chord& chord, const VoiceSpec& spec, int anchor, int vel, Source from, int stepIndex, int sample) {
        uint8_t v[kMaxVoices]; const int n = voiceChord(chord, spec, anchor, previous, previousCount, v);
        if (n == 0) return;
        for (int i = 0; i < n; ++i) notes[i] = previous[i] = v[i];
        noteCount = previousCount = n; uiNotes = n; velocity = vel; source = from; uiStep = stepIndex; uiChord = pack(chord);
        const bool wasActive = active; active = true; arpCounter = 0;
        if (lv->play == kSustain) { silence(sample); strike(sample, -1); return; }
        const double length = kRateBeats[lv->rate];
        if (!hostRuns && !wasActive) { blockBeat = -sample * bps; lastFired = kNever; return; }      // stopped: the grid starts on the key
        // Playing: a key pressed a little after the step still sounds at once rather than waiting for the next one.
        const double beat = blockBeat + sample * bps; const int64_t k = (int64_t) std::floor(beat / length); const double at = stepTime(k);
        if (beat >= at && beat - at < length * 0.5 && (lastFired == kNever || lastFired < k) && hostRuns) { fire(k, sample); lastFired = k; }
    }
    void playStep(int index, int sample, Source from, int vel) {
        const Step& s = sq->steps[index];
        const VoiceSpec spec { lv->voicing, lv->inversion + s.inversion, lv->octave + s.octave, lv->bass, lv->voiceLead };
        sound(s.chord, spec, 48 + s.chord.root, vel, from, index, sample);
    }
    void audition(const Audition& a) {
        if (!a.on) { if (source == kUi && !lv->latch) release(0); return; }
        const VoiceSpec spec { lv->voicing, lv->inversion + a.step.inversion, lv->octave + a.step.octave, lv->bass, lv->voiceLead };
        sound(a.step.chord, spec, 48 + a.step.chord.root, 100, kUi, a.index, 0);
    }

    bool playKey(int note, int vel, int sample) {
        if (lv->input == kPads) { const int index = note - kPadBase; if (index < 0 || index >= sq->count) return false; playStep(index, sample, kKeys, vel); return true; }
        if (lv->input != kScaleChords) return false;
        Chord chord; int root = note; const int degree = degreeOf(lv->key, lv->scale, note);
        if (degree >= 0) chord = diatonicChord(lv->key, lv->scale, degree, lv->colour);
        else if (lv->outside == kSilent) return false;
        else if (lv->outside == kPassing) { chord.root = (int8_t) mod12(note); chord.mask = 0x249; }      // the diminished seventh that leads to the next degree up
        else { while (degreeOf(lv->key, lv->scale, root) < 0) --root; chord = diatonicChord(lv->key, lv->scale, degreeOf(lv->key, lv->scale, root), lv->colour); }
        const VoiceSpec spec { lv->voicing, lv->inversion, lv->octave, lv->bass, lv->voiceLead };
        sound(chord, spec, root, vel, kKeys, -1, sample);
        return true;
    }
    void keyDown(int note, int vel, int sample) {
        heard[note % 12].fetch_add(1, std::memory_order_relaxed);
        const bool pad = lv->input == kPads && note >= kPadBase && note < kPadBase + sq->count;
        if (lv->input == kThru || (lv->input == kPads && !pad)) {
            if (gen[note]) { push(note, 0, false, sample); gen[note] = 0; }
            if (!thruHeld[note]) thruHeld[note] = push(note, vel, true, sample);
            return;
        }
        if (!playKey(note, vel, sample)) return;
        for (int i = 0; i < heldCount; ++i) if (held[i].note == note) { for (int j = i; j + 1 < heldCount; ++j) held[j] = held[j + 1]; --heldCount; break; }
        if (heldCount == (int) (sizeof held / sizeof held[0])) { for (int j = 0; j + 1 < heldCount; ++j) held[j] = held[j + 1]; --heldCount; }
        held[heldCount++] = { (uint8_t) note, (uint8_t) vel };
    }
    void keyUp(int note, int sample) {
        if (thruHeld[note]) { thruHeld[note] = false; push(note, 0, false, sample); return; }
        int at = -1; for (int i = 0; i < heldCount; ++i) if (held[i].note == note) at = i;
        if (at < 0) return;
        const bool top = at == heldCount - 1;
        for (int j = at; j + 1 < heldCount; ++j) held[j] = held[j + 1];
        --heldCount;
        if (lv->latch || source != kKeys) return;
        if (heldCount == 0) release(sample);
        else if (top && !playKey(held[heldCount - 1].note, held[heldCount - 1].velocity, sample)) release(sample);
    }

    double rate = 48000, bps = 0, blockBeat = 0, expected = 0, freeBeat = 0, seqBeat = 0, previewBeat = 0;
    const Live* lv = nullptr; const Sequence* sq = nullptr; NoteEvent* outBuffer = nullptr; int outCount = 0;
    Held held[16] {}; int heldCount = 0;
    bool active = false, hostRuns = false, wasPlaying = false, seqOn = false, wasPreview = false, lastLatch = false, strumFlip = false;
    uint8_t notes[kMaxVoices] {}, previous[kMaxVoices] {}; int noteCount = 0, previousCount = 0, velocity = 100, lastPlay = -1, seqStep = -1;
    Source source = kNone;
    uint32_t gen[128] {}, genCounter = 0; bool thruHeld[128] {};
    Pending queue[128] {}; int queueCount = 0;
    int64_t now = 0, blockStart = 0, lastFired = kNever, arpCounter = 0, seqCycle = kNever;
    std::atomic<bool> preview { false };
};

// The progression played through once, exactly as the plug-in would play it: for MIDI export and for tests.
// Times come back in samples at the given rate.
inline std::vector<NoteEvent> renderSequence(const Sequence& seq, Live live, double bpm, double rate = 48000, int passes = 1) {
    std::vector<NoteEvent> all; Brain brain; brain.prepare(rate); live.follow = true;
    double total = 0; for (int i = 0; i < seq.count; ++i) total += std::max(0.25f, seq.steps[i].beats);
    const int block = 256; const long long length = (long long) (total * passes * 60.0 / bpm * rate); NoteEvent out[Brain::kMaxOut];
    Transport t; t.bpm = bpm; t.playing = true;
    for (long long done = 0; done < length; done += block) {
        const int n = (int) std::min<long long>(block, length - done); t.beat = (double) done * bpm / 60.0 / rate;
        const int got = brain.process(nullptr, 0, nullptr, 0, n, t, live, seq, out);
        for (int i = 0; i < got; ++i) { auto e = out[i]; e.sample += (int) done; all.push_back(e); }
    }
    const int got = brain.panic(out);
    for (int i = 0; i < got; ++i) { auto e = out[i]; e.sample = (int) length; all.push_back(e); }
    // Notes still waiting to be let go (an arpeggio's last note) end with the progression.
    return all;
}

} // namespace windscale
