#pragma once

#include "LookAndFeel.h"

namespace toneshelf
{
// What is being dragged: a new effect from the browser, or one already in the rack.
struct Dragged
{
    static juce::var newEffect (const EffectSpec& spec) { return "new:" + spec.key; }
    static juce::var module (const int slot)            { return "slot:" + juce::String (slot); }

    explicit Dragged (const juce::var& v)
    {
        const auto text = v.toString();
        if (text.startsWith ("new:"))
            effect = findEffect (text.fromFirstOccurrenceOf (":", false, false));
        else if (text.startsWith ("slot:"))
            slot = text.fromFirstOccurrenceOf (":", false, false).getIntValue();
    }

    const EffectSpec* effect = nullptr;
    int slot = -1;
};

// The list of every effect. Click one to add it, or drag it into place.
class BrowserView final : public juce::Component
{
public:
    BrowserView();

    void resized() override;
    void paint (juce::Graphics&) override;
    void setRackFull (bool);

    std::function<void (const EffectSpec&)> onAdd;

private:
    class Item;
    struct Content final : juce::Component {};

    Content content;
    juce::Viewport viewport;
    juce::OwnedArray<juce::Label> headings;
    juce::OwnedArray<juce::Component> rows;     // headings and items, from top to bottom
    juce::Array<Item*> items;
};
}
