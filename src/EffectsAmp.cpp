#include "Effects.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
class Amp final : public Effect
{
    enum { model, gain, bass, mid, treble, presence, level };

    struct Voice
    {
        float tightness;         // Hz below which the first stage loses bass
        float gainLow, gainHigh; // dB at each end of the gain knob
        size_t stages;
        float midHz, trim;
    };

    static constexpr std::array<Voice, 3> voices { {
        { 50, 0, 26, 1, 450, 0.50f },      // clean
        { 90, 8, 36, 2, 650, 0.26f },      // crunch
        { 140, 16, 48, 3, 750, 0.20f },    // lead
    } };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        oversampled.prepare (sampleRate, maxBlock);
        for (auto* f : { &low, &middle, &high, &air })
            f->reset();
        coupling = {};
        rounding = {};
        dc = {};
        for (auto& p : dc)
            p.setCutoff (rate, 18);
    }

    void process (Block& b, const float* k) override
    {
        const auto& voice = voices[(size_t) juce::roundToInt (k[model])];
        const auto first = dsp::gain (juce::jmap (k[gain] / 10, voice.gainLow, voice.gainHigh));
        for (size_t c = 0; c < 2; ++c)
            for (size_t s = 0; s < maxStages; ++s)
            {
                coupling[c][s].setCutoff (oversampled.rate, s == 0 ? voice.tightness : 40.0f);
                rounding[c][s].setCutoff (oversampled.rate, s == 0 ? 11000.0f : 7500.0f);
            }

        oversampled.process (b.channel, b.size, [&] (const size_t c, float x)
        {
            x *= first;
            for (size_t s = 0; s < voice.stages; ++s)
            {
                if (s > 0)
                    x *= 2.4f;
                x = rounding[c][s].low (dsp::tube (coupling[c][s].high (x)));
            }
            return x;
        });

        low.lowShelf (rate, 130, (k[bass] - 5) * 2.6f);
        middle.peak (rate, voice.midHz, 0.7f, (k[mid] - 5) * 2.4f);
        high.highShelf (rate, 2000, (k[treble] - 5) * 2.4f);
        air.highShelf (rate, 4200, (k[presence] - 5) * 2.0f);
        const auto output = voice.trim * dsp::gain (k[level]);

        for (size_t c = 0; c < 2; ++c)
            for (int i = 0; i < b.size; ++i)
            {
                auto x = dc[c].high (b.channel[c][i]);
                x = high.process ((int) c, middle.process ((int) c, low.process ((int) c, x)));
                b.channel[c][i] = air.process ((int) c, 1.6f * std::tanh (x / 1.6f)) * output;
            }
    }

private:
    static constexpr size_t maxStages = 3;
    double rate = 44100;
    dsp::Oversampled oversampled;
    dsp::Biquad low, middle, high, air;
    std::array<std::array<dsp::OnePole, maxStages>, 2> coupling, rounding;
    std::array<dsp::OnePole, 2> dc;
};

class Cabinet final : public Effect
{
    enum { model, mic, room, lowCut, highCut, level };

    struct Voice
    {
        float resonanceHz, resonanceDb, dipHz, dipDb, biteHz, biteDb, topHz;
    };

    static constexpr std::array<Voice, 3> voices { {
        { 125, 3, 420, -2, 2300, 4, 5600 },      // open 1x12
        { 110, 4, 480, -3, 2700, 5, 5200 },      // 2x12
        { 95, 5, 400, -4.5f, 3100, 6, 4700 },    // closed 4x12
    } };

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        for (auto& f : filters)
            f.reset();
        for (auto& line : reflections)
            line.prepare ((int) (rate * 0.05));
    }

    void process (Block& b, const float* k) override
    {
        const auto& v = voices[(size_t) juce::roundToInt (k[model])];
        const auto brightness = k[mic];   // 0 is the edge of the speaker, 1 its centre
        const auto topHz = v.topHz * (0.65f + 0.5f * brightness);
        filters[0].highPass (rate, v.resonanceHz * 0.65f, 0.8f);
        filters[1].peak (rate, v.resonanceHz, 1.1f, v.resonanceDb);
        filters[2].peak (rate, v.dipHz, 0.8f, v.dipDb);
        filters[3].peak (rate, v.biteHz, 1.2f, v.biteDb * (brightness * 1.6f - 0.4f));
        filters[4].lowPass (rate, topHz, 0.9f);
        filters[5].lowPass (rate, topHz * 1.15f, 0.7f);
        filters[6].highPass (rate, k[lowCut], 0.7071f);
        filters[7].lowPass (rate, k[highCut], 0.7071f);
        const auto output = dsp::gain (k[level]);

        constexpr std::array<std::array<float, 3>, 2> times { { { 7.3f, 13.1f, 23.9f }, { 8.9f, 15.7f, 27.1f } } };
        for (size_t c = 0; c < 2; ++c)
            for (int i = 0; i < b.size; ++i)
            {
                auto x = b.channel[c][i];
                for (auto& f : filters)
                    x = f.process ((int) c, x);
                reflections[c].push (x);
                auto bounced = 0.0f;
                for (size_t t = 0; t < times[c].size(); ++t)
                    bounced += reflections[c].read (times[c][t] * 0.001f * (float) rate) * (0.6f - 0.15f * (float) t);
                b.channel[c][i] = (x + k[room] * 0.8f * bounced) * output;
            }
    }

private:
    double rate = 44100;
    std::array<dsp::Biquad, 8> filters;
    std::array<dsp::DelayLine, 2> reflections;
};
}

std::vector<EffectSpec> ampEffects()
{
    return {
        { "amp", "Amplifier", Family::amp,
          { choice ("model", "Channel", { "Clean", "Crunch", "Lead" }, 1), knob ("gain", "Gain", 0, 10, 5),
            knob ("bass", "Bass", 0, 10, 5), knob ("mid", "Mid", 0, 10, 5), knob ("treble", "Treble", 0, 10, 5),
            knob ("presence", "Presence", 0, 10, 5), knob ("level", "Level", -24, 12, 0, Unit::decibels) },
          make<Amp> },
        { "cabinet", "Cabinet", Family::amp,
          { choice ("model", "Speaker", { "Open 1x12", "2x12", "4x12" }, 1), percent ("mic", "Mic", 0.5f),
            percent ("room", "Room", 0.15f), knob ("lowcut", "Low cut", 20, 400, 60, Unit::hertz, 100),
            knob ("highcut", "High cut", 2000, 16000, 12000, Unit::hertz, 6000),
            knob ("level", "Level", -24, 12, 0, Unit::decibels) },
          make<Cabinet> },
    };
}
}
