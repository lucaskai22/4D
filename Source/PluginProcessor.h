#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SharedRegistry.h"

inline const juce::StringArray& groupNames()
{
    static const juce::StringArray names { "1  Coral", "2  Orange", "3  Yellow", "4  Green",
                                           "5  Cyan",  "6  Blue",   "7  Violet", "8  Pink" };
    return names;
}

//==============================================================================
// One plugin, two roles:
//   Hub  - put it on the channel/bus where all your routing ends. It shows every Node in 2D / 3D.
//   Node - put it on each track or group you want to see. It publishes its level, fader and position.
// In both roles the audio passes through untouched (unless "Apply to audio" is on in a Node).
class ThreeDSpaceProcessor : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    ThreeDSpaceProcessor();
    ~ThreeDSpaceProcessor() override;

    //==========================================================================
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
    void updateTrackProperties (const TrackProperties&) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    bool isHub() const noexcept { return modeParam->load() < 0.5f; }

    // Identity of this channel (Node mode)
    juce::String getDisplayName() const;
    juce::String getCustomName() const;
    void setCustomName (const juce::String&);
    int  getSelfSlotIndex() const noexcept { return slotIndex.load(); }

    // Moves a node: directly if it is this instance, through the registry otherwise.
    void requestMove (int slotToMove, float azimuthDeg, float elevationDeg, float distance);

    // View settings, stored with the project (not automatable)
    int   getUiInt   (const juce::Identifier& id, int def) const   { return (int) apvts.state.getProperty (id, def); }
    float getUiFloat (const juce::Identifier& id, float def) const { return (float) (double) apvts.state.getProperty (id, (double) def); }
    void  setUiValue (const juce::Identifier& id, const juce::var& v) { apvts.state.setProperty (id, v, nullptr); }

private:
    template <typename T> void processImpl (juce::AudioBuffer<T>&);

    void timerCallback() override;
    void publish (space::Slot&);
    void autoPlace (int slot);
    void setParameterValue (const char* paramId, float actualValue);

    std::atomic<float>* modeParam   = nullptr;
    std::atomic<float>* faderParam  = nullptr;
    std::atomic<float>* azParam     = nullptr;
    std::atomic<float>* elParam     = nullptr;
    std::atomic<float>* distParam   = nullptr;
    std::atomic<float>* groupParam  = nullptr;
    std::atomic<float>* muteParam   = nullptr;
    std::atomic<float>* applyParam  = nullptr;

    uint64_t instanceId = 0;
    std::atomic<space::Slot*> slot { nullptr };
    std::atomic<int> slotIndex { -1 };
    uint32_t lastReqSeq = 0;
    juce::String lastPublishedName;

    juce::SpinLock nameLock;
    juce::String hostTrackName;

    // audio thread
    double currentSampleRate = 44100.0;
    float envL = 0.0f, envR = 0.0f, envRms = 0.0f;
    float lastGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThreeDSpaceProcessor)
};
