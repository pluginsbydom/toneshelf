#include "LookAndFeel.h"
#include "ToneShelfFonts.h"

namespace toneshelf
{
juce::Colour enamel (const Family family)
{
    switch (family)
    {
        case Family::dynamics:   return juce::Colour { 0xffe9e1c9 };   // Olympic white
        case Family::drive:      return juce::Colour { 0xffe36a52 };   // fiesta red
        case Family::amp:        return juce::Colour { 0xffd9b262 };   // shoreline gold
        case Family::tone:       return juce::Colour { 0xff96cbaf };   // surf green
        case Family::modulation: return juce::Colour { 0xff8bbcd9 };   // Daphne blue
        case Family::space:      return juce::Colour { 0xffe8b3b4 };   // shell pink
    }
    return palette::cream;
}

Typefaces::Typefaces()
    : medium (juce::Typeface::createSystemTypefaceFor (ToneShelfFonts::BarlowSemiCondensedMedium_ttf,
                                                       ToneShelfFonts::BarlowSemiCondensedMedium_ttfSize)),
      semibold (juce::Typeface::createSystemTypefaceFor (ToneShelfFonts::BarlowSemiCondensedSemiBold_ttf,
                                                         ToneShelfFonts::BarlowSemiCondensedSemiBold_ttfSize))
{
}

juce::Font font (const float size, const Weight weight)
{
    const juce::SharedResourcePointer<Typefaces> faces;
    return juce::FontOptions (weight == Weight::semibold ? faces->semibold : faces->medium).withHeight (size);
}

ToneShelfLookAndFeel::ToneShelfLookAndFeel()
{
    using namespace palette;
    setColour (juce::ResizableWindow::backgroundColourId, tolex);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, cream);       // the knob
    setColour (juce::Slider::rotarySliderOutlineColourId, muted);    // the marks around it
    setColour (juce::TextEditor::backgroundColourId, cream);
    setColour (juce::TextEditor::textColourId, ink);
    setColour (juce::TextEditor::highlightColourId, enamel (Family::modulation));
    setColour (juce::TextEditor::highlightedTextColourId, ink);
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::focusedOutlineColourId, ink);
    setColour (juce::CaretComponent::caretColourId, ink);
    setColour (juce::TextButton::buttonColourId, raised);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::ComboBox::backgroundColourId, raised);
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::headerTextColourId, muted);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, raised);
    setColour (juce::PopupMenu::highlightedTextColourId, cream);
    setColour (juce::TooltipWindow::backgroundColourId, cream);
    setColour (juce::TooltipWindow::textColourId, ink);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, outline);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, cream);
    setDefaultSansSerifTypeface (typefaces->medium);
}

// An amp's chicken head knob.
void ToneShelfLookAndFeel::drawRotarySlider (juce::Graphics& g, const int x, const int y, const int width,
                                             const int height, const float position, const float startAngle,
                                             const float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) / 2;
    const auto centre = area.getCentre();
    const auto marks = slider.findColour (juce::Slider::rotarySliderOutlineColourId);
    const auto body = slider.findColour (juce::Slider::rotarySliderFillColourId);

    g.setColour (marks);
    for (int i = 0; i <= 10; ++i)
    {
        const auto angle = juce::jmap ((float) i / 10, startAngle, endAngle);
        const auto size = i % 5 == 0 ? 1.5f : 1.0f;
        const auto at = centre.getPointOnCircumference (radius - 2, angle);
        g.fillEllipse (juce::Rectangle<float> (size * 2, size * 2).withCentre (at));
    }

    const auto turn = juce::AffineTransform::rotation (juce::jmap (position, startAngle, endAngle))
                          .translated (centre);
    const auto r = radius - 6;

    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillEllipse (juce::Rectangle<float> (r * 1.5f, r * 1.5f).withCentre (centre.translated (0, 2)));
    g.setColour (body.interpolatedWith (juce::Colours::black, 0.35f));
    g.fillEllipse (juce::Rectangle<float> (r * 1.5f, r * 1.5f).withCentre (centre));

    juce::Path beak;
    beak.startNewSubPath (0, -r);
    beak.cubicTo (r * 0.16f, -r * 0.72f, r * 0.34f, -r * 0.35f, r * 0.38f, 0);
    beak.cubicTo (r * 0.40f, r * 0.35f, r * 0.30f, r * 0.62f, r * 0.22f, r * 0.78f);
    beak.lineTo (-r * 0.22f, r * 0.78f);
    beak.cubicTo (-r * 0.30f, r * 0.62f, -r * 0.40f, r * 0.35f, -r * 0.38f, 0);
    beak.cubicTo (-r * 0.34f, -r * 0.35f, -r * 0.16f, -r * 0.72f, 0, -r);
    beak.closeSubPath();
    g.setColour (body);
    g.fillPath (beak, turn);

    juce::Path line;
    line.addRectangle (-1.0f, -r * 0.92f, 2.0f, r * 0.75f);
    g.setColour (body.contrasting (0.9f));
    g.fillPath (line, turn);

    if (slider.hasKeyboardFocus (true))
    {
        g.setColour (marks);
        g.drawEllipse (area.withSizeKeepingCentre (radius * 2 - 1, radius * 2 - 1), 1.0f);
    }
}

juce::Label* ToneShelfLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setJustificationType (juce::Justification::centred);
    label->setBorderSize ({});
    label->setMinimumHorizontalScale (0.8f);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return label;
}

void ToneShelfLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& colour,
                                                 const bool over, const bool down)
{
    const auto area = button.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? colour.darker (0.2f) : over ? colour.brighter (0.12f) : colour);
    g.fillRoundedRectangle (area, 4);
    if (button.hasKeyboardFocus (false))
    {
        g.setColour (palette::cream);
        g.drawRoundedRectangle (area, 4, 1);
    }
}

void ToneShelfLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont (font (16));
    g.setColour (button.findColour (juce::TextButton::textColourOffId));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (10, 0), juce::Justification::centred, 1);
}

void ToneShelfLookAndFeel::drawComboBox (juce::Graphics& g, const int width, const int height, bool, int, int, int, int,
                                         juce::ComboBox& box)
{
    const auto area = juce::Rectangle<int> (width, height).toFloat().reduced (0.5f);
    const auto text = box.findColour (juce::ComboBox::textColourId);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (area, 4);
    if (box.hasKeyboardFocus (true))
    {
        g.setColour (text);
        g.drawRoundedRectangle (area, 4, 1);
    }
    juce::Path arrow;
    const auto cx = (float) width - 10, cy = (float) height / 2;
    arrow.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
    g.setColour (text);
    g.fillPath (arrow);
}

void ToneShelfLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 22, box.getHeight());
    label.setBorderSize ({});
    label.setMinimumHorizontalScale (0.75f);
    label.setFont (getComboBoxFont (box));
}

void ToneShelfLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, const int x, const int y,
                                          const int width, const int height, const bool vertical, const int thumbStart,
                                          const int thumbSize, const bool over, const bool down)
{
    if (thumbSize <= 0)
        return;
    const auto thumb = vertical ? juce::Rectangle<int> (x, thumbStart, width, thumbSize)
                                : juce::Rectangle<int> (thumbStart, y, thumbSize, height);
    g.setColour (bar.findColour (juce::ScrollBar::thumbColourId).brighter (over || down ? 0.2f : 0.0f));
    g.fillRoundedRectangle (thumb.toFloat().reduced (2), 3);
}

void ToneShelfLookAndFeel::drawCornerResizer (juce::Graphics& g, const int width, const int height, bool, bool)
{
    g.setColour (palette::outline);
    for (int i = 4; i <= 10; i += 3)
        g.drawLine ((float) (width - i), (float) height - 2, (float) width - 2, (float) (height - i), 1);
}

IconButton::IconButton (const Icon i, const juce::String& title, const juce::String& tooltip)
    : Button (title), icon (i)
{
    setTitle (title);
    setTooltip (tooltip);
}

void IconButton::paintButton (juce::Graphics& g, const bool over, const bool down)
{
    const auto area = getLocalBounds().toFloat();
    if (over || down || hasKeyboardFocus (false))
    {
        g.setColour (colour.withAlpha (down ? 0.28f : 0.16f));
        g.fillRoundedRectangle (area, 4);
    }

    juce::Path p;
    constexpr float s = 4;
    if (icon == Icon::remove)
    {
        p.startNewSubPath (-s, -s);
        p.lineTo (s, s);
        p.startNewSubPath (s, -s);
        p.lineTo (-s, s);
    }
    else
    {
        p.startNewSubPath (-s, s / 2);
        p.lineTo (0, -s / 2);
        p.lineTo (s, s / 2);
        const auto quarters = icon == Icon::right ? 1 : icon == Icon::down ? 2 : icon == Icon::left ? 3 : 0;
        p.applyTransform (juce::AffineTransform::rotation ((float) quarters * juce::MathConstants<float>::halfPi));
    }
    g.setColour (colour.withAlpha (isEnabled() ? 1.0f : 0.3f));
    g.strokePath (p, juce::PathStrokeType (1.8f), juce::AffineTransform::translation (area.getCentre()));
}
}
