// MIT License - Copyright (c) fintonlabs.com
// Drives the real processor and window without a DAW.  <program> --snapshots <folder>  also writes pictures of the window.
#include "Editor.h"
#include <cstdio>
using namespace windscale;
static int checks = 0, failures = 0;
static void check(bool ok, const juce::String& what) { ++checks; if (!ok) ++failures; std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.toRawUTF8()); }

struct Head : juce::AudioPlayHead {
    double beat = 0, bpm = 120; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm(bpm); p.setPpqPosition(beat); p.setIsPlaying(playing); return p; }
};
struct Host {
    WindscaleProcessor& p; Head head; juce::AudioBuffer<float> audio { 2, 512 }; std::vector<juce::MidiMessage> out; std::vector<int> times; std::vector<float> sound; int held[128] = {}; int errors = 0; long long done = 0;
    explicit Host(WindscaleProcessor& proc) : p(proc) { p.setPlayHead(&head); p.setRateAndBufferSizeDetails(48000, 512); p.prepareToPlay(48000, 512); }
    ~Host() { p.setPlayHead(nullptr); }
    void run(int blocks, std::initializer_list<juce::MidiMessage> first = {}) {
        for (int i = 0; i < blocks; ++i) {
            juce::MidiBuffer m; if (i == 0) { int at = 0; for (auto& e : first) m.addEvent(e, at++); }
            audio.clear(); p.processBlock(audio, m);
            for (const auto e : m) { const auto msg = e.getMessage(); out.push_back(msg); times.push_back((int) (done + e.samplePosition));
                if (msg.isNoteOn()) { if (held[msg.getNoteNumber()]++) ++errors; } else if (msg.isNoteOff() && --held[msg.getNoteNumber()] < 0) { ++errors; held[msg.getNoteNumber()] = 0; } }
            sound.insert(sound.end(), audio.getReadPointer(0), audio.getReadPointer(0) + 512); done += 512;
            if (head.playing) head.beat += 512 * head.bpm / 60.0 / 48000.0;
        }
    }
    juce::String sounding() const { juce::String s; for (int n = 0; n < 128; ++n) if (held[n]) s << n << " "; return s.trim(); }
    int count() const { int n = 0; for (int v : held) n += v; return n; }
    float peak() const { float v = 0; for (float x : sound) v = std::isfinite(x) ? juce::jmax(v, std::abs(x)) : 99; return v; }
};
static juce::MidiMessage on(int note, float v = 0.8f) { return juce::MidiMessage::noteOn(1, note, v); }
static juce::MidiMessage off(int note) { return juce::MidiMessage::noteOff(1, note); }
static void click(juce::Component& c, juce::Point<int> at, int clicks = 1) {
    const auto now = juce::Time::getCurrentTime(); const auto src = juce::Desktop::getInstance().getMainMouseSource();
    const juce::MouseEvent e(src, at.toFloat(), juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &c, &c, now, at.toFloat(), now, clicks, false);
    c.mouseDown(e); c.mouseUp(e); if (clicks == 2) c.mouseDoubleClick(e);
}
static void picture(juce::AudioProcessorEditor& e, const juce::File& dir, const juce::String& name) {
    const auto f = dir.getChildFile(name + ".png"); f.deleteFile(); juce::FileOutputStream out(f);
    juce::PNGImageFormat().writeImageToStream(e.createComponentSnapshot(e.getLocalBounds(), true, 1.0f), out);
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String(argv[1]) == "--icon") {      // the app icon, drawn by the same code as the mark in the window
        juce::Image image(juce::Image::ARGB, 1024, 1024, true); { juce::Graphics g(image); ui::drawMark(g, { 0, 0, 1024, 1024 }, true); }
        const auto f = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]); f.deleteFile(); juce::FileOutputStream out(f); return juce::PNGImageFormat().writeImageToStream(image, out) ? 0 : 1;
    }
    if (argc > 2 && juce::String(argv[1]) == "--snapshots") {
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]); dir.createDirectory();
        auto shot = [&](const juce::String& name, int width, std::function<void(WindscaleProcessor&, Host&)> prepare) {
            WindscaleProcessor p; Host h(p); p.editorWidth = width; prepare(p, h);
            std::unique_ptr<WindscaleEditor> e(static_cast<WindscaleEditor*>(p.createEditor())); e->content.refresh(); e->content.pump(); picture(*e, dir, name);
        };
        shot("1-default", 1280, [](WindscaleProcessor&, Host&) {});
        shot("2-sounding", 1280, [](WindscaleProcessor& p, Host& h) { p.setValue("colour", kSeventh); h.run(2, { on(55) }); });
        shot("3-minor-full-pads", 1280, [](WindscaleProcessor& p, Host& h) { p.setKeyAndScale(8, kHarmonicMinor); p.generate(3, 5, 16, 0.9f, 0.9f); p.setValue("input", kPads); p.setValue("play", kArp); h.run(2, { on(kPadBase + 2) }); });
        shot("4-empty", 1280, [](WindscaleProcessor& p, Host&) { Sequence none; p.setSong(none); p.setKeyAndScale(6, kDorian); });
        shot("5-smallest", 900, [](WindscaleProcessor& p, Host& h) { p.setValue("play", kRhythm); p.setValue("rhythm", 27); p.setValue("rate", 3); h.head.playing = true; h.run(30, { on(48) }); });
        shot("6-largest", 1920, [](WindscaleProcessor& p, Host&) { p.setKeyAndScale(3, kMinor); p.loadLibrary(40, false); });
        shot("7-eight-note-scale", 1280, [](WindscaleProcessor& p, Host&) { p.setKeyAndScale(1, 19); });
        // The picture on the audio site: the progression its demo plays, mid-bar.
        shot("8-site", 1600, [](WindscaleProcessor& p, Host& h) { p.setKeyAndScale(9, kMinor); Sequence s; s.count = parseProgression("i9 bVImaj7 bIIImaj7 bVII i9 bVImaj7 iv9 V7", 9, s.steps); p.setSong(s);
            p.setValue("play", kRhythm); p.setValue("rhythm", 26); p.setValue("rate", 3); p.setValue("bass", 1); p.setValue("follow", 1); h.head.playing = true; h.run(290); });
        return 0;
    }

    { WindscaleProcessor p; Host h(p); h.run(4, { on(48) });
      check(h.sounding() == "48 52 55" && h.peak() > 0.01f && h.peak() < 1, "a key plays its scale chord as MIDI (" + h.sounding() + ") and through the built-in sound");
      h.run(2, { off(48) }); check(h.count() == 0, "letting go sends the note-offs");
      h.out.clear(); h.run(1, { juce::MidiMessage::controllerEvent(1, 64, 127), juce::MidiMessage::pitchWheel(1, 9000) });
      check(h.out.size() == 2 && h.out[0].isController() && h.out[1].isPitchWheel(), "pedals and wheels pass straight through");
      bool sane = true; for (int s = 0; s < kNumSounds; ++s) { WindscaleProcessor q; Host hq(q); q.setValue("sound", (float) s); hq.run(40, { on(48), on(60) }); sane = sane && hq.peak() > 0.01f && hq.peak() < 1; }
      check(sane, "every built-in sound can be heard and stays below clipping");
      WindscaleProcessor quiet; Host hq(quiet); quiet.setValue("synth", 0); hq.run(20, { on(48) }); check(hq.peak() < 1e-4f && hq.count() == 3, "with the sound switched off it is silent and still sends MIDI"); }

    { WindscaleProcessor p; Host h(p); p.setValue("follow", 1); p.setValue("lead", 0); h.head.playing = true; h.run(376);      // a little over eight beats
      juce::String starts; int last = -1; for (size_t i = 0; i < h.out.size(); ++i) if (h.out[i].isNoteOn() && h.times[i] != last) { starts << h.times[i] << " "; last = h.times[i]; }
      check(starts == "0 96000 192000 " && h.errors == 0, "following the host, the chords change on their beats: " + starts);
      h.head.bpm = 174; h.run(200); h.head.beat = 2; h.run(50); h.head.playing = false; h.run(2);
      check(h.count() == 0 && h.errors == 0, "a tempo change, a jump and a stop leave no note sounding");
      p.setPlaying(true); h.run(100); const bool ran = h.count() > 0; p.setPlaying(false); h.run(2); check(ran && h.count() == 0, "Play runs the progression without the host, and Stop ends it");
      p.reset(); h.run(1, { on(60) }); p.reset(); h.run(1); check(h.count() == 0 && h.errors == 0, "a reset from the host silences everything"); }

    { WindscaleProcessor p; p.setKeyAndScale(9, kDorian); p.setValue("colour", kNinth); p.setValue("play", kArp); p.setValue("gate", 0.37f); p.loadLibrary(30, false); p.view.setProperty("category", 4, nullptr);
      auto song = p.song(); song.steps[1].inversion = 2; song.steps[1].beats = 6; song.steps[0].chord.bass = 4; p.setSong(song);
      juce::MemoryBlock saved; p.getStateInformation(saved);
      WindscaleProcessor q; q.setStateInformation(saved.getData(), (int) saved.getSize());
      bool same = q.song().count == p.song().count; for (int i = 0; i < p.song().count && same; ++i) same = q.song().steps[i].chord == p.song().steps[i].chord && std::abs(q.song().steps[i].beats - p.song().steps[i].beats) < 1e-4f && q.song().steps[i].inversion == p.song().steps[i].inversion;
      check(same && q.key() == 9 && q.scale() == p.scale() && std::abs(q.value("gate") - 0.37f) < 1e-4f && (int) q.view.getProperty("category") == 4, "a saved session restores the key, the settings and the progression");
      Host a(p), b(q); a.head.playing = b.head.playing = true; p.setValue("follow", 1); q.setValue("follow", 1); a.run(400, { on(50) }); b.run(400, { on(50) });
      bool equal = a.out.size() == b.out.size() && a.sound == b.sound; for (size_t i = 0; i < a.out.size() && equal; ++i) equal = a.times[i] == b.times[i] && a.out[i].getNoteNumber() == b.out[i].getNoteNumber();
      check(equal && a.out.size() > 20, "and plays exactly the same (" + juce::String((int) a.out.size()) + " events)");
      const int before = q.song().count; const char junk[] = "not a session"; q.setStateInformation(junk, sizeof junk);
      auto bad = q.apvts.copyState(); bad.setProperty("steps", "0:145:-1:4:0:0 99:3:zz", nullptr); bad.setProperty("key", 3, nullptr); juce::MemoryBlock badBlock; if (auto xml = bad.createXml()) juce::AudioProcessor::copyXmlToBinary(*xml, badBlock);
      q.setStateInformation(badBlock.getData(), (int) badBlock.getSize());
      check(q.song().count == before && q.key() == 9, "damaged state is refused and changes nothing");
      q.setCurrentProgram(0); check(q.song().count == before && std::abs(q.value("gate") - 0.37f) < 1e-4f, "a host repeating the current program changes nothing"); }

    { WindscaleProcessor p; const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("windscale-test");
      temp.deleteRecursively(); temp.createDirectory(); const auto mid = temp.getChildFile("out.mid");
      check(p.exportMidi(mid).wasOk(), "the progression exports as MIDI");
      juce::FileInputStream in(mid); juce::MidiFile file; int notes = 0; const bool read = file.readFrom(in);
      if (read && file.getNumTracks() > 0) for (auto* e : *file.getTrack(0)) notes += e->message.isNoteOn();
      check(read && notes == 12 && file.getLastTimestamp() >= 15 * 960, "and reads back: four triads over sixteen beats");
      Sequence none; p.setSong(none); check(p.exportMidi(mid).failed(), "an empty progression says why it cannot be exported");
      const auto mine = temp.getChildFile("mine.windscale"); mine.replaceWithText("windscale-progression 1\nscale 1\nsteps 0:137:-1:4.00:0:0 8:145:-1:4.00:0:0\n");
      p.setValue("key", 2); check(p.loadUser(mine, false).wasOk() && p.song().count == 2 && p.song().steps[0].chord == makeChord(2, "m") && p.scale() == kMinor, "a saved progression loads into the key that is set");
      mine.replaceWithText("something else entirely"); const auto refused = p.loadUser(mine, false);
      check(refused.failed() && refused.getErrorMessage().contains("not a Windscale progression") && p.song().count == 2, "a file that is not one is refused, with the reason: " + refused.getErrorMessage());
      temp.deleteRecursively(); }

    { WindscaleProcessor p; Host h(p); std::unique_ptr<WindscaleEditor> e(static_cast<WindscaleEditor*>(p.createEditor())); auto& c = e->content;
      click(c.grid, c.grid.cell(1, 4).getCentre(), 2); check(p.song().count == 5 && p.song().steps[4].chord == makeChord(7, "7"), "double-clicking a chord adds it to the progression");
      c.undo.onClick(); check(p.song().count == 4, "Undo takes it away again"); c.redo.onClick(); check(p.song().count == 5, "and Redo brings it back");
      click(c.progression, c.progression.slot(1).getCentre()); h.run(2); check(c.progression.selected() == 1 && c.remove.isEnabled(), "clicking a chord in the progression selects it");
      c.beatsBox.setSelectedId(2, juce::sendNotificationSync); c.inversionBox.setSelectedId(4, juce::sendNotificationSync);
      check(std::abs(p.song().steps[1].beats - 2) < 1e-4f && p.song().steps[1].inversion == 1, "its length and inversion can be set");
      c.moveRight.onClick(); check(c.progression.selected() == 2 && std::abs(p.song().steps[2].beats - 2) < 1e-4f, "it moves later with the arrow");
      c.duplicate.onClick(); check(p.song().count == 6, "Duplicate repeats it"); c.remove.onClick(); c.remove.onClick(); check(p.song().count == 4, "Delete removes it");
      c.keyBox.setSelectedId(8, juce::sendNotificationSync); c.scaleBox.setSelectedId(2, juce::sendNotificationSync); c.refresh();
      check(p.key() == 7 && c.grid.chordAt(0, 0) == makeChord(7, "m"), "choosing a key and scale changes the chords on offer");
      c.categoryBox.setSelectedId(4, juce::sendNotificationSync); c.list.selectRow(1); c.load.onClick();
      check(p.song().count == 3 && p.song().steps[0].chord.root == 9 && p.scale() == kHarmonicMinor, "loading from the library brings the progression into the key and sets its scale");
      c.append.onClick(); check(p.song().count == 6, "Add to end appends");
      c.generateButton.onClick(); const auto first = p.song(); c.generateButton.onClick();
      bool differs = first.count != p.song().count; for (int i = 0; i < first.count && !differs; ++i) differs = first.steps[i].chord != p.song().steps[i].chord;
      check(p.song().count >= 2 && differs, "Generate writes a new progression each time");
      const int before = p.song().count; c.circle.onPick(2, false); for (auto& route : c.paths) if (route.getTitle() == "Dominant") route.onClick();
      check(p.key() == 2 && p.scale() == kMajor && p.song().count == juce::jmin(kMaxSteps, before + 2) && p.song().steps[p.song().count - 1].chord == makeChord(2, ""), "a modulation route adds its chords and moves to the new key");
      c.circle.onPick(4, false); const int root = p.song().steps[0].chord.root; c.transposeAll.onClick(); check(p.key() == 4 && p.song().steps[0].chord.root == mod12(root + 2), "Move progression here transposes it");
      c.gate.setValue(1.5, juce::sendNotificationSync); c.latch.setToggleState(true, juce::sendNotificationSync); check(std::abs(p.value("gate") - 1.5f) < 1e-3f && p.value("latch") > 0.5f, "sliders and switches move their parameters");
      c.latch.setToggleState(false, juce::sendNotificationSync);
      click(c.grid, c.grid.cell(0, 0).getCentre()); h.run(2); check(h.count() == 0, "a clicked chord stops when the mouse is let go");
      c.clear.onClick(); check(p.song().count == 0 && !c.play.isEnabled(), "Clear empties the progression");
      for (int i = 0; i < 20; ++i) c.grid.onAdd(makeChord(i, ""), 0); check(p.song().count == kMaxSteps, "the progression stops at sixteen chords");
      check(c.rhythmBox.getNumItems() == kNumRhythms && c.orderBox.getNumItems() == kNumOrders && kNumRhythms == 32 && kNumOrders == 10, "the window offers every rhythm and arpeggio order");
      bool named = true; juce::String missing; for (auto* k : c.getChildren()) if (k->isVisible() && k->isEnabled() && (k->getTitle().isEmpty() || !k->getWantsKeyboardFocus()) && k != &c.keyboard && k != &c.stage) { named = false; missing << k->getName() << "/" << k->getTitle() << " "; }
      check(named, "every control has a name and can be reached by keyboard " + missing);
      bool inside = true; for (auto* k : c.getChildren()) inside = inside && c.getLocalBounds().contains(k->getBounds()); check(inside, "every control is inside the window");
      e->setSize(900, 900 * Content::kHeight / Content::kWidth); e.reset(); e.reset(static_cast<WindscaleEditor*>(p.createEditor())); check(e->getWidth() == 900, "the window opens at the size it was left"); }
    std::printf("%d checks, %d failed\n", checks, failures); return failures != 0;
}
