#pragma once
#include "PluginProcessor.h"

namespace jmui
{
inline const juce::Colour bg      { 0xff0b0d12 };
inline const juce::Colour panel   { 0xff151922 };
inline const juce::Colour outline { 0xff272d3a };
inline const juce::Colour text    { 0xffe8ecf3 };
inline const juce::Colour dim     { 0xff7b8496 };
inline const juce::Colour accentA { 0xff3ee6d6 };   // cyan
inline const juce::Colour accentB { 0xff9a6bff };   // violet

juce::Font uiFont (float size, bool bold = true, float kerning = 0.0f);
juce::String chordLabel (int rootPc, int quality);
juce::String midiName (int note);

//==============================================================================
class MorphLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MorphLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (13.0f, true); }
    juce::Font getPopupMenuFont() override               { return uiFont (14.0f, false); }
};

//==============================================================================
class PitchLane : public juce::Component
{
public:
    explicit PitchLane (JayMorphProcessor& p);
    void push();
    void paint (juce::Graphics&) override;

private:
    static constexpr int kHist = 150;   // 5 s at 30 fps
    JayMorphProcessor& proc;
    std::array<std::array<float, kHist>, jm::kMaxVoices> hist;
    int writePos = 0;
    float lo = 36.0f, hi = 72.0f;
};

//==============================================================================
class GlowKeyboard : public juce::MidiKeyboardComponent
{
public:
    GlowKeyboard (juce::MidiKeyboardState& s, JayMorphProcessor& p);
    void resized() override;
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour noteFillColour) override;
private:
    bool isChordNote (int note) const;
    JayMorphProcessor& proc;
};

//==============================================================================
class LearnPad : public juce::Component
{
public:
    LearnPad (JayMorphProcessor& p, int slotIndex);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    JayMorphProcessor& proc;
    int slot;
};
} // namespace jmui

//==============================================================================
class JayMorphEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit JayMorphEditor (JayMorphProcessor&);
    ~JayMorphEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int baseW = 1000, baseH = 700;

private:
    struct Content : public juce::Component
    {
        explicit Content (JayMorphEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintContent (g); }
        void resized() override { ed.layoutContent(); }
        JayMorphEditor& ed;
    };

    void timerCallback() override;
    void paintContent (juce::Graphics&);
    void layoutContent();
    void setChoice (const char* id, int index);
    void refreshPresetUI();
    void closeNameEditor();
    static void setHelp (juce::Component& c, const juce::String& help) { c.getProperties().set ("help", help); }

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    JayMorphProcessor& proc;
    jmui::MorphLookAndFeel lnf;
    Content content;

    juce::Slider glideKnob, toneKnob, releaseKnob, levelKnob;
    juce::Label glideValue, soundDesc, statusLabel, helpLabel, presetLabel;
    juce::TextButton parallelBtn { "PARALLEL" }, nearestBtn { "NEAREST" };
    std::array<juce::TextButton, 4> soundBtns;
    juce::ComboBox keyCombo, scaleCombo, chordCombo, octCombo;
    juce::TextEditor stepsEditor, nameEditor;
    juce::TextButton lockBtn { "LOCK" }, retrigBtn { "RETRIG" };
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, starBtn, saveBtn { "SAVE" };
    juce::TextButton clearLearnBtn { "CLEAR" };

    jmui::PitchLane lane;
    jmui::GlowKeyboard keyboard;
    std::vector<std::unique_ptr<jmui::LearnPad>> pads;

    std::unique_ptr<SliderAttachment> glideAtt, toneAtt, releaseAtt, levelAtt;
    std::unique_ptr<ComboAttachment>  keyAtt, scaleAtt, chordAtt, octAtt;
    std::unique_ptr<ButtonAttachment> lockAtt, retrigAtt;

    int lastArmed = -1;
    juce::String defaultHelp { "Hover any control to see what it does." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JayMorphEditor)
};
