#include "Rack.h"
#include "Dsp.h"

namespace toneshelf
{
Rack::Module::Module (const Entry e, const double sampleRate) : entry (e), effect (e.spec->create())
{
    effect->prepare (sampleRate);
}

void Rack::Module::process (Block& b, const SlotParameters& parameters, const double sampleRate)
{
    const auto target = parameters.on->getValue() > 0.5f ? 1.0f : 0.0f;
    const auto glide = 1 - std::pow (1 - dsp::smoothing (sampleRate, 12), (float) b.size);

    std::array<float, maxKnobs> values {};
    for (size_t i = 0; i < entry.spec->knobs.size(); ++i)
    {
        const auto& knob = entry.spec->knobs[i];
        const auto position = parameters.knobs[i]->getValue();
        const auto jumps = ! started || knob.isChoice() || knob.step > 0;
        positions[i] += (jumps ? 1 : glide) * (position - positions[i]);
        values[i] = knob.fromNormalised (positions[i]);
    }
    if (! std::exchange (started, true))
        wet = target;

    // It keeps running while switched off, so that switching it on does not play an old echo.
    std::array<std::array<float, Effect::maxBlock>, 2> dry;
    for (size_t c = 0; c < 2; ++c)
        std::copy_n (b.channel[c], b.size, dry[c].data());

    effect->process (b, values.data());

    if (wet == 1 && target == 1)
        return;
    const auto step = (float) (1 / (0.01 * sampleRate));
    for (int i = 0; i < b.size; ++i)
    {
        wet = target > wet ? juce::jmin (target, wet + step) : juce::jmax (target, wet - step);
        for (size_t c = 0; c < 2; ++c)
            b.channel[c][i] = wet == 0 ? dry[c][(size_t) i]
                                       : dry[c][(size_t) i] + wet * (b.channel[c][i] - dry[c][(size_t) i]);
    }
}

std::vector<Rack::Entry> Rack::entries() const
{
    const juce::ScopedLock lock (editLock);
    std::vector<Entry> out;
    for (auto& m : modules)
        out.push_back (m->entry);
    return out;
}

Rack::Chain::iterator Rack::find (const int slot)
{
    return std::find_if (modules.begin(), modules.end(), [slot] (auto& m) { return m->entry.slot == slot; });
}

int Rack::add (const EffectSpec& spec, const int position)
{
    const juce::ScopedLock lock (editLock);
    for (int slot = 0; slot < maxModules; ++slot)
        if (find (slot) == modules.end())
        {
            specs[(size_t) slot] = &spec;
            for (size_t i = 0; i < spec.knobs.size(); ++i)
                slots[(size_t) slot].knobs[i]->setValueNotifyingHost (spec.knobs[i].toNormalised (spec.knobs[i].initial));
            slots[(size_t) slot].on->setValueNotifyingHost (1);

            const auto at = juce::jlimit (0, (int) modules.size(), position);
            modules.insert (modules.begin() + at, std::make_shared<Module> (Entry { slot, &spec }, rate));
            publish();
            return slot;
        }
    return -1;
}

void Rack::move (const int slot, const int position)
{
    const juce::ScopedLock lock (editLock);
    const auto it = find (slot);
    if (it == modules.end())
        return;
    const auto module = *it;
    modules.erase (it);
    modules.insert (modules.begin() + juce::jlimit (0, (int) modules.size(), position), module);
    publish();
}

void Rack::remove (const int slot)
{
    const juce::ScopedLock lock (editLock);
    const auto it = find (slot);
    if (it == modules.end())
        return;
    modules.erase (it);
    specs[(size_t) slot] = nullptr;
    publish();
}

void Rack::replaceAll (const std::vector<Entry>& entries)
{
    const juce::ScopedLock lock (editLock);
    modules.clear();
    for (auto& s : specs)
        s = nullptr;
    for (auto& e : entries)
        if (juce::isPositiveAndBelow (e.slot, maxModules) && find (e.slot) == modules.end())
        {
            modules.push_back (std::make_shared<Module> (e, rate));
            specs[(size_t) e.slot] = e.spec;
        }
    publish();
}

void Rack::publish()
{
    auto next = modules;
    Chain finished;
    {
        const juce::SpinLock::ScopedLockType lock (handover);
        pending.swap (next);
        retired.swap (finished);
        hasPending = true;
    }
    // Both old chains are freed here, and never on the audio thread.
    sendChangeMessage();
}

void Rack::prepare (const double sampleRate)
{
    const juce::ScopedLock lock (editLock);
    rate = sampleRate;
    for (auto& m : modules)
    {
        m->effect->prepare (rate);
        m->started = false;
    }
    const juce::SpinLock::ScopedLockType swap (handover);
    playing = modules;
    pending.clear();
    retired.clear();
    hasPending = false;
    fade = 1;
}

void Rack::process (const std::array<float*, 2> channels, const int size, const double bpm)
{
    for (int start = 0; start < size; start += Effect::maxBlock)
    {
        Block b { { channels[0] + start, channels[1] + start }, juce::jmin (Effect::maxBlock, size - start), bpm };
        processBlock (b);
    }
}

void Rack::processBlock (Block& b)
{
    if (hasPending && fade == 0)
    {
        const juce::SpinLock::ScopedTryLockType lock (handover);
        if (lock.isLocked())
        {
            playing.swap (pending);
            retired.swap (pending);
            hasPending = false;
        }
    }

    for (auto& m : playing)
        m->process (b, slots[(size_t) m->entry.slot], rate);

    const auto target = hasPending ? 0.0f : 1.0f;
    if (fade == target && target == 1)
        return;
    const auto step = (float) (1 / (0.005 * rate));
    for (int i = 0; i < b.size; ++i)
    {
        fade = target > fade ? juce::jmin (target, fade + step) : juce::jmax (target, fade - step);
        for (auto* c : b.channel)
            c[i] *= fade;
    }
}
}
