#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Dsp.h"

namespace toneshelf
{
namespace
{
constexpr int largestBlock = 512;

// A knob of a slot. Its name and units are those of whichever effect is in the slot now.
class KnobParameter final : public juce::AudioParameterFloat
{
public:
    KnobParameter (const Rack& r, const int s, const int k)
        : AudioParameterFloat (juce::ParameterID { "slot" + juce::String (s + 1) + "knob" + juce::String (k + 1), 1 },
                               "Slot " + juce::String (s + 1) + " knob " + juce::String (k + 1),
                               juce::NormalisableRange<float> (0, 1), 0),
          rack (r), slot (s), index ((size_t) k)
    {
    }

    juce::String getName (const int length) const override
    {
        if (const auto* knob = spec())
            return (juce::String (slot + 1) + " " + rack.effectIn (slot)->name + " " + knob->name).substring (0, length);
        return AudioParameterFloat::getName (length);
    }

    juce::String getText (const float position, const int length) const override
    {
        if (const auto* knob = spec())
            return knob->toText (knob->fromNormalised (position));
        return juce::String (position, 2).substring (0, length);
    }

    float getValueForText (const juce::String& text) const override
    {
        if (const auto* knob = spec())
            return knob->toNormalised (knob->fromText (text));
        return text.getFloatValue();
    }

private:
    const KnobSpec* spec() const
    {
        const auto* effect = rack.effectIn (slot);
        return effect != nullptr && index < effect->knobs.size() ? &effect->knobs[index] : nullptr;
    }

    const Rack& rack;
    const int slot;
    const size_t index;
};

// Copies in what the plugin was sent, dropping anything that is not a sensible sample.
void copyClean (float* to, const float* from, const int size)
{
    for (int i = 0; i < size; ++i)
        to[i] = std::isfinite (from[i]) ? juce::jlimit (-16.0f, 16.0f, from[i]) : 0.0f;
}

void raise (std::atomic<float>& peak, const float value)
{
    if (value > peak.load (std::memory_order_relaxed))
        peak.store (value, std::memory_order_relaxed);
}
}

ToneShelfProcessor::ToneShelfProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo()))
{
    const auto level = [this] (const char* id, const char* title)
    {
        auto* p = new juce::AudioParameterFloat (
            juce::ParameterID { id, 1 }, title, { -24.0f, 24.0f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                [] (const float v, int) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; }));
        addParameter (p);
        return p;
    };

    input = level ("input", "Input");
    output = level ("output", "Output");
    addParameter (source = new juce::AudioParameterChoice (juce::ParameterID { "source", 1 }, "Guitar is on",
                                                           { "Left and right", "Left only", "Right only" }, 0));

    for (int s = 0; s < maxModules; ++s)
    {
        auto& slot = rack.slots[(size_t) s];
        auto* on = new juce::AudioParameterBool (juce::ParameterID { "slot" + juce::String (s + 1) + "on", 1 },
                                                 "Slot " + juce::String (s + 1) + " on", true);
        addParameter (on);
        slot.on = on;
        for (int k = 0; k < maxKnobs; ++k)
        {
            auto* p = new KnobParameter (rack, s, k);
            addParameter (p);
            slot.knobs[(size_t) k] = p;
        }
    }

    const auto first = presets::builtIn().front();
    apply (*first.read());
    setPresetName (first.name);
    rack.addChangeListener (this);
}

ToneShelfProcessor::~ToneShelfProcessor() { rack.removeChangeListener (this); }

bool ToneShelfProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (out == stereo && (in == stereo || in == mono)) || (out == mono && in == mono);
}

void ToneShelfProcessor::prepareToPlay (const double sampleRate, int)
{
    work.setSize (2, largestBlock);
    inputGain.reset (sampleRate, 0.02);
    outputGain.reset (sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue (dsp::gain (*input));
    outputGain.setCurrentAndTargetValue (dsp::gain (*output));
    rack.prepare (sampleRate);
}

void ToneShelfProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;

    auto bpm = 120.0;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            bpm = juce::jlimit (20.0, 999.0, position->getBpm().orFallback (120.0));

    inputGain.setTargetValue (dsp::gain (*input));
    outputGain.setTargetValue (dsp::gain (*output));
    const auto left = source->getIndex() == 2 && getTotalNumInputChannels() > 1 ? 1 : 0;
    const auto right = source->getIndex() == 1 || getTotalNumInputChannels() < 2 ? 0 : 1;

    for (int start = 0; start < buffer.getNumSamples(); start += largestBlock)
    {
        const auto size = juce::jmin (largestBlock, buffer.getNumSamples() - start);
        copyClean (work.getWritePointer (0), buffer.getReadPointer (left, start), size);
        copyClean (work.getWritePointer (1), buffer.getReadPointer (right, start), size);

        inputGain.applyGain (work, size);
        raise (inputPeak, work.getMagnitude (0, size));
        rack.process ({ work.getWritePointer (0), work.getWritePointer (1) }, size, bpm);
        outputGain.applyGain (work, size);
        raise (outputPeak, work.getMagnitude (0, size));

        if (getTotalNumOutputChannels() == 1)
        {
            buffer.copyFrom (0, start, work, 0, 0, size);
            buffer.addFrom (0, start, work, 1, 0, size);
            buffer.applyGain (0, start, size, 0.5f);
        }
        else
        {
            for (int c = 0; c < 2; ++c)
                buffer.copyFrom (c, start, work, c, 0, size);
        }
    }
}

juce::AudioProcessorEditor* ToneShelfProcessor::createEditor() { return new ToneShelfEditor (*this); }

int ToneShelfProcessor::addEffect (const EffectSpec& spec, const int position)
{
    const auto slot = rack.add (spec, position);
    edited();
    return slot;
}

void ToneShelfProcessor::moveEffect (const int slot, const int position)
{
    rack.move (slot, position);
    edited();
}

void ToneShelfProcessor::removeEffect (const int slot)
{
    rack.remove (slot);
    edited();
}

bool ToneShelfProcessor::loadPreset (const presets::Preset& preset)
{
    const auto xml = preset.read();
    if (xml == nullptr || ! apply (*xml))
        return false;
    setPresetName (preset.name);
    edited();
    return true;
}

bool ToneShelfProcessor::savePreset (const juce::File& file)
{
    juce::XmlElement xml ("ToneShelf");
    for (auto& e : rack.entries())
    {
        auto* module = xml.createNewChildElement ("Module");
        module->setAttribute ("type", e.spec->key);
        const auto& slot = rack.slots[(size_t) e.slot];
        module->setAttribute ("on", slot.on->getValue() > 0.5f ? 1 : 0);
        for (size_t i = 0; i < e.spec->knobs.size(); ++i)
            module->setAttribute (e.spec->knobs[i].key, e.spec->knobs[i].fromNormalised (slot.knobs[i]->getValue()));
    }
    if (! file.getParentDirectory().createDirectory() || ! xml.writeTo (file))
        return false;
    setPresetName (file.getFileNameWithoutExtension());
    edited();
    return true;
}

// Reads presets and saved projects. A project also says which slot each effect has, and holds every host parameter.
bool ToneShelfProcessor::apply (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("ToneShelf"))
        return false;

    std::vector<Rack::Entry> entries;
    for (auto* module : xml.getChildWithTagNameIterator ("Module"))
    {
        const auto* spec = findEffect (module->getStringAttribute ("type"));
        const auto slotNumber = module->getIntAttribute ("slot", (int) entries.size());
        if (spec == nullptr || ! juce::isPositiveAndBelow (slotNumber, maxModules))
            continue;

        entries.push_back ({ slotNumber, spec });
        auto& slot = rack.slots[(size_t) slotNumber];
        slot.on->setValueNotifyingHost (module->getBoolAttribute ("on", true) ? 1.0f : 0.0f);
        for (size_t i = 0; i < spec->knobs.size(); ++i)
        {
            const auto& knob = spec->knobs[i];
            const auto value = module->getDoubleAttribute (knob.key, knob.initial);
            slot.knobs[i]->setValueNotifyingHost (knob.toNormalised ((float) value));
        }
    }

    if (const auto* values = xml.getChildByName ("Parameters"))
        for (auto* p : getParameters())
            if (auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
                if (values->hasAttribute (parameter->paramID))
                    parameter->setValueNotifyingHost (
                        juce::jlimit (0.0f, 1.0f, (float) values->getDoubleAttribute (parameter->paramID)));

    rack.replaceAll (entries);
    return true;
}

void ToneShelfProcessor::getStateInformation (juce::MemoryBlock& out)
{
    juce::XmlElement xml ("ToneShelf");
    xml.setAttribute ("preset", presetName());
    for (auto& e : rack.entries())
    {
        auto* module = xml.createNewChildElement ("Module");
        module->setAttribute ("type", e.spec->key);
        module->setAttribute ("slot", e.slot);
    }
    auto* values = xml.createNewChildElement ("Parameters");
    for (auto* p : getParameters())
        if (auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            values->setAttribute (parameter->paramID, parameter->getValue());
    copyXmlToBinary (xml, out);
}

void ToneShelfProcessor::setStateInformation (const void* data, const int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (apply (*xml))
            setPresetName (xml->getStringAttribute ("preset"));
}

juce::String ToneShelfProcessor::presetName() const
{
    const juce::ScopedLock lock (nameLock);
    return name;
}

void ToneShelfProcessor::setPresetName (const juce::String& newName)
{
    const juce::ScopedLock lock (nameLock);
    name = newName;
}

void ToneShelfProcessor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
}

void ToneShelfProcessor::edited() { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new toneshelf::ToneShelfProcessor(); }
