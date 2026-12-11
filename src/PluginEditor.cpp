#include "PluginEditor.h"

namespace toneshelf
{
namespace
{
constexpr int headerHeight = 88, browserWidth = 188;
constexpr int refreshRate = 30;

KnobView levelKnob (juce::AudioParameterFloat& parameter, const juce::String& name)
{
    return { parameter, name, name + " level", palette::cream, palette::cream, 0 };
}

std::vector<presets::Preset> allPresets()
{
    auto list = presets::builtIn();
    for (auto& p : presets::saved())
        list.push_back (p);
    return list;
}

void warn (const juce::String& title, const juce::String& message, juce::Component* parent)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::NoIcon)
                                      .withTitle (title).withMessage (message).withButton ("OK")
                                      .withAssociatedComponent (parent), nullptr);
}
}

void Meter::update (const float peak)
{
    const auto before = decibels;
    decibels = juce::jmax (juce::Decibels::gainToDecibels (peak, -60.0f), decibels - 1.5f, -60.0f);
    const auto wasRed = redFor > 0;
    redFor = peak > 1 ? refreshRate * 2 : juce::jmax (0, redFor - 1);
    if (std::abs (before - decibels) > 0.01f || wasRed != (redFor > 0))
        repaint();
}

void Meter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (palette::tolex);
    g.fillRoundedRectangle (area, 2);
    const auto level = juce::jlimit (0.0f, 1.0f, (decibels + 60) / 60);
    g.setColour (enamel (Family::tone));
    g.fillRoundedRectangle (area.removeFromBottom (area.getHeight() * level), 2);
    if (redFor > 0)
    {
        g.setColour (palette::jewel);
        g.fillRoundedRectangle (getLocalBounds().toFloat().removeFromTop (6), 2);
    }
}

ToneShelfEditor::ToneShelfEditor (ToneShelfProcessor& p)
    : AudioProcessorEditor (p), processor (p), rack (p),
      source (*p.source, p.source->choices, "Guitar is on", "Guitar is on", palette::cream, palette::raised),
      input (levelKnob (*p.input, "Input")), output (levelKnob (*p.output, "Output"))
{
    setLookAndFeel (&look);

    browser.onAdd = [this] (const EffectSpec& spec)
    {
        processor.addEffect (spec);
        rack.scrollToEnd();
    };
    rack.onChange = [this] (const int count) { browser.setRackFull (count >= maxModules); };
    browser.setRackFull (processor.rack.entries().size() >= (size_t) maxModules);

    presetButton.setTitle ("Presets");
    presetButton.setTooltip ("Load or save a preset");
    presetButton.onClick = [this] { showPresetMenu(); };
    previous.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };

    for (auto* c : std::initializer_list<juce::Component*> { &browser, &rack, &presetButton, &previous, &next, &source,
                                                             &input, &output, &inputMeter, &outputMeter })
        addAndMakeVisible (c);

    timerCallback();
    startTimerHz (refreshRate);
    setResizable (true, true);
    setResizeLimits (960, 400, 1500, 1500);
    setSize (1000, 688);
}

ToneShelfEditor::~ToneShelfEditor() { setLookAndFeel (nullptr); }

void ToneShelfEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette::tolex);
    g.setColour (palette::panel);
    g.fillRect (0, 0, getWidth(), headerHeight);
    g.setColour (palette::cream);
    g.setFont (font (30, Weight::semibold));
    g.drawText ("ToneShelf", 18, 0, browserWidth, headerHeight, juce::Justification::centredLeft);
}

void ToneShelfEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (headerHeight).withTrimmedLeft (browserWidth).reduced (10, 6);

    const auto level = [&header] (KnobView& knob, Meter& meter)
    {
        meter.setBounds (header.removeFromRight (8).reduced (0, 6));
        header.removeFromRight (4);
        knob.setBounds (header.removeFromRight (78));
        header.removeFromRight (10);
    };
    level (output, outputMeter);
    level (input, inputMeter);
    source.setBounds (header.removeFromRight (136));
    header.removeFromRight (20);

    auto preset = header.withSizeKeepingCentre (header.getWidth(), 34);
    previous.setBounds (preset.removeFromLeft (28));
    next.setBounds (preset.removeFromRight (28));
    presetButton.setBounds (preset.reduced (4, 0));

    browser.setBounds (area.removeFromLeft (browserWidth));
    rack.setBounds (area);
}

void ToneShelfEditor::timerCallback()
{
    inputMeter.update (processor.inputPeak.exchange (0));
    outputMeter.update (processor.outputPeak.exchange (0));
    const auto name = processor.presetName();
    presetButton.setButtonText (name.isEmpty() ? "Presets" : name);
    presetButton.setTitle ("Preset: " + presetButton.getButtonText());
}

void ToneShelfEditor::load (const presets::Preset& preset)
{
    if (! processor.loadPreset (preset))
        warn ("Could not load " + preset.name, "The preset file is missing or damaged.", this);
}

void ToneShelfEditor::stepPreset (const int by)
{
    const auto list = allPresets();
    const auto name = processor.presetName();
    const auto current = std::find_if (list.begin(), list.end(), [&name] (auto& p) { return p.name == name; });
    const auto count = (int) list.size();
    const auto index = current == list.end() ? (by > 0 ? -1 : 0) : (int) (current - list.begin());
    load (list[(size_t) ((index + by + count) % count)]);
}

void ToneShelfEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto addAll = [this, &menu] (const std::vector<presets::Preset>& list)
    {
        for (auto& preset : list)
            menu.addItem (preset.name, true, preset.name == processor.presetName(), [this, preset] { load (preset); });
    };

    menu.addSectionHeader ("Built in");
    addAll (presets::builtIn());
    if (const auto own = presets::saved(); ! own.empty())
    {
        menu.addSectionHeader ("Yours");
        addAll (own);
    }
    menu.addSeparator();
    menu.addItem ("Save preset...", [this] { save(); });
    menu.addItem ("Show preset folder", []
    {
        presets::folder().createDirectory();
        presets::folder().startAsProcess();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton).withDeletionCheck (*this)
                            .withMinimumWidth (presetButton.getWidth()));
}

void ToneShelfEditor::save()
{
    presets::folder().createDirectory();
    chooser = std::make_unique<juce::FileChooser> (
        "Save preset", presets::folder().getChildFile ("My preset").withFileExtension (presets::extension),
        juce::String ("*") + presets::extension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& c)
    {
        const auto file = c.getResult();
        if (file != juce::File() && ! processor.savePreset (file.withFileExtension (presets::extension)))
            warn ("Could not save the preset", "Check that you can write to " + file.getParentDirectory().getFullPathName() + ".", this);
    });
}
}
