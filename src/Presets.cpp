#include "Presets.h"

namespace toneshelf::presets
{
std::vector<Preset> builtIn()
{
    const auto preset = [] (const char* name, const char* modules)
    {
        return Preset { name, juce::String ("<ToneShelf>") + modules + "</ToneShelf>", {} };
    };

    return {
        preset ("Classic crunch", R"(
            <Module type="gate" threshold="-60"/>
            <Module type="overdrive" drive="3" on="0"/>
            <Module type="amp" model="1" gain="5.5" mid="6"/>
            <Module type="cabinet" model="1"/>
            <Module type="reverb" mix="0.14" decay="1.2" size="0.35"/>)"),
        preset ("Glassy clean", R"(
            <Module type="compressor" threshold="-26" ratio="3" makeup="5"/>
            <Module type="amp" model="0" gain="3.5" mid="4" treble="6.5" presence="6"/>
            <Module type="cabinet" model="0" mic="0.65"/>
            <Module type="chorus" mix="0.35" depth="0.35"/>
            <Module type="reverb" mix="0.22" decay="2"/>)"),
        preset ("Edge of breakup", R"(
            <Module type="overdrive" drive="2" tone="6" level="3"/>
            <Module type="amp" model="0" gain="7" mid="6" treble="5.5"/>
            <Module type="cabinet" model="0"/>
            <Module type="delay" time="320" mix="0.14" feedback="0.2"/>
            <Module type="reverb" mix="0.16"/>)"),
        preset ("Tight metal rhythm", R"(
            <Module type="gate" threshold="-46" release="60" hold="20"/>
            <Module type="overdrive" drive="1" tone="7" level="8"/>
            <Module type="amp" model="2" gain="6" bass="5.5" mid="4" treble="6" presence="6"/>
            <Module type="cabinet" model="2" mic="0.6" room="0.05" lowcut="80" highcut="9000"/>)"),
        preset ("Singing lead", R"(
            <Module type="gate" threshold="-56" release="250"/>
            <Module type="overdrive" drive="4" tone="5" level="4"/>
            <Module type="amp" model="2" gain="5.5" mid="7.5" treble="5" level="-5"/>
            <Module type="cabinet" model="2" mic="0.45"/>
            <Module type="delay" mode="1" time="420" mix="0.22" feedback="0.35" tone="3500"/>
            <Module type="reverb" mix="0.2" decay="2.6"/>)"),
        preset ("Wall of fuzz", R"(
            <Module type="gate" threshold="-50"/>
            <Module type="fuzz" fuzz="8" tone="3.5" starve="0.05"/>
            <Module type="amp" model="0" gain="4" level="-6"/>
            <Module type="cabinet" model="2"/>
            <Module type="phaser" rate="0.2" mix="0.4"/>
            <Module type="reverb" mix="0.18"/>)"),
        preset ("Funk wah", R"(
            <Module type="compressor" threshold="-28" ratio="5" attack="4"/>
            <Module type="wah" mode="1" depth="0.8" position="0.15" mix="0.85" resonance="3.5"/>
            <Module type="amp" model="0" gain="5" treble="6.5" level="3"/>
            <Module type="cabinet" model="0" mic="0.7"/>
            <Module type="reverb" mix="0.1" decay="0.8" size="0.25"/>)"),
        preset ("Surf tremolo", R"(
            <Module type="amp" model="0" gain="5" treble="7" presence="6"/>
            <Module type="cabinet" model="1" mic="0.6"/>
            <Module type="tremolo" rate="6" depth="0.75"/>
            <Module type="reverb" mix="0.38" decay="2.4" damping="0.2"/>)"),
        preset ("Ambient swells", R"(
            <Module type="compressor" threshold="-30" makeup="8"/>
            <Module type="amp" model="0" gain="3"/>
            <Module type="cabinet" model="0"/>
            <Module type="chorus" mix="0.45"/>
            <Module type="delay" mode="1" sync="5" mix="0.4" feedback="0.55" tone="3000"/>
            <Module type="reverb" mix="0.5" decay="7" size="0.9" predelay="40"/>)"),
        preset ("Octave riff", R"(
            <Module type="gate" threshold="-50"/>
            <Module type="pitch" shift="-12" mix="0.4"/>
            <Module type="distortion" gain="6" filter="5"/>
            <Module type="amp" model="1" gain="4"/>
            <Module type="cabinet" model="2"/>)"),
        preset ("Empty rack", ""),
    };
}

std::unique_ptr<juce::XmlElement> Preset::read() const
{
    return file == juce::File() ? juce::parseXML (xml) : juce::parseXML (file);
}

juce::File folder()
{
    // On a Mac this is ~/Library, where an app's own files go in Application Support.
    auto data = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    data = data.getChildFile ("Application Support");
   #endif
    return data.getChildFile ("ToneShelf").getChildFile ("Presets");
}

std::vector<Preset> saved()
{
    auto files = folder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension);
    files.sort();
    std::vector<Preset> list;
    for (auto& f : files)
        list.push_back ({ f.getFileNameWithoutExtension(), {}, f });
    return list;
}
}
