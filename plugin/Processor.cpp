// MIT License - Copyright (c) fintonlabs.com
#include "Processor.h"
#include "Editor.h"
using namespace windscale;

namespace {
// Parameter IDs are for ever: sessions and automation are saved by them. Add new ones at the end; never rename one or
// reorder a choice list.
enum Param { pKey, pScale, pInput, pColour, pOutside, pVoicing, pInversion, pOctave, pLead, pBass, pLatch, pFollow,
             pPlay, pOrder, pRate, pOctaves, pRhythm, pGate, pSwing, pStrum, pStrumDir, pHumanize, pDynamics,
             pSound, pVolume, pSynth, pCount };
const char* kIds[pCount] = { "key", "scale", "input", "colour", "outside", "voicing", "inversion", "octave", "lead", "bass", "latch", "follow",
                             "play", "order", "rate", "octaves", "rhythm", "gate", "swing", "strum", "strumdir", "humanize", "dynamics",
                             "sound", "volume", "synth" };
constexpr int kStateVersion = 1;
}

juce::AudioProcessorValueTreeState::ParameterLayout WindscaleProcessor::layout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout out;
    auto choice = [&](const char* id, const char* name, StringArray items, int def) { out.add(std::make_unique<AudioParameterChoice>(ParameterID { id, 1 }, name, items, def)); };
    auto whole = [&](const char* id, const char* name, int low, int high, int def) { out.add(std::make_unique<AudioParameterInt>(ParameterID { id, 1 }, name, low, high, def)); };
    auto toggle = [&](const char* id, const char* name, bool def) { out.add(std::make_unique<AudioParameterBool>(ParameterID { id, 1 }, name, def)); };
    auto amount = [&](const char* id, const char* name, NormalisableRange<float> range, float def, std::function<String(float)> text) {
        out.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, range, def, AudioParameterFloatAttributes().withStringFromValueFunction([text](float v, int) { return text(v); })));
    };
    auto percent = [](float v) { return String(roundToInt(v * 100)) + "%"; };
    auto list = [](const char* const* names, int n) { StringArray a; for (int i = 0; i < n; ++i) a.add(names[i]); return a; };
    StringArray scales, sounds, rhythms; for (auto& s : kScales) scales.add(s.name); for (auto& s : kSounds) sounds.add(s.name); for (auto& r : kRhythms) rhythms.add(r.name);

    choice("key", "Key", list(kKeyNames, 12), 0);
    choice("scale", "Scale", scales, kMajor);
    choice("input", "Keys", list(kInputNames, kNumInputModes), kScaleChords);
    choice("colour", "Chord colour", list(kColourNames, kNumColours), kTriad);
    choice("outside", "Keys outside the scale", list(kOutsideNames, kNumOutside), kSnap);
    choice("voicing", "Voicing", list(kVoicingNames, kNumVoicings), kClose);
    whole("inversion", "Inversion", 0, 3, 0);
    whole("octave", "Octave", -2, 2, 0);
    toggle("lead", "Voice leading", true);
    toggle("bass", "Bass note", false);
    toggle("latch", "Latch", false);
    toggle("follow", "Play the progression with the host", false);
    choice("play", "Play as", list(kPlayNames, kNumPlayStyles), kSustain);
    choice("order", "Arpeggio order", list(kOrderNames, kNumOrders), kUp);
    choice("rate", "Rate", list(kRateNames, kNumRates), 1);
    whole("octaves", "Arpeggio octaves", 1, 4, 1);
    choice("rhythm", "Rhythm", rhythms, 0);
    amount("gate", "Note length", { 0.05f, 2.0f, 0.01f }, 0.8f, percent);
    amount("swing", "Swing", { 0, 1, 0.01f }, 0, percent);
    amount("strum", "Strum", { 0, 120, 1 }, 0, [](float v) { return String(roundToInt(v)) + " ms"; });
    choice("strumdir", "Strum direction", list(kStrumNames, kNumStrums), kStrumUp);
    amount("humanize", "Humanise", { 0, 1, 0.01f }, 0, percent);
    amount("dynamics", "Dynamics", { 0, 1, 0.01f }, 1, percent);
    choice("sound", "Sound", sounds, 0);
    amount("volume", "Volume", { -36, 6, 0.1f }, -6, [](float v) { return String(v, 1) + " dB"; });
    toggle("synth", "Built-in sound", true);
    return out;
}

WindscaleProcessor::WindscaleProcessor()
#if WINDSCALE_MIDI_FX
    : AudioProcessor(BusesProperties()),
#else
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
#endif
      apvts(*this, nullptr, "Windscale", layout()) {
    for (int i = 0; i < pCount; ++i) raw[i] = apvts.getRawParameterValue(kIds[i]);
    current.count = parseProgression("I V vi IV", 0, current.steps);
    others.ensureSize(4096);
    publish();
}

void WindscaleProcessor::prepareToPlay(double sampleRate, int) { brain.prepare(sampleRate); synth.prepare(sampleRate); resetAsked = false; }

bool WindscaleProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    if (isMidiEffect()) return true;
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet().isDisabled();
}

Live WindscaleProcessor::live() const {
    auto i = [this](int p) { return (int) std::lround(raw[p]->load()); }; auto b = [this](int p) { return raw[p]->load() > 0.5f; };
    Live l;
    l.key = i(pKey); l.scale = i(pScale); l.input = i(pInput); l.colour = i(pColour); l.outside = i(pOutside);
    l.voicing = i(pVoicing); l.inversion = i(pInversion); l.octave = i(pOctave);
    l.voiceLead = b(pLead); l.bass = b(pBass); l.latch = b(pLatch); l.follow = b(pFollow);
    l.play = i(pPlay); l.order = i(pOrder); l.rate = juce::jlimit(0, kNumRates - 1, i(pRate)); l.octaves = i(pOctaves); l.rhythm = i(pRhythm); l.strumDirection = i(pStrumDir);
    l.gate = raw[pGate]->load(); l.swing = raw[pSwing]->load(); l.strumMs = raw[pStrum]->load(); l.humanize = raw[pHumanize]->load(); l.dynamics = raw[pDynamics]->load();
    return l;
}

void WindscaleProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    NoteEvent out[Brain::kMaxOut + 128]; int made = 0;
    if (resetAsked.exchange(false)) { made = brain.panic(out); synth.allNotesOff(); }

    // The progression, when the window has changed it. A try-lock: if the window holds it, the old one plays one block more.
    if (versionPlayed != version.load()) { const juce::SpinLock::ScopedTryLockType lock(songLock); if (lock.isLocked()) { playingSong = shared; versionPlayed = version.load(); } }

    NoteEvent in[256]; int inCount = 0; others.clear();
    for (const auto e : midi) {
        const auto m = e.getMessage(); const int at = juce::jlimit(0, juce::jmax(0, total - 1), e.samplePosition);
        if (m.isNoteOn() && inCount < 256) { in[inCount++] = { at, (uint8_t) m.getNoteNumber(), (uint8_t) juce::jmax(1, (int) m.getVelocity()), true }; outChannel = m.getChannel(); }
        else if (m.isNoteOff() && inCount < 256) in[inCount++] = { at, (uint8_t) m.getNoteNumber(), 0, false };
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { made += brain.panic(out + made); synth.allNotesOff(); others.addEvent(m, at); }
        else if (!m.isNoteOnOrOff()) others.addEvent(m, at);              // wheels, pedals and the rest go straight through
    }
    Audition click[8]; int clickCount = 0;
    { int s1, n1, s2, n2; clickFifo.prepareToRead(juce::jmin(8, clickFifo.getNumReady()), s1, n1, s2, n2);
      for (int i = 0; i < n1; ++i) click[clickCount++] = clicks[s1 + i];
      for (int i = 0; i < n2; ++i) click[clickCount++] = clicks[s2 + i];
      clickFifo.finishedRead(n1 + n2); }

    Transport t;
    if (auto* head = getPlayHead())
        if (auto p = head->getPosition()) {
            if (auto bpm = p->getBpm(); bpm && *bpm > 0) { t.bpm = *bpm; lastBpm = *bpm; }
            if (auto ppq = p->getPpqPosition(); ppq && p->getIsPlaying()) { t.beat = *ppq; t.playing = true; }
        }
    if (total > 0) made += brain.process(in, inCount, click, clickCount, total, t, live(), playingSong, out + made);

    midi.clear(); midi.addEvents(others, 0, juce::jmax(1, total), 0);
    for (int i = 0; i < made; ++i)
        midi.addEvent(out[i].on ? juce::MidiMessage::noteOn(outChannel, out[i].note, (juce::uint8) out[i].velocity) : juce::MidiMessage::noteOff(outChannel, out[i].note), out[i].sample);

    if (isMidiEffect() || buffer.getNumChannels() < 2) { buffer.clear(); return; }
    // Notes land on their own sample, not at the start of the block.
    const float gain = raw[pSynth]->load() > 0.5f ? juce::Decibels::decibelsToGain(raw[pVolume]->load()) : 0.0f; const int soundIndex = (int) raw[pSound]->load();
    int done = 0; auto* left = buffer.getWritePointer(0); auto* right = buffer.getWritePointer(1);
    auto runTo = [&](int end) { if (end > done) { synth.process(left + done, right + done, end - done, soundIndex, gain); done = end; } };
    for (int i = 0; i < made; ++i) {
        runTo(juce::jlimit(0, total, out[i].sample));
        if (out[i].on) synth.noteOn(out[i].note, (float) out[i].velocity / 127.0f); else synth.noteOff(out[i].note);
    }
    runTo(total);
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, total);
}

void WindscaleProcessor::setValue(const juce::String& id, float plain) {
    if (auto* p = apvts.getParameter(id)) { const float v = p->convertTo0to1(plain); if (std::abs(v - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost(v); p->endChangeGesture(); } }
}

// ---------------------------------------------------------------------------------------------------------------------
// The progression

void WindscaleProcessor::publish() {
    { const juce::SpinLock::ScopedLockType lock(songLock); shared = current; }
    ++version;
}
void WindscaleProcessor::remember() { undoStack.push_back(moment()); if (undoStack.size() > 64) undoStack.erase(undoStack.begin()); redoStack.clear(); }
void WindscaleProcessor::restore(const Moment& m) { current = m.song; setValue("key", (float) m.key); setValue("scale", (float) m.scale); publish(); }
bool WindscaleProcessor::undo() { if (undoStack.empty()) return false; redoStack.push_back(moment()); const auto m = undoStack.back(); undoStack.pop_back(); restore(m); return true; }
bool WindscaleProcessor::redo() { if (redoStack.empty()) return false; undoStack.push_back(moment()); const auto m = redoStack.back(); redoStack.pop_back(); restore(m); return true; }

void WindscaleProcessor::setSong(const Sequence& s, bool undoable) {
    if (undoable) remember();
    current = s; current.count = juce::jlimit(0, kMaxSteps, current.count); publish();
}
bool WindscaleProcessor::addStep(const Step& s, int at) {
    if (current.count >= kMaxSteps) return false;
    auto next = current; at = at < 0 ? next.count : juce::jlimit(0, next.count, at);
    for (int i = next.count; i > at; --i) next.steps[i] = next.steps[i - 1];
    next.steps[at] = s; ++next.count; setSong(next); return true;
}
void WindscaleProcessor::setKeyAndScale(int k, int s) { remember(); setValue("key", (float) k); setValue("scale", (float) s); }

void WindscaleProcessor::loadLibrary(int index, bool append) {
    if (!juce::isPositiveAndBelow(index, kLibrarySize)) return;
    Sequence parsed; parsed.count = parseProgression(kLibrary[index].chords, key(), parsed.steps);
    if (parsed.count <= 0) return;
    remember();
    if (append) { auto next = current; for (int i = 0; i < parsed.count && next.count < kMaxSteps; ++i) next.steps[next.count++] = parsed.steps[i]; current = next; }
    else { current = parsed; setValue("scale", (float) kLibrary[index].scale); }
    publish();
}
void WindscaleProcessor::generate(int style, juce::uint32 seed, int bars, float colour, float spice) {
    const auto g = generateProgression(style, seed, bars, colour, spice);
    remember(); Sequence s; const int k = key();
    for (auto step : g.steps) { if (s.count >= kMaxSteps) break; step.chord.root = (int8_t) mod12(step.chord.root + k); s.steps[s.count++] = step; }
    current = s; setValue("scale", (float) g.scale); publish();
}
void WindscaleProcessor::applyPath(const Route& path, int toKey, int toScale) {
    remember(); auto next = current;
    for (auto& step : path.steps) if (next.count < kMaxSteps) next.steps[next.count++] = step;
    current = next; setValue("key", (float) toKey); setValue("scale", (float) toScale); publish();
}
void WindscaleProcessor::transposeSong(int semitones) {
    if (mod12(semitones) == 0) return;
    remember();
    for (int i = 0; i < current.count; ++i) { auto& c = current.steps[i].chord; c.root = (int8_t) mod12(c.root + semitones); if (c.bass >= 0) c.bass = (int8_t) mod12(c.bass + semitones); }
    setValue("key", (float) mod12(key() + semitones)); publish();
}

void WindscaleProcessor::audition(const Step& step, int index, bool on) {
    int s1, n1, s2, n2; clickFifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 + n2 < 1) return;
    clicks[n1 > 0 ? s1 : s2] = { step, index, on }; clickFifo.finishedWrite(1);
}

// ---------------------------------------------------------------------------------------------------------------------
// MIDI out as a file

juce::MidiFile WindscaleProcessor::midiFile(double bpm) const {
    if (bpm <= 0) bpm = lastBpm.load();
    const double rate = 48000; const int ticks = 960;
    const auto events = renderSequence(current, live(), bpm, rate);
    juce::MidiMessageSequence track; track.addEvent(juce::MidiMessage::textMetaEvent(3, "Windscale"), 0); track.addEvent(juce::MidiMessage::tempoMetaEvent(juce::roundToInt(60000000.0 / bpm)), 0);
    for (auto& e : events) {
        const double tick = std::round((double) e.sample / rate * bpm / 60.0 * ticks);
        track.addEvent(e.on ? juce::MidiMessage::noteOn(1, e.note, (juce::uint8) e.velocity) : juce::MidiMessage::noteOff(1, e.note), tick);
    }
    double total = 0; for (int i = 0; i < current.count; ++i) total += current.steps[i].beats;
    track.addEvent(juce::MidiMessage::endOfTrack(), total * ticks); track.updateMatchedPairs();
    juce::MidiFile file; file.setTicksPerQuarterNote(ticks); file.addTrack(track); return file;
}
juce::Result WindscaleProcessor::exportMidi(const juce::File& target) const {
    if (current.count == 0) return juce::Result::fail("There is no progression to export yet.");
    target.deleteFile(); juce::FileOutputStream out(target);
    if (!out.openedOk()) return juce::Result::fail("Could not write to " + target.getFullPathName() + ".");
    if (!midiFile().writeTo(out)) return juce::Result::fail("Could not write the MIDI file.");
    return juce::Result::ok();
}

// ---------------------------------------------------------------------------------------------------------------------
// Saving

juce::String WindscaleProcessor::stepsToText(const Sequence& s, int transposeDown) {
    juce::StringArray parts;
    for (int i = 0; i < s.count; ++i) {
        const auto& st = s.steps[i];
        parts.add(juce::String(mod12(st.chord.root - transposeDown)) + ":" + juce::String((int) st.chord.mask) + ":" + juce::String(st.chord.bass < 0 ? -1 : mod12(st.chord.bass - transposeDown)) + ":"
                  + juce::String(st.beats, 2) + ":" + juce::String((int) st.inversion) + ":" + juce::String((int) st.octave));
    }
    return parts.joinIntoString(" ");
}
// Refuses the whole text if any of it is wrong, and then changes nothing.
bool WindscaleProcessor::stepsFromText(const juce::String& text, Sequence& out) {
    Sequence s; const auto parts = juce::StringArray::fromTokens(text, " ", "");
    for (auto& part : parts) {
        if (part.isEmpty()) continue;
        const auto f = juce::StringArray::fromTokens(part, ":", "");
        if (f.size() != 6 || s.count >= kMaxSteps || !part.containsOnly("0123456789:-.")) return false;
        const int root = f[0].getIntValue(), mask = f[1].getIntValue(), bass = f[2].getIntValue(), inversion = f[4].getIntValue(), octave = f[5].getIntValue(); const float beats = f[3].getFloatValue();
        if (root < 0 || root > 11 || mask < 1 || mask > 4095 || !(mask & 1) || bass < -1 || bass > 11 || beats < 0.25f || beats > 64 || std::abs(inversion) > 4 || std::abs(octave) > 3) return false;
        auto& st = s.steps[s.count++]; st.chord.root = (int8_t) root; st.chord.mask = (uint16_t) mask; st.chord.bass = (int8_t) bass; st.beats = beats; st.inversion = (int8_t) inversion; st.octave = (int8_t) octave;
    }
    out = s; return true;
}

void WindscaleProcessor::getStateInformation(juce::MemoryBlock& out) {
    auto state = apvts.copyState();
    state.setProperty("version", kStateVersion, nullptr); state.setProperty("editorWidth", editorWidth.load(), nullptr);
    state.setProperty("steps", stepsToText(current), nullptr);
    state.removeChild(state.getChildWithName("view"), nullptr); state.appendChild(view.createCopy(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, out);
}

void WindscaleProcessor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;        // damaged or someone else's: change nothing
    auto state = juce::ValueTree::fromXml(*xml);
    Sequence loaded = current;
    if (state.hasProperty("steps") && !stepsFromText(state["steps"].toString(), loaded)) return;
    editorWidth = juce::jlimit(900, 1920, (int) state.getProperty("editorWidth", 1280));
    if (auto v = state.getChildWithName("view"); v.isValid()) { view = v.createCopy(); state.removeChild(v, nullptr); }
    apvts.replaceState(state);
    current = loaded; undoStack.clear(); redoStack.clear(); publish();
}

juce::File WindscaleProcessor::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
        .getChildFile("Application Support")
#endif
        .getChildFile("Fintonlabs").getChildFile("Windscale").getChildFile("Progressions");
}
juce::Result WindscaleProcessor::saveUser(const juce::String& name) const {
    const auto clean = juce::File::createLegalFileName(name.trim());
    if (clean.isEmpty()) return juce::Result::fail("Give the progression a name first.");
    if (current.count == 0) return juce::Result::fail("There is no progression to save yet.");
    const auto folder = userFolder();
    if (!folder.createDirectory()) return juce::Result::fail("Could not create " + folder.getFullPathName() + ".");
    // Kept relative to the key, so it loads into whatever key is set at the time.
    const auto text = "windscale-progression 1\nscale " + juce::String(scale()) + "\nsteps " + stepsToText(current, key()) + "\n";
    if (!folder.getChildFile(clean + ".windscale").replaceWithText(text)) return juce::Result::fail("Could not write " + clean + ".windscale.");
    return juce::Result::ok();
}
juce::Result WindscaleProcessor::loadUser(const juce::File& file, bool append) {
    if (!file.existsAsFile()) return juce::Result::fail(file.getFileName() + " is no longer there.");
    if (file.getSize() > 65536) return juce::Result::fail(file.getFileName() + " is too large to be a progression.");
    juce::StringArray lines; lines.addLines(file.loadFileAsString());
    if (lines.size() < 3 || !lines[0].startsWith("windscale-progression") || !lines[1].startsWith("scale ") || !lines[2].startsWith("steps "))
        return juce::Result::fail(file.getFileName() + " is not a Windscale progression.");
    Sequence loaded; const int sc = lines[1].fromFirstOccurrenceOf(" ", false, false).getIntValue();
    if (!stepsFromText(lines[2].fromFirstOccurrenceOf(" ", false, false), loaded) || loaded.count == 0 || !juce::isPositiveAndBelow(sc, kNumScales))
        return juce::Result::fail(file.getFileName() + " is damaged: its chords cannot be read.");
    const int k = key();
    for (int i = 0; i < loaded.count; ++i) { auto& c = loaded.steps[i].chord; c.root = (int8_t) mod12(c.root + k); if (c.bass >= 0) c.bass = (int8_t) mod12(c.bass + k); }
    remember();
    if (append) { for (int i = 0; i < loaded.count && current.count < kMaxSteps; ++i) current.steps[current.count++] = loaded.steps[i]; }
    else { current = loaded; setValue("scale", (float) sc); }
    publish(); return juce::Result::ok();
}

juce::AudioProcessorEditor* WindscaleProcessor::createEditor() { return new WindscaleEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WindscaleProcessor(); }
