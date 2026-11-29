#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>
#include "PluginProcessor.h"
#include "SpaceMath.h"

//==============================================================================
// The 2D / 3D picture of the stereo field.
//   x = pan (left .. right)      y = frequency (low .. high)      z = focused (front) .. diffuse (back)
// Every analysis band is a blob: its size / brightness follows the level.
class SpaceView : public juce::Component,
                  private juce::Timer
{
public:
    enum class ViewMode { front = 0, top = 1, perspective = 2, split = 3 };

    explicit SpaceView (ThreeDSpaceProcessor&);
    ~SpaceView() override;

    void paint (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int N = ThreeDSpaceProcessor::numBands;
    static constexpr int historyLen = 18;

    struct BandPoint
    {
        float n = 0.0f;          // 0..1 display level
        float level = -120.0f;
        float freq = 1000.0f, y01 = 0.0f;
        float pan = 0.0f, coh = 0.5f, corr = 0.0f;
        space::Vec3 pos;
    };

    struct Panel
    {
        juce::Rectangle<float> bounds;
        space::Camera* cam = nullptr;
        int kind = 0;   // 0 = front (pan x freq), 1 = top (pan x depth), 2 = 3D

        float scale() const noexcept { return 0.5f * std::min (bounds.getWidth(), bounds.getHeight()) / 1.45f * cam->zoom; }
        float cx() const noexcept    { return bounds.getCentreX(); }
        float cy() const noexcept    { return bounds.getCentreY(); }
    };

    struct Hit
    {
        int band = -1, panel = 0;
        juce::Point<float> centre;
        float radius = 0.0f;
    };

    void timerCallback() override;
    void readSettings();
    void refresh();
    void computePanels();
    void drawPanel (juce::Graphics&, const Panel&, int panelIndex);
    void saveCameras();
    int  panelAt (juce::Point<float>) const noexcept;
    int  bandAt (juce::Point<float>) const noexcept;

    ThreeDSpaceProcessor& proc;
    std::atomic<float>* gainParam  = nullptr;
    std::atomic<float>* floorParam = nullptr;

    ViewMode viewMode = ViewMode::split;
    bool showSpine = true, showTrails = true, showLabels = true, autoRotate = false;
    int colorMode = 0;      // 0 = frequency, 1 = depth (focus), 2 = phase

    space::Camera camTop, camFront, cam3D;
    Panel panels[2];
    int numPanels = 1;

    ThreeDSpaceProcessor::Snapshot snap;
    std::array<BandPoint, N> bands;
    std::array<std::array<BandPoint, N>, historyLen> history;
    int histHead = 0, histCount = 0, tick = 0;
    float peakSeen = 0.0f;

    std::vector<Hit> hits;
    int hoverBand = -1;
    juce::Point<float> hoverPos;

    bool orbiting = false;
    int activePanel = -1;
    float orbitStartYaw = 0.0f, orbitStartElev = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpaceView)
};
