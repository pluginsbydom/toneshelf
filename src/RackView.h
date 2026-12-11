#pragma once

#include "BrowserView.h"
#include "PluginProcessor.h"

namespace toneshelf
{
// A knob with its name above and its value below.
class KnobView final : public juce::Component
{
public:
    KnobView (juce::RangedAudioParameter&, const juce::String& name, const juce::String& title, juce::Colour ink,
              juce::Colour body, float initial);
    void resized() override;

private:
    juce::Label label;
    juce::Slider slider { juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow };
    juce::SliderParameterAttachment attachment;
};

// A list to pick from, with its name above.
class ChoiceView final : public juce::Component
{
public:
    ChoiceView (juce::RangedAudioParameter&, const juce::StringArray& options, const juce::String& name,
                const juce::String& title, juce::Colour ink, juce::Colour background);
    void resized() override;

private:
    juce::Label label;
    juce::ComboBox box;
    float scale;        // from the parameter's value to a position in the list
    juce::ParameterAttachment attachment;
};

// The effects in the rack. The sound goes through them from top to bottom.
class RackView final : public juce::Component, private juce::ChangeListener
{
public:
    explicit RackView (ToneShelfProcessor&);
    ~RackView() override;

    void resized() override;
    void scrollToEnd();

    std::function<void (int moduleCount)> onChange;

private:
    class Unit;

    class Shelf final : public juce::Component, public juce::DragAndDropTarget
    {
    public:
        explicit Shelf (RackView& r) : owner (r) {}
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragMove (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override { showDrop (-1); }
        void itemDropped (const SourceDetails&) override;

    private:
        void showDrop (int position);
        RackView& owner;
        int dropAt = -1;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
    void rebuild();
    void layOut();

    ToneShelfProcessor& processor;
    juce::OwnedArray<Unit> units;
    Shelf shelf { *this };
    juce::Viewport viewport;
};
}
