#include "Effects.h"

namespace toneshelf
{
juce::NormalisableRange<float> KnobSpec::range() const
{
    juce::NormalisableRange<float> r { minimum, maximum, isChoice() ? 1.0f : step };
    if (centre > minimum && centre < maximum)
        r.setSkewForCentre (centre);
    return r;
}

float KnobSpec::toNormalised (const float value) const
{
    return range().convertTo0to1 (juce::jlimit (minimum, maximum, value));
}

float KnobSpec::fromNormalised (const float normalised) const
{
    const auto r = range();
    return r.snapToLegalValue (r.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, normalised)));
}

juce::String KnobSpec::toText (const float value) const
{
    if (isChoice())
        return choices[juce::roundToInt (value)];

    const auto number = [] (const float v, const int decimals)
    {
        return decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
    };

    switch (unit)
    {
        case Unit::decibels:     return (value >= 0.05f && minimum < 0 && maximum > 0 ? "+" : "")
                                        + number (std::abs (value) < 0.05f ? 0.0f : value, 1) + " dB";
        case Unit::hertz:        return value >= 1000 ? number (value / 1000, 1) + " kHz"
                                                      : number (value, value < 20 ? 2 : 0) + " Hz";
        case Unit::milliseconds: return number (value, value < 10 ? 1 : 0) + " ms";
        case Unit::seconds:      return number (value, 1) + " s";
        case Unit::percent:      return number (value * 100, 0) + "%";
        case Unit::ratio:        return number (value, 1) + ":1";
        case Unit::semitones:    return (value > 0 ? "+" : "") + number (value, 0) + " st";
        case Unit::cents:        return (value > 0.5f ? "+" : "") + number (value, 0) + " ct";
        case Unit::plain:        break;
    }
    return number (value, 1);
}

float KnobSpec::fromText (const juce::String& text) const
{
    if (isChoice())
        return (float) juce::jmax (0, choices.indexOf (text.trim(), true));

    const auto value = text.getFloatValue();
    if (unit == Unit::percent)
        return value / 100;
    if (unit == Unit::hertz && text.containsIgnoreCase ("k"))
        return value * 1000;
    return value;
}

juce::String familyName (const Family family)
{
    switch (family)
    {
        case Family::dynamics:   return "Dynamics";
        case Family::drive:      return "Drive";
        case Family::amp:        return "Amp";
        case Family::tone:       return "Tone";
        case Family::modulation: return "Modulation";
        case Family::space:      return "Delay and reverb";
    }
    return {};
}

KnobSpec knob (const char* key, const char* name, const float minimum, const float maximum, const float initial,
               const Unit unit, const float centre, const float step)
{
    return { key, name, minimum, maximum, initial, unit, centre, step, {} };
}

KnobSpec percent (const char* key, const char* name, const float initial)
{
    return knob (key, name, 0, 1, initial, Unit::percent);
}

KnobSpec choice (const char* key, const char* name, juce::StringArray options, const int initial)
{
    const auto last = (float) options.size() - 1;
    return { key, name, 0, last, (float) initial, Unit::plain, 0, 1, std::move (options) };
}

KnobSpec syncChoice()
{
    return choice ("sync", "Sync", { "Off", "1/1", "1/2", "1/4D", "1/4", "1/8D", "1/8", "1/8T", "1/16" });
}

const std::vector<EffectSpec>& allEffects()
{
    static const auto all = []
    {
        std::vector<EffectSpec> list;
        for (auto& part : { dynamicsEffects(), driveEffects(), ampEffects(), toneEffects(), modulationEffects(),
                            spaceEffects() })
            list.insert (list.end(), part.begin(), part.end());
        for ([[maybe_unused]] auto& spec : list)
            jassert ((int) spec.knobs.size() <= maxKnobs);
        return list;
    }();
    return all;
}

const EffectSpec* findEffect (const juce::String& key)
{
    for (auto& spec : allEffects())
        if (spec.key == key)
            return &spec;
    return nullptr;
}
}
