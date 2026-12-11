#include "Effects.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
class Delay final : public Effect
{
    enum { mode, time, sync, feedback, tone, mix };
    static constexpr float longest = 4;

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        length = 0;
        for (auto& line : lines)
            line.prepare ((int) ((float) rate * longest));
        dark = thin = {};
        for (auto& f : thin)
            f.setCutoff (rate, 70);
    }

    void process (Block& b, const float* k) override
    {
        const auto synced = dsp::syncSeconds (k[sync], b.bpm);
        const auto seconds = synced > 0 ? synced : k[time] * 0.001f;
        const auto target = juce::jmin (longest - 0.01f, seconds) * (float) rate;
        if (length == 0)
            length = target;
        const auto glide = dsp::smoothing (rate, 120);
        const dsp::Mix balance (k[mix]);
        const auto pingPong = k[mode] > 0.5f;
        for (auto& f : dark)
            f.setCutoff (rate, k[tone]);

        for (int i = 0; i < b.size; ++i)
        {
            length += glide * (target - length);
            const std::array echo { lines[0].read (length - 1), lines[1].read (length - 1) };
            const std::array in { b.channel[0][i], b.channel[1][i] };
            for (size_t c = 0; c < 2; ++c)
            {
                // Ping pong goes in at the left, crosses to the right, and loses level on the way back.
                const auto crossing = pingPong && c == 1;
                const auto source = ! pingPong ? in[c] : crossing ? 0.0f : 0.5f * (in[0] + in[1]);
                const auto back = thin[c].high (dark[c].low (echo[pingPong ? 1 - c : c]));
                lines[c].push (source + std::tanh (crossing ? back : back * k[feedback]));
                b.channel[c][i] = in[c] * balance.dry + echo[c] * balance.wet;
            }
        }
    }

private:
    double rate = 44100;
    float length = 0;
    std::array<dsp::DelayLine, 2> lines;
    std::array<dsp::OnePole, 2> dark, thin;
};

// Eight delays that all feed each other.
class Reverb final : public Effect
{
    enum { size, decay, damping, preDelay, mix };
    static constexpr size_t count = 8;

public:
    void prepare (const double sampleRate) override
    {
        rate = sampleRate;
        scale = 0;
        wobble = {};
        for (auto& line : lines)
            line.prepare ((int) (rate * 0.15));
        for (auto& side : diffusers)
            for (auto& line : side)
                line.prepare ((int) (rate * 0.02));
        for (auto& line : before)
            line.prepare ((int) (rate * 0.25));
        dark = {};
        thin = {};
        for (auto& f : thin)
            f.setCutoff (rate, 90);
    }

    void process (Block& b, const float* k) override
    {
        constexpr std::array<float, count> times { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.3f, 73.1f };
        constexpr std::array<std::array<float, 4>, 2> diffuseTimes { { { 4.77f, 3.59f, 12.73f, 9.31f },
                                                                      { 4.91f, 3.41f, 12.31f, 9.67f } } };
        const auto target = 0.35f + 1.25f * k[size];
        if (scale == 0)
            scale = target;
        const auto glide = dsp::smoothing (rate, 200);
        const dsp::Mix balance (k[mix]);
        const auto ms = (float) rate * 0.001f;
        std::array<float, count> keep;
        for (size_t l = 0; l < count; ++l)
        {
            keep[l] = std::pow (10.0f, -3 * times[l] * 0.001f * target / k[decay]);
            dark[l].setCutoff (rate, 16000 * std::pow (0.075f, k[damping]));
        }

        for (int i = 0; i < b.size; ++i)
        {
            scale += glide * (target - scale);
            wobble.advance (rate, 0.7f);

            std::array<float, 2> in;
            for (size_t c = 0; c < 2; ++c)
            {
                before[c].push (thin[c].high (b.channel[c][i]));
                auto x = before[c].read (1 + k[preDelay] * ms);
                for (size_t d = 0; d < diffusers[c].size(); ++d)
                {
                    auto& line = diffusers[c][d];
                    const auto old = line.read (diffuseTimes[c][d] * ms);
                    const auto fed = x + 0.65f * old;
                    line.push (fed);
                    x = old - 0.65f * fed;
                }
                in[c] = x;
            }

            std::array<float, count> out;
            auto sum = 0.0f;
            for (size_t l = 0; l < count; ++l)
            {
                const auto sway = 0.12f * ms * wobble.sine ((float) l / (float) count);
                out[l] = dark[l].low (lines[l].read (times[l] * ms * scale + sway)) * keep[l];
                sum += out[l];
            }
            for (size_t l = 0; l < count; ++l)
                lines[l].push (in[l & 1] + out[l] - sum * (2.0f / (float) count));

            for (size_t c = 0; c < 2; ++c)
            {
                const auto wet = 0.45f * (out[c] - out[c + 2] + out[c + 4] - out[c + 6]);
                b.channel[c][i] = b.channel[c][i] * balance.dry + wet * balance.wet;
            }
        }
    }

private:
    double rate = 44100;
    float scale = 0;
    dsp::Lfo wobble;
    std::array<dsp::DelayLine, count> lines;
    std::array<dsp::OnePole, count> dark;
    std::array<std::array<dsp::DelayLine, 4>, 2> diffusers;
    std::array<dsp::DelayLine, 2> before;
    std::array<dsp::OnePole, 2> thin;
};
}

std::vector<EffectSpec> spaceEffects()
{
    return {
        { "delay", "Delay", Family::space,
          { choice ("mode", "Type", { "Stereo", "Ping pong" }),
            knob ("time", "Time", 20, 1500, 380, Unit::milliseconds, 400), syncChoice(),
            knob ("feedback", "Feedback", 0, 0.95f, 0.35f, Unit::percent),
            knob ("tone", "Tone", 600, 16000, 4500, Unit::hertz, 3500), percent ("mix", "Mix", 0.25f) },
          make<Delay> },
        { "reverb", "Reverb", Family::space,
          { percent ("size", "Size", 0.5f), knob ("decay", "Decay", 0.2f, 12, 1.8f, Unit::seconds, 2.5f),
            percent ("damping", "Damping", 0.4f), knob ("predelay", "Pre-delay", 0, 200, 15, Unit::milliseconds, 40),
            percent ("mix", "Mix", 0.2f) },
          make<Reverb> },
    };
}
}
