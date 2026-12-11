#include "RackView.h"

namespace toneshelf
{
namespace
{
constexpr int unitHeight = 108, unitGap = 6, margin = 10;

void styleName (juce::Label& label, const juce::String& name, const juce::Colour ink)
{
    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, ink);
    label.setBorderSize ({});
    label.setInterceptsMouseClicks (false, false);
}

// The jewel lamp that switches an effect on and off.
class Lamp final : public juce::Button
{
public:
    explicit Lamp (const juce::String& title) : Button (title)
    {
        setTitle (title);
        setTooltip ("Switch on or off");
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, const bool over, bool) override
    {
        const auto area = getLocalBounds().toFloat().withSizeKeepingCentre (18, 18);
        g.setColour (palette::ink);
        g.fillEllipse (area);
        const auto lens = area.reduced (3);
        const auto lit = getToggleState();
        const auto colour = lit ? palette::jewel : palette::jewel.interpolatedWith (palette::ink, 0.75f);
        g.setGradientFill ({ colour.brighter (lit ? 0.9f : 0.1f), lens.getCentreX() - 2, lens.getY() + 2, colour,
                             lens.getRight(), lens.getBottom(), true });
        g.fillEllipse (lens);
        if (over || hasKeyboardFocus (false))
        {
            g.setColour (palette::ink);
            g.drawEllipse (area.expanded (2), 1.2f);
        }
    }
};
}

KnobView::KnobView (juce::RangedAudioParameter& parameter, const juce::String& name, const juce::String& title,
                    const juce::Colour ink, const juce::Colour body, const float initial)
    : attachment (parameter, slider)
{
    styleName (label, name, ink);
    slider.setTitle (title);
    // Set here and not only in the look and feel: the slider makes its text box before it has a parent to take
    // the look and feel from.
    slider.setColour (juce::Slider::textBoxTextColourId, ink);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, ink.withAlpha (0.65f));
    slider.setColour (juce::Slider::rotarySliderFillColourId, body);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
    slider.setRotaryParameters (juce::degreesToRadians (215.0f), juce::degreesToRadians (505.0f), true);
    slider.setDoubleClickReturnValue (true, initial);
    slider.setPaintingIsUnclipped (true);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
    setInterceptsMouseClicks (false, true);
}

void KnobView::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromTop (16));
    slider.setBounds (area);
}

ChoiceView::ChoiceView (juce::RangedAudioParameter& parameter, const juce::StringArray& options,
                        const juce::String& name, const juce::String& title, const juce::Colour ink,
                        const juce::Colour background)
    : scale ((float) (options.size() - 1) / parameter.getNormalisableRange().end),
      attachment (parameter, [this] (const float value)
      {
          box.setSelectedItemIndex (juce::roundToInt (value * scale), juce::dontSendNotification);
      })
{
    styleName (label, name, ink);
    box.addItemList (options, 1);
    box.setTitle (title);
    box.setColour (juce::ComboBox::backgroundColourId, background);
    box.setColour (juce::ComboBox::textColourId, ink);
    box.onChange = [this] { attachment.setValueAsCompleteGesture ((float) box.getSelectedItemIndex() / scale); };
    attachment.sendInitialUpdate();
    addAndMakeVisible (box);
    addAndMakeVisible (label);
    setInterceptsMouseClicks (false, true);
}

void ChoiceView::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromTop (16));
    area.removeFromBottom (16);
    box.setBounds (area.withSizeKeepingCentre (area.getWidth() - 4, 24));
}

class RackView::Unit final : public juce::Component
{
public:
    Unit (RackView& r, const Rack::Entry e)
        : entry (e), owner (r), lamp (e.spec->name + " on"),
          up (IconButton::Icon::up, "Move " + e.spec->name + " up", "Move up"),
          down (IconButton::Icon::down, "Move " + e.spec->name + " down", "Move down"),
          close (IconButton::Icon::remove, "Remove " + e.spec->name, "Remove"),
          lampAttachment (*r.processor.rack.slots[(size_t) e.slot].on, lamp)
    {
        lamp.onStateChange = [this] { repaint(); };
        addAndMakeVisible (lamp);

        const auto index = [this] { return owner.units.indexOf (this); };
        up.onClick = [this, index] { owner.processor.moveEffect (entry.slot, index() - 1); };
        down.onClick = [this, index] { owner.processor.moveEffect (entry.slot, index() + 1); };
        close.onClick = [this] { owner.processor.removeEffect (entry.slot); };
        for (auto* b : { &up, &down, &close })
        {
            b->colour = palette::ink;
            addAndMakeVisible (b);
        }

        const auto face = enamel (e.spec->family);
        for (size_t i = 0; i < e.spec->knobs.size(); ++i)
        {
            const auto& knob = e.spec->knobs[i];
            auto& parameter = *r.processor.rack.slots[(size_t) e.slot].knobs[i];
            const auto title = e.spec->name + " " + knob.name;
            juce::Component* control;
            if (knob.isChoice())
                control = new ChoiceView (parameter, knob.choices, knob.name, title, palette::ink, face.brighter (0.45f));
            else
                control = new KnobView (parameter, knob.name, title, palette::ink, palette::ink,
                                        knob.toNormalised (knob.initial));
            addAndMakeVisible (controls.add (control));
        }
        setTitle (e.spec->name);
    }

    void place (const bool first, const bool last)
    {
        up.setEnabled (! first);
        down.setEnabled (! last);
    }

    void paint (juce::Graphics& g) override
    {
        auto face = enamel (entry.spec->family);
        if (! lamp.getToggleState())
            face = face.interpolatedWith (palette::tolex, 0.5f);
        g.setColour (face);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 5);

        g.setColour (palette::ink.withAlpha (0.45f));
        for (int i = 0; i < 10; ++i)
            g.fillEllipse (10.0f + (float) (i % 2) * 6, (float) getHeight() / 2 - 14 + (float) (i / 2) * 6, 2.5f, 2.5f);

        g.setColour (palette::ink);
        g.setFont (font (21, Weight::semibold));
        g.drawFittedText (entry.spec->name, 60, 0, nameEnd - 66, getHeight(), juce::Justification::centredLeft, 2);
    }

    void resized() override
    {
        lamp.setBounds (28, getHeight() / 2 - 14, 28, 28);
        auto right = getLocalBounds().removeFromRight (34).withSizeKeepingCentre (26, 84);
        close.setBounds (right.removeFromTop (26));
        right.removeFromTop (6);
        up.setBounds (right.removeFromTop (26));
        down.setBounds (right.removeFromTop (26));

        auto area = getLocalBounds().withTrimmedLeft (nameEnd).withTrimmedRight (38).reduced (0, 9);
        const auto cell = juce::jmin (88, area.getWidth() / 7);
        for (auto* c : controls)
            c->setBounds (area.removeFromLeft (cell).reduced (2, 0));
    }

    void mouseEnter (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
        if (e.getDistanceFromDragStart() > 6 && container != nullptr && ! container->isDragAndDropActive())
            container->startDragging (Dragged::module (entry.slot), this);
    }

    const Rack::Entry entry;

private:
    static constexpr int nameEnd = 162;

    RackView& owner;
    Lamp lamp;
    IconButton up, down, close;
    juce::OwnedArray<juce::Component> controls;
    juce::ButtonParameterAttachment lampAttachment;
};

void RackView::Shelf::paint (juce::Graphics& g)
{
    if (! owner.units.isEmpty())
        return;
    g.setColour (palette::muted);
    g.setFont (font (18));
    g.drawFittedText ("The rack is empty.\nClick an effect on the left to add it, or drag it here.",
                      getLocalBounds().reduced (40), juce::Justification::centred, 3);
}

void RackView::Shelf::paintOverChildren (juce::Graphics& g)
{
    if (dropAt < 0)
        return;
    g.setColour (palette::cream);
    g.fillRoundedRectangle (juce::Rectangle<int> (margin, margin + dropAt * (unitHeight + unitGap) - unitGap / 2 - 2,
                                                  getWidth() - 2 * margin, 4).toFloat(), 2);
}

void RackView::Shelf::showDrop (const int position)
{
    if (std::exchange (dropAt, position) != position)
        repaint();
}

bool RackView::Shelf::isInterestedInDragSource (const SourceDetails& details)
{
    const Dragged dragged (details.description);
    return dragged.slot >= 0 || (dragged.effect != nullptr && owner.units.size() < maxModules);
}

void RackView::Shelf::itemDragMove (const SourceDetails& details)
{
    const auto row = (details.localPosition.y - margin + (unitHeight + unitGap) / 2) / (unitHeight + unitGap);
    showDrop (juce::jlimit (0, owner.units.size(), row));
}

void RackView::Shelf::itemDropped (const SourceDetails& details)
{
    itemDragMove (details);
    auto position = dropAt;
    showDrop (-1);

    const Dragged dragged (details.description);
    if (dragged.effect != nullptr)
    {
        owner.processor.addEffect (*dragged.effect, position);
        return;
    }
    // Taking the effect out moves everything below it up by one.
    for (int i = 0; i < juce::jmin (position, owner.units.size()); ++i)
        if (owner.units[i]->entry.slot == dragged.slot)
            --position;
    owner.processor.moveEffect (dragged.slot, position);
}

RackView::RackView (ToneShelfProcessor& p) : processor (p)
{
    viewport.setViewedComponent (&shelf, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
    processor.rack.addChangeListener (this);
    rebuild();
}

RackView::~RackView() { processor.rack.removeChangeListener (this); }

void RackView::rebuild()
{
    juce::OwnedArray<Unit> old;
    old.swapWith (units);
    for (auto& entry : processor.rack.entries())
    {
        Unit* unit = nullptr;
        for (auto* u : old)
            if (u->entry.slot == entry.slot && u->entry.spec == entry.spec)
                unit = u;
        if (unit != nullptr)
            old.removeObject (unit, false);
        else
            shelf.addAndMakeVisible (unit = new Unit (*this, entry));
        units.add (unit);
    }
    old.clear();
    layOut();
    shelf.repaint();
    if (onChange != nullptr)
        onChange (units.size());
}

void RackView::layOut()
{
    const auto height = units.size() * (unitHeight + unitGap) + 2 * margin - unitGap;
    // Leaves room for the scroll bar whether or not it shows, so that nothing shifts when it appears.
    shelf.setSize (getWidth() - viewport.getScrollBarThickness(), juce::jmax (getHeight(), height));
    for (int i = 0; i < units.size(); ++i)
    {
        units[i]->setBounds (margin, margin + i * (unitHeight + unitGap), shelf.getWidth() - margin, unitHeight);
        units[i]->place (i == 0, i == units.size() - 1);
    }
}

void RackView::scrollToEnd()
{
    rebuild();
    viewport.setViewPosition (0, juce::jmax (0, shelf.getHeight() - viewport.getHeight()));
}

void RackView::resized()
{
    viewport.setBounds (getLocalBounds());
    layOut();
}
}
