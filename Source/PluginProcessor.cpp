#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        std::vector<std::unique_ptr<RangedAudioParameter>> p;

        // Display gain: how bright / big the blobs are for a given signal level
        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "gain", 1 }, "Gain",
            NormalisableRange<float> (-24.0f, 48.0f, 0.1f), 12.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            {
                return String (v > 0.05f ? "+" : "") + String (v, 1) + " dB";
            })));

        // Floor: signals quieter than this are not drawn
        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "floor", 1 }, "Floor",
            NormalisableRange<float> (-100.0f, -30.0f, 1.0f), -70.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v)) + " dB"; })));

        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "release", 1 }, "Release",
            NormalisableRange<float> (40.0f, 3000.0f, 1.0f, 0.4f), 300.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v)) + " ms"; })));

        // Spectral tilt: music has far less energy in the highs, this keeps them visible
        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "tilt", 1 }, "Tilt",
            NormalisableRange<float> (0.0f, 9.0f, 0.1f), 3.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB/oct"; })));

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
    gainParam    = apvts.getRawParameterValue ("gain");
    releaseParam = apvts.getRawParameterValue ("release");
    tiltParam    = apvts.getRawParameterValue ("tilt");

    for (size_t i = 0; i < (size_t) numBands; ++i)
    {
        aLevel[i].store (-120.0f);
        aPan[i].store (0.0f);
        aCoh[i].store (0.5f);
        aCorr[i].store (0.0f);
        aFreq[i].store (analyzer.centre[i]);
    }
}

//==============================================================================
void ThreeDSpaceProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    analyzer.prepare (currentSampleRate);
    envL = envR = 0.0f;

    for (size_t i = 0; i < (size_t) numBands; ++i)
        aFreq[i].store (analyzer.centre[i]);

    publish();
}

bool ThreeDSpaceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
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

    analyzer.setReleaseMs (releaseParam->load());
    analyzer.setTilt (tiltParam->load());

    // The audio is NOT modified: we only listen.
    const T* l = buffer.getReadPointer (0);
    const T* r = nch > 1 ? buffer.getReadPointer (1) : l;

    float pkL = 0.0f, pkR = 0.0f;
    bool updated = false;

    for (int i = 0; i < n; ++i)
    {
        const float a = (float) l[i], b = (float) r[i];
        pkL = std::max (pkL, std::abs (a));
        pkR = std::max (pkR, std::abs (b));
        if (analyzer.pushSample (a, b))
            updated = true;
    }

    if (updated)
        publish();

    const float decay = std::exp (-(float) n / (float) (currentSampleRate * 0.4));
    envL = std::max (pkL, envL * decay);
    envR = std::max (pkR, envR * decay);
    aPeakL.store (envL, std::memory_order_relaxed);
    aPeakR.store (envR, std::memory_order_relaxed);
}

void ThreeDSpaceProcessor::publish() noexcept
{
    for (size_t i = 0; i < (size_t) numBands; ++i)
    {
        aLevel[i].store (analyzer.level[i],       std::memory_order_relaxed);
        aPan[i].store   (analyzer.pan[i],         std::memory_order_relaxed);
        aCoh[i].store   (analyzer.coherence[i],   std::memory_order_relaxed);
        aCorr[i].store  (analyzer.correlation[i], std::memory_order_relaxed);
    }
    aGCorr.store (analyzer.globalCorrelation, std::memory_order_relaxed);
    aGBal.store  (analyzer.globalBalance,     std::memory_order_relaxed);
}

void ThreeDSpaceProcessor::getSnapshot (Snapshot& s) const
{
    for (size_t i = 0; i < (size_t) numBands; ++i)
    {
        s.level[i] = aLevel[i].load (std::memory_order_relaxed);
        s.pan[i]   = aPan[i].load   (std::memory_order_relaxed);
        s.coh[i]   = aCoh[i].load   (std::memory_order_relaxed);
        s.corr[i]  = aCorr[i].load  (std::memory_order_relaxed);
    }
    s.gCorr = aGCorr.load (std::memory_order_relaxed);
    s.gBal  = aGBal.load  (std::memory_order_relaxed);
    s.peakL = aPeakL.load (std::memory_order_relaxed);
    s.peakR = aPeakR.load (std::memory_order_relaxed);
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
