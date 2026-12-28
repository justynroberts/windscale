// MIT License - Copyright (c) fintonlabs.com
// A small built-in instrument, so chords can be heard without loading anything else. The plug-in's real output is MIDI.
// No allocation in process(), every level smoothed, control work every 16 samples whatever the host's block size.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace windscale {

// trimDb is measured, not guessed: the engine tests print each sound's level until they sit together.
// The order is saved in sessions: add to the end.
struct Sound { const char* name; float saw, square, sine, detune, attack, decay, sustain, release, cutoff, envelope, chorus, trimDb; };
constexpr Sound kSounds[] = {
    { "Soft keys", 0.25f, 0.0f, 0.9f, 3, 0.004f, 1.6f, 0.25f, 0.35f, 0.42f, 0.30f, 0.15f, -0.8f },
    { "Warm pad", 0.8f, 0.1f, 0.3f, 9, 0.35f, 1.2f, 0.85f, 1.1f, 0.38f, 0.15f, 0.6f, 2.3f },
    { "Pluck", 0.7f, 0.3f, 0.2f, 5, 0.002f, 0.28f, 0.0f, 0.22f, 0.30f, 0.55f, 0.2f, 8.5f },
    { "Organ", 0.0f, 0.45f, 0.8f, 2, 0.006f, 0.1f, 1.0f, 0.08f, 0.55f, 0.0f, 0.35f, -3.8f },
    { "Glass", 0.1f, 0.0f, 1.0f, 12, 0.003f, 2.4f, 0.1f, 1.4f, 0.70f, 0.10f, 0.5f, -1.7f },
    { "Strings", 1.0f, 0.0f, 0.1f, 11, 0.18f, 0.8f, 0.9f, 0.6f, 0.52f, 0.10f, 0.7f, -2.3f },
    { "Hollow", 0.0f, 0.9f, 0.2f, 4, 0.01f, 0.9f, 0.55f, 0.3f, 0.36f, 0.25f, 0.25f, -1.5f },
    { "Bright", 0.9f, 0.4f, 0.0f, 7, 0.003f, 0.7f, 0.5f, 0.25f, 0.62f, 0.30f, 0.3f, 6.2f },
};
constexpr int kNumSounds = (int) (sizeof kSounds / sizeof kSounds[0]);

class Synth {
public:
    // Can be called again with a lower rate: anything holding a position or a tail starts afresh.
    void prepare(double sampleRate) { rate = (float) sampleRate; reset(); }
    void reset() { voices = {}; delay.fill(0); write = 0; lfo = 0; tick = 0; age = 0; gainNow = 0; settled = false; }

    void noteOn(int note, float velocity) {
        auto* v = &voices[0];
        for (auto& c : voices) { if (c.stage == 0) { v = &c; break; } if (c.started < v->started) v = &c; }
        const float keep = v->stage != 0 ? v->env : 0;      // a stolen voice carries on from where it was, so it does not click
        *v = {}; v->note = note; v->stage = 1; v->env = keep; v->level = 0.35f + 0.65f * velocity; v->started = ++age;
        v->step = 440.0f * std::exp2((float) (note - 69) / 12.0f) / rate;
    }
    void noteOff(int note) { for (auto& v : voices) if (v.note == note && v.stage != 0 && v.stage != 4) v.stage = 4; }
    void allNotesOff() { for (auto& v : voices) if (v.stage != 0) v.stage = 4; }

    // Adds nothing to what is there: writes the instrument's sound over the buffers.
    void process(float* left, float* right, int count, int soundIndex, float gain) {
        const Sound& s = kSounds[std::max(0, std::min(kNumSounds - 1, soundIndex))];
        gain *= std::pow(10.0f, s.trimDb / 20.0f);
        if (!settled) { gainNow = gain; settled = true; }
        const float ease = 1.0f - std::exp(-1.0f / (0.01f * rate));
        const float up = 1.0f / (std::max(0.001f, s.attack) * rate), down = 1.0f - std::exp(-1.0f / (std::max(0.01f, s.decay) * 0.35f * rate));
        const float away = 1.0f - std::exp(-1.0f / (std::max(0.01f, s.release) * 0.3f * rate));
        const float spread = std::exp2(s.detune / 1200.0f), mix = 1.0f / (s.saw + s.square + s.sine + 0.001f);
        const int size = (int) delay.size();
        for (int i = 0; i < count; ++i) {
            const bool control = (tick++ & 15) == 0; float a = 0, b = 0;
            for (auto& v : voices) {
                if (v.stage == 0) continue;
                if (v.stage == 1) { v.env += up; if (v.env >= 1) { v.env = 1; v.stage = 2; } }
                else if (v.stage == 2) v.env += (s.sustain - v.env) * down;
                else { v.env -= v.env * away; if (v.env < 0.0004f) { v.stage = 0; v.env = 0; continue; } }
                if (control) {
                    const float open = std::min(0.98f, s.cutoff + s.envelope * v.env * v.env + (float) (v.note - 60) * 0.004f);
                    v.g = std::tan(3.14159265f * std::min(40.0f * std::exp2(open * 9.0f), rate * 0.45f) / rate);
                }
                v.phaseA += v.step * spread; if (v.phaseA >= 1) v.phaseA -= 1;
                v.phaseB += v.step / spread; if (v.phaseB >= 1) v.phaseB -= 1;
                const float sawA = 2 * v.phaseA - 1 - blep(v.phaseA, v.step), sawB = 2 * v.phaseB - 1 - blep(v.phaseB, v.step);
                float half = v.phaseA + 0.5f; if (half >= 1) half -= 1;
                const float square = (v.phaseA < 0.5f ? 1.0f : -1.0f) + blep(v.phaseA, v.step) - blep(half, v.step);
                const float sine = std::sin(6.2831853f * v.phaseB);
                const float level = v.env * v.level * mix;
                const float x = v.low.next((sawA * s.saw + square * s.square * 0.8f + sine * s.sine) * level, v.g);
                const float y = v.low2.next((sawB * s.saw + square * s.square * 0.8f + sine * s.sine) * level, v.g);
                a += x; b += y;
            }
            // A slow, short, wandering delay on each side: width and a little movement.
            delay[(size_t) write] = (a + b) * 0.5f;
            if (control) { lfo += 16.0f * 0.6f / rate; if (lfo >= 1) lfo -= 1; }
            const float sweep = 0.012f * rate, base = 0.016f * rate;
            const float wetA = tap(base + sweep * (0.5f + 0.5f * std::sin(6.2831853f * lfo)), size);
            const float wetB = tap(base + sweep * (0.5f + 0.5f * std::sin(6.2831853f * (lfo + 0.33f))), size);
            write = (write + 1) % size;
            gainNow += (gain - gainNow) * ease;
            const float out = gainNow * 0.16f;
            left[i] = std::tanh((a + wetA * s.chorus) * out); right[i] = std::tanh((b + wetB * s.chorus) * out);
        }
    }
    int sounding() const { int n = 0; for (auto& v : voices) n += v.stage != 0; return n; }

private:
    struct LowPass {
        float a = 0, b = 0;
        float next(float x, float k) { const float h = 1.0f / (1.0f + k * (k + 1.4142f)), v1 = h * (a + k * (x - b)), v2 = b + k * v1; a = 2 * v1 - a; b = 2 * v2 - b; return v2; }
    };
    struct Voice { int note = -1, stage = 0; float level = 0, env = 0, phaseA = 0, phaseB = 0.37f, step = 0, g = 0.2f; uint64_t started = 0; LowPass low, low2; };
    static float blep(float p, float d) { if (p < d) { p /= d; return p + p - p * p - 1; } if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; } return 0; }
    // Read behind the write position. Wrapped after rounding, so a position just under the length cannot read past the end.
    float tap(float behind, int size) const {
        float at = (float) write - behind; while (at < 0) at += (float) size;
        int i = (int) at; const float f = at - (float) i; i %= size; const int j = (i + 1) % size;
        return delay[(size_t) i] * (1 - f) + delay[(size_t) j] * f;
    }

    std::array<Voice, 32> voices {}; std::array<float, 8192> delay {};
    float rate = 48000, lfo = 0, gainNow = 0; int write = 0; uint32_t tick = 0; uint64_t age = 0; bool settled = false;
};

} // namespace windscale
