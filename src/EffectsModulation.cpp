#include "Effects.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
// How far the right channel's sweep runs behind the left's.
float rightOffset (const size_t channel, const float width) { return channel == 1 ? 0.5f * width : 0.0f; }

class Chorus final : public Effect
{
    enum { rateHz, depth, width, mix };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        cycle = {};
        for (auto& line : lines)
            line.prepare ((int) (rate * 0.05));
    }

    void process (Block& b, const float* k) override
    {
        const dsp::Mix balance (k[mix]);
        const auto ms = (float) rate * 0.001f;
        for (int i = 0; i < b.size; ++i)
        {
            cycle.advance (rate, k[rateHz]);
            for (size_t c = 0; c < 2; ++c)
            {
                auto& x = b.channel[c][i];
                lines[c].push (x);
                const auto offset = rightOffset (c, k[width]);
                const auto wet = 0.6f * (lines[c].read (ms * (9 + 5 * k[depth] * cycle.sine (offset)))
                                         + lines[c].read (ms * (14 + 6 * k[depth] * cycle.sine (offset + 0.33f))));
                x = x * balance.dry + wet * balance.wet;
            }
        }
    }

private:
    double rate = 44100;
    dsp::Lfo cycle;
    std::array<dsp::DelayLine, 2> lines;
};

class Flanger final : public Effect
{
    enum { rateHz, sync, depth, feedback, width, mix };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        cycle = {};
        last = {};
        for (auto& line : lines)
            line.prepare ((int) (rate * 0.02));
    }

    void process (Block& b, const float* k) override
    {
        const dsp::Mix balance (k[mix]);
        const auto hz = dsp::syncedRate (k[rateHz], k[sync], b.bpm);
        for (int i = 0; i < b.size; ++i)
        {
            cycle.advance (rate, hz);
            for (size_t c = 0; c < 2; ++c)
            {
                auto& x = b.channel[c][i];
                const auto sweep = 0.5f + 0.5f * cycle.sine (rightOffset (c, k[width]));
                lines[c].push (x + std::tanh (last[c] * k[feedback]));
                last[c] = lines[c].read ((float) rate * 0.001f * (0.6f + 6 * k[depth] * sweep));
                x = x * balance.dry + last[c] * balance.wet;
            }
        }
    }

private:
    double rate = 44100;
    dsp::Lfo cycle;
    std::array<float, 2> last {};
    std::array<dsp::DelayLine, 2> lines;
};

class Phaser final : public Effect
{
    enum { rateHz, sync, depth, feedback, width, mix };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        cycle = {};
        last = {};
        stages = {};
    }

    void process (Block& b, const float* k) override
    {
        const dsp::Mix balance (k[mix]);
        const auto hz = dsp::syncedRate (k[rateHz], k[sync], b.bpm);
        for (int i = 0; i < b.size; ++i)
        {
            cycle.advance (rate, hz);
            for (size_t c = 0; c < 2; ++c)
            {
                const auto f = 700 * std::pow (4.0f, k[depth] * cycle.sine (rightOffset (c, k[width])));
                const auto t = std::tan (dsp::pi * f / (float) rate);
                const auto a = (t - 1) / (t + 1);
                auto& x = b.channel[c][i];
                auto y = x + std::tanh (last[c] * k[feedback]);
                for (auto& s : stages[c])
                {
                    const auto out = a * y + s;
                    s = y - a * out;
                    y = out;
                }
                last[c] = y;
                x = x * balance.dry + y * balance.wet;
            }
        }
    }

private:
    double rate = 44100;
    dsp::Lfo cycle;
    std::array<float, 2> last {};
    std::array<std::array<float, 6>, 2> stages {};
};

class Tremolo final : public Effect
{
    enum { rateHz, sync, depth, shape, pan };
    enum { sine, triangle, square };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        cycle = {};
        level.fill (1);
    }

    void process (Block& b, const float* k) override
    {
        const auto hz = dsp::syncedRate (k[rateHz], k[sync], b.bpm);
        const auto soften = dsp::smoothing (rate, 2);
        const auto which = juce::roundToInt (k[shape]);
        for (int i = 0; i < b.size; ++i)
        {
            cycle.advance (rate, hz);
            for (size_t c = 0; c < 2; ++c)
            {
                auto p = cycle.phase + rightOffset (c, k[pan]);
                p -= std::floor (p);
                const auto wave = which == sine ? 0.5f + 0.5f * std::cos (2 * dsp::pi * p)
                                : which == triangle ? std::abs (1 - 2 * p)
                                                    : (p < 0.5f ? 1.0f : 0.0f);
                level[c] += soften * (1 - k[depth] * (1 - wave) - level[c]);
                b.channel[c][i] *= level[c];
            }
        }
    }

private:
    double rate = 44100;
    dsp::Lfo cycle;
    std::array<float, 2> level { 1, 1 };
};

KnobSpec rateKnob (const float initial) { return knob ("rate", "Rate", 0.05f, 12, initial, Unit::hertz, 1.5f); }
}

std::vector<EffectSpec> modulationEffects()
{
    return {
        { "chorus", "Chorus", Family::modulation,
          { rateKnob (0.8f), percent ("depth", "Depth", 0.4f), percent ("width", "Width", 0.7f),
            percent ("mix", "Mix", 0.4f) },
          make<Chorus> },
        { "flanger", "Flanger", Family::modulation,
          { rateKnob (0.3f), syncChoice(), percent ("depth", "Depth", 0.6f),
            knob ("feedback", "Feedback", -0.95f, 0.95f, 0.6f, Unit::percent), percent ("width", "Width", 0.3f),
            percent ("mix", "Mix", 0.5f) },
          make<Flanger> },
        { "phaser", "Phaser", Family::modulation,
          { rateKnob (0.5f), syncChoice(), percent ("depth", "Depth", 0.8f),
            knob ("feedback", "Feedback", 0, 0.95f, 0.4f, Unit::percent), percent ("width", "Width", 0.3f),
            percent ("mix", "Mix", 0.5f) },
          make<Phaser> },
        { "tremolo", "Tremolo", Family::modulation,
          { rateKnob (5), syncChoice(), percent ("depth", "Depth", 0.7f),
            choice ("shape", "Shape", { "Sine", "Triangle", "Square" }), percent ("pan", "Pan", 0) },
          make<Tremolo> },
    };
}
}
