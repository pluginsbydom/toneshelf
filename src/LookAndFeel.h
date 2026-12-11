#pragma once

#include "Effects.h"

namespace toneshelf
{
// The case is dark amp covering. Each family of effects has a guitar's enamel color.
namespace palette
{
inline const juce::Colour tolex   { 0xff1c2b2c };
inline const juce::Colour panel   { 0xff263839 };
inline const juce::Colour raised  { 0xff34494a };
inline const juce::Colour outline { 0xff4b6364 };
inline const juce::Colour cream   { 0xfff4ecd6 };
inline const juce::Colour muted   { 0xffb3c2bd };
inline const juce::Colour ink     { 0xff15201f };
inline const juce::Colour jewel   { 0xffe2382b };
}

juce::Colour enamel (Family);

enum class Weight { medium, semibold };
juce::Font font (float size, Weight = Weight::medium);

struct Typefaces
{
    Typefaces();
    juce::Typeface::Ptr medium, semibold;
};

class ToneShelfLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ToneShelfLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position, float startAngle,
                           float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getLabelFont (juce::Label&) override { return font (13.0f); }

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (14.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return font (15.0f); }

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    void drawCornerResizer (juce::Graphics&, int width, int height, bool over, bool dragging) override;

private:
    juce::SharedResourcePointer<Typefaces> typefaces;
};

// A small button that is only a picture.
class IconButton final : public juce::Button
{
public:
    enum class Icon { up, down, left, right, remove };

    IconButton (Icon, const juce::String& title, const juce::String& tooltip);
    void paintButton (juce::Graphics&, bool over, bool down) override;

    juce::Colour colour = palette::cream;

private:
    Icon icon;
};
}
