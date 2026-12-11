#include "Effects.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
struct StereoPole
{
    void reset() { for (auto& p : pole) p.state = 0; }
    void setCutoff (const double rate, const float hz) { for (auto& p : pole) p.setCutoff (rate, hz); }
    dsp::OnePole& operator[] (const size_t c) { return pole[c]; }
    std::array<dsp::OnePole, 2> pole;
};

class Drive : public Effect
{
public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        oversampled.prepare (sampleRate, maxBlock);
        for (auto* p : { &input, &dc, &toneLow, &toneHigh })
            p->reset();
        dc.setCutoff (rate, 18);
    }

protected:
    template <typename Function>
    void finish (Block& b, const float levelDb, Function&& tone)
    {
        const auto level = dsp::gain (levelDb);
        for (size_t c = 0; c < 2; ++c)
            for (int i = 0; i < b.size; ++i)
                b.channel[c][i] = tone (c, dc[c].high (b.channel[c][i])) * level;
    }

    double rate = 44100;
    dsp::Oversampled oversampled;
    StereoPole input, dc, toneLow, toneHigh;
};

// Only the part above the bass is clipped, and the clean sound stays underneath. Pushes an amp without mud.
class Overdrive final : public Drive
{
    enum { drive, tone, level };

public:
    void process (Block& b, const float* k) override
    {
        input.setCutoff (oversampled.rate, 720);
        const auto boost = dsp::gain (6 + k[drive] * 3.8f);
        oversampled.process (b.channel, b.size, [&] (const size_t c, const float x)
        {
            return 0.6f * x + 0.28f * dsp::tube (input[c].high (x) * boost);
        });
        toneLow.setCutoff (rate, 800 * std::pow (9.0f, k[tone] / 10));
        finish (b, k[level], [&] (const size_t c, const float x) { return toneLow[c].low (x); });
    }
};

class Distortion final : public Drive
{
    enum { gain, filter, level };

public:
    void process (Block& b, const float* k) override
    {
        input.setCutoff (oversampled.rate, 110);
        const auto boost = dsp::gain (14 + k[gain] * 4.2f);
        oversampled.process (b.channel, b.size, [&] (const size_t c, const float x)
        {
            const auto y = input[c].high (x) * boost;
            return 0.26f * y / std::cbrt (1 + std::abs (y * y * y));
        });
        toneLow.setCutoff (rate, 600 * std::pow (20.0f, k[filter] / 10));
        finish (b, k[level], [&] (const size_t c, const float x) { return toneLow[c].low (x); });
    }
};

class Fuzz final : public Drive
{
    enum { fuzz, tone, starve, level };

public:
    void process (Block& b, const float* k) override
    {
        input.setCutoff (oversampled.rate, 60);
        const auto boost = dsp::gain (30 + k[fuzz] * 3.2f);
        const auto bias = k[starve] * 0.9f;
        const auto floor = k[starve] * 0.012f;
        oversampled.process (b.channel, b.size, [&] (const size_t c, const float x)
        {
            const auto y = input[c].high (x);
            const auto kept = std::copysign (juce::jmax (0.0f, std::abs (y) - floor), y);
            return 0.15f * (std::tanh (kept * boost + bias) - std::tanh (bias));
        });
        toneLow.setCutoff (rate, 420);
        toneHigh.setCutoff (rate, 1100);
        const auto blend = k[tone] / 10;
        finish (b, k[level], [&] (const size_t c, const float x)
        {
            return 1.4f * ((1 - blend) * toneLow[c].low (x) + blend * toneHigh[c].high (x));
        });
    }
};
}

std::vector<EffectSpec> driveEffects()
{
    return {
        { "overdrive", "Overdrive", Family::drive,
          { knob ("drive", "Drive", 0, 10, 4), knob ("tone", "Tone", 0, 10, 6),
            knob ("level", "Level", -24, 18, 0, Unit::decibels) },
          make<Overdrive> },
        { "distortion", "Distortion", Family::drive,
          { knob ("gain", "Gain", 0, 10, 5), knob ("filter", "Filter", 0, 10, 6),
            knob ("level", "Level", -24, 18, 0, Unit::decibels) },
          make<Distortion> },
        { "fuzz", "Fuzz", Family::drive,
          { knob ("fuzz", "Fuzz", 0, 10, 6), knob ("tone", "Tone", 0, 10, 4), percent ("starve", "Starve", 0.1f),
            knob ("level", "Level", -24, 18, 0, Unit::decibels) },
          make<Fuzz> },
    };
}
}
