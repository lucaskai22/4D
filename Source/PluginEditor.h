#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "SpaceView.h"

//==============================================================================
class SpaceLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SpaceLookAndFeel();
};

//==============================================================================
// Peak L / R, stereo correlation (phase) and balance.
class MeterPanel : public juce::Component,
                   private juce::Timer
{
public:
    explicit MeterPanel (ThreeDSpaceProcessor& p) : proc (p) { startTimerHz (30); }
    ~MeterPanel() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    ThreeDSpaceProcessor& proc;
    ThreeDSpaceProcessor::Snapshot snap;
    float corrSmooth = 1.0f, balSmooth = 0.0f;
};

//==============================================================================
class ThreeDSpaceEditor : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit ThreeDSpaceEditor (ThreeDSpaceProcessor&);
    ~ThreeDSpaceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void syncFromState();
    void heading (juce::Label&, const juce::String&);
    void setupSlider (juce::Slider&, juce::Label&, const juce::String&, double defaultValue);
    void toggleOption (juce::ToggleButton&, const char* id);

    ThreeDSpaceProcessor& proc;
    SpaceLookAndFeel laf;

    SpaceView view;
    MeterPanel meters;

    juce::TextButton viewButtons[4];

    juce::Label headView, headResponse, headMeters, colorLabel, legend;
    juce::ToggleButton tgSpine { "Spine" }, tgTrails { "Trails" }, tgLabels { "Labels" }, tgRotate { "Auto-rotate 3D" };
    juce::ComboBox colorBox;

    juce::Label gainLabel, floorLabel, releaseLabel, tiltLabel;
    juce::Slider gainSlider, floorSlider, releaseSlider, tiltSlider;
    std::unique_ptr<SliderAtt> gainAtt, floorAtt, releaseAtt, tiltAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThreeDSpaceEditor)
};
