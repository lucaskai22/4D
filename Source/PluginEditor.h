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
// Scrollable list of every node in the session (Hub mode).
class NodeListComponent : public juce::Component,
                          private juce::Timer
{
public:
    explicit NodeListComponent (SpaceView& v) : view (v) { startTimerHz (15); }
    ~NodeListComponent() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override { repaint(); }

    static constexpr int rowH = 26;
    SpaceView& view;
    float scroll = 0.0f;
};

//==============================================================================
// 8 coloured chips: click to show / hide a group in the viewer.
class GroupChips : public juce::Component
{
public:
    explicit GroupChips (ThreeDSpaceProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int chipAt (juce::Point<int>) const;
    ThreeDSpaceProcessor& proc;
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
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void updateModeLayout();
    void syncFromState();
    void heading (juce::Label&, const juce::String&);
    void setupSlider (juce::Slider&, juce::Label&, const juce::String&);
    void toggleOption (juce::ToggleButton&, const char* id);

    ThreeDSpaceProcessor& proc;
    SpaceLookAndFeel laf;

    SpaceView view;
    NodeListComponent nodeList;
    GroupChips groupChips;

    // shared
    juce::ComboBox modeBox;
    juce::TextButton viewButtons[4];

    // hub
    juce::Label headDisplay, headGroups, headNodes, sizeByLabel;
    juce::ToggleButton tgLabels { "Names" }, tgLevels { "Levels" }, tgLinks { "Links" },
                       tgTrails { "Trails" }, tgRotate { "Auto-rotate 3D" };
    juce::ComboBox sizeBy;

    // node
    juce::Label headNode, nameLabel, groupLabel, faderLabel, azLabel, elLabel, distLabel, helpLabel, statusLabel;
    juce::TextEditor nameEditor;
    juce::ComboBox groupBox;
    juce::Slider faderSlider, azSlider, elSlider, distSlider;
    juce::ToggleButton muteButton { "Mute" }, applyButton { "Apply to audio" };

    std::unique_ptr<ComboAtt>  modeAtt, groupAtt;
    std::unique_ptr<SliderAtt> faderAtt, azAtt, elAtt, distAtt;
    std::unique_ptr<ButtonAtt> muteAtt, applyAtt;

    bool lastHub = true;
    juce::String lastPlaceholder;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThreeDSpaceEditor)
};
