#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        std::vector<std::unique_ptr<RangedAudioParameter>> p;

        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode",
                                                             StringArray { "Hub", "Node" }, 0));

        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "fader", 1 }, "Fader (dB)",
            NormalisableRange<float> (-60.0f, 12.0f, 0.1f, 2.0f), 0.0f,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return v <= -59.9f ? String ("-inf") : String (v, 1) + " dB"; })
                .withValueFromStringFunction ([] (const String& t)
                {
                    return t.containsIgnoreCase ("inf") ? -60.0f : t.retainCharacters ("-0123456789.").getFloatValue();
                })));

        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "azimuth", 1 }, "Azimuth",
            NormalisableRange<float> (-180.0f, 180.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " deg"; })));

        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "elevation", 1 }, "Elevation",
            NormalisableRange<float> (-90.0f, 90.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " deg"; })));

        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "distance", 1 }, "Distance",
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.6f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; })));

        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "group", 1 }, "Group", groupNames(), 0));
        p.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "mute", 1 }, "Mute", false));
        p.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "applyToAudio", 1 }, "Apply to audio", false));

        return { p.begin(), p.end() };
    }
}

//==============================================================================
ThreeDSpaceProcessor::ThreeDSpaceProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    modeParam  = apvts.getRawParameterValue ("mode");
    faderParam = apvts.getRawParameterValue ("fader");
    azParam    = apvts.getRawParameterValue ("azimuth");
    elParam    = apvts.getRawParameterValue ("elevation");
    distParam  = apvts.getRawParameterValue ("distance");
    groupParam = apvts.getRawParameterValue ("group");
    muteParam  = apvts.getRawParameterValue ("mute");
    applyParam = apvts.getRawParameterValue ("applyToAudio");

    auto& rnd = juce::Random::getSystemRandom();
    instanceId = (static_cast<uint64_t> (rnd.nextInt64()) ^ static_cast<uint64_t> (juce::Time::getHighResolutionTicks())) | 1ull;

    startTimerHz (30);
}

ThreeDSpaceProcessor::~ThreeDSpaceProcessor()
{
    stopTimer();

    if (auto* s = slot.exchange (nullptr))
        space::SharedRegistry::get().release (s, instanceId);
}

//==============================================================================
void ThreeDSpaceProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    lastGain = 1.0f;
}

bool ThreeDSpaceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return ! out.isDisabled() && in == out;    // mono, stereo, 5.1, 7.1.4 ... anything symmetric
}

void ThreeDSpaceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)  { processImpl (buffer); }
void ThreeDSpaceProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer&) { processImpl (buffer); }

template <typename T>
void ThreeDSpaceProcessor::processImpl (juce::AudioBuffer<T>& buffer)
{
    juce::ScopedNoDenormals noDenormals;

    const int n   = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    if (n <= 0 || nch <= 0)
        return;

    // Optional: the node's fader / mute really act on the audio (off by default = transparent)
    const bool apply = ! isHub() && applyParam->load() > 0.5f;
    const float target = apply ? (muteParam->load() > 0.5f ? 0.0f
                                                           : juce::Decibels::decibelsToGain (faderParam->load(), -59.9f))
                               : 1.0f;
    if (std::abs (target - lastGain) > 1.0e-6f)
        buffer.applyGainRamp (0, n, (T) lastGain, (T) target);
    else if (target != 1.0f)
        buffer.applyGain ((T) target);
    lastGain = target;

    // Metering (peak with smooth release, shared with the hub)
    const float pkL = (float) buffer.getMagnitude (0, 0, n);
    const float pkR = nch > 1 ? (float) buffer.getMagnitude (1, 0, n) : pkL;
    float rms = 0.0f;
    for (int ch = 0; ch < nch; ++ch)
        rms = std::max (rms, (float) buffer.getRMSLevel (ch, 0, n));

    const float decay = std::exp (-(float) n / (float) (currentSampleRate * 0.35));
    envL   = std::max (pkL, envL * decay);
    envR   = std::max (pkR, envR * decay);
    envRms = std::max (rms, envRms * decay);

    if (auto* s = slot.load (std::memory_order_acquire))
    {
        s->peakL.store (envL,   std::memory_order_relaxed);
        s->peakR.store (envR,   std::memory_order_relaxed);
        s->rms.store   (envRms, std::memory_order_relaxed);
    }
}

//==============================================================================
// Message thread, 30 Hz: claims/releases the registry slot, publishes the parameters and applies move
// requests coming from the hub.
void ThreeDSpaceProcessor::timerCallback()
{
    const bool wantNode = ! isHub();
    auto* s = slot.load();

    if (wantNode && s == nullptr)
    {
        auto& reg = space::SharedRegistry::get();
        s = reg.claim (instanceId);

        if (s != nullptr)
        {
            const int idx = reg.indexOf (s);
            lastReqSeq = s->reqSeq.load();
            lastPublishedName = {};
            autoPlace (idx);
            slotIndex.store (idx);
            slot.store (s, std::memory_order_release);
        }
    }
    else if (! wantNode && s != nullptr)
    {
        slot.store (nullptr, std::memory_order_release);
        slotIndex.store (-1);
        space::SharedRegistry::get().release (s, instanceId);
        s = nullptr;
    }

    if (s != nullptr)
        publish (*s);
}

void ThreeDSpaceProcessor::publish (space::Slot& s)
{
    s.heartbeat.store (juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    s.faderDb.store   (faderParam->load(), std::memory_order_relaxed);
    s.azimuth.store   (azParam->load(),    std::memory_order_relaxed);
    s.elevation.store (elParam->load(),    std::memory_order_relaxed);
    s.distance.store  (distParam->load(),  std::memory_order_relaxed);
    s.group.store     ((int32_t) groupParam->load(), std::memory_order_relaxed);
    s.muted.store     (muteParam->load() > 0.5f ? 1 : 0, std::memory_order_relaxed);

    const auto name = getDisplayName();
    if (name != lastPublishedName)
    {
        lastPublishedName = name;
        name.copyToUTF8 (s.name, sizeof (s.name));
        s.name[sizeof (s.name) - 1] = 0;
    }

    // A move requested from the hub: apply it to our own parameters (the host records the automation)
    const auto seq = s.reqSeq.load (std::memory_order_relaxed);
    if (seq != lastReqSeq)
    {
        lastReqSeq = seq;
        setParameterValue ("azimuth",   s.reqAz.load());
        setParameterValue ("elevation", s.reqEl.load());
        setParameterValue ("distance",  s.reqDist.load());
    }
}

// New nodes spread themselves around the listener instead of stacking in the same spot.
void ThreeDSpaceProcessor::autoPlace (int idx)
{
    if ((bool) apvts.state.getProperty ("placed", false))
        return;

    const float az   = std::fmod ((float) idx * 137.5f, 360.0f) - 180.0f;
    const float dist = 0.45f + 0.45f * std::fmod ((float) idx * 0.381966f, 1.0f);

    setParameterValue ("azimuth", az);
    setParameterValue ("elevation", 0.0f);
    setParameterValue ("distance", dist);
    apvts.state.setProperty ("placed", true, nullptr);
}

void ThreeDSpaceProcessor::setParameterValue (const char* paramId, float actualValue)
{
    if (auto* p = apvts.getParameter (paramId))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (actualValue));
        p->endChangeGesture();
    }
}

void ThreeDSpaceProcessor::requestMove (int slotToMove, float az, float el, float dist)
{
    if (slotToMove < 0 || slotToMove >= space::SharedRegistry::maxSlots)
        return;

    if (slotToMove == slotIndex.load())
    {
        setParameterValue ("azimuth", az);
        setParameterValue ("elevation", el);
        setParameterValue ("distance", dist);
        return;
    }

    auto* s = space::SharedRegistry::get().at (slotToMove);
    s->reqAz.store (az);
    s->reqEl.store (el);
    s->reqDist.store (dist);
    s->reqSeq.fetch_add (1);
}

//==============================================================================
juce::String ThreeDSpaceProcessor::getCustomName() const
{
    return apvts.state.getProperty ("name").toString();
}

void ThreeDSpaceProcessor::setCustomName (const juce::String& n)
{
    apvts.state.setProperty ("name", n.trim().substring (0, 24), nullptr);
}

juce::String ThreeDSpaceProcessor::getDisplayName() const
{
    auto custom = getCustomName();
    if (custom.isNotEmpty())
        return custom;

    {
        const juce::SpinLock::ScopedLockType sl (nameLock);
        if (hostTrackName.isNotEmpty())
            return hostTrackName.substring (0, 24);
    }

    return "Node " + juce::String (slotIndex.load() + 1);
}

void ThreeDSpaceProcessor::updateTrackProperties (const TrackProperties& props)
{
    const juce::SpinLock::ScopedLockType sl (nameLock);
    hostTrackName = props.name.has_value() ? *props.name : juce::String();
}

//==============================================================================
void ThreeDSpaceProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void ThreeDSpaceProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ThreeDSpaceProcessor::createEditor()
{
    return new ThreeDSpaceEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ThreeDSpaceProcessor();
}
