// Checks what a player hears and what a saved project gets back.

#include "../src/PluginProcessor.h"

#include <complex>
#include <iostream>

using namespace toneshelf;

namespace
{
constexpr double rate = 48000;
using Audio = juce::AudioBuffer<float>;

Audio tone (const float hz, const double seconds, const float level)
{
    Audio a (2, (int) (seconds * rate));
    for (int i = 0; i < a.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c)
            a.setSample (c, i, level * std::sin (juce::MathConstants<float>::twoPi * hz * (float) i / (float) rate));
    return a;
}

Audio silence (const double seconds)
{
    Audio a (2, (int) (seconds * rate));
    a.clear();
    return a;
}

// Decaying plucks of a low E string and its harmonics.
Audio guitar (const double seconds)
{
    auto a = silence (seconds);
    for (int i = 0; i < a.getNumSamples(); ++i)
    {
        const auto t = (float) (i % (int) (rate / 2)) / (float) rate;
        auto x = 0.0f;
        for (int h = 1; h <= 8; ++h)
            x += std::sin (juce::MathConstants<float>::twoPi * 82.4f * (float) h * t) / (float) h;
        for (int c = 0; c < 2; ++c)
            a.setSample (c, i, 0.2f * x * std::exp (-4 * t));
    }
    return a;
}

float rms (const Audio& a, const double from = 0, const double to = 1e9)
{
    const auto start = (int) (from * rate), end = juce::jmin (a.getNumSamples(), (int) (juce::jmin (to, 1e4) * rate));
    return a.getRMSLevel (0, start, end - start);
}

float biggestStep (const Audio& a, const double from, const double to)
{
    auto step = 0.0f;
    for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
        step = juce::jmax (step, std::abs (a.getSample (0, i) - a.getSample (0, i - 1)));
    return step;
}

bool finite (const Audio& a)
{
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            if (! std::isfinite (a.getSample (c, i)))
                return false;
    return true;
}

// A plugin with nothing in its rack.
struct Player
{
    explicit Player (const double sampleRate = rate)
    {
        plugin.rack.replaceAll ({});
        plugin.setRateAndBufferSizeDetails (sampleRate, 256);
        plugin.prepareToPlay (sampleRate, 256);
    }

    int add (const char* key, const std::vector<std::pair<const char*, double>>& knobs = {})
    {
        const auto& spec = *findEffect (key);
        const auto slot = plugin.addEffect (spec);
        for (auto& [knob, value] : knobs)
            set (slot, knob, (float) value);
        return slot;
    }

    void set (const int slot, const juce::String& name, const float value)
    {
        const auto& knobs = plugin.rack.effectIn (slot)->knobs;
        for (size_t i = 0; i < knobs.size(); ++i)
            if (knobs[i].key == name)
                plugin.rack.slots[(size_t) slot].knobs[i]->setValueNotifyingHost (knobs[i].toNormalised (value));
    }

    void turnOn (const int slot, const bool on) { plugin.rack.slots[(size_t) slot].on->setValueNotifyingHost (on ? 1.0f : 0.0f); }

    // Lets an edit reach the audio, then plays this.
    Audio play (const Audio& in)
    {
        auto lead = silence (1);
        run (lead);
        auto out = in;
        run (out);
        return out;
    }

    void run (Audio& a)
    {
        for (int start = 0; start < a.getNumSamples(); start += 256)
        {
            Audio block (a.getArrayOfWritePointers(), 2, start, juce::jmin (256, a.getNumSamples() - start));
            juce::MidiBuffer midi;
            plugin.processBlock (block, midi);
        }
    }

    ToneShelfProcessor plugin;
};

struct Tests final : juce::UnitTest
{
    Tests() : UnitTest ("ToneShelf") {}

    void runTest() override
    {
        beginTest ("An empty rack leaves the sound alone");
        {
            Player p;
            const auto in = guitar (0.5);
            const auto out = p.play (in);
            for (int i = 0; i < in.getNumSamples(); ++i)
                if (in.getSample (0, i) != out.getSample (0, i))
                    return expect (false, "sample " + juce::String (i) + " changed");
        }

        beginTest ("Every effect changes the sound, and does nothing when switched off");
        for (auto& spec : allEffects())
        {
            Player p;
            const auto slot = p.add (spec.key.toRawUTF8());
            if (spec.key == "eq")
                p.set (slot, "mid", 9);
            const auto in = guitar (0.5);
            auto difference = [&in] (Audio out)
            {
                out.addFrom (0, 0, in, 0, 0, in.getNumSamples(), -1.0f);
                return rms (out);
            };
            expectGreaterThan (difference (p.play (in)), 0.002f, spec.name);
            p.turnOn (slot, false);
            expectEquals (difference (p.play (in)), 0.0f, spec.name + " off");
        }

        beginTest ("Every effect stays stable at the ends of its knobs, at any sample rate");
        for (auto& spec : allEffects())
            for (const auto sampleRate : { 22050.0, 44100.0, 192000.0 })
                for (const auto setting : { 0, 1, 2, 3 })
                {
                    Player p (sampleRate);
                    const auto slot = p.add (spec.key.toRawUTF8());
                    for (size_t i = 0; i < spec.knobs.size(); ++i)
                        p.plugin.rack.slots[(size_t) slot].knobs[i]->setValueNotifyingHost (
                            setting < 2 ? (float) setting : (float) ((i + (size_t) setting) % 2));
                    auto loud = tone (110, 1.0, 1.0f);
                    p.run (loud);
                    const auto which = spec.name + " " + juce::String (sampleRate) + " setting " + juce::String (setting);
                    expect (finite (loud), which);
                    expectLessThan (loud.getMagnitude (0, loud.getNumSamples()), 60.0f, which);
                }

        beginTest ("The sound dies away after the playing stops");
        for (auto& spec : allEffects())
        {
            Player p;
            p.add (spec.key.toRawUTF8());
            p.play (guitar (1));
            expectLessThan (rms (p.play (silence (12)), 11), 0.0001f, spec.name);
        }

        beginTest ("The order of the effects matters");
        {
            const auto in = guitar (0.5);
            Player p;
            const auto fuzz = p.add ("fuzz");
            p.add ("wah");
            const auto before = rms (p.play (in));
            p.plugin.moveEffect (fuzz, 1);
            expect (p.plugin.rack.entries()[1].slot == fuzz);
            expectGreaterThan (std::abs (rms (p.play (in)) - before), 0.005f);
        }

        beginTest ("Moving an effect keeps its knobs and its automation");
        {
            Player p;
            const auto drive = p.add ("overdrive", { { "drive", 9 } });
            p.add ("reverb");
            p.add ("delay");
            p.plugin.moveEffect (drive, 2);
            const auto last = p.plugin.rack.entries().back();
            expect (last.spec->key == "overdrive" && last.slot == drive);
            expect (p.plugin.rack.slots[(size_t) drive].knobs[0]->getName (100) == "1 Overdrive Drive");
            expect (p.plugin.rack.slots[(size_t) drive].knobs[0]->getCurrentValueAsText() == "9.0");
        }

        beginTest ("The rack holds twelve effects and refuses a thirteenth");
        {
            Player p;
            for (int i = 0; i < maxModules; ++i)
                expect (p.add ("eq") >= 0);
            expectEquals (p.plugin.addEffect (*findEffect ("eq")), -1);
            p.plugin.removeEffect (4);
            expectEquals (p.plugin.addEffect (*findEffect ("eq")), 4);
        }

        beginTest ("Changing the rack while playing does not click");
        {
            Player p;
            p.add ("eq", { { "level", 12 } });
            auto a = tone (110, 0.2, 0.2f);
            p.run (a);
            p.plugin.removeEffect (0);
            auto b = tone (110, 0.2, 0.2f);
            // Carry the wave on from where the first stretch ended.
            p.run (b);
            const auto steady = biggestStep (a, 0.05, 0.15);
            expectLessThan (biggestStep (b, 0.001, 0.15), steady * 1.5f);
            expect (std::abs (b.getSample (0, 0) - a.getSample (0, a.getNumSamples() - 1)) < 0.05f);
            expectWithinAbsoluteError (rms (b, 0.1), 0.2f / std::sqrt (2.0f), 0.005f);
        }

        beginTest ("The gate silences noise and lets playing through");
        {
            Player p;
            p.add ("gate", { { "threshold", -40 } });
            expectLessThan (rms (p.play (tone (200, 1, 0.003f)), 0.5), 0.00001f);
            expectWithinAbsoluteError (rms (p.play (tone (200, 1, 0.2f)), 0.5), 0.2f / std::sqrt (2.0f), 0.002f);
        }

        beginTest ("The compressor turns down what is over its threshold by its ratio");
        {
            Player p;
            p.add ("compressor", { { "threshold", -30 }, { "ratio", 4 }, { "makeup", 0 }, { "release", 1000 }, { "attack", 0.2f } });
            const auto change = juce::Decibels::gainToDecibels (
                rms (p.play (tone (1000, 2, 1.0f)), 1.5) / rms (p.play (tone (1000, 2, 0.1f)), 1.5));
            expectWithinAbsoluteError (change, 5.0f, 0.5f);   // 20 dB over the threshold comes out as 5
        }

        beginTest ("The delay repeats at its time, or at the song's tempo");
        for (const auto synced : { false, true })
        {
            Player p;
            p.add ("delay", { { "time", 300 }, { "sync", synced ? 4.0f : 0.0f }, { "mix", 0.5f }, { "feedback", 0 }, { "tone", 16000 } });
            auto in = silence (1);
            in.setSample (0, 0, 1);
            const auto out = p.play (in);
            auto loudest = 100;
            for (int i = 100; i < out.getNumSamples(); ++i)
                if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, loudest)))
                    loudest = i;
            // A host that gives no tempo counts as 120 BPM, where a quarter note lasts half a second.
            expectWithinAbsoluteError ((double) loudest / rate, synced ? 0.5 : 0.3, 0.001);
        }

        beginTest ("Ping pong bounces from left to right");
        {
            Player p;
            p.add ("delay", { { "mode", 1 }, { "time", 200 }, { "mix", 1 }, { "feedback", 0.5f } });
            auto in = silence (1);
            for (int i = 0; i < 100; ++i)
                for (int c = 0; c < 2; ++c)
                    in.setSample (c, i, 0.5f);
            const auto out = p.play (in);
            const auto side = [&out] (const int c, const double at) { return out.getMagnitude (c, (int) (at * rate) - 200, 600); };
            expect (side (0, 0.2) > 0.1f && side (1, 0.2) < 0.001f, "first on the left");
            expect (side (1, 0.4) > 0.1f && side (0, 0.4) < 0.001f, "then on the right");
            expect (side (0, 0.6) > 0.02f && side (1, 0.6) < 0.001f, "then on the left again");
        }

        beginTest ("The pitch shifter moves a note by the interval it says");
        for (const auto semitones : { -12.0f, 7.0f, 12.0f })
        {
            Player p;
            p.add ("pitch", { { "shift", semitones }, { "mix", 1 } });
            const auto out = p.play (tone (440, 2, 0.5f));
            const auto strength = [&out] (const float hz)
            {
                std::complex<double> sum;
                for (int i = (int) rate / 2; i < out.getNumSamples(); ++i)
                    sum += (double) out.getSample (0, i) * std::polar (1.0, juce::MathConstants<double>::twoPi * hz * i / rate);
                return std::abs (sum);
            };
            // The loop it plays can nudge the pitch by a few Hz, so look for the peak around the interval.
            const auto expected = 440 * std::pow (2.0f, semitones / 12);
            auto near = 0.0;
            for (int d = -15; d <= 15; ++d)
                near = juce::jmax (near, strength (expected + (float) d));
            expectGreaterThan (near, 8 * strength (440), juce::String (semitones));
        }

        beginTest ("A reverb rings for as long as its decay says");
        {
            const auto drop = [] (const float decay)
            {
                Player p;
                p.add ("reverb", { { "decay", decay }, { "mix", 1 }, { "damping", 0 }, { "predelay", 0 } });
                p.play (guitar (1));
                const auto out = p.play (silence (2));
                return juce::Decibels::gainToDecibels (rms (out, 0.2, 0.4) / juce::jmax (1e-9f, rms (out, 1.2, 1.4)));
            };
            // 60 dB over the decay time.
            expectWithinAbsoluteError (drop (2), 30.0f, 7.0f);
            expectWithinAbsoluteError (drop (6), 10.0f, 4.0f);
        }

        beginTest ("Every built-in preset plays at a usable level");
        for (auto& preset : presets::builtIn())
        {
            Player p;
            expect (p.plugin.loadPreset (preset), preset.name);
            const auto in = guitar (2);
            const auto started = juce::Time::getHighResolutionTicks();
            const auto out = p.play (in);
            const auto cpu = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - started) / 3.0;
            const auto change = juce::Decibels::gainToDecibels (rms (out, 0.5) / rms (in, 0.5));
            const auto peak = juce::Decibels::gainToDecibels (out.getMagnitude (0, out.getNumSamples()));
            std::cout << "  " << preset.name.paddedRight (' ', 20) << " level " << juce::String (change, 1) << " dB, peak "
                      << juce::String (peak, 1) << " dBFS, " << juce::String (cpu * 100, 1) << "% of one core\n";
            expect (change > -9 && change < 9, preset.name + " level");
            expect (peak < 0, preset.name + " peak");
        }

        beginTest ("Every preset knob exists");
        for (auto& preset : presets::builtIn())
        {
            const auto xml = preset.read();
            for (auto* module : xml->getChildIterator())
            {
                const auto* spec = findEffect (module->getStringAttribute ("type"));
                if (spec == nullptr)
                {
                    expect (false, preset.name + " " + module->getStringAttribute ("type"));
                    continue;
                }
                for (int a = 0; a < module->getNumAttributes(); ++a)
                {
                    const auto attribute = module->getAttributeName (a);
                    expect (attribute == "type" || attribute == "on"
                                || std::any_of (spec->knobs.begin(), spec->knobs.end(), [&attribute] (auto& k) { return k.key == attribute; }),
                            preset.name + " " + attribute);
                }
            }
        }

        beginTest ("A reopened project sounds the same");
        {
            Player saved;
            const auto first = saved.add ("overdrive", { { "drive", 7 } });
            saved.add ("amp", { { "model", 2 }, { "gain", 8 } });
            const auto off = saved.add ("delay", { { "time", 250 } });
            saved.add ("cabinet");
            saved.plugin.removeEffect (off);
            saved.add ("tremolo", { { "sync", 6 } });
            saved.plugin.moveEffect (first, 2);
            saved.turnOn (first, false);
            *saved.plugin.output = -6;

            juce::MemoryBlock state;
            saved.plugin.getStateInformation (state);
            Player opened;
            opened.add ("reverb");
            opened.plugin.setStateInformation (state.getData(), (int) state.getSize());

            const auto a = saved.plugin.rack.entries(), b = opened.plugin.rack.entries();
            expectEquals ((int) b.size(), (int) a.size());
            for (size_t i = 0; i < juce::jmin (a.size(), b.size()); ++i)
                expect (a[i].slot == b[i].slot && a[i].spec == b[i].spec);
            for (int i = 0; i < saved.plugin.getParameters().size(); ++i)
                expectWithinAbsoluteError (opened.plugin.getParameters()[i]->getValue(),
                                           saved.plugin.getParameters()[i]->getValue(), 0.0001f);
        }

        beginTest ("A saved preset loads as it was");
        {
            const juce::TemporaryFile file (presets::extension);
            Player saved;
            saved.add ("fuzz", { { "fuzz", 3 } });
            saved.turnOn (saved.add ("wah", { { "rate", 4 } }), false);
            expect (saved.plugin.savePreset (file.getFile()));
            Player opened;
            expect (opened.plugin.loadPreset ({ "Mine", {}, file.getFile() }));
            expectEquals ((int) opened.plugin.rack.entries().size(), 2);
            expect (opened.plugin.rack.slots[0].knobs[0]->getCurrentValueAsText() == "3.0");
            expect (opened.plugin.rack.slots[1].knobs[3]->getCurrentValueAsText() == "4.00 Hz");
            expect (opened.plugin.rack.slots[1].on->getValue() < 0.5f);
        }

        beginTest ("A damaged preset or project changes nothing");
        {
            Player p;
            p.add ("fuzz");
            expect (! p.plugin.loadPreset ({ "Broken", "<nonsense", {} }));
            p.plugin.setStateInformation ("garbage", 7);
            expectEquals ((int) p.plugin.rack.entries().size(), 1);
        }

        beginTest ("The guitar can be taken from one side of the input");
        {
            Player p;
            *p.plugin.source = 1;
            auto in = tone (200, 0.3, 0.2f);
            in.clear (1, 0, in.getNumSamples());
            const auto out = p.play (in);
            expectGreaterThan (out.getRMSLevel (1, 0, out.getNumSamples()), 0.1f);
        }
    }
};
}

// The stock runner logs only to a debugger.
struct Runner final : juce::UnitTestRunner
{
    void logMessage (const juce::String& message) override { std::cout << message << std::endl; }
};

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    Tests tests;
    Runner runner;
    runner.setAssertOnFailure (false);
    runner.runTests ({ &tests });
    auto failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;
    return failures == 0 ? 0 : 1;
}
