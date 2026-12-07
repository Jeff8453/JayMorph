#include "PluginEditor.h"

using namespace juce;

namespace jmui
{
Font uiFont (float size, bool bold, float kerning)
{
    return Font (FontOptions (size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (kerning);
}

String chordLabel (int rootPc, int quality)
{
    if (rootPc < 0) return "--";
    String q (jm::qualityName (quality));
    if (quality == 17) q = "*";
    return String (jm::noteName (rootPc)) + q;
}

String midiName (int note) { return String (jm::noteName (note)) + String (jm::octaveOf (note)); }

static const String dot = String (CharPointer_UTF8 (" \xc2\xb7 "));

//==============================================================================
MorphLookAndFeel::MorphLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, bg);
    setColour (ComboBox::backgroundColourId, panel);
    setColour (ComboBox::outlineColourId, outline);
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::arrowColourId, dim);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, accentB.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextEditor::backgroundColourId, panel);
    setColour (TextEditor::outlineColourId, outline);
    setColour (TextEditor::focusedOutlineColourId, accentA);
    setColour (TextEditor::textColourId, text);
    setColour (TextEditor::highlightColourId, accentB.withAlpha (0.4f));
    setColour (CaretComponent::caretColourId, accentA);
    setColour (Label::textColourId, text);
    setColour (TextButton::textColourOffId, text);
    setColour (TextButton::textColourOnId, bg);
}

void MorphLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, Slider&)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const bool big = r > 60.0f;
    const float tw = big ? 6.0f : 3.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (c.x, c.y, r - tw, r - tw, 0.0f, startAngle, endAngle, true);
    g.setColour (outline);
    g.strokePath (track, PathStrokeType (tw, PathStrokeType::curved, PathStrokeType::rounded));

    Path val;
    val.addCentredArc (c.x, c.y, r - tw, r - tw, 0.0f, startAngle, angle, true);
    ColourGradient grad (accentA, c.x - r, c.y + r, accentB, c.x + r, c.y - r, false);
    if (big)
    {
        g.setGradientFill (grad); g.setOpacity (0.15f);
        g.strokePath (val, PathStrokeType (tw * 3.5f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setOpacity (1.0f);
    }
    g.setGradientFill (grad);
    g.strokePath (val, PathStrokeType (tw, PathStrokeType::curved, PathStrokeType::rounded));

    const float kr = r - tw * 2.6f;
    ColourGradient body (Colour (0xff2a303c), c.x, c.y - kr, Colour (0xff10131a), c.x, c.y + kr, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (outline);
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    Path ptr;
    ptr.addRoundedRectangle (-tw * 0.5f, -kr + kr * 0.12f, tw, kr * 0.35f, tw * 0.5f);
    g.setColour (accentA.interpolatedWith (accentB, pos));
    g.fillPath (ptr, AffineTransform::rotation (angle).translated (c.x, c.y));
}

void MorphLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    if (b.getToggleState())
    {
        g.setGradientFill (ColourGradient (accentA, r.getX(), r.getY(), accentB, r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.0f);
    }
    else
    {
        g.setColour (over ? panel.brighter (0.08f) : panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }
}

void MorphLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (uiFont (12.5f, true, 0.12f));
    g.setColour (b.getToggleState() ? bg : text);
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

//==============================================================================
PitchLane::PitchLane (JayMorphProcessor& p) : proc (p)
{
    for (auto& h : hist) h.fill (std::numeric_limits<float>::quiet_NaN());
}

void PitchLane::push()
{
    float mn = 1000.0f, mx = -1000.0f;
    for (int v = 0; v < jm::kMaxVoices; ++v)
        hist[(size_t) v][(size_t) writePos] = proc.uiActive[v].load() ? proc.uiPitch[v].load()
                                                                       : std::numeric_limits<float>::quiet_NaN();
    writePos = (writePos + 1) % kHist;

    for (auto& h : hist)
        for (float val : h)
            if (! std::isnan (val)) { mn = jmin (mn, val); mx = jmax (mx, val); }

    if (mx >= mn)
    {
        float tlo = mn - 5.0f, thi = mx + 5.0f;
        if (thi - tlo < 24.0f) { const float mid = 0.5f * (tlo + thi); tlo = mid - 12.0f; thi = mid + 12.0f; }
        lo += (tlo - lo) * 0.15f;
        hi += (thi - hi) * 0.15f;
    }
    repaint();
}

void PitchLane::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (outline);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

    const bool holding = proc.uiHolding.load();
    g.setColour (dim);  g.setFont (uiFont (11.0f, true, 0.15f));
    g.drawText ("CHORD", 16, 14, 60, 18, Justification::centredLeft);
    g.setColour (text); g.setFont (uiFont (24.0f, true));
    g.drawText (chordLabel (proc.uiRootPc.load(), proc.uiQuality.load()), 76, 6, 260, 32, Justification::centredLeft);
    g.setColour (proc.getArmedSlot() >= 0 ? accentB : (holding ? accentA : dim));
    g.setFont (uiFont (11.0f, true, 0.15f));
    g.drawText (proc.getArmedSlot() >= 0 ? "LEARNING" : (holding ? "HOLDING" : "IDLE"),
                (int) b.getRight() - 130, 14, 114, 18, Justification::centredRight);

    const auto plot = Rectangle<float> (b.getX() + 40.0f, b.getY() + 44.0f, b.getWidth() - 120.0f, b.getHeight() - 56.0f);
    auto yOf = [&] (float p) { return jmap (p, lo, hi, plot.getBottom(), plot.getY()); };

    g.setFont (uiFont (10.0f, true));
    for (int m = (int) std::ceil (lo / 12.0f) * 12; (float) m <= hi; m += 12)
    {
        const float y = yOf ((float) m);
        g.setColour (outline);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim);
        g.drawText (midiName (m), 8, (int) y - 7, 30, 14, Justification::centredLeft);
    }
    g.setColour (outline.brighter (0.25f));
    g.drawVerticalLine ((int) plot.getRight(), plot.getY(), plot.getBottom());

    struct Tag { float y; int note; Colour c; };
    std::array<Tag, jm::kMaxVoices> tags;
    int nt = 0;

    for (int v = 0; v < jm::kMaxVoices; ++v)
    {
        Path p;
        bool started = false;
        float lastY = 0.0f;
        for (int i = 0; i < kHist; ++i)
        {
            const float val = hist[(size_t) v][(size_t) ((writePos + i) % kHist)];
            const float x = jmap ((float) i, 0.0f, (float) (kHist - 1), plot.getX(), plot.getRight());
            if (std::isnan (val)) { started = false; continue; }
            const float y = yOf (val);
            if (! started) { p.startNewSubPath (x, y); started = true; }
            else p.lineTo (x, y);
            lastY = y;
        }
        if (p.isEmpty()) continue;

        const auto c = accentA.interpolatedWith (accentB, (float) v / (float) (jm::kMaxVoices - 1));
        g.setColour (c.withAlpha (0.07f));
        g.strokePath (p, PathStrokeType (10.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c.withAlpha (0.20f));
        g.strokePath (p, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

        const float latest = hist[(size_t) v][(size_t) ((writePos + kHist - 1) % kHist)];
        if (! std::isnan (latest) && proc.uiTarget[v].load() >= 0)
        {
            g.setColour (Colours::white);
            g.fillEllipse (plot.getRight() - 3.5f, lastY - 3.5f, 7.0f, 7.0f);
            tags[(size_t) nt++] = { lastY, proc.uiTarget[v].load(), c };
        }
    }

    std::sort (tags.begin(), tags.begin() + nt, [] (const Tag& a, const Tag& t) { return a.y > t.y; });
    for (int i = 1; i < nt; ++i)
        if (tags[(size_t) (i - 1)].y - tags[(size_t) i].y < 18.0f)
            tags[(size_t) i].y = tags[(size_t) (i - 1)].y - 18.0f;

    g.setFont (uiFont (11.0f, true));
    for (int i = 0; i < nt; ++i)
    {
        const auto& t = tags[(size_t) i];
        Rectangle<float> box (plot.getRight() + 12.0f, t.y - 8.0f, 52.0f, 16.0f);
        g.setColour (t.c.withAlpha (0.15f)); g.fillRoundedRectangle (box, 4.0f);
        g.setColour (t.c);                   g.drawRoundedRectangle (box, 4.0f, 1.0f);
        g.setColour (text);                  g.drawText (midiName (t.note), box, Justification::centred);
    }
}

//==============================================================================
GlowKeyboard::GlowKeyboard (MidiKeyboardState& s, JayMorphProcessor& p)
    : MidiKeyboardComponent (s, MidiKeyboardComponent::horizontalKeyboard), proc (p)
{
    setAvailableRange (36, 96);       // C1..C6 (Ableton names)
    setOctaveForMiddleC (3);
    setScrollButtonsVisible (false);
    setBlackNoteLengthProportion (0.62f);
}

void GlowKeyboard::resized()
{
    setKeyWidth ((float) getWidth() / 36.0f);
    MidiKeyboardComponent::resized();
}

bool GlowKeyboard::isChordNote (int note) const
{
    for (int i = 0; i < jm::kMaxVoices; ++i)
        if (proc.uiActive[i].load() && proc.uiTarget[i].load() == note) return true;
    return false;
}

void GlowKeyboard::drawWhiteNote (int note, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour, Colour)
{
    auto c = Colour (0xffe6e9f0);
    if (isChordNote (note)) c = accentA.interpolatedWith (Colours::white, 0.3f);
    if (isDown || note == proc.uiPlayedKey.load()) c = accentB;
    else if (isOver) c = c.darker (0.08f);
    g.setColour (c);
    g.fillRect (area.reduced (0.5f, 0.0f));
    g.setColour (bg);
    g.drawLine (area.getRight(), area.getY(), area.getRight(), area.getBottom(), 1.0f);
    if (note % 12 == 0)
    {
        g.setColour (Colour (0xff4a5060));
        g.setFont (uiFont (9.5f, true));
        g.drawText (midiName (note), area.removeFromBottom (14.0f), Justification::centred);
    }
}

void GlowKeyboard::drawBlackNote (int note, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour)
{
    auto c = Colour (0xff1b1f29);
    if (isChordNote (note)) c = accentA;
    if (isDown || note == proc.uiPlayedKey.load()) c = accentB;
    else if (isOver) c = c.brighter (0.15f);
    g.setColour (c);
    g.fillRoundedRectangle (area.reduced (1.0f, 0.0f), 2.0f);
}

//==============================================================================
LearnPad::LearnPad (JayMorphProcessor& p, int slotIndex) : proc (p), slot (slotIndex) {}

void LearnPad::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool armed = proc.getArmedSlot() == slot;
    const int n = proc.getLearnedCount (slot);

    if (armed)
    {
        const float pulse = 0.55f + 0.45f * std::sin ((float) Time::getMillisecondCounter() * 0.008f);
        g.setGradientFill (ColourGradient (accentA.withAlpha (pulse), r.getX(), r.getY(),
                                           accentB.withAlpha (pulse), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 7.0f);
    }
    else
    {
        g.setColour (isMouseOver() ? panel.brighter (0.08f) : panel);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (n > 0 ? accentA.withAlpha (0.8f) : outline);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }

    g.setColour (armed ? bg : dim);
    g.setFont (uiFont (10.0f, true, 0.1f));
    g.drawText (jm::noteName (slot), r.removeFromTop (18.0f), Justification::centred);

    String label = "+";
    if (armed) label = "PLAY";
    else if (n > 0)
    {
        int notes[jm::kMaxVoices];
        for (int i = 0; i < n; ++i) notes[i] = proc.getLearnedNote (slot, i);
        const auto c = jm::chordFromNotes (notes, n, 0);
        label = chordLabel (c.rootPc, c.quality);
    }
    g.setColour (armed ? bg : (n > 0 ? text : dim));
    g.setFont (uiFont (label.length() > 6 ? 10.0f : 12.0f, true));
    g.drawText (label, r.withTrimmedBottom (4.0f), Justification::centred);
}

void LearnPad::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isShiftDown())
    {
        proc.clearLearned (slot);
        if (proc.getArmedSlot() == slot) proc.armLearn (-1);
    }
    else
    {
        proc.armLearn (proc.getArmedSlot() == slot ? -1 : slot);
    }
    if (auto* parent = getParentComponent()) parent->repaint();
}
} // namespace jmui

//==============================================================================
JayMorphEditor::JayMorphEditor (JayMorphProcessor& p)
    : AudioProcessorEditor (p), proc (p), content (*this), lane (p), keyboard (p.keyboardState, p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    auto setupKnob = [this] (Slider& s)
    {
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        content.addAndMakeVisible (s);
    };
    setupKnob (glideKnob); setupKnob (toneKnob); setupKnob (releaseKnob); setupKnob (levelKnob);
    glideAtt   = std::make_unique<SliderAttachment> (proc.apvts, "glide", glideKnob);
    toneAtt    = std::make_unique<SliderAttachment> (proc.apvts, "tone", toneKnob);
    releaseAtt = std::make_unique<SliderAttachment> (proc.apvts, "release", releaseKnob);
    levelAtt   = std::make_unique<SliderAttachment> (proc.apvts, "level", levelKnob);
    glideKnob.setDoubleClickReturnValue (true, 250.0);

    for (auto* l : { &glideValue, &soundDesc, &statusLabel, &helpLabel, &presetLabel })
        content.addAndMakeVisible (*l);
    glideValue.setFont (jmui::uiFont (28.0f, true));
    glideValue.setJustificationType (Justification::centred);
    soundDesc.setFont (jmui::uiFont (12.0f, false));
    soundDesc.setColour (Label::textColourId, jmui::dim);
    soundDesc.setJustificationType (Justification::centredRight);
    statusLabel.setFont (jmui::uiFont (12.0f, true, 0.05f));
    helpLabel.setFont (jmui::uiFont (12.0f, false));
    helpLabel.setColour (Label::textColourId, jmui::dim);
    helpLabel.setText (defaultHelp, dontSendNotification);
    presetLabel.setFont (jmui::uiFont (14.0f, true));
    presetLabel.setJustificationType (Justification::centred);
    presetLabel.setColour (Label::backgroundColourId, jmui::panel);
    presetLabel.setColour (Label::outlineColourId, jmui::outline);

    // Slide path + sound selectors
    parallelBtn.onClick = [this] { setChoice ("path", 0); };
    nearestBtn.onClick  = [this] { setChoice ("path", 1); };
    content.addAndMakeVisible (parallelBtn);
    content.addAndMakeVisible (nearestBtn);
    const char* soundNames[] = { "KEYS", "PAD", "PLUCK", "BELL" };
    for (int i = 0; i < 4; ++i)
    {
        soundBtns[(size_t) i].setButtonText (soundNames[i]);
        soundBtns[(size_t) i].onClick = [this, i] { setChoice ("sound", i); };
        content.addAndMakeVisible (soundBtns[(size_t) i]);
    }

    auto setupCombo = [this] (ComboBox& c, const char* id, std::unique_ptr<ComboAttachment>& att)
    {
        if (auto* ch = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
            c.addItemList (ch->choices, 1);
        content.addAndMakeVisible (c);
        att = std::make_unique<ComboAttachment> (proc.apvts, id, c);
    };
    setupCombo (keyCombo, "key", keyAtt);
    setupCombo (scaleCombo, "scale", scaleAtt);
    setupCombo (chordCombo, "chord", chordAtt);
    setupCombo (octCombo, "octave", octAtt);

    lockBtn.setClickingTogglesState (true);
    retrigBtn.setClickingTogglesState (true);
    content.addAndMakeVisible (lockBtn);
    content.addAndMakeVisible (retrigBtn);
    lockAtt   = std::make_unique<ButtonAttachment> (proc.apvts, "lock", lockBtn);
    retrigAtt = std::make_unique<ButtonAttachment> (proc.apvts, "retrig", retrigBtn);

    // Custom steps: type 3434 -> 3-4-3-4
    stepsEditor.setFont (jmui::uiFont (13.0f, true));
    stepsEditor.setJustification (Justification::centred);
    stepsEditor.setInputRestrictions (9, "0123456789- ");
    stepsEditor.setText (proc.getCustomSteps(), false);
    stepsEditor.onTextChange = [this]
    {
        const auto digits = stepsEditor.getText().retainCharacters ("123456789").substring (0, 5);
        StringArray parts;
        for (int i = 0; i < digits.length(); ++i) parts.add (String::charToString (digits[i]));
        const auto formatted = parts.joinIntoString ("-");
        if (stepsEditor.getText() != formatted)
        {
            stepsEditor.setText (formatted, false);
            stepsEditor.moveCaretToEnd();
        }
        proc.setCustomSteps (formatted);
    };
    content.addAndMakeVisible (stepsEditor);

    // Preset bar
    prevBtn.onClick = [this] { proc.presets.previous(); refreshPresetUI(); };
    nextBtn.onClick = [this] { proc.presets.next(); refreshPresetUI(); };
    starBtn.onClick = [this] { proc.presets.toggleFavorite (proc.presets.getCurrentName()); refreshPresetUI(); };
    saveBtn.onClick = [this]
    {
        nameEditor.setText (proc.presets.getCurrentName(), false);
        presetLabel.setVisible (false);
        nameEditor.setVisible (true);
        nameEditor.grabKeyboardFocus();
        nameEditor.selectAll();
    };
    nameEditor.setFont (jmui::uiFont (14.0f, true));
    nameEditor.setJustification (Justification::centred);
    nameEditor.onReturnKey = [this]
    {
        const auto n = nameEditor.getText().trim();
        if (n.isNotEmpty()) proc.presets.save (n);
        closeNameEditor();
    };
    nameEditor.onEscapeKey = [this] { closeNameEditor(); };
    nameEditor.onFocusLost = [this] { closeNameEditor(); };
    for (auto* b : { &prevBtn, &nextBtn, &starBtn, &saveBtn }) content.addAndMakeVisible (*b);
    content.addChildComponent (nameEditor);

    // Learn chords
    for (int s = 0; s < jm::kLearnSlots; ++s)
    {
        pads.push_back (std::make_unique<jmui::LearnPad> (proc, s));
        setHelp (*pads.back(), "Learn pad " + String (jm::noteName (s)) + ": click, play any chord on your keyboard, let go. "
                               "With Chord = Learned, any " + String (jm::noteName (s)) + " key plays it. Right-click clears.");
        content.addAndMakeVisible (*pads.back());
    }
    clearLearnBtn.onClick = [this] { proc.clearAllLearned(); content.repaint(); };
    content.addAndMakeVisible (clearLearnBtn);

    content.addAndMakeVisible (lane);
    content.addAndMakeVisible (keyboard);

    // Hover help
    setHelp (glideKnob,   "Glide: how long every note takes to slide into the next chord. Far left = instant, far right = 2 s. Double-click = 250 ms.");
    setHelp (parallelBtn, "Parallel: all voices move together in the same order. Big, sweeping slides.");
    setHelp (nearestBtn,  "Nearest: each voice takes the shortest route to the next chord. Smooth voice leading.");
    setHelp (toneKnob,    "Tone: brightness of the sound.");
    setHelp (releaseKnob, "Release: how long the chord rings after you let go.");
    setHelp (levelKnob,   "Level: output volume.");
    setHelp (keyCombo,    "Key: the key your chords are built in.");
    setHelp (scaleCombo,  "Scale: major or minor.");
    setHelp (chordCombo,  "Chord: in-key triads/7ths/9ths/sus, Custom (your step stack) or Learned (your pads).");
    setHelp (stepsEditor, "Custom steps: semitones stacked from the root. Type 3434 and it becomes 3-4-3-4 (a minor 9th shape).");
    setHelp (octCombo,    "Octave: where chords sit when Lock is on.");
    setHelp (lockBtn,     "Lock: chords always play in the set octave, whatever key you hit them from.");
    setHelp (retrigBtn,   "Retrig: re-strike the envelope on every chord change. Turn on for Pluck and Bell.");
    setHelp (lane,        "Pitch lanes: each line is one voice. Watch the notes slide between chords.");
    setHelp (keyboard,    "Play one key = one chord. Violet = key you pressed, cyan = the notes sounding.");
    setHelp (prevBtn,     "Previous preset.");
    setHelp (nextBtn,     "Next preset.");
    setHelp (starBtn,     "Mark this preset as a favorite.");
    setHelp (saveBtn,     "Save the current sound (custom steps and learned chords included). Type a name and hit Enter.");
    setHelp (clearLearnBtn, "Clear every learned chord.");
    const char* soundHelp[] = { "Keys: FM electric piano. Warm body, bites harder with velocity.",
                                "Pad: three detuned saws through a soft low-pass. Slow bloom.",
                                "Pluck: snappy filter envelope. Turn Retrig on for a fresh pluck per chord.",
                                "Bell: glassy FM bell with a long shimmer." };
    for (int i = 0; i < 4; ++i) setHelp (soundBtns[(size_t) i], soundHelp[i]);

    content.addMouseListener (this, true);

    setResizable (true, true);
    setResizeLimits (700, 490, 1600, 1120);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);

    refreshPresetUI();
    startTimerHz (30);
}

JayMorphEditor::~JayMorphEditor()
{
    stopTimer();
    content.removeMouseListener (this);
    setLookAndFeel (nullptr);
}

void JayMorphEditor::setChoice (const char* id, int index)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index));
        prm->endChangeGesture();
    }
}

void JayMorphEditor::refreshPresetUI()
{
    const auto name = proc.presets.getCurrentName();
    presetLabel.setText (name, dontSendNotification);
    starBtn.setButtonText (String (CharPointer_UTF8 (proc.presets.isFavorite (name) ? "\xe2\x98\x85" : "\xe2\x98\x86")));
    stepsEditor.setText (proc.getCustomSteps(), false);
}

void JayMorphEditor::closeNameEditor()
{
    if (! nameEditor.isVisible()) return;
    nameEditor.setVisible (false);
    presetLabel.setVisible (true);
    refreshPresetUI();
}

void JayMorphEditor::mouseEnter (const MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (c->getProperties().contains ("help"))
        {
            helpLabel.setText (c->getProperties()["help"].toString(), dontSendNotification);
            return;
        }
}

void JayMorphEditor::mouseExit (const MouseEvent&)
{
    helpLabel.setText (defaultHelp, dontSendNotification);
}

void JayMorphEditor::timerCallback()
{
    lane.push();
    keyboard.repaint();

    auto raw = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const int sound = (int) raw ("sound");
    const int path  = (int) raw ("path");
    const int chord = (int) raw ("chord");
    const int key   = (int) raw ("key");
    const bool minor = raw ("scale") > 0.5f;
    const float glide = raw ("glide");

    for (int i = 0; i < 4; ++i) soundBtns[(size_t) i].setToggleState (i == sound, dontSendNotification);
    parallelBtn.setToggleState (path == 0, dontSendNotification);
    nearestBtn.setToggleState (path == 1, dontSendNotification);

    const char* descs[] = { "Electric keys: warm FM body, a little bite when you play hard.",
                            "Pad: wide detuned saws, slow bloom.",
                            "Pluck: short and snappy. Try Retrig.",
                            "Bell: glassy FM shimmer." };
    soundDesc.setText (descs[jlimit (0, 3, sound)], dontSendNotification);

    String g = glide < 1.0f ? String ("INSTANT")
             : glide < 1000.0f ? String (roundToInt (glide)) + " ms"
             : String (glide / 1000.0f, 2) + " s";
    glideValue.setText (g, dontSendNotification);

    const char* soundNames[] = { "KEYS", "PAD", "PLUCK", "BELL" };
    const char* chordNames[] = { "TRIAD", "7TH", "9TH", "SUS2", "SUS4", "CUSTOM", "LEARNED" };
    const String status = String (CharPointer_UTF8 ("\xe2\x97\x8f  "))
        + jmui::chordLabel (proc.uiRootPc.load(), proc.uiQuality.load())
        + jmui::dot + soundNames[jlimit (0, 3, sound)]
        + jmui::dot + "GLIDE " + g.toUpperCase()
        + jmui::dot + (path == 0 ? "PARALLEL" : "NEAREST")
        + jmui::dot + jm::noteName (key) + (minor ? " MINOR" : " MAJOR")
        + jmui::dot + chordNames[jlimit (0, 6, chord)];
    statusLabel.setText (status, dontSendNotification);
    statusLabel.setColour (Label::textColourId, proc.uiHolding.load() ? jmui::accentA : jmui::text);

    stepsEditor.setAlpha (chord == 5 ? 1.0f : 0.45f);
    if (! stepsEditor.hasKeyboardFocus (true) && stepsEditor.getText() != proc.getCustomSteps())
        stepsEditor.setText (proc.getCustomSteps(), false);

    // After a chord is learned, switch Chord to "Learned" so you hear it right away.
    const int armed = proc.getArmedSlot();
    if (lastArmed >= 0 && armed < 0 && proc.getLearnedCount (lastArmed) > 0 && chord != 6)
        setChoice ("chord", 6);
    lastArmed = armed;

    for (auto& pad : pads) pad->repaint();
}

void JayMorphEditor::paint (Graphics& g) { g.fillAll (jmui::bg); }

void JayMorphEditor::resized()
{
    content.setBounds (0, 0, baseW, baseH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / (float) baseW,
                                                  (float) getHeight() / (float) baseH));
}

static void drawBadge (Graphics& g, int x, int y, const String& num, const String& title)
{
    g.setGradientFill (ColourGradient (jmui::accentA, (float) x, (float) y, jmui::accentB,
                                       (float) x + 18.0f, (float) y + 18.0f, false));
    g.fillEllipse ((float) x, (float) y, 18.0f, 18.0f);
    g.setColour (jmui::bg);
    g.setFont (jmui::uiFont (11.0f, true));
    g.drawText (num, x, y, 18, 18, Justification::centred);
    g.setColour (jmui::text);
    g.setFont (jmui::uiFont (12.0f, true, 0.18f));
    g.drawText (title, x + 26, y, 320, 18, Justification::centredLeft);
}

void JayMorphEditor::paintContent (Graphics& g)
{
    using namespace jmui;
    g.fillAll (bg);
    g.setGradientFill (ColourGradient (accentB.withAlpha (0.10f), 500.0f, 0.0f,
                                       Colours::transparentBlack, 500.0f, 320.0f, true));
    g.fillRect (0, 0, baseW, 320);

    // Header
    g.setGradientFill (ColourGradient (accentA, 24.0f, 0.0f, accentB, 220.0f, 0.0f, false));
    g.setFont (uiFont (24.0f, true, 0.08f));
    g.drawText ("JAY MORPH", 24, 14, 220, 30, Justification::centredLeft);
    g.setColour (dim);
    g.setFont (uiFont (11.0f, true, 0.15f));
    g.drawText ("CHORD GLIDE INSTRUMENT", 744, 14, 240, 30, Justification::centredRight);
    g.setColour (outline);
    g.drawHorizontalLine (58, 16.0f, 984.0f);

    // Left panel
    g.setColour (panel.withAlpha (0.6f));
    g.fillRoundedRectangle (16.0f, 68.0f, 294.0f, 490.0f, 12.0f);
    drawBadge (g, 28, 80, "1", "SET THE GLIDE");
    g.setColour (accentA);
    g.setFont (uiFont (10.0f, true, 0.12f));
    g.drawText ("ONE KEY. FULL CHORD. EVERY NOTE SLIDES.", 28, 102, 270, 14, Justification::centredLeft);
    g.setColour (dim);
    g.setFont (uiFont (10.0f, true, 0.15f));
    g.drawText ("INSTANT", 40, 334, 90, 14, Justification::centredLeft);
    g.drawText ("2 S", 190, 334, 90, 14, Justification::centredRight);
    g.setColour (accentA.withAlpha (0.85f));
    g.drawText ("EVERY NEW CHORD SLIDES IN", 28, 384, 270, 14, Justification::centred);
    g.setColour (dim);
    g.drawText ("SLIDE PATH", 28, 404, 200, 14, Justification::centredLeft);
    g.drawText ("TONE", 24, 538, 90, 14, Justification::centred);
    g.drawText ("RELEASE", 116, 538, 90, 14, Justification::centred);
    g.drawText ("LEVEL", 208, 538, 90, 14, Justification::centred);

    // Right column
    drawBadge (g, 320, 74, "2", "PICK A SOUND");
    drawBadge (g, 320, 406, "3", "PLAY ONE KEY = ONE CHORD");
    g.setColour (dim);
    g.setFont (uiFont (10.0f, true, 0.1f));
    g.drawText ("CUSTOM = SEMITONE STEPS FROM ROOT", 640, 406, 344, 18, Justification::centredRight);

    // Learn section
    g.setColour (outline);
    g.drawHorizontalLine (568, 16.0f, 984.0f);
    drawBadge (g, 24, 580, "4", "LEARN CHORDS");
    g.setColour (dim);
    g.setFont (uiFont (10.5f, false));
    g.drawText ("Click a pad, play a chord, let go.", 24, 602, 210, 14, Justification::centredLeft);
    g.drawText ("Right-click a pad to clear it.", 24, 616, 210, 14, Justification::centredLeft);

    // Footer
    g.setColour (outline);
    g.drawHorizontalLine (636, 16.0f, 984.0f);
    g.setColour (dim);
    g.setFont (uiFont (10.0f, true, 0.15f));
    g.drawText (String ("INSTRUMENT") + dot + "MIDI IN", 700, 644, 284, 18, Justification::centredRight);
    g.drawText ("v1.0.0", 700, 664, 284, 18, Justification::centredRight);
}

void JayMorphEditor::layoutContent()
{
    // Header / presets
    prevBtn.setBounds (330, 14, 30, 30);
    presetLabel.setBounds (366, 14, 214, 30);
    nameEditor.setBounds (366, 14, 214, 30);
    starBtn.setBounds (586, 14, 30, 30);
    nextBtn.setBounds (622, 14, 30, 30);
    saveBtn.setBounds (662, 14, 70, 30);

    // Left column
    glideKnob.setBounds (48, 122, 226, 226);
    glideValue.setBounds (28, 352, 270, 30);
    parallelBtn.setBounds (28, 422, 128, 34);
    nearestBtn.setBounds (164, 422, 128, 34);
    toneKnob.setBounds (24, 464, 90, 72);
    releaseKnob.setBounds (116, 464, 90, 72);
    levelKnob.setBounds (208, 464, 90, 72);

    // Sound
    soundDesc.setBounds (520, 74, 464, 20);
    for (int i = 0; i < 4; ++i)
        soundBtns[(size_t) i].setBounds (320 + roundToInt ((float) i * 168.67f), 100, 158, 40);

    lane.setBounds (320, 150, 664, 250);

    // Play row
    keyCombo.setBounds (320, 430, 80, 28);
    scaleCombo.setBounds (408, 430, 90, 28);
    chordCombo.setBounds (506, 430, 96, 28);
    stepsEditor.setBounds (610, 430, 100, 28);
    octCombo.setBounds (718, 430, 80, 28);
    lockBtn.setBounds (806, 430, 84, 28);
    retrigBtn.setBounds (898, 430, 86, 28);
    keyboard.setBounds (320, 462, 664, 98);

    // Learn pads
    for (int s = 0; s < jm::kLearnSlots; ++s)
        pads[(size_t) s]->setBounds (240 + s * 56, 578, 52, 48);
    clearLearnBtn.setBounds (916, 578, 68, 48);

    // Footer
    statusLabel.setBounds (20, 642, 660, 20);
    helpLabel.setBounds (20, 662, 660, 20);
}
