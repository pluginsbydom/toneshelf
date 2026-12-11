#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>
#include <vector>

// The building blocks the effects share.
namespace toneshelf::dsp
{
constexpr float pi = juce::MathConstants<float>::pi;

inline float gain (const float decibels) { return std::pow (10.0f, decibels / 20.0f); }

// How far a one-pole filter moves per sample to reach its target in about this time.
inline float smoothing (const double sampleRate, const float milliseconds)
{
    return 1.0f - std::exp (-1000.0f / ((float) sampleRate * juce::jmax (0.01f, milliseconds)));
}

struct OnePole
{
    void setCutoff (const double sampleRate, const float hz)
    {
        amount = 1.0f - std::exp (-2.0f * pi * juce::jmin (hz, (float) sampleRate * 0.45f) / (float) sampleRate);
    }

    float low (const float x)  { return state += amount * (x - state); }
    float high (const float x) { return x - low (x); }

    float amount = 1, state = 0;
};

// RBJ cookbook filters, stereo.
struct Biquad
{
    void lowPass (const double sr, const float hz, const float q)   { pass (sr, hz, q, false); }
    void highPass (const double sr, const float hz, const float q)  { pass (sr, hz, q, true); }

    void peak (const double sr, const float hz, const float q, const float decibels)
    {
        const auto [c, alpha] = angle (sr, hz, q);
        const auto a = std::pow (10.0f, decibels / 40);
        set (1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a);
    }

    void lowShelf (const double sr, const float hz, const float decibels)  { shelf (sr, hz, decibels, 1); }
    void highShelf (const double sr, const float hz, const float decibels) { shelf (sr, hz, decibels, -1); }

    float process (const int channel, const float x)
    {
        auto& s = state[(size_t) channel];
        const auto y = b0 * x + s[0];
        s[0] = b1 * x - a1 * y + s[1];
        s[1] = b2 * x - a2 * y;
        return y;
    }

    void reset() { state = {}; }

private:
    static std::pair<float, float> angle (const double sr, const float hz, const float q)
    {
        const auto w = 2 * pi * juce::jlimit (10.0f, (float) sr * 0.45f, hz) / (float) sr;
        return { std::cos (w), std::sin (w) / (2 * q) };
    }

    void pass (const double sr, const float hz, const float q, const bool high)
    {
        const auto [c, alpha] = angle (sr, hz, q);
        const auto edge = high ? 1 + c : 1 - c;
        set (edge / 2, high ? -edge : edge, edge / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    void shelf (const double sr, const float hz, const float decibels, const float sign)
    {
        const auto [cosine, alpha] = angle (sr, hz, 0.7071f);
        const auto c = sign * cosine;
        const auto a = std::pow (10.0f, decibels / 40);
        const auto r = 2 * std::sqrt (a) * alpha;
        set (a * (a + 1 - (a - 1) * c + r), sign * 2 * a * (a - 1 - (a + 1) * c), a * (a + 1 - (a - 1) * c - r),
             a + 1 + (a - 1) * c + r, -sign * 2 * (a - 1 + (a + 1) * c), a + 1 + (a - 1) * c - r);
    }

    void set (const float n0, const float n1, const float n2, const float d0, const float d1, const float d2)
    {
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }

    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<std::array<float, 2>, 2> state {};
};

struct DelayLine
{
    void prepare (const int maxDelay)
    {
        buffer.assign ((size_t) juce::nextPowerOfTwo (maxDelay + 8), 0.0f);
        mask = (int) buffer.size() - 1;
        head = 0;
    }

    void push (const float x)
    {
        head = (head + 1) & mask;
        buffer[(size_t) head] = x;
    }

    // Reads this many samples behind the last push. Between samples it draws a Hermite curve.
    float read (float delay) const
    {
        delay = juce::jlimit (1.0f, (float) mask - 4.0f, delay);
        const auto whole = (int) delay;
        const auto f = delay - (float) whole;
        const auto at = [this] (const int d) { return buffer[(size_t) ((head - d) & mask)]; };
        const auto y0 = at (whole - 1), y1 = at (whole), y2 = at (whole + 1), y3 = at (whole + 2);
        const auto c1 = 0.5f * (y2 - y0);
        const auto c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3;
        const auto c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

private:
    std::vector<float> buffer;
    int mask = 0, head = 0;
};

struct Lfo
{
    void advance (const double sampleRate, const float hz)
    {
        phase += (float) (hz / sampleRate);
        phase -= std::floor (phase);
    }

    float sine (const float offset = 0) const { return std::sin (2 * pi * (phase + offset)); }

    float phase = 0;
};

// A saturating curve that bends the two halves of the wave differently, as a tube does.
inline float tube (const float x) { return x >= 0 ? std::tanh (x) : 1.25f * std::tanh (0.8f * x); }

// Keeps the dry signal whole up to halfway, then fades it out.
struct Mix
{
    explicit Mix (const float mix) : dry (juce::jmin (1.0f, 2 - 2 * mix)), wet (juce::jmin (1.0f, 2 * mix)) {}
    float dry, wet;
};

// The length of a syncChoice() setting in seconds, or 0 when it is off.
inline float syncSeconds (const float choice, const double bpm)
{
    constexpr std::array beats { 0.0, 4.0, 2.0, 1.5, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };
    return (float) (beats[(size_t) juce::jlimit (0, (int) beats.size() - 1, juce::roundToInt (choice))] * 60.0 / bpm);
}

inline float syncedRate (const float hz, const float choice, const double bpm)
{
    const auto seconds = syncSeconds (choice, bpm);
    return seconds > 0 ? 1 / seconds : hz;
}

// Runs a distortion at four times the sample rate, so that it does not fold harmonics back as noise.
class Oversampled
{
public:
    void prepare (const double sampleRate, const int blockSize)
    {
        rate = sampleRate * 4;
        oversampling.initProcessing ((size_t) blockSize);
        oversampling.reset();
    }

    template <typename Function>
    void process (std::array<float*, 2>& channels, const int size, Function&& function)
    {
        juce::dsp::AudioBlock<float> block (channels.data(), 2, (size_t) size);
        auto up = oversampling.processSamplesUp (block);
        for (size_t c = 0; c < 2; ++c)
        {
            auto* data = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                data[i] = function (c, data[i]);
        }
        oversampling.processSamplesDown (block);
    }

    double rate = 0;

private:
    juce::dsp::Oversampling<float> oversampling { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
};
}
