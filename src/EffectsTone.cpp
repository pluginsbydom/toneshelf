#include "Effects.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
class Equalizer final : public Effect
{
    enum { bass, lowMid, mid, highMid, treble, level };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        for (auto& f : bands)
            f.reset();
    }

    void process (Block& b, const float* k) override
    {
        bands[0].lowShelf (rate, 100, k[bass]);
        bands[1].peak (rate, 280, 0.9f, k[lowMid]);
        bands[2].peak (rate, 800, 0.9f, k[mid]);
        bands[3].peak (rate, 2400, 0.9f, k[highMid]);
        bands[4].highShelf (rate, 6000, k[treble]);
        const auto output = dsp::gain (k[level]);
        for (size_t c = 0; c < 2; ++c)
            for (int i = 0; i < b.size; ++i)
            {
                auto x = b.channel[c][i];
                for (auto& f : bands)
                    x = f.process ((int) c, x);
                b.channel[c][i] = x * output;
            }
    }

private:
    double rate = 44100;
    std::array<dsp::Biquad, 5> bands;
};

class Wah final : public Effect
{
    enum { mode, position, depth, rateHz, sync, resonance, mix };
    enum { byPosition, byPlaying, byLfo };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        level = 0;
        state = {};
        cycle = {};
    }

    void process (Block& b, const float* k) override
    {
        const auto hz = dsp::syncedRate (k[rateHz], k[sync], b.bpm);
        const auto rise = dsp::smoothing (rate, 6), fall = dsp::smoothing (rate, 120);
        const auto sweepBy = juce::roundToInt (k[mode]);

        for (int i = 0; i < b.size; ++i)
        {
            const auto x = 0.5f * std::abs (b.channel[0][i] + b.channel[1][i]);
            level += (x > level ? rise : fall) * (x - level);
            cycle.advance (rate, hz);
            auto p = k[position];
            if (sweepBy == byPlaying)
                p += k[depth] * juce::jmin (1.0f, level * 6);
            else if (sweepBy == byLfo)
                p += k[depth] * 0.5f * cycle.sine();

            // A state variable filter, because its cutoff can move every sample without clicking.
            const auto f = 350 * std::pow (6.5f, juce::jlimit (0.0f, 1.0f, p));
            const auto g = std::tan (dsp::pi * f / (float) rate);
            const auto damping = 1 / k[resonance];
            const auto a = 1 / (1 + g * (g + damping));
            for (size_t c = 0; c < 2; ++c)
            {
                auto& s = state[c];
                const auto in = b.channel[c][i];
                const auto v1 = a * (s[0] + g * (in - s[1]));
                const auto v2 = s[1] + g * v1;
                s[0] = 2 * v1 - s[0];
                s[1] = 2 * v2 - s[1];
                const auto wet = 2.0f * v1 * std::sqrt (damping);
                b.channel[c][i] = in + k[mix] * (wet - in);
            }
        }
    }

private:
    double rate = 44100;
    float level = 0;
    dsp::Lfo cycle;
    std::array<std::array<float, 2>, 2> state {};
};

// Reads a short loop of the sound faster or slower. Two reads half a loop apart hide the jump at its end.
class Pitch final : public Effect
{
    enum { shift, fine, mix };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        for (auto& line : lines)
            line.prepare ((int) (rate * 0.1));
        phase = 0.5f;
    }

    void process (Block& b, const float* k) override
    {
        const auto window = (float) (rate * 0.05);
        const auto ratio = std::pow (2.0f, (k[shift] + k[fine] / 100) / 12);
        const auto step = (1 - ratio) / window;
        const dsp::Mix balance (k[mix]);
        const auto unshifted = std::abs (ratio - 1) < 0.0001f;

        for (int i = 0; i < b.size; ++i)
        {
            // Unshifted, it settles where only one of the reads is heard, so the two do not comb.
            phase = unshifted ? phase + 0.001f * (0.5f - phase) : phase + step;
            phase -= std::floor (phase);
            const auto other = phase < 0.5f ? phase + 0.5f : phase - 0.5f;
            const auto weight = juce::square (std::sin (dsp::pi * phase));
            for (size_t c = 0; c < 2; ++c)
            {
                auto& x = b.channel[c][i];
                lines[c].push (x);
                const auto wet = lines[c].read (2 + phase * window) * weight
                               + lines[c].read (2 + other * window) * (1 - weight);
                x = x * balance.dry + wet * balance.wet;
            }
        }
    }

private:
    double rate = 44100;
    float phase = 0.5f;
    std::array<dsp::DelayLine, 2> lines;
};
}

std::vector<EffectSpec> toneEffects()
{
    const auto band = [] (const char* key, const char* name) { return knob (key, name, -15, 15, 0, Unit::decibels); };
    return {
        { "eq", "Equalizer", Family::tone,
          { band ("bass", "Bass"), band ("lowmid", "Low mid"), band ("mid", "Mid"), band ("highmid", "High mid"),
            band ("treble", "Treble"), band ("level", "Level") },
          make<Equalizer> },
        { "wah", "Wah", Family::tone,
          { choice ("mode", "Sweep by", { "Position", "Playing", "LFO" }, 1), percent ("position", "Position", 0.25f),
            percent ("depth", "Depth", 0.7f), knob ("rate", "Rate", 0.1f, 10, 2, Unit::hertz, 2), syncChoice(),
            knob ("resonance", "Peak", 2, 12, 6), percent ("mix", "Mix", 1) },
          make<Wah> },
        { "pitch", "Pitch shifter", Family::tone,
          { knob ("shift", "Shift", -12, 12, -12, Unit::semitones, 0, 1), knob ("fine", "Fine", -50, 50, 0, Unit::cents),
            percent ("mix", "Mix", 0.4f) },
          make<Pitch> },
    };
}
}
