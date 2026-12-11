#include "BrowserView.h"

namespace toneshelf
{
class BrowserView::Item final : public juce::Button
{
public:
    explicit Item (const EffectSpec& s) : Button (s.name), spec (s) { setTitle ("Add " + s.name); }

    void paintButton (juce::Graphics& g, const bool over, const bool down) override
    {
        const auto area = getLocalBounds().reduced (8, 1);
        if (isEnabled() && (over || down || hasKeyboardFocus (false)))
        {
            g.setColour (down ? palette::outline : palette::raised);
            g.fillRoundedRectangle (area.toFloat(), 4);
        }
        const auto strength = isEnabled() ? 1.0f : 0.4f;
        g.setColour (enamel (spec.family).withAlpha (strength));
        g.fillRoundedRectangle (area.withWidth (10).reduced (0, 7).translated (8, 0).toFloat(), 2);
        g.setColour (palette::cream.withAlpha (strength));
        g.setFont (font (16));
        g.drawText (spec.name, area.withTrimmedLeft (28), juce::Justification::centredLeft);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isEnabled() && e.getDistanceFromDragStart() > 6)
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
                if (! container->isDragAndDropActive())
                {
                    container->startDragging (Dragged::newEffect (spec), this);
                    setState (buttonNormal);    // so that letting go does not also count as a click
                    return;
                }
        Button::mouseDrag (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() <= 6)
            Button::mouseUp (e);
        else
            setState (buttonNormal);
    }

    const EffectSpec& spec;
};

BrowserView::BrowserView()
{
    auto first = true;
    auto family = Family::dynamics;
    for (auto& spec : allEffects())
    {
        if (std::exchange (first, false) || spec.family != family)
        {
            family = spec.family;
            auto* heading = new juce::Label ({}, familyName (family));
            heading->setColour (juce::Label::textColourId, palette::muted);
            heading->setBorderSize ({ 0, 16, 0, 0 });
            heading->setJustificationType (juce::Justification::bottomLeft);
            rows.add (heading);
            content.addAndMakeVisible (heading);
        }
        auto* item = new Item (spec);
        item->onClick = [this, item] { onAdd (item->spec); };
        rows.add (item);
        items.add (item);
        content.addAndMakeVisible (item);
    }
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
}

void BrowserView::setRackFull (const bool full)
{
    for (auto* item : items)
    {
        item->setEnabled (! full);
        item->setTooltip (full ? "The rack is full. Remove an effect to add another." : juce::String());
    }
}

void BrowserView::paint (juce::Graphics& g) { g.fillAll (palette::panel); }

void BrowserView::resized()
{
    viewport.setBounds (getLocalBounds());
    auto y = 0;
    for (auto* row : rows)
    {
        const auto height = dynamic_cast<Item*> (row) != nullptr ? 26 : 28;
        row->setBounds (0, y, getWidth(), height);
        y += height;
    }
    content.setSize (getWidth(), y + 10);
}
}
