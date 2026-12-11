#pragma once

#include <JuceHeader.h>

// A preset is XML that lists the effects from top to bottom, with knobs in real units. Knobs left out keep their
// starting value.
namespace toneshelf::presets
{
struct Preset
{
    juce::String name;
    std::unique_ptr<juce::XmlElement> read() const;     // null when the file is gone or damaged
    juce::String xml;       // a built-in preset
    juce::File file;        // one the user saved
};

constexpr auto extension = ".toneshelf";

std::vector<Preset> builtIn();
std::vector<Preset> saved();
juce::File folder();
}
