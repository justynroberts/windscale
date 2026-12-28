// MIT License - Copyright (c) fintonlabs.com
#pragma once
#include "Brain.h"
#include "Generator.h"
#include "Harmony.h"
#include "Library.h"
#include "Synth.h"
#include <juce_audio_utils/juce_audio_utils.h>

#ifndef WINDSCALE_MIDI_FX
#define WINDSCALE_MIDI_FX 0
#endif

class WindscaleProcessor : public juce::AudioProcessor {
public:
    WindscaleProcessor();

    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override {}
    void reset() override { resetAsked = true; }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return WINDSCALE_MIDI_FX != 0; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Windscale"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- Everything below is for the message thread: the window and the tests.
    float value(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
    void setValue(const juce::String& id, float plain);
    int key() const { return (int) value("key"); }
    int scale() const { return (int) value("scale"); }
    windscale::Live live() const;

    const windscale::Sequence& song() const { return current; }
    void setSong(const windscale::Sequence&, bool undoable = true);      // the progression; also what the audio thread plays
    bool addStep(const windscale::Step&, int at = -1);                   // false when the sixteen slots are full
    void setKeyAndScale(int key, int scale);
    bool undo(); bool redo();
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    int songVersion() const { return version.load(); }

    void loadLibrary(int index, bool append);
    void generate(int style, juce::uint32 seed, int bars, float colour, float spice);
    void applyPath(const windscale::Route&, int toKey, int toScale);     // adds the route and moves to the new key
    void transposeSong(int semitones);

    void audition(const windscale::Step&, int index, bool on);          // a chord clicked in the window
    void setPlaying(bool on) { brain.setPreview(on); }                  // run the progression without the host
    bool playing() const { return brain.previewing(); }

    // MIDI of the progression as it would be played now. bpm 0 means the host's last tempo.
    juce::MidiFile midiFile(double bpm = 0) const;
    juce::Result exportMidi(const juce::File&) const;

    // Progressions of the user's own, kept as small files.
    static juce::File userFolder();
    juce::Result saveUser(const juce::String& name) const;
    juce::Result loadUser(const juce::File&, bool append);

    static juce::String stepsToText(const windscale::Sequence&, int transposeDown = 0);
    static bool stepsFromText(const juce::String&, windscale::Sequence&);

    juce::AudioProcessorValueTreeState apvts;
    windscale::Brain brain;                                              // its atomics tell the window what is sounding
    std::atomic<int> editorWidth { 1280 };
    juce::ValueTree view { "view" };                                     // what the window had selected; saved with the session

private:
    struct Moment { windscale::Sequence song; int key, scale; };
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    Moment moment() const { return { current, key(), scale() }; }
    void remember();
    void restore(const Moment&);
    void publish();

    windscale::Synth synth;
    windscale::Sequence current;                    // message thread
    windscale::Sequence shared, playingSong;        // shared: under the lock. playingSong: the audio thread's own copy
    juce::SpinLock songLock; std::atomic<int> version { 0 }; int versionPlayed = -1;
    std::vector<Moment> undoStack, redoStack;

    juce::AbstractFifo clickFifo { 32 }; windscale::Audition clicks[32];
    std::atomic<bool> resetAsked { false };
    std::atomic<double> lastBpm { 120 };
    int outChannel = 1;
    std::atomic<float>* raw[32] {};
    juce::MidiBuffer others;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WindscaleProcessor)
};
