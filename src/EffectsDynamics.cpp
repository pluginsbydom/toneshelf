#include "Effects.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
float loudest (const Block& b, const int i)
{
    return juce::jmax (std::abs (b.channel[0][i]), std::abs (b.channel[1][i]));
}

class Gate final : public Effect
{
    enum { threshold, hold, release };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        level = gain = 0;
        held = 0;
        open = false;
    }

    void process (Block& b, const float* k) override
    {
        const auto openAt = dsp::gain (k[threshold]), closeAt = openAt * 0.5f;
        const auto fall = dsp::smoothing (rate, 8), attack = dsp::smoothing (rate, 1),
                   shut = dsp::smoothing (rate, k[release] / 3);
        const auto holdSamples = (int) (k[hold] * 0.001 * rate);

        for (int i = 0; i < b.size; ++i)
        {
            const auto x = loudest (b, i);
            level = x > level ? x : level + fall * (x - level);
            if (level > openAt || (open && level > closeAt))
            {
                open = true;
                held = holdSamples;
            }
            else if (open && --held <= 0)
            {
                open = false;
            }
            gain += (open ? attack : shut) * ((open ? 1.0f : 0.0f) - gain);
            for (auto* c : b.channel)
                c[i] *= gain;
        }
    }

private:
    double rate = 44100;
    float level = 0, gain = 0;
    int held = 0;
    bool open = false;
};

class Compressor final : public Effect
{
    enum { threshold, ratio, attack, release, makeup, mix };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        reduction = 0;
    }

    void process (Block& b, const float* k) override
    {
        constexpr float knee = 6;
        const auto slope = 1 - 1 / k[ratio];
        const auto up = dsp::smoothing (rate, k[attack]), down = dsp::smoothing (rate, k[release]);
        const auto boost = dsp::gain (k[makeup]);

        for (int i = 0; i < b.size; ++i)
        {
            const auto over = juce::Decibels::gainToDecibels (loudest (b, i)) - k[threshold];
            const auto target = over <= -knee / 2 ? 0.0f
                              : over >= knee / 2 ? slope * over
                                                 : slope * juce::square (over + knee / 2) / (2 * knee);
            reduction += (target > reduction ? up : down) * (target - reduction);
            const auto g = 1 - k[mix] + k[mix] * boost * dsp::gain (-reduction);
            for (auto* c : b.channel)
                c[i] *= g;
        }
    }

private:
    double rate = 44100;
    float reduction = 0;
};
}

std::vector<EffectSpec> dynamicsEffects()
{
    return {
        { "gate", "Noise gate", Family::dynamics,
          { knob ("threshold", "Threshold", -80, -20, -52, Unit::decibels),
            knob ("hold", "Hold", 5, 500, 40, Unit::milliseconds, 80),
            knob ("release", "Release", 10, 1000, 120, Unit::milliseconds, 150) },
          make<Gate> },
        { "compressor", "Compressor", Family::dynamics,
          { knob ("threshold", "Threshold", -50, 0, -24, Unit::decibels),
            knob ("ratio", "Ratio", 1, 20, 4, Unit::ratio, 5),
            knob ("attack", "Attack", 0.2f, 100, 8, Unit::milliseconds, 10),
            knob ("release", "Release", 20, 1000, 150, Unit::milliseconds, 200),
            knob ("makeup", "Makeup", 0, 24, 6, Unit::decibels),
            percent ("mix", "Mix", 1) },
          make<Compressor> },
    };
}
}
