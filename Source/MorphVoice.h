#pragma once
// Jay Morph - one gliding synth voice. Pure C++ (no JUCE).
#include <cmath>
#include <algorithm>

namespace jm
{
enum SoundType { Keys = 0, Pad = 1, Pluck = 2, Bell = 3 };

struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    void reset() { ic1 = ic2 = 0.0f; }
    float process (float x, float cutoff, float res, float sr)
    {
        cutoff = std::clamp (cutoff, 20.0f, 0.45f * sr);
        const float g = std::tan (3.14159265f * cutoff / sr);
        const float k = 2.0f - 2.0f * res;
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }
};

class MorphVoice
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; reset(); }
    void reset() { stage = Idle; level = 0.0f; modEnv = filtEnv = 0.0f; gate = false; glideLeft = 0; svf.reset(); }

    bool  isSounding() const { return stage != Idle; }
    bool  isGated() const    { return gate; }
    float getPitch() const   { return pitch; }
    float getTarget() const  { return target; }
    void  setVelocity (float v) { vel = v; }

    void start (float p, float velocity, int sound)
    {
        pitch = target = p; glideLeft = 0;
        level = 0.0f; svf.reset();
        trigger (velocity, sound);
    }

    void glideTo (float p, int samples)
    {
        target = p;
        if (samples <= 0) { pitch = p; glideLeft = 0; }
        else { glideLeft = samples; step = (target - pitch) / (float) samples; }
    }

    // (re)gate without resetting level -> legato
    void trigger (float velocity, int sound)
    {
        vel = velocity; gate = true;
        configure (sound);
        stage = Attack;
        modEnv = 1.0f; filtEnv = 1.0f;
    }

    void release (float releaseMs)
    {
        gate = false;
        if (stage != Idle) { stage = Release; relCoef = coef (releaseMs); }
    }

    float render (int sound, float tone)
    {
        if (stage == Idle) return 0.0f;

        if (glideLeft > 0) { pitch += step; if (--glideLeft == 0) pitch = target; }

        switch (stage)
        {
            case Attack:  level += attackInc; if (level >= 1.0f) { level = 1.0f; stage = Decay; } break;
            case Decay:   level = sustain + (level - sustain) * decayCoef; break;
            case Release: level *= relCoef; if (level < 1.0e-4f) { level = 0.0f; stage = Idle; return 0.0f; } break;
            default: break;
        }
        modEnv  *= modCoef;
        filtEnv *= filtCoef;

        const float f  = 440.0f * std::pow (2.0f, (pitch - 69.0f) / 12.0f);
        const float dt = f / sr;
        constexpr float twoPi = 6.28318531f;
        float s = 0.0f;

        switch (sound)
        {
            case Keys:
            {
                adv (phm, dt); adv (ph0, dt);
                const float idx = (0.25f + 0.9f * tone) + modEnv * (0.6f + 2.6f * vel) * (0.5f + tone);
                s = std::sin (twoPi * ph0 + idx * std::sin (twoPi * phm));
                s = std::tanh (s * (1.0f + 1.2f * vel));
                break;
            }
            case Pad:
            {
                adv (ph0, dt * 0.9955f); adv (ph1, dt * 1.0045f); adv (ph2, dt); adv (phm, dt * 0.5f);
                s = (saw (ph0, dt) + saw (ph1, dt) + saw (ph2, dt)) * 0.27f + 0.35f * std::sin (twoPi * phm);
                s = svf.process (s, 250.0f + 5500.0f * tone * tone + 1200.0f * vel, 0.25f, sr);
                break;
            }
            case Pluck:
            {
                adv (ph0, dt); adv (ph1, dt * 1.004f);
                s = (saw (ph0, dt) + saw (ph1, dt)) * 0.5f;
                const float cut = 150.0f * (1.0f + tone) + (400.0f + 7000.0f * tone) * (0.35f + 0.65f * vel) * filtEnv;
                s = svf.process (s, cut, 0.3f, sr);
                break;
            }
            case Bell:
            default:
            {
                adv (phm, dt * 3.5f); adv (ph0, dt); adv (ph1, dt * 2.0f);
                const float idx = 0.15f + modEnv * (1.2f + 3.0f * vel) * (0.4f + 0.8f * tone);
                s = 0.8f * std::sin (twoPi * ph0 + idx * std::sin (twoPi * phm)) + 0.2f * modEnv * std::sin (twoPi * ph1);
                break;
            }
        }
        return s * level * (0.55f + 0.45f * vel) * 0.25f;
    }

private:
    enum Stage { Idle, Attack, Decay, Release };

    static void adv (float& ph, float inc) { ph += inc; ph -= std::floor (ph); }

    static float blep (float t, float dt)
    {
        if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    static float saw (float ph, float dt) { return 2.0f * ph - 1.0f - blep (ph, dt); }

    float coef (float ms) const { return std::exp (-4.6f / (std::max (ms, 0.5f) * 0.001f * sr)); }

    void configure (int sound)
    {
        float a = 2, d = 2200, su = 0.5f, md = 300, fd = 300;
        switch (sound)
        {
            case Keys:  a = 2;   d = 2200; su = 0.50f; md = 300;  fd = 300;  break;
            case Pad:   a = 450; d = 1500; su = 0.85f; md = 1000; fd = 1500; break;
            case Pluck: a = 1;   d = 600;  su = 0.15f; md = 200;  fd = 180;  break;
            case Bell:  a = 1;   d = 3000; su = 0.20f; md = 900;  fd = 900;  break;
            default: break;
        }
        attackInc = 1.0f / (std::max (a, 0.5f) * 0.001f * sr);
        decayCoef = coef (d); sustain = su; modCoef = coef (md); filtCoef = coef (fd);
    }

    float sr = 44100.0f;
    Stage stage = Idle;
    bool gate = false;
    float level = 0.0f, attackInc = 0.01f, decayCoef = 0.999f, sustain = 0.5f, relCoef = 0.999f;
    float modEnv = 0.0f, modCoef = 0.999f, filtEnv = 0.0f, filtCoef = 0.999f;
    float pitch = 60.0f, target = 60.0f, step = 0.0f;
    int   glideLeft = 0;
    float vel = 0.8f;
    float ph0 = 0.0f, ph1 = 0.31f, ph2 = 0.67f, phm = 0.0f;
    Svf svf;
};
} // namespace jm
