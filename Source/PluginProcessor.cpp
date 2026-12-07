#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
namespace
{
struct FactoryPreset
{
    const char* name;
    float glide; int path, sound, key, scale, chord; bool lock; int oct;
    float tone, release, level; const char* steps; bool retrig;
};

// path: 0 Parallel 1 Nearest | sound: 0 Keys 1 Pad 2 Pluck 3 Bell | scale: 0 Major 1 Minor
// chord: 0 Triad 1 7th 2 9th 3 Sus2 4 Sus4 5 Custom 6 Learned | oct: index (0 = Oct 1)
const FactoryPreset kFactory[] =
{
    { "Soft Keys Morph",      250,  1, 0, 0, 1, 1, true, 1, 0.45f, 700,  -3, "3-4-3-4", false },
    { "Lazy Keys Bend",       900,  0, 0, 0, 1, 1, true, 1, 0.40f, 900,  -3, "3-4-3-4", false },
    { "Neo Soul Ninths",      180,  1, 0, 3, 0, 2, true, 1, 0.55f, 900,  -4, "4-3-4-3", false },
    { "Dub Pad Drift",        1200, 1, 1, 7, 1, 0, true, 1, 0.35f, 2200, -4, "3-4-3",   false },
    { "Lo-Fi Glass Bell",     400,  1, 3, 5, 0, 1, true, 2, 0.50f, 1500, -5, "4-3-4",   false },
    { "Pluck Steps",          120,  1, 2, 9, 1, 1, true, 1, 0.60f, 500,  -3, "3-4-3",   true  },
    { "Custom Stack 3-4-3-4", 300,  1, 1, 0, 1, 5, true, 1, 0.50f, 1400, -4, "3-4-3-4", false },
    { "Wide Parallel Sweep",  1600, 0, 1, 2, 1, 2, true, 1, 0.45f, 2500, -5, "3-4-3-4", false },
    { "My Learned Chords",    250,  1, 0, 0, 1, 6, true, 1, 0.45f, 800,  -3, "3-4-3-4", false },
};
constexpr int kNumFactory = (int) (sizeof (kFactory) / sizeof (kFactory[0]));
}

//==============================================================================
PresetManager::PresetManager (JayMorphProcessor& p) : proc (p)
{
    currentName = kFactory[0].name;
    loadFavorites();
}

File PresetManager::getPresetFolder()
{
    auto dir = File::getSpecialLocation (File::userDocumentsDirectory)
                   .getChildFile ("Jay Morph").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

Array<File> PresetManager::getUserFiles() const
{
    auto files = getPresetFolder().findChildFiles (File::findFiles, false, "*.jaymorph");
    files.sort();
    return files;
}

StringArray PresetManager::getNames() const
{
    StringArray names;
    for (auto& f : kFactory) names.add (f.name);
    for (auto& f : getUserFiles()) names.add (f.getFileNameWithoutExtension());
    return names;
}

void PresetManager::applyFactory (int index)
{
    const auto& f = kFactory[index];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            prm->endChangeGesture();
        }
    };
    set ("glide", f.glide);   set ("path", (float) f.path);   set ("sound", (float) f.sound);
    set ("key", (float) f.key); set ("scale", (float) f.scale); set ("chord", (float) f.chord);
    set ("lock", f.lock ? 1.0f : 0.0f); set ("octave", (float) f.oct);
    set ("tone", f.tone); set ("release", f.release); set ("level", f.level);
    set ("retrig", f.retrig ? 1.0f : 0.0f);
    proc.setCustomSteps (f.steps);
}

void PresetManager::load (int index)
{
    const auto names = getNames();
    if (names.isEmpty()) return;
    index = (index % names.size() + names.size()) % names.size();

    if (index < kNumFactory)
    {
        applyFactory (index);
    }
    else
    {
        auto file = getUserFiles()[index - kNumFactory];
        if (auto xml = XmlDocument::parse (file))
        {
            if (xml->hasTagName (proc.apvts.state.getType()))
            {
                auto tree = ValueTree::fromXml (*xml);
                proc.apvts.replaceState (tree);
                proc.setCustomSteps (tree.getProperty ("customSteps", "3-4-3-4").toString());
                if (tree.hasProperty ("learned"))
                    proc.setLearnedString (tree.getProperty ("learned").toString());
            }
        }
    }
    currentIndex = index;
    currentName = names[index];
}

void PresetManager::next()     { load (currentIndex + 1); }
void PresetManager::previous() { load (currentIndex - 1); }

bool PresetManager::save (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    auto state = proc.apvts.copyState();
    state.setProperty ("customSteps", proc.getCustomSteps(), nullptr);
    state.setProperty ("learned", proc.getLearnedString(), nullptr);

    auto file = getPresetFolder().getChildFile (name + ".jaymorph");
    bool ok = false;
    if (auto xml = state.createXml())
        ok = xml->writeTo (file);

    if (ok) setCurrentName (name);
    return ok;
}

void PresetManager::setCurrentName (const String& name)
{
    const auto names = getNames();
    const int idx = names.indexOf (name);
    if (idx >= 0) { currentIndex = idx; currentName = name; }
    else if (name.isNotEmpty()) currentName = name;
}

void PresetManager::toggleFavorite (const String& name)
{
    if (favorites.contains (name)) favorites.removeString (name);
    else favorites.add (name);
    saveFavorites();
}

void PresetManager::loadFavorites()
{
    favorites.clear();
    favorites.addLines (getPresetFolder().getChildFile ("favorites.txt").loadFileAsString());
    favorites.removeEmptyStrings();
}

void PresetManager::saveFavorites()
{
    getPresetFolder().getChildFile ("favorites.txt").replaceWithText (favorites.joinIntoString ("\n"));
}

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout JayMorphProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, "Glide",
            NormalisableRange<float> (0.0f, 2000.0f, 1.0f, 0.4f), 250.0f,
            AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "path", 1 }, "Slide Path",
            StringArray { "Parallel", "Nearest" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Sound",
            StringArray { "Keys", "Pad", "Pluck", "Bell" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key",
            StringArray { "Key C", "Key Db", "Key D", "Key Eb", "Key E", "Key F",
                          "Key Gb", "Key G", "Key Ab", "Key A", "Key Bb", "Key B" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale",
            StringArray { "Major", "Minor" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "chord", 1 }, "Chord",
            StringArray { "Triad", "7th", "9th", "Sus2", "Sus4", "Custom", "Learned" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "lock", 1 }, "Range Lock", true));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "octave", 1 }, "Chord Octave",
            StringArray { "Oct 1", "Oct 2", "Oct 3", "Oct 4", "Oct 5" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone",
            NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release",
            NormalisableRange<float> (10.0f, 5000.0f, 1.0f, 0.35f), 700.0f,
            AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "level", 1 }, "Level",
            NormalisableRange<float> (-24.0f, 6.0f, 0.1f), -3.0f,
            AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "retrig", 1 }, "Retrigger", false));
    return l;
}

JayMorphProcessor::JayMorphProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "JayMorphState", createLayout()),
      presets (*this)
{
    pGlide   = apvts.getRawParameterValue ("glide");
    pPath    = apvts.getRawParameterValue ("path");
    pSound   = apvts.getRawParameterValue ("sound");
    pKey     = apvts.getRawParameterValue ("key");
    pScale   = apvts.getRawParameterValue ("scale");
    pChord   = apvts.getRawParameterValue ("chord");
    pLock    = apvts.getRawParameterValue ("lock");
    pOct     = apvts.getRawParameterValue ("octave");
    pTone    = apvts.getRawParameterValue ("tone");
    pRelease = apvts.getRawParameterValue ("release");
    pLevel   = apvts.getRawParameterValue ("level");
    pRetrig  = apvts.getRawParameterValue ("retrig");

    for (int i = 0; i < jm::kMaxVoices; ++i)
    {
        uiPitch[i].store (60.0f); uiActive[i].store (false); uiTarget[i].store (-1);
    }
    for (int s = 0; s < jm::kLearnSlots; ++s)
    {
        learnCount[s].store (0);
        for (int i = 0; i < jm::kMaxVoices; ++i) learnNotes[s][i].store (0);
    }
    for (auto& c : customSteps) c.store (0);
    held.reserve (128);
    setCustomSteps ("3-4-3-4");
}

void JayMorphProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateHz = sampleRate;
    for (auto& v : voices) v.prepare (sampleRate);
    held.clear();
    sustainDown = false;
    keyboardState.reset();
}

bool JayMorphProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

//==============================================================================
void JayMorphProcessor::setCustomSteps (const String& s)
{
    const auto digits = s.retainCharacters ("123456789").substring (0, 5);
    StringArray parts;
    for (int i = 0; i < digits.length(); ++i)
    {
        parts.add (String::charToString (digits[i]));
        customSteps[i].store ((int) (digits[i] - '0'));
    }
    customCount.store (digits.length());
    const ScopedLock sl (stepsLock);
    stepsText = parts.joinIntoString ("-");
}

String JayMorphProcessor::getCustomSteps() const
{
    const ScopedLock sl (stepsLock);
    return stepsText;
}

//==============================================================================
void JayMorphProcessor::clearLearned (int slot)
{
    if (slot < 0 || slot >= jm::kLearnSlots) return;
    learnCount[slot].store (0);
    ++learnVersion;
}

void JayMorphProcessor::clearAllLearned()
{
    for (int s = 0; s < jm::kLearnSlots; ++s) learnCount[s].store (0);
    learnArmed.store (-1);
    ++learnVersion;
}

// Format: "0:60,63,67,70|7:55,59,62"
String JayMorphProcessor::getLearnedString() const
{
    StringArray slots;
    for (int s = 0; s < jm::kLearnSlots; ++s)
    {
        const int n = learnCount[s].load();
        if (n <= 0) continue;
        StringArray notes;
        for (int i = 0; i < n; ++i) notes.add (String (learnNotes[s][i].load()));
        slots.add (String (s) + ":" + notes.joinIntoString (","));
    }
    return slots.joinIntoString ("|");
}

void JayMorphProcessor::setLearnedString (const String& str)
{
    for (int s = 0; s < jm::kLearnSlots; ++s) learnCount[s].store (0);
    for (auto& entry : StringArray::fromTokens (str, "|", ""))
    {
        const int slot = entry.upToFirstOccurrenceOf (":", false, false).getIntValue();
        if (slot < 0 || slot >= jm::kLearnSlots) continue;
        auto notes = StringArray::fromTokens (entry.fromFirstOccurrenceOf (":", false, false), ",", "");
        int n = 0;
        for (auto& t : notes)
            if (n < jm::kMaxVoices && t.trim().isNotEmpty())
                learnNotes[slot][n++].store (jlimit (0, 127, t.getIntValue()));
        learnCount[slot].store (n);
    }
    ++learnVersion;
}

// While a pad is armed, incoming notes are captured instead of played.
// Releasing every key stores the chord into the armed slot.
void JayMorphProcessor::handleLearn (const MidiMessage& m, int armed)
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        if (! captureHeld[n] && captureCount < jm::kMaxVoices)
        {
            bool dup = false;
            for (int i = 0; i < captureCount; ++i) dup |= (capture[(size_t) i] == n);
            if (! dup) capture[(size_t) captureCount++] = n;
        }
        captureHeld[n] = true;
        uiPlayedKey.store (n);
    }
    else if (m.isNoteOff())
    {
        bool anyHeld = false;
        for (bool b : captureHeld) anyHeld |= b;
        if (! anyHeld && captureCount > 0)
        {
            std::sort (capture.begin(), capture.begin() + captureCount);
            for (int i = 0; i < captureCount; ++i) learnNotes[armed][i].store (capture[(size_t) i]);
            learnCount[armed].store (captureCount);
            captureCount = 0;
            learnArmed.store (-1);
            ++learnVersion;
        }
    }
}

//==============================================================================
void JayMorphProcessor::triggerChord (int note, float velocity)
{
    const auto type = (jm::ChordType) (int) pChord->load();
    const bool lock = pLock->load() > 0.5f;
    const int  oct  = (int) pOct->load() + 1;
    jm::Chord chord;

    const int slot = jm::pcOf (note);
    if (type == jm::ChordType::Learned && learnCount[slot].load() > 0)
    {
        int notes[jm::kMaxVoices];
        const int n = learnCount[slot].load();
        for (int i = 0; i < n; ++i) notes[i] = learnNotes[slot][i].load();
        // Lock on: plays where you recorded it (Octave shifts it). Lock off: follows the octave you trigger from.
        const int shift = lock ? 12 * (oct - 2) : 12 * (note / 12 - 5);
        chord = jm::chordFromNotes (notes, n, shift);
    }
    else
    {
        std::array<int, jm::kMaxVoices> steps {};
        const int n = customCount.load();
        for (int i = 0; i < n; ++i) steps[(size_t) i] = customSteps[i].load();
        const auto buildType = type == jm::ChordType::Learned ? jm::ChordType::Seventh : type; // empty pad -> in-key 7th
        chord = jm::buildChord (note, (int) pKey->load(), (jm::ScaleType) (int) pScale->load(),
                                buildType, steps, n, lock, oct);
    }
    if (chord.count == 0) return;

    std::array<float, jm::kMaxVoices> prevT {}, tgt {};
    std::array<bool,  jm::kMaxVoices> prevA {}, act {};
    for (int i = 0; i < jm::kMaxVoices; ++i)
    {
        prevA[(size_t) i] = voices[(size_t) i].isSounding();
        prevT[(size_t) i] = voices[(size_t) i].getTarget();
    }
    jm::voiceLead (chord, pPath->load() > 0.5f, prevT, prevA, tgt, act);

    const int glideSamples = (int) (pGlide->load() * 0.001 * sampleRateHz);
    const int sound = (int) pSound->load();
    const bool retrig = pRetrig->load() > 0.5f;

    for (int i = 0; i < jm::kMaxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (act[(size_t) i])
        {
            if (v.isSounding())
            {
                v.glideTo (tgt[(size_t) i], glideSamples);
                if (retrig || ! v.isGated()) v.trigger (velocity, sound);
                else v.setVelocity (velocity);
            }
            else
            {
                v.start (tgt[(size_t) i], velocity, sound);
            }
        }
        else if (v.isGated())
        {
            v.release (pRelease->load());
        }
    }
    uiRootPc.store (chord.rootPc);
    uiQuality.store (chord.quality);
    uiPlayedKey.store (note);
}

void JayMorphProcessor::releaseAll()
{
    for (auto& v : voices)
        if (v.isGated()) v.release (pRelease->load());
    uiPlayedKey.store (-1);
}

void JayMorphProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOff()) captureHeld[m.getNoteNumber()] = false;

    const int armed = learnArmed.load();
    if (armed >= 0 && armed < jm::kLearnSlots)
    {
        const bool playingKey = m.isNoteOff()
            && std::find (held.begin(), held.end(), m.getNoteNumber()) != held.end();
        if (m.isNoteOn() || (m.isNoteOff() && ! playingKey))
        {
            handleLearn (m, armed);
            return;
        }
    }
    else if (captureCount > 0)
    {
        captureCount = 0;   // pad was cancelled mid-capture
        std::fill (std::begin (captureHeld), std::end (captureHeld), false);
    }

    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        held.erase (std::remove (held.begin(), held.end(), n), held.end());
        held.push_back (n);
        lastVelocity = m.getFloatVelocity();
        triggerChord (n, lastVelocity);
    }
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber();
        const bool wasTop = ! held.empty() && held.back() == n;
        held.erase (std::remove (held.begin(), held.end(), n), held.end());
        if (! held.empty()) { if (wasTop) triggerChord (held.back(), lastVelocity); }
        else if (! sustainDown) releaseAll();
    }
    else if (m.isSustainPedalOn())  { sustainDown = true; }
    else if (m.isSustainPedalOff()) { sustainDown = false; if (held.empty()) releaseAll(); }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { held.clear(); releaseAll(); }
}

void JayMorphProcessor::render (AudioBuffer<float>& buffer, int start, int num)
{
    if (num <= 0) return;
    const int sound = (int) pSound->load();
    const float tone = pTone->load();
    const float gain = Decibels::decibelsToGain (pLevel->load());

    float panL[jm::kMaxVoices], panR[jm::kMaxVoices];
    for (int i = 0; i < jm::kMaxVoices; ++i)
    {
        const float pan = ((float) i / (float) (jm::kMaxVoices - 1) - 0.5f) * 0.7f;
        const float ang = (pan + 1.0f) * MathConstants<float>::pi * 0.25f;
        panL[i] = std::cos (ang); panR[i] = std::sin (ang);
    }

    auto* L = buffer.getWritePointer (0, start);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, start) : nullptr;

    for (int s = 0; s < num; ++s)
    {
        float l = 0.0f, r = 0.0f;
        for (int v = 0; v < jm::kMaxVoices; ++v)
        {
            const float x = voices[(size_t) v].render (sound, tone);
            l += x * panL[v]; r += x * panR[v];
        }
        l = std::tanh (l * gain); r = std::tanh (r * gain);
        if (R != nullptr) { L[s] = l; R[s] = r; }
        else L[s] = 0.5f * (l + r);
    }
}

void JayMorphProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);
    buffer.clear();

    int pos = 0;
    for (const auto meta : midi)
    {
        const int smp = jlimit (0, numSamples, meta.samplePosition);
        render (buffer, pos, smp - pos);
        pos = smp;
        handleMidi (meta.getMessage());
    }
    render (buffer, pos, numSamples - pos);

    for (int i = 0; i < jm::kMaxVoices; ++i)
    {
        const auto& v = voices[(size_t) i];
        uiPitch[i].store (v.getPitch());
        uiActive[i].store (v.isSounding());
        uiTarget[i].store (v.isSounding() ? (int) std::lround (v.getTarget()) : -1);
    }
    uiHolding.store (! held.empty() || sustainDown);
}

//==============================================================================
void JayMorphProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("customSteps", getCustomSteps(), nullptr);
    state.setProperty ("learned", getLearnedString(), nullptr);
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void JayMorphProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            setCustomSteps (tree.getProperty ("customSteps", "3-4-3-4").toString());
            setLearnedString (tree.getProperty ("learned", "").toString());
            presets.setCurrentName (tree.getProperty ("presetName", "").toString());
        }
    }
}

AudioProcessorEditor* JayMorphProcessor::createEditor() { return new JayMorphEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new JayMorphProcessor(); }
