#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>
#include <vector>

namespace toneshelf
{
constexpr int maxKnobs = 8;

enum class Unit { plain, decibels, hertz, milliseconds, seconds, percent, ratio, semitones, cents };

// One control of an effect. Values are in real units, such as Hz, everywhere except in the host's 0 to 1 parameters.
struct KnobSpec
{
    juce::String key, name;
    float minimum = 0, maximum = 1, initial = 0;
    Unit unit = Unit::plain;
    float centre = 0;               // the value at 12 o'clock, when it is not halfway
    float step = 0;
    juce::StringArray choices;

    bool isChoice() const { return ! choices.isEmpty(); }
    float toNormalised (float value) const;
    float fromNormalised (float normalised) const;
    juce::String toText (float value) const;
    float fromText (const juce::String&) const;

private:
    juce::NormalisableRange<float> range() const;
};

// A short stretch of stereo audio, processed in place.
struct Block
{
    std::array<float*, 2> channel;
    int size;
    double bpm;
};

class Effect
{
public:
    static constexpr int maxBlock = 32;

    virtual ~Effect() = default;
    virtual void prepare (double sampleRate) = 0;     // also silences anything still ringing
    virtual void process (Block&, const float* knobs) = 0;
};

enum class Family { dynamics, drive, amp, tone, modulation, space };
juce::String familyName (Family);

struct EffectSpec
{
    juce::String key, name;
    Family family;
    std::vector<KnobSpec> knobs;
    std::unique_ptr<Effect> (*create)();
};

// Every effect there is, in the order the browser shows them.
const std::vector<EffectSpec>& allEffects();
const EffectSpec* findEffect (const juce::String& key);

// One list per source file. Used only by allEffects().
std::vector<EffectSpec> dynamicsEffects();
std::vector<EffectSpec> driveEffects();
std::vector<EffectSpec> ampEffects();
std::vector<EffectSpec> toneEffects();
std::vector<EffectSpec> modulationEffects();
std::vector<EffectSpec> spaceEffects();

KnobSpec knob (const char* key, const char* name, float minimum, float maximum, float initial,
               Unit unit = Unit::plain, float centre = 0, float step = 0);
KnobSpec percent (const char* key, const char* name, float initial);
KnobSpec choice (const char* key, const char* name, juce::StringArray options, int initial = 0);
KnobSpec syncChoice();

template <typename T>
std::unique_ptr<Effect> make() { return std::make_unique<T>(); }
}
