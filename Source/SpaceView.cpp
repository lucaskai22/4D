#include "SpaceView.h"
#include <algorithm>

using space::Vec3;

namespace
{
    constexpr float kTwoPi = 6.28318530718f;

    juce::Font fontOf (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String freqString (float f)
    {
        if (f >= 1000.0f)
            return juce::String (f / 1000.0f, f >= 10000.0f ? 0 : 1) + " kHz";
        return juce::String (juce::roundToInt (f)) + " Hz";
    }

    juce::String panString (float p)
    {
        const int pct = juce::roundToInt (std::abs (p) * 100.0f);
        if (pct < 3)
            return "Center";
        return (p < 0.0f ? juce::String ("L ") : juce::String ("R ")) + juce::String (pct) + "%";
    }

    juce::Colour bandColour (int mode, float y01, float coh, float corr)
    {
        switch (mode)
        {
            case 1:  return juce::Colour::fromHSV (0.50f + 0.42f * (1.0f - coh), 0.75f, 1.0f, 1.0f);
            case 2:  return juce::Colour::fromHSV (0.36f * juce::jlimit (0.0f, 1.0f, (corr + 1.0f) / 1.3f), 0.80f, 1.0f, 1.0f);
            default: return juce::Colour::fromHSV (0.80f * y01, 0.72f, 1.0f, 1.0f);
        }
    }

    // text with a soft shadow; j = left / right / centred horizontally, always vertically centred on y
    void drawLabel (juce::Graphics& g, const juce::String& text, float x, float y, float h,
                    juce::Colour c, juce::Justification j, bool bold = false)
    {
        g.setFont (fontOf (h, bold));
        const float w = 120.0f;
        float x0 = x - w * 0.5f;
        if (j.testFlags (juce::Justification::left))        x0 = x;
        else if (j.testFlags (juce::Justification::right))  x0 = x - w;

        const juce::Rectangle<float> r (x0, y - (h + 4.0f) * 0.5f, w, h + 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawText (text, r.translated (1.0f, 1.0f), j, false);
        g.setColour (c);
        g.drawText (text, r, j, false);
    }
}

//==============================================================================
SpaceView::SpaceView (ThreeDSpaceProcessor& p) : proc (p)
{
    gainParam  = proc.apvts.getRawParameterValue ("gain");
    floorParam = proc.apvts.getRawParameterValue ("floor");

    camTop.ortho = true;    camTop.elev = space::pi * 0.5f;
    camFront.ortho = true;  camFront.elev = 0.0f;
    cam3D.ortho = false;

    cam3D.yaw     = proc.getUiFloat ("camYaw", 0.6f);
    cam3D.elev    = proc.getUiFloat ("camElev", 0.45f);
    cam3D.zoom    = proc.getUiFloat ("zoom3D", 1.0f);
    camTop.zoom   = proc.getUiFloat ("zoomTop", 1.0f);
    camFront.zoom = proc.getUiFloat ("zoomFront", 1.0f);

    setOpaque (true);
    readSettings();
    startTimerHz (30);
}

SpaceView::~SpaceView()
{
    stopTimer();
}

void SpaceView::saveCameras()
{
    proc.setUiValue ("camYaw", (double) cam3D.yaw);
    proc.setUiValue ("camElev", (double) cam3D.elev);
    proc.setUiValue ("zoom3D", (double) cam3D.zoom);
    proc.setUiValue ("zoomTop", (double) camTop.zoom);
    proc.setUiValue ("zoomFront", (double) camFront.zoom);
}

void SpaceView::readSettings()
{
    viewMode   = (ViewMode) juce::jlimit (0, 3, proc.getUiInt ("viewMode", 3));
    showSpine  = proc.getUiInt ("showSpine", 1) != 0;
    showTrails = proc.getUiInt ("showTrails", 1) != 0;
    showLabels = proc.getUiInt ("showLabels", 1) != 0;
    autoRotate = proc.getUiInt ("autoRotate", 0) != 0;
    colorMode  = juce::jlimit (0, 2, proc.getUiInt ("colorMode", 0));
}

void SpaceView::timerCallback()
{
    readSettings();
    refresh();

    if (autoRotate && ! orbiting && (viewMode == ViewMode::perspective || viewMode == ViewMode::split))
        cam3D.yaw += 0.004f;

    repaint();
}

void SpaceView::refresh()
{
    proc.getSnapshot (snap);

    const float gain = gainParam->load();
    const float floorDb = std::min (-10.0f, floorParam->load());
    float maxN = 0.0f;

    for (int i = 0; i < N; ++i)
    {
        const auto u = (size_t) i;
        BandPoint& b = bands[u];

        b.level = snap.level[u];
        b.freq  = proc.getBandFreq (i);
        b.y01   = space::freqToY01 (b.freq);
        b.n     = juce::jlimit (0.0f, 1.0f, (b.level + gain - floorDb) / (-floorDb));
        b.pan   = juce::jlimit (-1.0f, 1.0f, snap.pan[u]);
        b.coh   = juce::jlimit (0.0f, 1.0f, snap.coh[u]);
        b.corr  = juce::jlimit (-1.0f, 1.0f, snap.corr[u]);

        // world: x = pan, y = frequency (bottom = low), z = +front (focused) .. -back (diffuse)
        b.pos = { b.pan * 0.94f, (b.y01 * 2.0f - 1.0f) * 0.94f, (b.coh * 2.0f - 1.0f) * 0.94f };
        maxN = std::max (maxN, b.n);
    }

    peakSeen = maxN;

    if ((++tick & 1) == 0)
    {
        history[(size_t) histHead] = bands;
        histHead = (histHead + 1) % historyLen;
        histCount = std::min (histCount + 1, historyLen);
    }
}

//==============================================================================
void SpaceView::computePanels()
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    numPanels = 1;

    switch (viewMode)
    {
        case ViewMode::front:       panels[0] = { b, &camFront, 0 }; break;
        case ViewMode::top:         panels[0] = { b, &camTop, 1 };   break;
        case ViewMode::perspective: panels[0] = { b, &cam3D, 2 };    break;
        case ViewMode::split:
        {
            auto left = b.removeFromLeft (b.getWidth() * 0.5f - 3.0f);
            b.removeFromLeft (6.0f);
            panels[0] = { left, &camFront, 0 };
            panels[1] = { b, &cam3D, 2 };
            numPanels = 2;
            break;
        }
    }
}

int SpaceView::panelAt (juce::Point<float> pos) const noexcept
{
    for (int i = 0; i < numPanels; ++i)
        if (panels[i].bounds.contains (pos))
            return i;
    return -1;
}

int SpaceView::bandAt (juce::Point<float> pos) const noexcept
{
    int best = -1;
    float bestDist = 1.0e9f;

    for (const auto& h : hits)
    {
        const float d = h.centre.getDistanceFrom (pos);
        if (d <= h.radius + 10.0f && d < bestDist)
        {
            best = h.band;
            bestDist = d;
        }
    }
    return best;
}

//==============================================================================
void SpaceView::paint (juce::Graphics& g)
{
    computePanels();
    hits.clear();

    g.fillAll (juce::Colour (0xff070a10));

    for (int i = 0; i < numPanels; ++i)
        drawPanel (g, panels[i], i);

    if (peakSeen < 0.03f)
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (fontOf (14.0f, true));
        g.drawText ("Waiting for audio...", r.withSizeKeepingCentre (r.getWidth(), 20.0f).translated (0.0f, 70.0f),
                    juce::Justification::centred, false);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (fontOf (12.0f));
        g.drawText ("Play your mix through this channel. If nothing shows up, raise Gain or lower Floor.",
                    r.withSizeKeepingCentre (r.getWidth(), 20.0f).translated (0.0f, 92.0f), juce::Justification::centred, false);
    }

    if (hoverBand >= 0 && hoverBand < N)
    {
        const auto& b = bands[(size_t) hoverBand];
        const juce::String t = freqString (b.freq) + "    " + panString (b.pan)
                             + "    focus " + juce::String (juce::roundToInt (b.coh * 100.0f)) + "%";
        const float w = 7.4f * (float) t.length() + 20.0f;
        auto r = juce::Rectangle<float> (hoverPos.x + 14.0f, hoverPos.y - 34.0f, w, 24.0f);
        if (r.getRight() > (float) getWidth() - 4.0f) r.setX ((float) getWidth() - 4.0f - w);
        if (r.getY() < 4.0f) r.setY (4.0f);

        g.setColour (juce::Colour (0xee141a27));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colour (0xff33d0d6).withAlpha (0.7f));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (fontOf (12.0f, true));
        g.drawText (t, r, juce::Justification::centred, false);
    }
}

void SpaceView::drawPanel (juce::Graphics& g, const Panel& P, int panelIndex)
{
    const float S  = std::max (1.0f, P.scale());
    const float ui = juce::jlimit (0.7f, 1.5f, S / 230.0f);
    const float cx = P.cx(), cy = P.cy();

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (P.bounds.toNearestInt());

    g.setColour (juce::Colour (0xff0b0f17));
    g.fillRoundedRectangle (P.bounds, 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x2230d5ff), cx, cy,
                                             juce::Colour (0x0030d5ff), cx + S * 1.7f, cy, true));
    g.fillRoundedRectangle (P.bounds, 8.0f);

    auto proj = [&] (Vec3 w) { return space::project (*P.cam, w, S, cx, cy); };
    const juce::Colour lineCol (0xff86a9d4);

    auto line3 = [&] (Vec3 a, Vec3 b, float alpha, float thick)
    {
        const auto pa = proj (a), pb = proj (b);
        if (pa.ok && pb.ok)
        {
            g.setColour (lineCol.withAlpha (alpha));
            g.drawLine (pa.x, pa.y, pb.x, pb.y, thick);
        }
    };

    auto label3 = [&] (const juce::String& t, Vec3 w, float alpha, juce::Justification j)
    {
        const auto p = proj (w);
        if (p.ok && showLabels)
            drawLabel (g, t, p.x, p.y, 11.0f * ui, juce::Colour (0xffa9bdd6).withAlpha (alpha), j);
    };

    const float ticks[] = { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f };
    auto tickY = [] (float f) { return (space::freqToY01 (f) * 2.0f - 1.0f) * 0.94f; };
    auto isMajor = [] (float f) { return f == 100.0f || f == 1000.0f || f == 10000.0f; };

    // ---- grid -------------------------------------------------------------------------------
    if (P.kind == 0)        // front: pan x frequency
    {
        for (float x : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
            line3 ({ x, -1.0f, 0.0f }, { x, 1.0f, 0.0f }, (x == 0.0f || std::abs (x) == 1.0f) ? 0.28f : 0.09f, 1.0f);

        line3 ({ -1.0f, -1.0f, 0.0f }, { 1.0f, -1.0f, 0.0f }, 0.28f, 1.0f);
        line3 ({ -1.0f,  1.0f, 0.0f }, { 1.0f,  1.0f, 0.0f }, 0.28f, 1.0f);

        for (float f : ticks)
        {
            line3 ({ -1.0f, tickY (f), 0.0f }, { 1.0f, tickY (f), 0.0f }, isMajor (f) ? 0.20f : 0.07f, 1.0f);
            if (isMajor (f))
                label3 (freqString (f), { -0.985f, tickY (f) + 0.045f, 0.0f }, 0.75f, juce::Justification::left);
        }
        label3 ("L", { -0.97f, -0.93f, 0.0f }, 0.8f, juce::Justification::left);
        label3 ("R", {  0.97f, -0.93f, 0.0f }, 0.8f, juce::Justification::right);
        label3 ("HIGH", { 0.0f, 0.95f, 0.0f }, 0.45f, juce::Justification::centred);
        label3 ("LOW",  { 0.0f, -0.95f, 0.0f }, 0.45f, juce::Justification::centred);
    }
    else if (P.kind == 1)   // top: pan x depth
    {
        for (float x : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
            line3 ({ x, 0.0f, -1.0f }, { x, 0.0f, 1.0f }, (x == 0.0f || std::abs (x) == 1.0f) ? 0.28f : 0.09f, 1.0f);
        for (float z : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
            line3 ({ -1.0f, 0.0f, z }, { 1.0f, 0.0f, z }, (z == 0.0f || std::abs (z) == 1.0f) ? 0.28f : 0.09f, 1.0f);

        label3 ("FOCUSED  (front)", { 0.0f, 0.0f, 0.93f }, 0.7f, juce::Justification::centred);
        label3 ("DIFFUSE  (back)",  { 0.0f, 0.0f, -0.93f }, 0.7f, juce::Justification::centred);
        label3 ("L", { -0.97f, 0.0f, 0.0f }, 0.8f, juce::Justification::left);
        label3 ("R", {  0.97f, 0.0f, 0.0f }, 0.8f, juce::Justification::right);
    }
    else                    // 3D box
    {
        for (float a : { -1.0f, 1.0f })
            for (float b : { -1.0f, 1.0f })
            {
                line3 ({ a, -1.0f, b }, { a, 1.0f, b }, 0.20f, 1.0f);   // vertical edges
                line3 ({ -1.0f, a, b }, { 1.0f, a, b }, 0.20f, 1.0f);   // along x
                line3 ({ a, b, -1.0f }, { a, b, 1.0f }, 0.20f, 1.0f);   // along z
            }
        for (float t : { -0.5f, 0.0f, 0.5f })
        {
            line3 ({ t, -1.0f, -1.0f }, { t, -1.0f, 1.0f }, t == 0.0f ? 0.16f : 0.07f, 1.0f);
            line3 ({ -1.0f, -1.0f, t }, { 1.0f, -1.0f, t }, t == 0.0f ? 0.16f : 0.07f, 1.0f);
        }
        for (float f : ticks)
            if (isMajor (f))
            {
                line3 ({ -1.0f, tickY (f), -1.0f }, { 1.0f, tickY (f), -1.0f }, 0.09f, 1.0f);
                label3 (freqString (f), { -1.04f, tickY (f), -1.04f }, 0.7f, juce::Justification::right);
            }

        label3 ("L", { -1.12f, -1.0f, 0.0f }, 0.8f, juce::Justification::centred);
        label3 ("R", {  1.12f, -1.0f, 0.0f }, 0.8f, juce::Justification::centred);
        label3 ("FOCUSED", { 0.0f, -1.0f,  1.14f }, 0.7f, juce::Justification::centred);
        label3 ("DIFFUSE", { 0.0f, -1.0f, -1.14f }, 0.7f, juce::Justification::centred);
        label3 ("HIGH", { 0.0f,  1.1f, 0.0f }, 0.5f, juce::Justification::centred);
    }

    // ---- trails (recent history, faint) -----------------------------------------------------
    if (showTrails && histCount > 1)
    {
        for (int k = 0; k < histCount - 1; ++k)
        {
            const int idx = (histHead - histCount + k + historyLen * 2) % historyLen;
            const float age = (float) (k + 1) / (float) histCount;   // 0 = oldest, 1 = newest
            const auto& frame = history[(size_t) idx];

            for (int i = 0; i < N; ++i)
            {
                const auto& b = frame[(size_t) i];
                if (b.n < 0.05f)
                    continue;
                const auto p = proj (b.pos);
                if (! p.ok)
                    continue;

                const float r = (1.5f + 4.0f * b.n) * ui * (P.cam->ortho ? 1.0f : p.scale);
                g.setColour (bandColour (colorMode, b.y01, b.coh, b.corr).withAlpha (0.10f * age * b.n));
                g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
            }
        }
    }

    // ---- current frame ----------------------------------------------------------------------
    struct Item { int band; space::Projected p; };
    std::vector<Item> items;
    items.reserve ((size_t) N);

    for (int i = 0; i < N; ++i)
        if (bands[(size_t) i].n >= 0.03f)
            items.push_back ({ i, proj (bands[(size_t) i].pos) });

    // spine: a line that threads the bands from low to high, so the shape of the mix is easy to read
    if (showSpine)
    {
        for (size_t k = 1; k < items.size(); ++k)
        {
            const auto& a = items[k - 1];
            const auto& b = items[k];
            if (! a.p.ok || ! b.p.ok || b.band != a.band + 1)
                continue;

            const auto& ba = bands[(size_t) a.band];
            const auto& bb = bands[(size_t) b.band];
            g.setColour (bandColour (colorMode, bb.y01, bb.coh, bb.corr).withAlpha (0.12f + 0.5f * std::min (ba.n, bb.n)));
            g.drawLine (a.p.x, a.p.y, b.p.x, b.p.y, 1.0f + 1.6f * std::min (ba.n, bb.n));
        }
    }

    std::sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.p.depth > b.p.depth; });

    for (const auto& it : items)
    {
        if (! it.p.ok)
            continue;

        const BandPoint& b = bands[(size_t) it.band];
        const juce::Colour base = bandColour (colorMode, b.y01, b.coh, b.corr);
        const float persp = P.cam->ortho ? 1.0f : it.p.scale;
        const float rad = (3.0f + 15.0f * std::pow (b.n, 1.1f)) * ui * persp;
        const float x = it.p.x, y = it.p.y;

        g.setColour (base.withAlpha (0.05f + 0.20f * b.n));
        g.fillEllipse (x - rad * 2.1f, y - rad * 2.1f, rad * 4.2f, rad * 4.2f);

        g.setGradientFill (juce::ColourGradient (base.brighter (0.7f).withAlpha (0.55f + 0.45f * b.n), x - rad * 0.4f, y - rad * 0.45f,
                                                 base.darker (0.6f).withAlpha (0.55f + 0.45f * b.n),   x + rad * 0.7f, y + rad * 0.8f, true));
        g.fillEllipse (x - rad, y - rad, rad * 2.0f, rad * 2.0f);

        if (it.band == hoverBand)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawEllipse (x - rad - 4.0f, y - rad - 4.0f, (rad + 4.0f) * 2.0f, (rad + 4.0f) * 2.0f, 1.5f);
        }

        hits.push_back ({ it.band, panelIndex, { x, y }, rad });
    }

    // ---- HUD --------------------------------------------------------------------------------
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (fontOf (11.0f, true));
    const char* title = P.kind == 0 ? "2D  FRONT  -  pan x frequency"
                                    : (P.kind == 1 ? "2D  TOP  -  pan x depth" : "3D  VIEW");
    g.drawText (title, P.bounds.reduced (12.0f, 8.0f), juce::Justification::topLeft, false);

    if (P.kind == 2)
    {
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.setFont (fontOf (10.5f));
        g.drawText ("drag: orbit   |   wheel: zoom   |   double click: reset", P.bounds.reduced (12.0f, 8.0f),
                    juce::Justification::bottomLeft, false);
    }
}

//==============================================================================
void SpaceView::mouseDown (const juce::MouseEvent& e)
{
    computePanels();
    activePanel = panelAt (e.position);
    orbiting = activePanel >= 0 && panels[activePanel].kind == 2;

    if (orbiting)
    {
        orbitStartYaw = cam3D.yaw;
        orbitStartElev = cam3D.elev;
    }
}

void SpaceView::mouseDrag (const juce::MouseEvent& e)
{
    if (orbiting)
    {
        const auto d = e.getOffsetFromDragStart();
        cam3D.yaw  = orbitStartYaw + (float) d.x * 0.01f;
        cam3D.elev = juce::jlimit (0.03f, 1.5f, orbitStartElev + (float) d.y * 0.01f);
    }
}

void SpaceView::mouseUp (const juce::MouseEvent&)
{
    if (orbiting)
        saveCameras();
    orbiting = false;
}

void SpaceView::mouseMove (const juce::MouseEvent& e)
{
    hoverPos = e.position;
    hoverBand = bandAt (e.position);
}

void SpaceView::mouseExit (const juce::MouseEvent&)
{
    hoverBand = -1;
}

void SpaceView::mouseDoubleClick (const juce::MouseEvent& e)
{
    computePanels();
    const int pi = panelAt (e.position);
    if (pi < 0)
        return;

    if (panels[pi].kind == 2) { cam3D.yaw = 0.6f; cam3D.elev = 0.45f; }
    panels[pi].cam->zoom = 1.0f;
    saveCameras();
}

void SpaceView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    computePanels();
    const int pi = panelAt (e.position);
    if (pi < 0)
        return;

    auto& z = panels[pi].cam->zoom;
    z = juce::jlimit (0.4f, 3.0f, z * std::exp (wheel.deltaY * 0.6f));
    saveCameras();
}
