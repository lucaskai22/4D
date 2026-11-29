#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Analyzer.h"

//==============================================================================
// Stereo-field analyser. Put it on the channel / bus where all your routing ends: it listens to the
// stereo signal arriving there and draws where every part of the mix sits (left-right, low-high
// frequency, focused-diffuse). The audio passes through untouched.
class ThreeDSpaceProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numBands = space::StereoAnalyzer::numBands;

    struct Snapshot
    {
        std::array<float, numBands> level {}, pan {}, coh {}, corr {};
        float gCorr = 1.0f, gBal = 0.0f, peakL = 0.0f, peakR = 0.0f;
    };

    ThreeDSpaceProcessor();
    ~ThreeDSpaceProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "3D SPACE"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    void  getSnapshot (Snapshot&) const;
    float getBandFreq (int band) const noexcept { return aFreq[(size_t) band].load (std::memory_order_relaxed); }

    // View settings, stored with the project (not automatable)
    int   getUiInt   (const juce::Identifier& id, int def) const   { return (int) apvts.state.getProperty (id, def); }
    float getUiFloat (const juce::Identifier& id, float def) const { return (float) (double) apvts.state.getProperty (id, (double) def); }
    void  setUiValue (const juce::Identifier& id, const juce::var& v) { apvts.state.setProperty (id, v, nullptr); }

    juce::AudioProcessorValueTreeState apvts;

private:
    template <typename T> void processImpl (juce::AudioBuffer<T>&);
    void publish() noexcept;

    std::atomic<float>* gainParam    = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* tiltParam    = nullptr;

    space::StereoAnalyzer analyzer;

    std::array<std::atomic<float>, numBands> aLevel, aPan, aCoh, aCorr, aFreq;
    std::atomic<float> aGCorr { 1.0f }, aGBal { 0.0f }, aPeakL { 0.0f }, aPeakR { 0.0f };

    double currentSampleRate = 44100.0;
    float envL = 0.0f, envR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThreeDSpaceProcessor)
};
