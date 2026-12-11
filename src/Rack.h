#pragma once

#include "Effects.h"
#include <atomic>

namespace toneshelf
{
constexpr int maxModules = 12;

// The host parameters of one slot.
struct SlotParameters
{
    std::array<juce::RangedAudioParameter*, maxKnobs> knobs {};
    juce::RangedAudioParameter* on = nullptr;
};

// The effects in use and the order they play in. Each keeps the slot it was given, and so the host parameters of that
// slot, wherever it is moved: automation follows the effect and not its position.
//
// Edits come from any thread but the audio thread, and reach it as a whole new chain. The sound dips for a few
// milliseconds at the change, so that it does not click. Sends a change message after every edit.
class Rack final : public juce::ChangeBroadcaster
{
public:
    struct Entry
    {
        int slot;
        const EffectSpec* spec;
    };

    std::vector<Entry> entries() const;
    const EffectSpec* effectIn (int slot) const { return specs[(size_t) slot]; }

    // Both positions count from the top of the rack. Returns the slot taken, or -1 when the rack is full.
    int add (const EffectSpec&, int position);
    void move (int slot, int position);
    void remove (int slot);
    void replaceAll (const std::vector<Entry>&);

    void prepare (double sampleRate);
    void process (std::array<float*, 2> channels, int size, double bpm);

    std::array<SlotParameters, maxModules> slots;

private:
    struct Module
    {
        Module (Entry, double sampleRate);
        void process (Block&, const SlotParameters&, double sampleRate);

        Entry entry;
        std::unique_ptr<Effect> effect;
        std::array<float, maxKnobs> positions {};   // where each knob is on its way to where the parameter is
        float wet = 0;
        bool started = false;
    };

    using Chain = std::vector<std::shared_ptr<Module>>;

    Chain::iterator find (int slot);
    void publish();
    void processBlock (Block&);

    mutable juce::CriticalSection editLock;     // never taken by the audio thread
    Chain modules;
    std::array<std::atomic<const EffectSpec*>, maxModules> specs {};
    double rate = 44100;

    juce::SpinLock handover;                    // the audio thread only tries it
    Chain pending, retired;
    std::atomic<bool> hasPending { false };

    Chain playing;                              // audio thread only
    float fade = 1;
};
}
