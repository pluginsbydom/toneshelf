#pragma once

#include "RackView.h"

namespace toneshelf
{
// Shows how loud the sound is. Anything over full scale turns the top red for a while.
class Meter final : public juce::Component
{
public:
    void update (float peak);
    void paint (juce::Graphics&) override;

private:
    float decibels = -60;
    int redFor = 0;
};

class ToneShelfEditor final : public juce::AudioProcessorEditor,
                              public juce::DragAndDropContainer,
                              private juce::Timer
{
public:
    explicit ToneShelfEditor (ToneShelfProcessor&);
    ~ToneShelfEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int by);
    void load (const presets::Preset&);
    void save();

    ToneShelfProcessor& processor;
    ToneShelfLookAndFeel look;

    BrowserView browser;
    RackView rack;
    juce::TextButton presetButton;
    IconButton previous { IconButton::Icon::left, "Previous preset", "Previous preset" };
    IconButton next { IconButton::Icon::right, "Next preset", "Next preset" };
    ChoiceView source;
    KnobView input, output;
    Meter inputMeter, outputMeter;
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneShelfEditor)
};
}
