#pragma once
// Jay Morph - chord building + voice leading. Pure C++ (no JUCE) so it can be unit tested.
#include <array>
#include <algorithm>
#include <cmath>

namespace jm
{
constexpr int kMaxVoices = 6;
constexpr int kLearnSlots = 12;

enum class ScaleType { Major = 0, Minor = 1 };
enum class ChordType { Triad = 0, Seventh, Ninth, Sus2, Sus4, Custom, Learned };

struct Chord
{
    std::array<int, kMaxVoices> notes {};   // ascending MIDI notes
    int count = 0;
    int rootPc = 0;
    int quality = 0;
};

inline int pcOf (int n) { return ((n % 12) + 12) % 12; }

inline const char* noteName (int pc)
{
    static const char* n[] = { "C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B" };
    return n[pcOf (pc)];
}

// Ableton naming: MIDI 60 = C3
inline int octaveOf (int midi) { return (int) std::floor (midi / 12.0) - 2; }

inline const char* qualityName (int q)
{
    static const char* names[] = { "", "m", "dim", "aug", "sus2", "sus4", "maj7", "7", "m7", "m7b5",
                                   "dim7", "m(maj7)", "maj9", "9", "m9", "7b9", "m7b9", " (custom)", "m7b5(b9)" };
    return (q >= 0 && q < 19) ? names[q] : "";
}

inline const int* scaleTable (ScaleType s)
{
    static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
    return s == ScaleType::Major ? maj : mnr;
}

inline int degreeSemis (const int* sc, int k) { return sc[k % 7] + 12 * (k / 7); }

struct Snapped { int degree; int midi; };

// Snap the played key down to the nearest scale tone.
inline Snapped snapToScale (int midiNote, int keyPc, ScaleType s)
{
    const int* sc = scaleTable (s);
    const int rel = midiNote - keyPc;
    const int oct = (int) std::floor (rel / 12.0);
    const int within = rel - oct * 12;
    int deg = 0;
    for (int i = 6; i >= 0; --i)
        if (sc[i] <= within) { deg = i; break; }
    return { deg, keyPc + oct * 12 + sc[deg] };
}

inline int detectQuality (const Chord& c)
{
    if (c.count < 2) return 17;
    bool has[12] = {};
    bool ext9 = false, extb9 = false;
    for (int i = 1; i < c.count; ++i)
    {
        const int iv = c.notes[i] - c.notes[0];
        has[pcOf (iv)] = true;
        if (iv == 14) ext9 = true;
        if (iv == 13) extb9 = true;
    }
    int tri = -1;
    if      (has[4] && has[7]) tri = 0;
    else if (has[3] && has[7]) tri = 1;
    else if (has[3] && has[6]) tri = 2;
    else if (has[4] && has[8]) tri = 3;
    else if (has[2] && has[7] && ! has[3] && ! has[4]) tri = 4;
    else if (has[5] && has[7] && ! has[3] && ! has[4]) tri = 5;

    int q = -1;
    if      (tri == 0 && has[11]) q = 6;
    else if (tri == 0 && has[10]) q = 7;
    else if (tri == 1 && has[10]) q = 8;
    else if (tri == 2 && has[10]) q = 9;
    else if (tri == 2 && has[9])  q = 10;
    else if (tri == 1 && has[11]) q = 11;

    if (q < 0) return tri >= 0 ? tri : 17;
    if (ext9)  { if (q == 6) return 12; if (q == 7) return 13; if (q == 8) return 14; }
    if (extb9) { if (q == 7) return 15; if (q == 8) return 16; if (q == 9) return 18; }
    return q;
}

// Build a chord from raw notes (used for learned chords). Lowest note = root.
inline Chord chordFromNotes (const int* notes, int count, int shift)
{
    Chord c;
    for (int i = 0; i < count && c.count < kMaxVoices; ++i)
        c.notes[c.count++] = std::clamp (notes[i] + shift, 0, 127);
    std::sort (c.notes.begin(), c.notes.begin() + c.count);
    c.rootPc = c.count > 0 ? pcOf (c.notes[0]) : 0;
    c.quality = detectQuality (c);
    return c;
}

// rangeLock: root always lands in lockOctave (Ableton octave numbers, C3 = 60)
inline Chord buildChord (int playedNote, int keyPc, ScaleType s, ChordType t,
                         const std::array<int, kMaxVoices>& customSteps, int customCount,
                         bool rangeLock, int lockOctave)
{
    const int* sc = scaleTable (s);
    const auto sn = snapToScale (playedNote, keyPc, s);
    int root = sn.midi;
    if (rangeLock)
        root = 12 * (lockOctave + 2) + pcOf (root);

    Chord c;
    c.rootPc = pcOf (root);
    const int base = degreeSemis (sc, sn.degree);
    auto addDeg = [&] (int step)
    {
        if (c.count < kMaxVoices)
            c.notes[c.count++] = root + degreeSemis (sc, sn.degree + step) - base;
    };

    switch (t)
    {
        case ChordType::Triad:   addDeg (0); addDeg (2); addDeg (4); break;
        case ChordType::Seventh: addDeg (0); addDeg (2); addDeg (4); addDeg (6); break;
        case ChordType::Ninth:   addDeg (0); addDeg (2); addDeg (4); addDeg (6); addDeg (8); break;
        case ChordType::Sus2:    addDeg (0); addDeg (1); addDeg (4); break;
        case ChordType::Sus4:    addDeg (0); addDeg (3); addDeg (4); break;
        case ChordType::Custom:
        case ChordType::Learned:
        default:
        {
            c.notes[c.count++] = root;
            int acc = 0;
            for (int i = 0; i < customCount && c.count < kMaxVoices; ++i)
            {
                acc += customSteps[(size_t) i];
                c.notes[c.count++] = root + acc;
            }
            break;
        }
    }
    for (int i = 0; i < c.count; ++i)
        c.notes[(size_t) i] = std::clamp (c.notes[(size_t) i], 0, 127);
    c.quality = detectQuality (c);
    return c;
}

inline float placeNear (int note, float ref, int lo, int hi)
{
    float t = (float) note + 12.0f * std::round ((ref - (float) note) / 12.0f);
    while (t < (float) (lo - 12)) t += 12.0f;
    while (t > (float) (hi + 12)) t -= 12.0f;
    return std::clamp (t, 0.0f, 127.0f);
}

// nearest = true  -> each voice takes the shortest route (smooth voice leading)
// nearest = false -> parallel: voice i always plays chord tone i
inline void voiceLead (const Chord& c, bool nearest,
                       const std::array<float, kMaxVoices>& prevPitch,
                       const std::array<bool,  kMaxVoices>& prevActive,
                       std::array<float, kMaxVoices>& outTarget,
                       std::array<bool,  kMaxVoices>& outActive)
{
    outActive.fill (false);
    for (int i = 0; i < kMaxVoices; ++i) outTarget[(size_t) i] = prevPitch[(size_t) i];

    const bool anyPrev = std::any_of (prevActive.begin(), prevActive.end(), [] (bool b) { return b; });
    const int m = c.count;

    if (! nearest || ! anyPrev)
    {
        for (int i = 0; i < m; ++i) { outTarget[(size_t) i] = (float) c.notes[(size_t) i]; outActive[(size_t) i] = true; }
        return;
    }

    const int lo = c.notes[0], hi = c.notes[(size_t) (m - 1)];
    std::array<int, kMaxVoices> slots { 0, 1, 2, 3, 4, 5 };
    std::array<int, kMaxVoices> bestMap = slots;
    std::array<float, kMaxVoices> bestPitch {};
    float best = 1.0e9f;

    do
    {
        float cost = 0.0f;
        std::array<float, kMaxVoices> pitch {};
        for (int j = 0; j < m; ++j)
        {
            const int s = slots[(size_t) j];
            float t;
            if (prevActive[(size_t) s])
            {
                t = placeNear (c.notes[(size_t) j], prevPitch[(size_t) s], lo, hi);
                cost += std::abs (t - prevPitch[(size_t) s]);
            }
            else
            {
                t = (float) c.notes[(size_t) j];
                cost += 12.0f;
            }
            pitch[(size_t) j] = t;
        }
        if (cost < best - 1.0e-4f) { best = cost; bestMap = slots; bestPitch = pitch; }
    }
    while (std::next_permutation (slots.begin(), slots.end()));

    for (int j = 0; j < m; ++j)
    {
        outTarget[(size_t) bestMap[(size_t) j]] = bestPitch[(size_t) j];
        outActive[(size_t) bestMap[(size_t) j]] = true;
    }
}
} // namespace jm
