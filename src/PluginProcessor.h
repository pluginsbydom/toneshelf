#pragma once

#include "Rack.h"
#include "Presets.h"

namespace toneshelf
{
class ToneShelfProcessor final : public juce::AudioProcessor, private juce::ChangeListener
{
public:
    ToneShelfProcessor();
    ~ToneShelfProcessor() override;

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ToneShelf"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // What the editor does to the rack. These also tell the host that the project has unsaved changes.
    int addEffect (const EffectSpec&, int position = maxModules);
    void moveEffect (int slot, int position);
    void removeEffect (int slot);
    bool loadPreset (const presets::Preset&);
    bool savePreset (const juce::File&);

    juce::String presetName() const;

    Rack rack;
    juce::AudioParameterFloat* input = nullptr;
    juce::AudioParameterFloat* output = nullptr;
    juce::AudioParameterChoice* source = nullptr;

    // The loudest sample since the editor last looked.
    std::atomic<float> inputPeak { 0 }, outputPeak { 0 };

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void edited();
    bool apply (const juce::XmlElement&);
    void setPresetName (const juce::String&);

    juce::AudioBuffer<float> work;
    juce::SmoothedValue<float> inputGain, outputGain;
    mutable juce::CriticalSection nameLock;
    juce::String name;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneShelfProcessor)
};
}
