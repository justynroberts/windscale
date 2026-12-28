// MIT License - Copyright (c) fintonlabs.com
#include "Editor.h"
#include "WindscaleAssets.h"
using namespace juce;
using namespace windscale;

#if JUCE_MAC
bool systemReducesMotion();      // ReduceMotion.mm
#else
static bool systemReducesMotion() { return false; }
#endif

namespace {
const Colour kGround { 0xff18181b }, kPanel { 0xff1c1c1f }, kRaised { 0xff27272a }, kLine { 0xff3a3a40 }, kText { 0xfffafafa }, kSoft { 0xffa1a1aa }, kDim { 0xff7c7c86 }, kInk { 0xff101012 };
const Colour kFunction[3] = { Colour(0xff14b8a6), Colour(0xffa855f7), Colour(0xffec4899) };      // tonic, subdominant, dominant
const char* kFunctionNames[3] = { "tonic", "subdominant", "dominant" };
const char* kRowNames[ChordGrid::kRows] = { "Triads", "Sevenths", "Ninths", "Sus", "Add 9", "Sixths", "Borrowed", "Leads to" };
const float kBeatChoices[] = { 1, 2, 3, 4, 6, 8, 12, 16 };
constexpr int kIdeasPerStyle = 24;
struct Faces {      // one copy for every window that is open, released with the last of them
    Typeface::Ptr regular = Typeface::createSystemTypefaceFor(WindscaleAssets::HankenGroteskRegular_ttf, WindscaleAssets::HankenGroteskRegular_ttfSize);
    Typeface::Ptr strong = Typeface::createSystemTypefaceFor(WindscaleAssets::HankenGroteskSemiBold_ttf, WindscaleAssets::HankenGroteskSemiBold_ttfSize);
};
int textWidth(const Font& f, const String& text) { return GlyphArrangement::getStringWidthInt(f, text); }

String keyTitle(int key, int scale) { return String(noteName(key, useFlats(key, scale))) + " " + String(kScales[scale].name).toLowerCase(); }
String padName(int note) { return String(kSharpNames[note % 12]) + String(note / 12 - 2); }        // C3 is 60, as Ableton counts
void focusRing(Graphics& g, const Component& c, Rectangle<float> r) { if (c.hasKeyboardFocus(false)) { g.setColour(kText); g.drawRoundedRectangle(r, 4.0f, 1.0f); } }
}

Colour ui::functionColour(int function) { return kFunction[jlimit(0, 2, function)]; }
Font ui::font(float size, bool strong) { const SharedResourcePointer<Faces> faces; return Font(FontOptions(strong ? faces->strong : faces->regular).withHeight(size)); }
using ui::font;

void ui::drawMark(Graphics& g, Rectangle<float> area, bool tile) {
    const float full = jmin(area.getWidth(), area.getHeight()); auto box = area.withSizeKeepingCentre(full, full);
    if (tile) { box = box.reduced(full * 0.1f); g.setColour(kGround); g.fillRoundedRectangle(box, box.getWidth() * 0.225f); g.setColour(kLine); g.drawRoundedRectangle(box.reduced(full * 0.004f), box.getWidth() * 0.225f, full * 0.008f); box = box.reduced(box.getWidth() * 0.14f); }
    const float size = box.getWidth(), radius = size * 0.4f; const auto centre = box.getCentre();
    auto at = [&](int pc) { const float a = (float) pc * MathConstants<float>::twoPi / 12.0f; return Point<float>(centre.x + radius * std::sin(a), centre.y - radius * std::cos(a)); };
    Path triad; triad.startNewSubPath(at(0)); triad.lineTo(at(4)); triad.lineTo(at(7)); triad.closeSubPath();
    g.setColour(kText); g.strokePath(triad, PathStrokeType(size * 0.055f, PathStrokeType::curved, PathStrokeType::rounded));
    for (int pc = 0; pc < 12; ++pc) {
        const bool tone = pc == 0 || pc == 4 || pc == 7; const float r = size * (tone ? 0.095f : 0.035f);
        g.setColour(pc == 0 ? kFunction[0] : pc == 4 ? kFunction[1] : pc == 7 ? kFunction[2] : kDim); g.fillEllipse(Rectangle<float>(r * 2, r * 2).withCentre(at(pc)));
    }
}

// ---------------------------------------------------------------------------------------------------------------------

WindscaleLook::WindscaleLook() {
    const SharedResourcePointer<Faces> faces; regular = faces->regular; strong = faces->strong;
    setColour(PopupMenu::backgroundColourId, kRaised); setColour(PopupMenu::textColourId, kText); setColour(PopupMenu::headerTextColourId, kSoft);
    setColour(PopupMenu::highlightedBackgroundColourId, kLine); setColour(PopupMenu::highlightedTextColourId, kText);
    setColour(ComboBox::backgroundColourId, kRaised); setColour(ComboBox::textColourId, kText); setColour(ComboBox::outlineColourId, kLine);
    setColour(ComboBox::focusedOutlineColourId, kText); setColour(ComboBox::arrowColourId, kSoft);
    setColour(TextButton::buttonColourId, kRaised); setColour(TextButton::buttonOnColourId, kText); setColour(TextButton::textColourOffId, kText); setColour(TextButton::textColourOnId, kInk);
    setColour(ToggleButton::textColourId, kText);
    setColour(Slider::textBoxTextColourId, kSoft); setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack); setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour(Label::textColourId, kText); setColour(TextEditor::backgroundColourId, kGround); setColour(TextEditor::textColourId, kText); setColour(TextEditor::outlineColourId, kLine);
    setColour(TextEditor::focusedOutlineColourId, kText); setColour(TextEditor::highlightColourId, kLine); setColour(CaretComponent::caretColourId, kText);
    setColour(ListBox::backgroundColourId, kGround); setColour(ListBox::outlineColourId, kLine);
    setColour(ScrollBar::thumbColourId, kLine);
    setColour(TooltipWindow::backgroundColourId, kRaised); setColour(TooltipWindow::textColourId, kText); setColour(TooltipWindow::outlineColourId, kLine);
    setColour(AlertWindow::backgroundColourId, kPanel); setColour(AlertWindow::textColourId, kText); setColour(AlertWindow::outlineColourId, kLine);
    setColour(ResizableWindow::backgroundColourId, kGround);
}
Typeface::Ptr WindscaleLook::getTypefaceForFont(const Font& f) { return f.isBold() ? strong : regular; }
Font WindscaleLook::getComboBoxFont(ComboBox&) { return font(13); }
Font WindscaleLook::getPopupMenuFont() { return font(13.5f); }
Font WindscaleLook::getTextButtonFont(TextButton&, int) { return font(13); }
Font WindscaleLook::getLabelFont(Label&) { return font(12.5f); }

void WindscaleLook::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box) {
    const auto r = Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f); const float alpha = box.isEnabled() ? 1.0f : 0.4f;
    g.setColour(kRaised.withMultipliedAlpha(alpha)); g.fillRoundedRectangle(r, 4.0f);
    g.setColour((box.hasKeyboardFocus(true) ? kText : kLine).withMultipliedAlpha(alpha)); g.drawRoundedRectangle(r, 4.0f, 1.0f);
    Path arrow; const float x = (float) w - 14.0f, y = (float) h * 0.5f - 2.0f; arrow.startNewSubPath(x, y); arrow.lineTo(x + 4, y + 4); arrow.lineTo(x + 8, y);
    g.setColour(kSoft.withMultipliedAlpha(alpha)); g.strokePath(arrow, PathStrokeType(1.4f));
}
void WindscaleLook::positionComboBoxText(ComboBox& box, Label& label) { label.setBounds(6, 0, box.getWidth() - 24, box.getHeight()); label.setFont(getComboBoxFont(box)); label.setAlpha(box.isEnabled() ? 1.0f : 0.4f); }
void WindscaleLook::drawPopupMenuBackground(Graphics& g, int w, int h) { g.fillAll(kRaised); g.setColour(kLine); g.drawRect(0, 0, w, h, 1); }

void WindscaleLook::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) {
    const auto r = b.getLocalBounds().toFloat().reduced(0.5f); const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    const bool on = b.getToggleState();
    g.setColour((on ? kText : down ? kLine : over ? kRaised.brighter(0.08f) : kRaised).withMultipliedAlpha(alpha)); g.fillRoundedRectangle(r, 4.0f);
    g.setColour((b.hasKeyboardFocus(false) ? kText : kLine).withMultipliedAlpha(alpha)); g.drawRoundedRectangle(r, 4.0f, 1.0f);
}
void WindscaleLook::drawButtonText(Graphics& g, TextButton& b, bool, bool) {
    g.setFont(getTextButtonFont(b, b.getHeight())); g.setColour((b.getToggleState() ? kInk : kText).withMultipliedAlpha(b.isEnabled() ? 1.0f : 0.4f));
    const bool left = (bool) b.getProperties()["left"];
    g.drawText(b.getButtonText(), b.getLocalBounds().reduced(left ? 8 : 2, 0), left ? Justification::centredLeft : Justification::centred, true);
}
void WindscaleLook::drawToggleButton(Graphics& g, ToggleButton& b, bool over, bool) {
    const float alpha = b.isEnabled() ? 1.0f : 0.4f; const auto box = Rectangle<float>(1.0f, ((float) b.getHeight() - 14.0f) * 0.5f, 14.0f, 14.0f);
    g.setColour((b.getToggleState() ? kText : over ? kRaised.brighter(0.08f) : kRaised).withMultipliedAlpha(alpha)); g.fillRoundedRectangle(box, 3.0f);
    g.setColour((b.getToggleState() || b.hasKeyboardFocus(false) ? kText : kLine).withMultipliedAlpha(alpha)); g.drawRoundedRectangle(box, 3.0f, 1.0f);
    if (b.getToggleState()) { Path tick; tick.startNewSubPath(box.getX() + 3.5f, box.getCentreY()); tick.lineTo(box.getX() + 6.0f, box.getBottom() - 4.0f); tick.lineTo(box.getRight() - 3.5f, box.getY() + 4.0f); g.setColour(kInk); g.strokePath(tick, PathStrokeType(1.6f)); }
    g.setColour(kText.withMultipliedAlpha(alpha)); g.setFont(font(13)); g.drawText(b.getButtonText(), 22, 0, b.getWidth() - 22, b.getHeight(), Justification::centredLeft, true);
    if (b.hasKeyboardFocus(false)) { g.setColour(kSoft); g.fillRect(22, b.getHeight() - 3, jmin(b.getWidth() - 24, textWidth(font(13), b.getButtonText())), 1); }
}
void WindscaleLook::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s) {
    const float cy = (float) y + (float) h * 0.5f, left = (float) x, alpha = s.isEnabled() ? 1.0f : 0.4f;
    g.setColour(kLine.withMultipliedAlpha(alpha)); g.fillRoundedRectangle(left, cy - 1.5f, (float) w, 3.0f, 1.5f);
    g.setColour(kSoft.withMultipliedAlpha(alpha)); g.fillRoundedRectangle(left, cy - 1.5f, jmax(0.0f, pos - left), 3.0f, 1.5f);
    g.setColour(kText.withMultipliedAlpha(alpha)); g.fillEllipse(pos - 6, cy - 6, 12, 12);
    if (s.hasKeyboardFocus(true)) { g.setColour(kText); g.drawEllipse(pos - 9, cy - 9, 18, 18, 1.0f); }
}

// ---------------------------------------------------------------------------------------------------------------------
// The chord grid

ChordGrid::ChordGrid() { setWantsKeyboardFocus(true); setTitle("Chords of the scale"); setDescription("Arrow keys move, space plays, return adds the chord to the progression."); }
void ChordGrid::setKey(int k, int s) { if (k != key || s != scale) { key = k; scale = s; focusColumn = jmin(focusColumn, columns() - 1); repaint(); } }
void ChordGrid::setSounding(const Chord* c) { const bool had = hasSounding; const Chord was = sounding; hasSounding = c != nullptr; if (c) { sounding = *c; sounding.bass = -1; } if (had != hasSounding || was != sounding) repaint(); }
Chord ChordGrid::chordAt(int row, int column) const {
    static const int colours[6] = { kTriad, kSeventh, kNinth, kSus4, kAdd9, kSixth };
    if (row < 6) return diatonicChord(key, scale, column, colours[row]);
    if (row == 6) return borrowedChord(key, scale, column % 7, false);
    return secondaryDominant(key, scale, column);
}
Rectangle<int> ChordGrid::cell(int row, int column) const {
    const float w = (float) (getWidth() - kLabel) / (float) columns();
    return Rectangle<float>((float) kLabel + w * (float) column, (float) (kHead + row * kRowHeight), w, (float) kRowHeight).reduced(2.0f).toNearestInt();
}
bool ChordGrid::at(Point<int> p, int& row, int& column) const {
    for (row = 0; row < kRows; ++row) for (column = 0; column < columns(); ++column) if (cell(row, column).contains(p)) return true;
    return false;
}
void ChordGrid::paint(Graphics& g) {
    for (int c = 0; c < columns(); ++c) {
        const Chord triad = diatonicChord(key, scale, c, kTriad); const auto r = cell(0, c);
        g.setColour(kFunction[functionOf(triad, key)]); g.setFont(font(12.5f, true));
        g.drawText(romanName(triad, key), r.getX(), 0, r.getWidth(), kHead - 2, Justification::centred);
    }
    for (int row = 0; row < kRows; ++row) {
        g.setColour(row >= 6 ? kDim : kSoft); g.setFont(font(12.5f));
        g.drawText(kRowNames[row], 0, kHead + row * kRowHeight, kLabel - 8, kRowHeight, Justification::centredLeft);
        for (int c = 0; c < columns(); ++c) {
            const Chord chord = chordAt(row, c); const auto r = cell(row, c).toFloat(); const Colour colour = kFunction[functionOf(chord, key)];
            const bool on = hasSounding && chord == sounding, inside = isDiatonic(chord, key, scale);
            g.setColour(on ? colour : row == hoverRow && c == hoverColumn ? kRaised.brighter(0.1f) : kRaised); g.fillRoundedRectangle(r, 4.0f);
            if (!on) { g.setColour(colour.withAlpha(inside ? 1.0f : 0.55f)); g.fillRoundedRectangle(r.getX(), r.getY() + 5, 3.0f, r.getHeight() - 10, 1.5f); }
            g.setColour(on ? kInk : inside ? kText : kSoft); g.setFont(font(13.5f, true));
            g.drawText(spellChord(chord, key, scale), r.reduced(8, 0).withTrimmedLeft(2), Justification::centredLeft, true);
            if (row == focusRow && c == focusColumn) focusRing(g, *this, r.reduced(0.5f));
        }
    }
}
void ChordGrid::start(int row, int column) { focusRow = row; focusColumn = column; held = true; if (onAudition) onAudition(chordAt(row, column), true); repaint(); }
void ChordGrid::stop() { if (held && onAudition) onAudition(chordAt(focusRow, focusColumn), false); held = false; }
void ChordGrid::mouseDown(const MouseEvent& e) {
    int row, column; if (!at(e.getPosition(), row, column)) return;
    if (e.mods.isPopupMenu()) {
        focusRow = row; focusColumn = column; repaint(); const Chord chord = chordAt(row, column);
        PopupMenu m; m.setLookAndFeel(&getLookAndFeel());
        m.addItem("Add to the end", [this, chord] { if (onAdd) onAdd(chord, 0); });
        m.addItem("Replace the selected chord", [this, chord] { if (onAdd) onAdd(chord, 1); });
        m.addItem("Put before the selected chord", [this, chord] { if (onAdd) onAdd(chord, 2); });
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(Rectangle<int>(1, 1).withPosition(e.getScreenPosition())));
        return;
    }
    start(row, column);
}
void ChordGrid::mouseUp(const MouseEvent&) { stop(); }
void ChordGrid::mouseMove(const MouseEvent& e) { int row, column; if (!at(e.getPosition(), row, column)) row = column = -1; if (row != hoverRow || column != hoverColumn) { hoverRow = row; hoverColumn = column; repaint(); } }
void ChordGrid::mouseExit(const MouseEvent&) { if (hoverRow >= 0) { hoverRow = hoverColumn = -1; repaint(); } }
void ChordGrid::mouseDoubleClick(const MouseEvent& e) { int row, column; if (at(e.getPosition(), row, column) && onAdd) onAdd(chordAt(row, column), 0); }
bool ChordGrid::keyPressed(const KeyPress& k) {
    if (k == KeyPress::leftKey) focusColumn = jmax(0, focusColumn - 1);
    else if (k == KeyPress::rightKey) focusColumn = jmin(columns() - 1, focusColumn + 1);
    else if (k == KeyPress::upKey) focusRow = jmax(0, focusRow - 1);
    else if (k == KeyPress::downKey) focusRow = jmin(kRows - 1, focusRow + 1);
    else if (k == KeyPress::returnKey) { if (onAdd) onAdd(chordAt(focusRow, focusColumn), 0); }
    else if (k == KeyPress::spaceKey) { if (!spaceDown) { spaceDown = true; start(focusRow, focusColumn); } }
    else return false;
    repaint(); return true;
}
bool ChordGrid::keyStateChanged(bool) { if (spaceDown && !KeyPress::isKeyCurrentlyDown(KeyPress::spaceKey)) { spaceDown = false; stop(); return true; } return false; }

// ---------------------------------------------------------------------------------------------------------------------
// The progression

ProgressionView::ProgressionView() { setWantsKeyboardFocus(true); setTitle("Progression"); setDescription("Arrow keys choose a chord, space plays it, delete removes it."); }
void ProgressionView::setSong(const Sequence& s, int k, int sc) { song = s; key = k; scale = sc; if (chosen >= song.count) chosen = song.count - 1; repaint(); }
void ProgressionView::setPlaying(int step) { if (step != playing) { playing = step; repaint(); } }
void ProgressionView::setSelected(int index) { index = jlimit(-1, song.count - 1, index); if (index != chosen) { chosen = index; repaint(); } }
Rectangle<int> ProgressionView::slot(int index) const {
    const float gap = 4.0f, w = ((float) getWidth() - gap * (kPerRow - 1)) / kPerRow, h = ((float) getHeight() - gap) / 2;
    return Rectangle<float>((float) (index % kPerRow) * (w + gap), (float) (index / kPerRow) * (h + gap), w, h).toNearestInt();
}
void ProgressionView::paint(Graphics& g) {
    for (int i = 0; i < kMaxSteps; ++i) {
        const auto r = slot(i).toFloat().reduced(0.5f);
        if (i >= song.count) { g.setColour(kLine.withAlpha(0.6f)); g.drawRoundedRectangle(r, 4.0f, 1.0f); continue; }
        const auto& step = song.steps[i]; const Colour colour = kFunction[functionOf(step.chord, key)]; const bool on = i == playing;
        g.setColour(on ? colour : kRaised); g.fillRoundedRectangle(r, 4.0f);
        g.setColour(on ? kInk.withAlpha(0.7f) : kDim); g.setFont(font(11));
        g.drawText(padMode ? padName(kPadBase + i) : String(i + 1), r.reduced(7, 5), Justification::topLeft);
        const bool whole = std::abs(step.beats - std::round(step.beats)) < 0.01f;
        g.drawText(String(step.beats, whole ? 0 : 1) + (std::abs(step.beats - 1) < 0.01f ? " beat" : " beats"), r.reduced(7, 5), Justification::topRight);
        g.setColour(on ? kInk : kText); g.setFont(font(15.5f, true)); g.drawText(spellChord(step.chord, key, scale), r.reduced(5, 0).translated(0, -1), Justification::centred, true);
        String under = romanName(step.chord, key); if (step.inversion != 0) under << "  inv " << (int) step.inversion; if (step.octave != 0) under << "  oct " << (step.octave > 0 ? "+" : "") << (int) step.octave;
        g.setColour(on ? kInk.withAlpha(0.75f) : kSoft); g.setFont(font(11.5f)); g.drawText(under, r.reduced(5, 6), Justification::centredBottom, true);
        if (!on) { g.setColour(colour); g.fillRoundedRectangle(r.getX() + 5, r.getBottom() - 3.5f, r.getWidth() - 10, 2.5f, 1.0f); }
        if (i == chosen) { g.setColour(kText); g.drawRoundedRectangle(r, 4.0f, hasKeyboardFocus(false) ? 2.0f : 1.2f); }
    }
}
void ProgressionView::mouseDown(const MouseEvent& e) {
    for (int i = 0; i < song.count; ++i) if (slot(i).contains(e.getPosition())) { chosen = i; if (onSelect) onSelect(i); held = true; if (onAudition) onAudition(i, true); repaint(); return; }
    chosen = -1; if (onSelect) onSelect(-1); repaint();
}
void ProgressionView::mouseUp(const MouseEvent&) { if (held && onAudition) onAudition(chosen, false); held = false; }
bool ProgressionView::keyPressed(const KeyPress& k) {
    if (song.count == 0) return false;
    int next = chosen;
    if (k == KeyPress::leftKey) next = jmax(0, chosen - 1);
    else if (k == KeyPress::rightKey) next = jmin(song.count - 1, chosen + 1);
    else if (k == KeyPress::upKey) next = chosen >= kPerRow ? chosen - kPerRow : chosen;
    else if (k == KeyPress::downKey) next = chosen + kPerRow < song.count ? chosen + kPerRow : chosen;
    else if ((k == KeyPress::deleteKey || k == KeyPress::backspaceKey) && chosen >= 0) { if (onDelete) onDelete(chosen); return true; }
    else if (k == KeyPress::spaceKey && chosen >= 0) { if (!spaceDown) { spaceDown = true; held = true; if (onAudition) onAudition(chosen, true); } return true; }
    else return false;
    if (next != chosen) { chosen = next; if (onSelect) onSelect(next); repaint(); }
    return true;
}
bool ProgressionView::keyStateChanged(bool) { if (spaceDown && !KeyPress::isKeyCurrentlyDown(KeyPress::spaceKey)) { spaceDown = false; if (held && onAudition) onAudition(chosen, false); held = false; return true; } return false; }

// ---------------------------------------------------------------------------------------------------------------------
// Keyboard

void KeyboardView::set(int k, int s, uint64 l, uint64 h, int f, int p) { if (k != key || s != scale || l != low || h != high || f != function || p != pads) { key = k; scale = s; low = l; high = h; function = f; pads = p; repaint(); } }
void KeyboardView::paint(Graphics& g) {
    static const bool black[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    int whites = 0; for (int n = kLow; n <= kHigh; ++n) whites += !black[n % 12];
    const float w = (float) getWidth() / (float) whites, h = (float) getHeight() - 8.0f; const Colour lit = kFunction[function];
    float x = 0; float xs[128] = {};
    for (int n = kLow; n <= kHigh; ++n) if (!black[n % 12]) {
        xs[n] = x; const auto r = Rectangle<float>(x + 0.5f, 0, w - 1.0f, h);
        g.setColour(sounding(n) ? lit : Colour(0xffe4e4e7)); g.fillRoundedRectangle(r, 2.0f);
        if (inScale(key, scale, n)) { g.setColour(mod12(n - key) == 0 ? kInk : kInk.withAlpha(0.35f)); g.fillEllipse(r.getCentreX() - 2.5f, h - 11.0f, 5.0f, 5.0f); }
        if (n % 12 == 0) { g.setColour(kInk.withAlpha(0.55f)); g.setFont(font(9.5f)); g.drawText(padName(n), r.withTrimmedBottom(14), Justification::centredBottom); }
        x += w;
    }
    for (int n = kLow; n <= kHigh; ++n) if (black[n % 12]) {
        const auto r = Rectangle<float>(xs[n - 1] + w * 0.68f, 0, w * 0.64f, h * 0.6f);
        g.setColour(sounding(n) ? lit : kGround); g.fillRoundedRectangle(r, 2.0f); g.setColour(kLine); g.drawRoundedRectangle(r, 2.0f, 1.0f);
        if (inScale(key, scale, n)) { g.setColour(mod12(n - key) == 0 ? kText : kText.withAlpha(0.45f)); g.fillEllipse(r.getCentreX() - 2.0f, r.getBottom() - 9.0f, 4.0f, 4.0f); }
    }
    if (pads > 0) {       // the keys that play the progression
        const int last = jmin(kHigh, kPadBase + pads - 1); const float from = xs[kPadBase];      // the first pad is a C
        const float to = black[last % 12] ? xs[last - 1] + w * 1.32f : xs[last] + w;
        g.setColour(kText); g.fillRect(from, (float) getHeight() - 4.0f, to - from, 2.0f);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Circle of fifths

CircleView::CircleView() { setWantsKeyboardFocus(true); setTitle("Key to move to"); setDescription("Left and right go round the circle, up and down switch between major and minor."); }
void CircleView::set(int k, int s, int tk, bool tm) { if (k != key || s != scale || tk != toKey || tm != toMinor) { key = k; scale = s; toKey = tk; toMinor = tm; repaint(); } }
void CircleView::paint(Graphics& g) {
    const auto area = getLocalBounds().toFloat().reduced(1.5f); const float size = jmin(area.getWidth(), area.getHeight()); const auto box = area.withSizeKeepingCentre(size, size);
    const bool minorNow = isMinorish(scale); const float step = MathConstants<float>::twoPi / 12.0f;
    for (int ring = 0; ring < 2; ++ring)
        for (int p = 0; p < 12; ++p) {
            const int k = mod12(p * 7 + (ring ? 9 : 0)); const bool minor = ring == 1;
            const float inner = ring ? 0.36f : 0.68f; const auto ringBox = ring ? box.reduced(size * 0.16f) : box;
            Path seg; seg.addPieSegment(ringBox, (float) p * step - step * 0.5f, (float) p * step + step * 0.5f, ring ? 0.36f / 0.68f : inner);
            const bool current = k == key && minor == minorNow, target = k == toKey && minor == toMinor;
            const int distance = keyDistance(key, scale, k, minor ? kMinor : kMajor);
            g.setColour(current ? kText : distance <= 1 ? kRaised : kGround); g.fillPath(seg);
            g.setColour(kLine); g.strokePath(seg, PathStrokeType(1.0f));
            if (target) { g.setColour(kFunction[kDominant]); g.strokePath(seg, PathStrokeType(2.0f)); }
            const float radius = size * 0.5f * (ring ? 0.52f : 0.84f), angle = (float) p * step;
            const Point<float> c(box.getCentreX() + radius * std::sin(angle), box.getCentreY() - radius * std::cos(angle));
            g.setColour(current ? kInk : target ? kText : distance <= 1 ? kText : kSoft); g.setFont(font(ring ? 11.0f : 13.0f, current || target));
            g.drawText(String(kKeyNames[k]) + (minor ? "m" : ""), Rectangle<float>(34, 16).withCentre(c), Justification::centred);
        }
    if (hasKeyboardFocus(false)) { g.setColour(kText); g.drawEllipse(box.expanded(1.0f), 1.0f); }
}
void CircleView::mouseDown(const MouseEvent& e) {
    const auto c = getLocalBounds().toFloat().getCentre(); const auto d = e.position - c; const float size = (float) jmin(getWidth(), getHeight()) - 3.0f;
    const float radius = d.getDistanceFromOrigin() / (size * 0.5f); if (radius > 1.0f || radius < 0.36f * 0.84f) return;
    float angle = std::atan2(d.x, -d.y); if (angle < 0) angle += MathConstants<float>::twoPi;
    const int p = ((int) std::floor(angle / (MathConstants<float>::twoPi / 12.0f) + 0.5f)) % 12; const bool minor = radius < 0.68f;
    if (onPick) onPick(mod12(p * 7 + (minor ? 9 : 0)), minor);
}
bool CircleView::keyPressed(const KeyPress& k) {
    if (k == KeyPress::rightKey) { if (onPick) onPick(mod12(toKey + 7), toMinor); }
    else if (k == KeyPress::leftKey) { if (onPick) onPick(mod12(toKey + 5), toMinor); }
    else if (k == KeyPress::upKey || k == KeyPress::downKey) { if (onPick) onPick(mod12(toKey + (toMinor ? 3 : 9)), !toMinor); }
    else return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// What is sounding

void StageView::paint(Graphics& g) {
    const auto all = getLocalBounds().toFloat().reduced(0.5f); const float h = (float) getHeight();
    g.setColour(kPanel); g.fillRoundedRectangle(all, 4.0f); g.setColour(kLine); g.drawRoundedRectangle(all, 4.0f, 1.0f);
    Chord c; const bool have = Brain::unpack(state.chord, c); const int f = have ? functionOf(c, state.key) : 0; const Colour colour = kFunction[f];

    // The circle of twelve notes, C at the top: the scale as an outline, the chord as a filled shape.
    const Point<float> centre(h * 0.5f + 6.0f, h * 0.5f); const float radius = h * 0.5f - 11.0f;
    auto at = [&](int pc) { const float a = (float) pc * MathConstants<float>::twoPi / 12.0f; return Point<float>(centre.x + radius * std::sin(a), centre.y - radius * std::cos(a)); };
    auto shapeOf = [&](std::function<bool(int)> has) { Path p; bool first = true; for (int pc = 0; pc < 12; ++pc) if (has(pc)) { if (first) p.startNewSubPath(at(pc)); else p.lineTo(at(pc)); first = false; } p.closeSubPath(); return p; };
    auto tone = [&](int pc) { return have && ((c.mask >> mod12(pc - c.root)) & 1u) != 0; };
    g.setColour(kLine); g.strokePath(shapeOf([&](int pc) { return inScale(state.key, state.scale, pc); }), PathStrokeType(1.0f));
    if (have) { const Path shape = shapeOf(tone); g.setColour(colour.withAlpha(0.25f)); g.fillPath(shape); g.setColour(colour); g.strokePath(shape, PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded)); }
    for (int pc = 0; pc < 12; ++pc) {
        const bool in = inScale(state.key, state.scale, pc), root = have && pc == mod12(c.root); const float r = root ? 4.5f : tone(pc) ? 3.5f : in ? 2.0f : 1.2f;
        g.setColour(root ? kText : tone(pc) ? colour : in ? kSoft : kLine); g.fillEllipse(Rectangle<float>(r * 2, r * 2).withCentre(at(pc)));
    }

    const int x0 = (int) h + 14, tw = 236;
    if (have) {
        g.setColour(kText); g.setFont(font(26, true)); g.drawText(spellChord(c, state.key, state.scale), x0, 9, tw, 30, Justification::centredLeft, true);
        g.setColour(kSoft); g.setFont(font(12.5f)); g.drawText(romanName(c, state.key) + ", " + kFunctionNames[f] + (isDiatonic(c, state.key, state.scale) ? "" : ", outside the scale"), x0, 40, tw, 16, Justification::centredLeft, true);
        String notes; const String spelled = spellChord(c, state.key, state.scale);      // the notes take their accidental from the chord's own name
        const bool flats = spelled.substring(1, 2) == "b" || (spelled.substring(1, 2) != "#" && useFlats(state.key, state.scale));
        for (int i = 0; i < 12; ++i) if ((c.mask >> i) & 1u) notes << noteName(mod12(c.root + i), flats) << "  ";
        g.setColour(kDim); g.drawText(notes.trimEnd(), x0, 57, tw, 16, Justification::centredLeft, true);
    } else { g.setColour(kDim); g.setFont(font(13)); g.drawText("Play a key, or click a chord", x0, 0, tw, (int) h, Justification::centredLeft); }

    // The pattern, and the step of it that is sounding.
    const float lx = (float) (x0 + tw + 12), lw = (float) getWidth() - lx - 14.0f, top = 32.0f, lh = h - top - 12.0f, bottom = top + lh;
    const String rate = kRateNames[jlimit(0, kNumRates - 1, state.rate)]; const int rhythm = jlimit(0, kNumRhythms - 1, state.rhythm), order = jlimit(0, (int) kNumOrders - 1, state.order);
    g.setColour(kSoft); g.setFont(font(12.5f));
    g.drawText(state.play == kSustain ? String("Held chords") : state.play == kArp ? "Arpeggio: " + String(kOrderNames[order]) + ", " + rate : "Rhythm: " + String(kRhythms[rhythm].name) + ", " + rate, (int) lx, 9, (int) lw, 16, Justification::centredLeft, true);
    if (state.play == kSustain) { g.setColour(have ? colour : kLine); g.fillRoundedRectangle(lx, top + lh * 0.25f, lw, lh * 0.5f, 2.0f); return; }
    if (state.play == kRhythm) {
        const RhythmDef& r = kRhythms[rhythm]; const float gap = 6.0f, w = (lw - gap * 3) / 16.0f;
        for (int i = 0; i < 16; ++i) {
            const float x = lx + (float) i * w + (float) (i / 4) * gap; const uint16_t bit = (uint16_t) (1u << i); const bool on = have && i == state.tick;
            g.setColour(on ? colour : (r.accent & bit) ? kText : kSoft);
            if (r.hits & bit) g.fillRoundedRectangle(x + 1, top, w - 2, lh, 2.0f);
            else if (r.bass & bit) g.fillRoundedRectangle(x + 1, bottom - lh * 0.3f, w - 2, lh * 0.3f, 2.0f);
            else if (r.top & bit) g.fillRoundedRectangle(x + 1, top, w - 2, lh * 0.6f, 2.0f);
            else { g.setColour(on ? colour : kLine); g.fillRect(x + 1, bottom - 2.0f, w - 2, 2.0f); }
        }
        return;
    }
    const int span = jmax(1, state.notes) * jlimit(1, 4, state.octaves), period = Brain::arpPeriod(order, span), shown = jmin(32, order == kRandom ? 16 : period); const float w = lw / (float) shown, block = 6.0f;
    for (int i = 0; i < shown; ++i) {
        const bool on = have && i == state.tick; const float x = lx + (float) i * w;
        const float up = order == kRandom ? 0.5f : span > 1 ? (float) Brain::arpIndex(order, i, span) / (float) (span - 1) : 0.0f;
        g.setColour(kLine); g.fillRect(x + 1, bottom - 1.0f, w - 2, 1.0f);
        g.setColour(on ? colour : order == kRandom ? kDim : kSoft); g.fillRoundedRectangle(x + 1, bottom - block - (lh - block) * up, w - 2, block, 2.0f);
    }
}

// ---------------------------------------------------------------------------------------------------------------------

DragHandle::DragHandle() { setWantsKeyboardFocus(true); setTitle("Drag MIDI"); setTooltip("Drag from here into a track to drop the progression as a MIDI clip, played as it is set now."); setMouseCursor(MouseCursor::DraggingHandCursor); }
void DragHandle::paint(Graphics& g) {
    const auto r = getLocalBounds().toFloat().reduced(0.5f); g.setColour(kGround); g.fillRoundedRectangle(r, 4.0f);
    Path outline; outline.addRoundedRectangle(r, 4.0f); const float dashes[2] = { 4.0f, 3.0f }; Path dashed; PathStrokeType(1.0f).createDashedStroke(dashed, outline, dashes, 2);
    g.setColour(hasKeyboardFocus(false) ? kText : kSoft); g.fillPath(dashed);
    for (int row = 0; row < 3; ++row) for (int col = 0; col < 2; ++col) g.fillEllipse(10.0f + (float) col * 5.0f, r.getCentreY() - 6.0f + (float) row * 5.0f, 2.2f, 2.2f);
    g.setColour(kText); g.setFont(font(13)); g.drawText("Drag MIDI", getLocalBounds().withTrimmedLeft(24), Justification::centredLeft);
}
void DragHandle::mouseDrag(const MouseEvent& e) {
    if (dragging || e.getDistanceFromDragStart() < 5 || !makeFile) return;
    dragging = true; const File f = makeFile();
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
}

// ---------------------------------------------------------------------------------------------------------------------
// The whole window

Content::Content(WindscaleProcessor& p) : proc(p) {
    setLookAndFeel(&look);
    auto caption = [this](const char* text, int x, int y, int w, bool title = false) { captions.push_back({ text, { x, y, w, title ? 20 : 24 }, title }); };
    auto box = [&](ComboBox& b, const char* id, const char* title, Rectangle<int> r) {
        if (id) { if (auto* c = dynamic_cast<AudioParameterChoice*>(proc.apvts.getParameter(id))) b.addItemList(c->choices, 1); boxLinks.push_back(std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, id, b)); }
        b.setTitle(title); b.setTooltip(title); b.setWantsKeyboardFocus(true); b.setBounds(r); addAndMakeVisible(b);
    };
    auto slider = [&](Slider& s, const char* id, const char* title, Rectangle<int> r, int textWidth = 46) {
        s.setSliderStyle(Slider::LinearHorizontal); s.setTextBoxStyle(textWidth > 0 ? Slider::TextBoxRight : Slider::NoTextBox, false, textWidth, 20);
        if (id) { sliderLinks.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, id, s)); auto* q = proc.apvts.getParameter(id); s.setDoubleClickReturnValue(true, q->convertFrom0to1(q->getDefaultValue())); }
        s.setTitle(title); s.setTooltip(title); s.setWantsKeyboardFocus(true); s.setBounds(r); addAndMakeVisible(s);
    };
    auto toggle = [&](ToggleButton& b, const char* id, const char* tip, Rectangle<int> r) {
        buttonLinks.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, id, b));
        b.setTitle(b.getButtonText()); b.setTooltip(tip); b.setWantsKeyboardFocus(true); b.setBounds(r); addAndMakeVisible(b);
    };
    auto button = [&](TextButton& b, const char* tip, Rectangle<int> r, std::function<void()> click) { b.setTitle(tip); b.setTooltip(tip); b.setWantsKeyboardFocus(true); b.setBounds(r); b.onClick = std::move(click); addAndMakeVisible(b); };

    // ---- Top bar
    box(keyBox, "key", "Key", { 176, 13, 68, 30 }); box(scaleBox, "scale", "Scale", { 250, 13, 176, 30 });
    button(detect, "Work out the key from what you play", { 432, 13, 84, 30 }, [this] { showDetect(); });
    button(undo, "Undo the last change to the progression", { 800, 13, 56, 30 }, [this] { if (proc.undo()) refresh(); });
    button(redo, "Redo", { 860, 13, 56, 30 }, [this] { if (proc.redo()) refresh(); });
    box(soundBox, "sound", "Built-in sound", { 934, 13, 124, 30 }); slider(volume, "volume", "Volume of the built-in sound", { 1064, 13, 100, 30 }, 0);
    toggle(synthOn, "synth", "The built-in sound. Switch it off when another instrument is playing the MIDI.", { 1172, 13, 66, 30 });
    button(info, "About this app", { 1242, 13, 26, 30 }, [this] { showAbout(); });
    if (proc.isMidiEffect()) { soundBox.setVisible(false); volume.setVisible(false); synthOn.setVisible(false); }

    // ---- Left: the library and the generator
    caption("Progressions", 16, 68, 200, true);
    box(categoryBox, nullptr, "Style of progression", { 16, 94, 244, 28 });
    { StringArray seen; int id = 1; categoryBox.addItem("All styles", id++);
      for (auto& e : kLibrary) if (!seen.contains(e.category)) { seen.add(e.category); categoryBox.addItem(e.category, id++); }
      categoryBox.addSeparator(); for (auto& st : kStyles) categoryBox.addItem("Ideas: " + String(st.name), id++);
      categoryBox.addSeparator(); categoryBox.addItem("My progressions", id++); }
    categoryBox.setSelectedId(jlimit(1, categoryBox.getNumItems(), (int) proc.view.getProperty("category", 1)), dontSendNotification);
    categoryBox.onChange = [this] { proc.view.setProperty("category", categoryBox.getSelectedId(), nullptr); fillRows(); };
    list.setModel(this); list.setRowHeight(30); list.setTitle("Progressions"); list.setWantsKeyboardFocus(true); list.setOutlineThickness(1); list.setBounds(16, 128, 244, 500); addAndMakeVisible(list);
    button(load, "Replace the progression with this one", { 16, 636, 64, 28 }, [this] { loadRow(false); });
    button(append, "Add this one to the end of the progression", { 86, 636, 92, 28 }, [this] { loadRow(true); });
    button(saveMine, "Keep the progression you have now under My progressions", { 184, 636, 76, 28 }, [this] { askName(); });

    caption("Generate", 16, 680, 200, true);
    caption("Style", 16, 706, 60); box(styleBox, nullptr, "Style to generate in", { 80, 706, 180, 26 });
    for (int i = 0; i < kNumStyles; ++i) styleBox.addItem(kStyles[i].name, i + 1);
    styleBox.setSelectedId(jlimit(1, kNumStyles, (int) proc.view.getProperty("style", 1)), dontSendNotification);
    caption("Length", 16, 736, 60); box(barsBox, nullptr, "How many chords to generate", { 80, 736, 180, 26 });
    for (int n : { 4, 8, 12, 16 }) barsBox.addItem(String(n) + " chords", n);
    barsBox.setSelectedId((int) proc.view.getProperty("bars", 8), dontSendNotification); if (barsBox.getSelectedId() == 0) barsBox.setSelectedId(8, dontSendNotification);
    caption("Colour", 16, 766, 60); slider(colourAmount, nullptr, "Colour: how many sevenths, ninths and suspensions", { 80, 766, 180, 24 }, 0);
    caption("Spice", 16, 794, 60); slider(spiceAmount, nullptr, "Spice: borrowed chords, secondary dominants and tritone substitutes", { 80, 794, 180, 24 }, 0);
    for (auto* s : { &colourAmount, &spiceAmount }) { s->setRange(0, 1, 0.01); s->setDoubleClickReturnValue(true, 0.5); }
    colourAmount.setValue((double) proc.view.getProperty("colour", 0.5), dontSendNotification); spiceAmount.setValue((double) proc.view.getProperty("spice", 0.5), dontSendNotification);
    auto remember = [this] { proc.view.setProperty("style", styleBox.getSelectedId(), nullptr); proc.view.setProperty("bars", barsBox.getSelectedId(), nullptr);
                             proc.view.setProperty("colour", colourAmount.getValue(), nullptr); proc.view.setProperty("spice", spiceAmount.getValue(), nullptr); if (!rows.empty() && rows[0].kind == 1) fillRows(); };
    styleBox.onChange = remember; barsBox.onChange = remember; colourAmount.onDragEnd = remember; spiceAmount.onDragEnd = remember;
    button(generateButton, "Write a new progression in this style", { 16, 828, 244, 30 }, [this] {
        seed = (uint32) Random::getSystemRandom().nextInt(99999) + 1; const int style = styleBox.getSelectedId() - 1;
        proc.generate(style, seed, barsBox.getSelectedId(), (float) colourAmount.getValue(), (float) spiceAmount.getValue());
        progression.setSelected(-1); refresh(); say(String(kStyles[style].name) + " idea " + String(seed));
    });

    // ---- Middle: the chords, the progression, the keyboard
    stage.setBounds(292, 66, 648, 84); addAndMakeVisible(stage);
    grid.setBounds(292, 186, 648, ChordGrid::kHead + ChordGrid::kRows * ChordGrid::kRowHeight); addAndMakeVisible(grid);
    grid.onAudition = [this](const Chord& c, bool on) { proc.audition(stepFor(c), -1, on); };
    grid.onAdd = [this](const Chord& c, int how) {
        const int at = progression.selected();
        if (how == 1 && at >= 0) { editSelected([c](Sequence& s, int& i) { s.steps[i].chord = c; }); return; }
        if (!proc.addStep(stepFor(c), how == 2 && at >= 0 ? at : -1)) { say("The progression is full: sixteen chords."); return; }
        refresh(); progression.setSelected(how == 2 && at >= 0 ? at : proc.song().count - 1);
    };
    const int py = 502;
    progression.setBounds(292, py, 648, 144); addAndMakeVisible(progression);
    progression.onSelect = [this](int) { refresh(); };
    progression.onAudition = [this](int i, bool on) { if (isPositiveAndBelow(i, proc.song().count)) proc.audition(proc.song().steps[i], i, on); };
    progression.onDelete = [this](int) { remove.onClick(); };
    const int ty = py + 154;
    button(play, "Play the progression", { 292, ty, 60, 28 }, [this] { proc.setPlaying(!proc.playing()); });
    toggle(follow, "follow", "Play the progression in time with the host whenever it plays", { 362, ty, 110, 28 });
    button(moveLeft, "Move the selected chord earlier", { 482, ty, 30, 28 }, [this] { editSelected([](Sequence& s, int& i) { if (i > 0) { std::swap(s.steps[i], s.steps[i - 1]); --i; } }); });
    button(moveRight, "Move the selected chord later", { 516, ty, 30, 28 }, [this] { editSelected([](Sequence& s, int& i) { if (i + 1 < s.count) { std::swap(s.steps[i], s.steps[i + 1]); ++i; } }); });
    button(duplicate, "Repeat the selected chord", { 554, ty, 80, 28 }, [this] {
        if (proc.song().count >= kMaxSteps) { say("The progression is full: sixteen chords."); return; }
        editSelected([](Sequence& s, int& i) { for (int k = s.count; k > i; --k) s.steps[k] = s.steps[k - 1]; ++s.count; ++i; }); });
    button(remove, "Remove the selected chord", { 638, ty, 60, 28 }, [this] { editSelected([](Sequence& s, int& i) { for (int k = i; k + 1 < s.count; ++k) s.steps[k] = s.steps[k + 1]; --s.count; i = jmin(i, s.count - 1); }); });
    button(clear, "Remove every chord", { 702, ty, 54, 28 }, [this] { if (proc.song().count == 0) return; Sequence empty; proc.setSong(empty); progression.setSelected(-1); refresh(); });
    button(substitute, "Chords that could stand in for the selected one, or lead into it", { 764, ty, 88, 28 }, [this] { showSubstitutes(); });
    const int uy = ty + 34;
    caption("Length", 292, uy, 48); box(beatsBox, nullptr, "Length of the selected chord", { 342, uy, 92, 26 });
    for (int i = 0; i < 8; ++i) beatsBox.addItem(String(kBeatChoices[i]) + (i == 0 ? " beat" : " beats"), i + 1);
    beatsBox.onChange = [this] { const int id = beatsBox.getSelectedId(); if (id > 0) editSelected([id](Sequence& s, int& i) { s.steps[i].beats = kBeatChoices[id - 1]; }); };
    caption("Inversion", 446, uy, 60); box(inversionBox, nullptr, "Inversion of the selected chord, on top of the one set for all chords", { 508, uy, 84, 26 });
    { const char* names[] = { "2 down", "1 down", "Root", "1st", "2nd", "3rd" }; for (int i = 0; i < 6; ++i) inversionBox.addItem(names[i], i + 1); }
    inversionBox.onChange = [this] { const int id = inversionBox.getSelectedId(); if (id > 0) editSelected([id](Sequence& s, int& i) { s.steps[i].inversion = (int8_t) (id - 3); }); };
    caption("Octave", 604, uy, 50); box(octaveBox, nullptr, "Octave of the selected chord", { 656, uy, 70, 26 });
    for (int i = -2; i <= 2; ++i) octaveBox.addItem(i > 0 ? "+" + String(i) : String(i), i + 3);
    octaveBox.onChange = [this] { const int id = octaveBox.getSelectedId(); if (id > 0) editSelected([id](Sequence& s, int& i) { s.steps[i].octave = (int8_t) (id - 3); }); };
    for (auto* b : { &beatsBox, &inversionBox, &octaveBox }) b->setTextWhenNothingSelected("-");
    drag.setBounds(742, uy, 104, 26); addAndMakeVisible(drag);
    drag.makeFile = [this] {
        const auto f = File::getSpecialLocation(File::tempDirectory).getChildFile("Windscale progression.mid");
        const auto result = proc.exportMidi(f); if (result.failed()) { say(result.getErrorMessage()); return File(); } return f;
    };
    button(exportMidi, "Save the progression as a MIDI file", { 850, uy, 90, 26 }, [this] { chooseExport(); });
    keyboard.setBounds(292, uy + 44, 648, kHeight - (uy + 44) - 16); addAndMakeVisible(keyboard);

    // ---- Right: how it is played, and where to go next
    const int rx = 972, cx = 1068, cw = 196; int y = 94; const int pitch = 26, h = 22;
    caption("Play", rx, 68, 200, true);
    caption("Keys", rx, y, 92); box(inputBox, "input", "What the keys of your keyboard do", { cx, y, cw, h }); y += pitch;
    caption("Colour", rx, y, 92); box(colourBox, "colour", "Which chord each key plays", { cx, y, cw, h }); y += pitch;
    caption("Outside keys", rx, y, 92); box(outsideBox, "outside", "What a key that is not in the scale plays", { cx, y, cw, h }); y += pitch;
    caption("Voicing", rx, y, 92); box(voicingBox, "voicing", "How the notes of each chord are spread", { cx, y, cw, h }); y += pitch;
    caption("Inversion", rx, y, 92); slider(inversion, "inversion", "Inversion of every chord", { cx, y, cw, h }, 30); y += pitch;
    caption("Octave", rx, y, 92); slider(octave, "octave", "Octave of every chord", { cx, y, cw, h }, 30); y += pitch;
    toggle(lead, "lead", "Choose each chord's inversion so the notes move as little as possible", { rx, y, 122, h });
    toggle(bass, "bass", "Add the root an octave or two below", { rx + 126, y, 96, h });
    toggle(latch, "latch", "Keep the chord sounding after the key is let go", { rx + 224, y, 68, h }); y += pitch + 4;
    caption("Play as", rx, y, 92); box(playBox, "play", "Held chords, an arpeggio or a rhythm", { cx, y, cw, h }); y += pitch;
    caption("Order", rx, y, 92); box(orderBox, "order", "Order of the arpeggio's notes", { cx, y, 106, h }); box(rateBox, "rate", "Rate of the arpeggio or rhythm", { cx + 110, y, 86, h }); y += pitch;
    caption("Rhythm", rx, y, 92); box(rhythmBox, "rhythm", "Rhythm pattern", { cx, y, cw, h }); y += pitch;
    caption("Arp octaves", rx, y, 92); slider(octaves, "octaves", "How many octaves the arpeggio covers", { cx, y, cw, h }, 30); y += pitch;
    caption("Note length", rx, y, 92); slider(gate, "gate", "Length of each arpeggio or rhythm note", { cx, y, cw, h }); y += pitch;
    caption("Swing", rx, y, 92); slider(swing, "swing", "Swing: delays every other step", { cx, y, cw, h }); y += pitch;
    caption("Strum", rx, y, 92); slider(strum, "strum", "Strum: time between the notes of a chord", { cx, y, 112, h }); box(strumBox, "strumdir", "Strum direction", { cx + 116, y, 80, h }); y += pitch;
    caption("Humanise", rx, y, 92); slider(humanize, "humanize", "Small changes in timing and loudness", { cx, y, cw, h }); y += pitch;
    caption("Dynamics", rx, y, 92); slider(dynamics, "dynamics", "How much the chord follows how hard you play", { cx, y, cw, h }); y += pitch;

    y += 10; caption("Modulate", rx, y, 200, true); y += 26;
    circle.setBounds(rx, y, 160, 160); addAndMakeVisible(circle);
    toKey = jlimit(0, 11, (int) proc.view.getProperty("toKey", 7)); toMinor = (bool) proc.view.getProperty("toMinor", false);
    circle.onPick = [this](int k, bool minor) { toKey = k; toMinor = minor; proc.view.setProperty("toKey", k, nullptr); proc.view.setProperty("toMinor", minor, nullptr); rebuildPaths(); repaint(); };
    button(transposeAll, "Transpose the whole progression into the chosen key", { rx + 172, y + 130, 120, 26 }, [this] {
        const int from = proc.key(), fromMinor = isMinorish(proc.scale()); const int home = mod12(toKey - (toMinor && !fromMinor ? 9 : !toMinor && fromMinor ? 3 : 0));
        proc.transposeSong(home - from); refresh(); });
    y += 166;
    for (int i = 0; i < 6; ++i) {
        paths[i].getProperties().set("left", true);
        button(paths[i], "", { rx, y + i * 28, 292, 24 }, [this, i] { if (i < (int) routes.size()) { proc.applyPath(routes[(size_t) i], toKey, toMinor ? (int) kMinor : (int) kMajor); refresh(); say("Moved to " + keyTitle(proc.key(), proc.scale()) + " by " + String(routes[(size_t) i].name).toLowerCase()); } });
    }

    still = systemReducesMotion();
    setSize(kWidth, kHeight); fillRows(); refresh(); startTimerHz(30);
}
Content::~Content() { stopTimer(); proc.setPlaying(false); list.setModel(nullptr); setLookAndFeel(nullptr); }

Step Content::stepFor(const Chord& c) const { Step s; s.chord = c; return s; }
void Content::say(const String& text) { message = text; messageUntil = Time::getMillisecondCounter() + 5000; repaint(292, 472, 648, 26); }

void Content::editSelected(std::function<void(Sequence&, int&)> change) {
    int i = progression.selected(); if (!isPositiveAndBelow(i, proc.song().count)) { say("Choose a chord in the progression first."); return; }
    auto s = proc.song(); change(s, i); proc.setSong(s); refresh(); progression.setSelected(i); refresh();
}

void Content::rebuildPaths() {
    const int k = proc.key(), sc = proc.scale(); const int target = toMinor ? (int) kMinor : (int) kMajor;
    routes = modulationPaths(k, sc, toKey, target);
    const bool same = k == toKey && isMinorish(sc) == toMinor;
    for (int i = 0; i < 6; ++i) {
        const bool have = i < (int) routes.size() && !same; paths[i].setVisible(have); if (!have) continue;
        String text = String(routes[(size_t) i].name) + ":  "; for (auto& s : routes[(size_t) i].steps) text << spellChord(s.chord, toKey, target) << "  ";
        paths[i].setButtonText(text.trimEnd()); paths[i].setTitle(routes[(size_t) i].name); paths[i].setTooltip(String(routes[(size_t) i].why) + ". Click to add these chords and move to " + keyTitle(toKey, target) + ".");
    }
    transposeAll.setEnabled(!same);
    circle.set(k, sc, toKey, toMinor);
}

void Content::refresh() {
    const int k = proc.key(), sc = proc.scale(); const auto& song = proc.song();
    seenVersion = proc.songVersion(); seenKey = k; seenScale = sc;
    grid.setKey(k, sc); progression.setSong(song, k, sc); rebuildPaths();
    const int i = progression.selected(); const bool have = isPositiveAndBelow(i, song.count);
    for (auto* c : std::initializer_list<Component*> { &moveLeft, &moveRight, &duplicate, &remove, &substitute, &beatsBox, &inversionBox, &octaveBox }) c->setEnabled(have);
    if (have) {
        int beat = 0; for (int b = 0; b < 8; ++b) if (std::abs(kBeatChoices[b] - song.steps[i].beats) < 0.01f) beat = b + 1;
        beatsBox.setSelectedId(beat, dontSendNotification); inversionBox.setSelectedId(jlimit(1, 6, song.steps[i].inversion + 3), dontSendNotification); octaveBox.setSelectedId(jlimit(1, 5, song.steps[i].octave + 3), dontSendNotification);
    } else { beatsBox.setSelectedId(0, dontSendNotification); inversionBox.setSelectedId(0, dontSendNotification); octaveBox.setSelectedId(0, dontSendNotification); }
    clear.setEnabled(song.count > 0); play.setEnabled(song.count > 0); exportMidi.setEnabled(song.count > 0); drag.setEnabled(song.count > 0); drag.setAlpha(song.count > 0 ? 1.0f : 0.4f);
    undo.setEnabled(proc.canUndo()); redo.setEnabled(proc.canRedo());
    seenLow = ~proc.brain.keysLow.load(); repaint();
}

void Content::timerCallback() {
    if (proc.songVersion() != seenVersion || proc.key() != seenKey || proc.scale() != seenScale) refresh();
    const int playStyle = (int) proc.value("play"), input = (int) proc.value("input");
    if (playStyle != seenPlay || input != seenInput) {
        seenPlay = playStyle; seenInput = input;
        orderBox.setEnabled(playStyle == kArp); octaves.setEnabled(playStyle == kArp); rhythmBox.setEnabled(playStyle == kRhythm);
        rateBox.setEnabled(playStyle != kSustain); gate.setEnabled(playStyle != kSustain); swing.setEnabled(playStyle != kSustain);
        strum.setEnabled(playStyle != kArp); strumBox.setEnabled(playStyle != kArp);
        colourBox.setEnabled(input == kScaleChords); outsideBox.setEnabled(input == kScaleChords);
        progression.padMode = input == kPads; progression.repaint(); seenLow = ~seenLow;
    }
    const bool nowPlaying = proc.playing();
    if (nowPlaying != seenPlaying) { seenPlaying = nowPlaying; play.setButtonText(nowPlaying ? "Stop" : "Play"); play.setToggleState(nowPlaying, dontSendNotification); }
    const int step = proc.brain.uiStep.load(); if (step != seenStep) { seenStep = step; progression.setPlaying(step); }
    const uint32 packed = proc.brain.uiChord.load(); const uint64 low = proc.brain.keysLow.load(), high = proc.brain.keysHigh.load();
    if (packed != seenChord || low != seenLow || high != seenHigh) {
        Chord c; const bool have = Brain::unpack(packed, c); if (packed != seenChord) grid.setSounding(have ? &c : nullptr);
        seenChord = packed; seenLow = low; seenHigh = high;
        keyboard.set(proc.key(), proc.scale(), low, high, have ? functionOf(c, proc.key()) : (int) kTonic, input == kPads ? proc.song().count : 0);
    }
    { StageView::State st; st.key = proc.key(); st.scale = proc.scale(); st.play = playStyle; st.order = (int) proc.value("order"); st.rate = (int) proc.value("rate"); st.rhythm = (int) proc.value("rhythm");
      st.octaves = (int) proc.value("octaves"); st.tick = still ? -1 : proc.brain.uiTick.load(); st.notes = proc.brain.uiNotes.load(); st.chord = packed; st.low = low; st.high = high; stage.set(st); }
    if (messageUntil != 0 && Time::getMillisecondCounter() > messageUntil) { messageUntil = 0; message.clear(); repaint(292, 472, 648, 26); }
    if (listening) {
        float w[12]; float total = 0; for (int i = 0; i < 12; ++i) { w[i] = (float) (proc.brain.heard[i].load() - heardBase[i]); total += w[i]; }
        KeyGuess g[1]; const String text = total >= 3 && detectKeys(w, g, 1) > 0 ? keyTitle(g[0].key, g[0].scale) + "?" : String("Listening");
        if (detect.getButtonText() != text) detect.setButtonText(text);
    }
}

void Content::paint(Graphics& g) {
    g.fillAll(kGround);
    g.setColour(kPanel); g.fillRect(0, 56, 276, kHeight - 56); g.fillRect(956, 56, kWidth - 956, kHeight - 56);
    g.setColour(kLine); g.fillRect(0, 56, kWidth, 1); g.fillRect(276, 56, 1, kHeight - 56); g.fillRect(956, 56, 1, kHeight - 56);
    ui::drawMark(g, { 14.0f, 11.0f, 34.0f, 34.0f }, false);
    g.setColour(kText); g.setFont(font(20, true)); g.drawText("Windscale", 56, 9, 116, 24, Justification::centredLeft);
    g.setColour(kSoft); g.setFont(font(12)); g.drawText("by Fintonlabs", 56, 32, 116, 16, Justification::centredLeft);
    const int k = proc.key(), sc = proc.scale();

    for (auto& cap : captions) { g.setColour(cap.title ? kText : kSoft); g.setFont(font(cap.title ? 14.0f : 12.5f, cap.title)); g.drawText(cap.text, cap.area, Justification::centredLeft, true); }
    g.setColour(kText); g.setFont(font(14, true)); g.drawText("Chords in " + keyTitle(k, sc), 292, 160, 300, 20, Justification::centredLeft);
    g.drawText("Progression", 292, 476, 120, 20, Justification::centredLeft);
    // The key to the three colours, where the chords are.
    int x = 940; g.setFont(font(12));
    for (int f = 2; f >= 0; --f) { const String name = String(kFunctionNames[f]).substring(0, 1).toUpperCase() + String(kFunctionNames[f]).substring(1); const int w = textWidth(font(12), name) + 4;
        x -= w; g.setColour(kSoft); g.drawText(name, x, 160, w, 20, Justification::centredLeft); x -= 12; g.setColour(kFunction[f]); g.fillRoundedRectangle((float) x, 166.0f, 8.0f, 8.0f, 2.0f); x -= 14; }
    if (message.isNotEmpty()) { g.setColour(kSoft); g.setFont(font(12.5f)); g.drawText(message, 420, 476, 520, 20, Justification::centredRight, true); }
    else if (proc.song().count == 0) { g.setColour(kDim); g.setFont(font(12.5f)); g.drawText("Double-click a chord above, or load a progression", 420, 476, 520, 20, Justification::centredRight, true); }

    // Where the modulation goes.
    const auto cb = circle.getBounds(); const int target = toMinor ? (int) kMinor : (int) kMajor; const int tx = cb.getRight() + 12;
    const bool same = k == toKey && isMinorish(sc) == toMinor;
    g.setColour(kText); g.setFont(font(14, true)); g.drawText(same ? "You are here" : "To " + keyTitle(toKey, target), tx, cb.getY() + 4, 120, 20, Justification::centredLeft);
    const int distance = keyDistance(k, sc, toKey, target);
    g.setColour(kSoft); g.setFont(font(12));
    g.drawFittedText(same ? "Click a key on the circle to choose where to go." : distance == 0 ? "The same notes: the relative key." : String(distance) + (distance == 1 ? " step" : " steps") + " round the circle. Pick a route below.", tx, cb.getY() + 28, 120, 84, Justification::topLeft, 5);
}
void Content::resized() {}

// ---------------------------------------------------------------------------------------------------------------------
// The library list

void Content::fillRows() {
    rows.clear(); const String chosen = categoryBox.getText();
    if (chosen == "My progressions") {
        Array<File> files; WindscaleProcessor::userFolder().findChildFiles(files, File::findFiles, false, "*.windscale"); files.sort();
        for (auto& f : files) rows.push_back({ f.getFileNameWithoutExtension(), "", 2, 0, f });
    } else if (chosen.startsWith("Ideas: ")) {
        int style = 0; for (int i = 0; i < kNumStyles; ++i) if (chosen.endsWith(kStyles[i].name)) style = i;
        for (int n = 1; n <= kIdeasPerStyle; ++n) {
            const auto made = generateProgression(style, (uint32) n, barsBox.getSelectedId(), (float) colourAmount.getValue(), (float) spiceAmount.getValue()); String detail;
            for (auto& s : made.steps) detail << romanName(s.chord, 0) << " ";
            rows.push_back({ String(kStyles[style].name) + " idea " + String(n), detail.trimEnd(), 1, style * 1000 + n, {} });
        }
    } else for (int i = 0; i < kLibrarySize; ++i) if (chosen == "All styles" || chosen == kLibrary[i].category) rows.push_back({ kLibrary[i].name, kLibrary[i].chords, 0, i, {} });
    list.updateContent(); list.deselectAllRows(); if (!rows.empty()) list.selectRow(0); list.repaint();
}
void Content::paintListBoxItem(int row, Graphics& g, int w, int h, bool selected) {
    if (!isPositiveAndBelow(row, (int) rows.size())) return;
    const auto& r = rows[(size_t) row];
    if (selected) { g.setColour(kRaised); g.fillRect(0, 0, w, h); g.setColour(kText); g.fillRect(0, 0, 2, h); }
    g.setColour(kText); g.setFont(font(13)); const int nameWidth = jmin(w - 16, textWidth(font(13), r.name) + 6);
    g.drawText(r.name, 10, 0, nameWidth, h, Justification::centredLeft, true);
    g.setColour(kDim); g.setFont(font(11.5f)); g.drawText(r.detail, 10 + nameWidth + 6, 0, w - nameWidth - 24, h, Justification::centredRight, true);
}
void Content::loadRow(bool add) {
    const int row = list.getSelectedRow(); if (!isPositiveAndBelow(row, (int) rows.size())) { say(rows.empty() ? "Nothing here yet. Save mine keeps the progression you have now." : "Choose a progression in the list first."); return; }
    const auto r = rows[(size_t) row];
    if (r.kind == 0) proc.loadLibrary(r.index, add);
    else if (r.kind == 1) {
        if (!add) proc.generate(r.index / 1000, (uint32) (r.index % 1000), barsBox.getSelectedId(), (float) colourAmount.getValue(), (float) spiceAmount.getValue());
        else { const auto made = generateProgression(r.index / 1000, (uint32) (r.index % 1000), barsBox.getSelectedId(), (float) colourAmount.getValue(), (float) spiceAmount.getValue()); auto s = proc.song();
               for (auto step : made.steps) if (s.count < kMaxSteps) { step.chord.root = (int8_t) mod12(step.chord.root + proc.key()); s.steps[s.count++] = step; } proc.setSong(s); }
    } else if (const auto result = proc.loadUser(r.file, add); result.failed()) { say(result.getErrorMessage()); return; }
    if (!add) progression.setSelected(-1);
    refresh(); say((add ? "Added " : "Loaded ") + r.name + (add && proc.song().count == kMaxSteps ? ". The progression is now full." : ""));
}

// ---------------------------------------------------------------------------------------------------------------------
// Menus and dialogs

void Content::showAbout() {
    PopupMenu m; m.setLookAndFeel(&look);
    m.addSectionHeader("Windscale " JucePlugin_VersionString);
    m.addItem("Made by FintonLabs", [] { URL("https://fintonlabs.com").launchInDefaultBrowser(); });
    m.addSeparator(); m.addItem("Typeface: Hanken Grotesk, SIL Open Font Licence", false, false, [] {});
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(info));
}

// First click listens; the second offers what was heard.
void Content::showDetect() {
    if (!listening) { listening = true; for (int i = 0; i < 12; ++i) heardBase[i] = proc.brain.heard[i].load(); detect.setButtonText("Listening"); detect.setToggleState(true, dontSendNotification); say("Play a few notes or chords, then click again."); return; }
    listening = false; detect.setButtonText("Detect"); detect.setToggleState(false, dontSendNotification);
    float w[12]; float total = 0; for (int i = 0; i < 12; ++i) { w[i] = (float) (proc.brain.heard[i].load() - heardBase[i]); total += w[i]; }
    KeyGuess guesses[5]; const int n = total >= 3 ? detectKeys(w, guesses, 5) : 0;
    if (n == 0) { say("Not enough notes were played to tell the key."); return; }
    PopupMenu m; m.setLookAndFeel(&look); m.addSectionHeader("It sounds like");
    for (int i = 0; i < n; ++i) { const auto guess = guesses[i]; m.addItem(keyTitle(guess.key, guess.scale), [this, guess] { proc.setKeyAndScale(guess.key, guess.scale); refresh(); }); }
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(detect));
}

void Content::showSubstitutes() {
    const int i = progression.selected(); if (!isPositiveAndBelow(i, proc.song().count)) { say("Choose a chord in the progression first."); return; }
    const int k = proc.key(), sc = proc.scale(); const auto options = substitutesFor(proc.song().steps[i].chord, k, sc);
    PopupMenu m; m.setLookAndFeel(&look); m.addSectionHeader("Instead of " + spellChord(proc.song().steps[i].chord, k, sc));
    for (auto& o : options) if (!o.before) m.addItem(spellChord(o.chord, k, sc) + "   " + o.label, [this, o] { editSelected([o](Sequence& s, int& at) { s.steps[at].chord = o.chord; }); });
    m.addSectionHeader("In front of it");
    for (auto& o : options) if (o.before) m.addItem(spellChord(o.chord, k, sc) + "   " + o.label, [this, o] {
        if (proc.song().count >= kMaxSteps) { say("The progression is full: sixteen chords."); return; }
        // The new chord takes the second half of the chord before, so the progression stays the same length.
        editSelected([o](Sequence& s, int& at) { for (int n = s.count; n > at; --n) s.steps[n] = s.steps[n - 1]; ++s.count; Step before; before.chord = o.chord; before.beats = 4;
            if (at > 0 && s.steps[at - 1].beats >= 2) { s.steps[at - 1].beats /= 2; before.beats = s.steps[at - 1].beats; } s.steps[at] = before; ++at; }); });
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(substitute));
}

void Content::askName() {
    if (proc.song().count == 0) { say("There is no progression to save yet."); return; }
    auto* w = new AlertWindow("Save progression", "It is kept under My progressions, and loads into whatever key is set.", MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look); w->addTextEditor("name", "", "Name"); w->addButton("Save", 1, KeyPress(KeyPress::returnKey)); w->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    Component::SafePointer<Content> safe(this);
    w->enterModalState(true, ModalCallbackFunction::create([safe, w](int chosen) {
        if (safe == nullptr || chosen != 1) return;
        const auto name = w->getTextEditorContents("name"); const auto saved = safe->proc.saveUser(name);
        safe->say(saved.wasOk() ? "Saved " + name.trim() : saved.getErrorMessage());
        if (safe->categoryBox.getText() == "My progressions") safe->fillRows();
    }), true);
}

void Content::chooseExport() {
    chooser = std::make_unique<FileChooser>("Save the progression as MIDI", File::getSpecialLocation(File::userDesktopDirectory).getChildFile("Windscale progression.mid"), "*.mid");
    Component::SafePointer<Content> safe(this);
    chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [safe](const FileChooser& fc) {
        const auto f = fc.getResult(); if (safe == nullptr || f == File()) return;
        const auto result = safe->proc.exportMidi(f.withFileExtension("mid")); safe->say(result.wasOk() ? "Saved " + f.withFileExtension("mid").getFileName() : result.getErrorMessage());
    });
}

// ---------------------------------------------------------------------------------------------------------------------

WindscaleEditor::WindscaleEditor(WindscaleProcessor& p) : AudioProcessorEditor(p), content(p), proc(p) {
    addAndMakeVisible(content); tips.setLookAndFeel(&content.getLookAndFeel()); const int w = p.editorWidth.load();
    setResizable(true, true); setResizeLimits(900, 900 * Content::kHeight / Content::kWidth, 1920, 1920 * Content::kHeight / Content::kWidth);
    getConstrainer()->setFixedAspectRatio((double) Content::kWidth / Content::kHeight);
    setSize(w, roundToInt(w * (double) Content::kHeight / Content::kWidth));
}
void WindscaleEditor::paint(Graphics& g) { g.fillAll(kGround); }
void WindscaleEditor::resized() { content.setTransform(AffineTransform::scale((float) getWidth() / Content::kWidth)); proc.editorWidth = getWidth(); }
