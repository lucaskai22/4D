#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>
#include "PluginProcessor.h"
#include "SpaceMath.h"

namespace space
{
inline juce::Colour groupColour (int g)
{
    static const juce::uint32 table[8] = { 0xffff5a6a, 0xffffa24d, 0xfff2d14c, 0xff5ce08a,
                                           0xff33d0d6, 0xff5b8cff, 0xffa56bff, 0xffff6bc1 };
    return juce::Colour (table[juce::jlimit (0, 7, g)]);
}
}

//==============================================================================
// The 2D / 3D viewer. Reads every active Node from the shared registry and draws it around the
// listener. Nodes can be dragged with the mouse (the hub writes the new position to the node).
class SpaceView : public juce::Component,
                  private juce::Timer
{
public:
    enum class ViewMode { top = 0, front = 1, perspective = 2, split = 3 };

    struct Node
    {
        int slot = -1;
        juce::String name;
        int group = 0;
        float peakL = 0.0f, peakR = 0.0f, rms = 0.0f;   // linear
        float faderDb = 0.0f, az = 0.0f, el = 0.0f, dist = 0.0f;
        bool muted = false, isSelf = false, visible = true;
        float lvl = 0.0f;       // smoothed 0..1, what drives the size of the sphere
        float levelDb = -60.0f; // what is shown as text
        space::Vec3 pos;
    };

    explicit SpaceView (ThreeDSpaceProcessor&);
    ~SpaceView() override;

    void paint (juce::Graphics&) override;
    void resized() override {}

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    const std::vector<Node>& getNodes() const noexcept { return nodes; }
    int  getSelected() const noexcept { return selectedSlot; }
    void setSelected (int slot) noexcept { selectedSlot = slot; }

private:
    struct Panel
    {
        juce::Rectangle<float> bounds;
        space::Camera* cam = nullptr;
        int kind = 0; // 0 = top, 1 = front, 2 = perspective

        float scale() const noexcept { return 0.5f * std::min (bounds.getWidth(), bounds.getHeight()) / 1.45f * cam->zoom; }
        float cx() const noexcept    { return bounds.getCentreX(); }
        float cy() const noexcept    { return bounds.getCentreY(); }
    };

    struct Hit
    {
        int slot = -1, panel = 0;
        juce::Point<float> centre;
        float radius = 0.0f;
    };

    void timerCallback() override;
    void readSettings();
    void refreshNodes();
    void computePanels();
    void drawPanel (juce::Graphics&, const Panel&, int panelIndex);
    void saveCameras();

    int  panelAt (juce::Point<float>) const noexcept;
    Node* findNode (int slot) noexcept;
    bool canMove (int slot) const;

    ThreeDSpaceProcessor& proc;

    ViewMode viewMode = ViewMode::split;
    bool showLabels = true, showLevels = true, showLinks = true, showTrails = true, autoRotate = false, levelFromFader = false;

    space::Camera camTop, camFront, cam3D;
    Panel panels[2];
    int numPanels = 1;

    std::vector<Node> nodes;
    std::array<float, space::SharedRegistry::maxSlots> smooth {};
    std::array<std::vector<space::Vec3>, space::SharedRegistry::maxSlots> trails;
    std::vector<Hit> hits;

    int selectedSlot = -1;

    // interaction
    int dragSlot = -1, activePanel = -1;
    bool orbiting = false, dragVertical = false;
    space::Vec3 dragStartPos;
    juce::Point<float> dragStartMouse;
    float dragAz = 0.0f, dragEl = 0.0f, dragDist = 0.0f;
    float orbitStartYaw = 0.0f, orbitStartElev = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpaceView)
};
