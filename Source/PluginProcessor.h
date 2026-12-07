#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ChordEngine.h"
#include "MorphVoice.h"

class JayMorphProcessor;

//==============================================================================
class PresetManager
{
public:
    explicit PresetManager (JayMorphProcessor& p);

    juce::StringArray getNames() const;
    int  getCurrentIndex() const       { return currentIndex; }
    juce::String getCurrentName() const { return currentName; }
    void load (int index);
    void next();
    void previous();
    bool save (const juce::String& name);
    bool isFavorite (const juce::String& name) const { return favorites.contains (name); }
    void toggleFavorite (const juce::String& name);
    void setCurrentName (const juce::String& name);
    static juce::File getPresetFolder();

private:
    juce::Array<juce::File> getUserFiles() const;
    void applyFactory (int index);
    void loadFavorites();
    void saveFavorites();

    JayMorphProcessor& proc;
    int currentIndex = 0;
    juce::String currentName;
    juce::StringArray favorites;
};

//==============================================================================
class JayMorphProcessor : public juce::AudioProcessor
{
public:
    JayMorphProcessor();
    ~JayMorphProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Jay Morph"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    PresetManager presets;

    // Custom chord steps ("3-4-3-4" = semitones stacked from the root)
    void setCustomSteps (const juce::String&);
    juce::String getCustomSteps() const;

    // Learn chords: 12 slots, one per key C..B
    void armLearn (int slot)            { learnArmed.store (slot); }
    int  getArmedSlot() const           { return learnArmed.load(); }
    void clearLearned (int slot);
    void clearAllLearned();
    int  getLearnedCount (int slot) const { return learnCount[slot].load(); }
    int  getLearnedNote (int slot, int i) const { return learnNotes[slot][i].load(); }
    juce::String getLearnedString() const;
    void setLearnedString (const juce::String&);
    std::atomic<int> learnVersion { 0 };

    // UI feed (audio -> editor)
    std::atomic<float> uiPitch[jm::kMaxVoices];
    std::atomic<bool>  uiActive[jm::kMaxVoices];
    std::atomic<int>   uiTarget[jm::kMaxVoices];
    std::atomic<int>   uiRootPc { -1 }, uiQuality { 0 }, uiPlayedKey { -1 };
    std::atomic<bool>  uiHolding { false };

private:
    void handleMidi (const juce::MidiMessage&);
    void handleLearn (const juce::MidiMessage&, int armedSlot);
    void triggerChord (int note, float velocity);
    void releaseAll();
    void render (juce::AudioBuffer<float>&, int start, int num);

    std::array<jm::MorphVoice, jm::kMaxVoices> voices;
    std::vector<int> held;
    bool sustainDown = false;
    float lastVelocity = 0.8f;
    double sampleRateHz = 44100.0;

    mutable juce::CriticalSection stepsLock;
    juce::String stepsText { "3-4-3-4" };
    std::atomic<int> customSteps[5];
    std::atomic<int> customCount { 0 };

    std::atomic<int> learnArmed { -1 };
    std::atomic<int> learnNotes[jm::kLearnSlots][jm::kMaxVoices];
    std::atomic<int> learnCount[jm::kLearnSlots];
    std::array<int, jm::kMaxVoices> capture {};
    int  captureCount = 0;
    bool captureHeld[128] = {};

    std::atomic<float>* pGlide; std::atomic<float>* pPath;  std::atomic<float>* pSound;
    std::atomic<float>* pKey;   std::atomic<float>* pScale; std::atomic<float>* pChord;
    std::atomic<float>* pLock;  std::atomic<float>* pOct;   std::atomic<float>* pTone;
    std::atomic<float>* pRelease; std::atomic<float>* pLevel; std::atomic<float>* pRetrig;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JayMorphProcessor)
};
