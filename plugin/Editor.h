// MIT License - Copyright (c) fintonlabs.com
// The window. Laid out once at 1280 x 900 and scaled as a whole. See DESIGN.md for the look: colour means harmonic
// function and nothing else.
#pragma once
#include "Processor.h"

namespace ui {
juce::Colour functionColour(int function);
juce::Font font(float size, bool strong = false);
// The mark: a major triad drawn on the circle of twelve notes. tile puts it on the dark square of the app icon.
void drawMark(juce::Graphics&, juce::Rectangle<float> area, bool tile);
}

class WindscaleLook : public juce::LookAndFeel_V4 {
public:
    WindscaleLook();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    juce::Font getLabelFont(juce::Label&) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground(juce::Graphics&, int, int) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Typeface::Ptr regular, strong;
};

// Every chord the key offers: one column per degree of the scale, one row per colour, then the chords borrowed from
// the parallel key and the dominant that leads to each degree.
class ChordGrid : public juce::Component {
public:
    static constexpr int kRows = 8, kLabel = 92, kHead = 22, kRowHeight = 32;
    ChordGrid();
    void setKey(int key, int scale);
    void setSounding(const windscale::Chord* chord);
    windscale::Chord chordAt(int row, int column) const;
    int columns() const { return windscale::scaleDef(scale).count; }
    juce::Rectangle<int> cell(int row, int column) const;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { stop(); repaint(); }
    std::function<void(const windscale::Chord&, bool)> onAudition;
    std::function<void(const windscale::Chord&, int)> onAdd;       // 0 add to the end, 1 replace the selected chord, 2 put before it
    int focusRow = 0, focusColumn = 0;
private:
    bool at(juce::Point<int>, int& row, int& column) const;
    void start(int row, int column); void stop();
    int key = 0, scale = 0, hoverRow = -1, hoverColumn = -1; bool held = false, spaceDown = false; windscale::Chord sounding; bool hasSounding = false;
};

class ProgressionView : public juce::Component {
public:
    static constexpr int kPerRow = 8;
    ProgressionView();
    void setSong(const windscale::Sequence&, int key, int scale);
    void setPlaying(int step);
    void setSelected(int index);
    int selected() const { return chosen; }
    juce::Rectangle<int> slot(int index) const;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { if (held && onAudition) onAudition(chosen, false); held = false; repaint(); }
    std::function<void(int)> onSelect, onDelete;
    std::function<void(int, bool)> onAudition;
    bool padMode = false;
private:
    windscale::Sequence song; int key = 0, scale = 0, chosen = -1, playing = -1; bool held = false, spaceDown = false;
};

class KeyboardView : public juce::Component {
public:
    static constexpr int kLow = 36, kHigh = 96;
    KeyboardView() { setInterceptsMouseClicks(false, false); }
    void set(int key, int scale, juce::uint64 low, juce::uint64 high, int function, int pads);
    void paint(juce::Graphics&) override;
private:
    bool sounding(int note) const { return ((note < 64 ? low : high) >> (note & 63)) & 1u; }
    int key = 0, scale = 0, function = 0, pads = 0; juce::uint64 low = 0, high = 0;
};

// The twelve keys in fifths, major outside and minor inside. The key in use is filled; a click picks where to go.
class CircleView : public juce::Component {
public:
    CircleView();
    void set(int key, int scale, int toKey, bool toMinor);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    std::function<void(int key, bool minor)> onPick;
private:
    int key = 0, scale = 0, toKey = 7; bool toMinor = false;
};

// What is sounding, drawn: the chord as a shape on the circle of twelve notes (over the shape of the scale), its name
// and notes, and the pattern it is being played in with the step that is sounding.
class StageView : public juce::Component {
public:
    struct State {
        int key = 0, scale = 0, play = 0, order = 0, rate = 0, rhythm = 0, octaves = 1, tick = -1, notes = 3; juce::uint32 chord = 0; juce::uint64 low = 0, high = 0;
        bool operator== (const State& o) const { return key == o.key && scale == o.scale && play == o.play && order == o.order && rate == o.rate && rhythm == o.rhythm && octaves == o.octaves && tick == o.tick && notes == o.notes && chord == o.chord && low == o.low && high == o.high; }
    };
    StageView() { setInterceptsMouseClicks(false, false); setTitle("Now playing"); }
    void set(const State& s) { if (!(s == state)) { state = s; repaint(); } }
    void paint(juce::Graphics&) override;
private:
    State state;
};

// Dragged out of the window into the host, it becomes a MIDI clip of the progression.
class DragHandle : public juce::Component, public juce::SettableTooltipClient {
public:
    DragHandle();
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }
    std::function<juce::File()> makeFile;
private:
    bool dragging = false;
};

class Content : public juce::Component, private juce::Timer, private juce::ListBoxModel {
public:
    static constexpr int kWidth = 1280, kHeight = 900;
    explicit Content(WindscaleProcessor&);
    ~Content() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();                         // read everything from the processor now (the timer does this when something changed)
    void say(const juce::String&);          // one line of feedback beside the progression
    void pump() { timerCallback(); }        // what the timer does, at once: for tests and pictures

    juce::ComboBox keyBox, scaleBox, soundBox, categoryBox, styleBox, barsBox, inputBox, colourBox, outsideBox, voicingBox, playBox, orderBox, rateBox, rhythmBox, strumBox, beatsBox, inversionBox, octaveBox;
    juce::TextButton detect { "Detect" }, undo { "Undo" }, redo { "Redo" }, info { "i" }, load { "Load" }, append { "Add to end" }, saveMine { "Save mine" }, generateButton { "Generate" },
        play { "Play" }, moveLeft { "<" }, moveRight { ">" }, duplicate { "Duplicate" }, remove { "Delete" }, clear { "Clear" }, substitute { "Substitute" }, exportMidi { "Export MIDI" }, transposeAll { "Move chords here" };
    juce::ToggleButton synthOn { "Sound" }, lead { "Voice leading" }, bass { "Bass note" }, latch { "Latch" }, follow { "Follow host" };
    juce::Slider volume, colourAmount, spiceAmount, inversion, octave, octaves, gate, swing, strum, humanize, dynamics;
    juce::ListBox list;
    juce::TextButton paths[6];
    ChordGrid grid; ProgressionView progression; KeyboardView keyboard; CircleView circle; DragHandle drag; StageView stage;

private:
    struct Row { juce::String name, detail; int kind = 0, index = 0; juce::File file; };      // kind 0 library, 1 generated idea, 2 the user's own
    void timerCallback() override;
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { loadRow(false); }
    void returnKeyPressed(int) override { loadRow(false); }
    void fillRows();
    void loadRow(bool append);
    void showAbout(); void showDetect(); void showSubstitutes(); void askName(); void chooseExport();
    void editSelected(std::function<void(windscale::Sequence&, int&)>);
    void rebuildPaths();
    windscale::Step stepFor(const windscale::Chord&) const;

    WindscaleProcessor& proc; WindscaleLook look;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> boxLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
    struct Caption { juce::String text; juce::Rectangle<int> area; bool title; };
    std::vector<Caption> captions;
    std::vector<Row> rows; std::vector<windscale::Route> routes;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message; juce::uint32 messageUntil = 0;
    int seenVersion = -1, seenKey = -1, seenScale = -1, seenStep = -2, seenPlay = -1, seenInput = -1, toKey = 7; bool toMinor = false, listening = false, seenPlaying = false, still = false;
    juce::uint32 seenChord = 0xFFFFFFFF; juce::uint64 seenLow = 1, seenHigh = 1; juce::uint32 heardBase[12] {}; juce::uint32 seed = 1;
};

class WindscaleEditor : public juce::AudioProcessorEditor {
public:
    explicit WindscaleEditor(WindscaleProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    Content content;
private:
    WindscaleProcessor& proc;
    juce::TooltipWindow tips { this, 600 };
};
