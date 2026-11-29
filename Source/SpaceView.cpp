#include "SpaceView.h"
#include <algorithm>
#include <cstring>

using space::Vec3;

namespace
{
    constexpr float kTwoPi = 6.28318530718f;

    juce::Font fontOf (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String dbString (float db)
    {
        return db <= -59.9f ? juce::String ("-inf") : juce::String (db, 1) + " dB";
    }

    void drawTag (juce::Graphics& g, const juce::String& text, float cx, float y, float h, juce::Colour c, bool bold = false)
    {
        g.setFont (fontOf (h, bold));
        const juce::Rectangle<float> r (cx - 90.0f, y, 180.0f, h + 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawText (text, r.translated (1.0f, 1.0f), juce::Justification::centredTop, false);
        g.setColour (c);
        g.drawText (text, r, juce::Justification::centredTop, false);
    }
}

//==============================================================================
SpaceView::SpaceView (ThreeDSpaceProcessor& p) : proc (p)
{
    camTop.ortho = true;    camTop.elev = space::pi * 0.5f;
    camFront.ortho = true;  camFront.elev = 0.0f;
    cam3D.ortho = false;

    cam3D.yaw    = proc.getUiFloat ("camYaw", 0.55f);
    cam3D.elev   = proc.getUiFloat ("camElev", 0.5f);
    cam3D.zoom   = proc.getUiFloat ("zoom3D", 1.0f);
    camTop.zoom  = proc.getUiFloat ("zoomTop", 1.0f);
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
    viewMode       = (ViewMode) juce::jlimit (0, 3, proc.getUiInt ("viewMode", 3));
    showLabels     = proc.getUiInt ("showLabels", 1) != 0;
    showLevels     = proc.getUiInt ("showLevels", 1) != 0;
    showLinks      = proc.getUiInt ("showLinks", 1) != 0;
    showTrails     = proc.getUiInt ("showTrails", 1) != 0;
    autoRotate     = proc.getUiInt ("autoRotate", 0) != 0;
    levelFromFader = proc.getUiInt ("levelFader", 0) != 0;
}

void SpaceView::timerCallback()
{
    readSettings();
    refreshNodes();

    if (autoRotate && ! orbiting && (viewMode == ViewMode::perspective || viewMode == ViewMode::split))
        cam3D.yaw += 0.004f;

    repaint();
}

void SpaceView::refreshNodes()
{
    auto& reg = space::SharedRegistry::get();
    const auto now = juce::Time::currentTimeMillis();
    const int self = proc.getSelfSlotIndex();
    const int mask = proc.getUiInt ("groupMask", 255);

    nodes.clear();

    for (int i = 0; i < space::SharedRegistry::maxSlots; ++i)
    {
        auto* s = reg.at (i);

        if (! space::SharedRegistry::isAlive (*s, now))
        {
            smooth[(size_t) i] = 0.0f;
            trails[(size_t) i].clear();
            continue;
        }

        Node n;
        n.slot    = i;
        n.isSelf  = (i == self);

        char buf[sizeof (s->name)];
        std::memcpy (buf, s->name, sizeof (buf));
        buf[sizeof (buf) - 1] = 0;
        n.name = juce::String::fromUTF8 (buf);
        if (n.name.isEmpty())
            n.name = "Node " + juce::String (i + 1);

        n.group   = juce::jlimit (0, 7, (int) s->group.load());
        n.muted   = s->muted.load() != 0;
        n.peakL   = s->peakL.load();
        n.peakR   = s->peakR.load();
        n.rms     = s->rms.load();
        n.faderDb = s->faderDb.load();
        n.az      = s->azimuth.load();
        n.el      = s->elevation.load();
        n.dist    = s->distance.load();
        n.visible = (mask & (1 << n.group)) != 0;

        if (i == dragSlot)      // keep the dragged node under the mouse until the node confirms it
        {
            n.az = dragAz;
            n.el = dragEl;
            n.dist = dragDist;
        }

        n.pos = space::fromSpherical (n.az, n.el, n.dist);

        n.levelDb = levelFromFader ? n.faderDb : space::linToDb (std::max (n.peakL, n.peakR));
        const float target = space::dbToNorm (n.levelDb);
        float& sm = smooth[(size_t) i];
        sm += (target - sm) * (target > sm ? 0.6f : 0.12f);
        n.lvl = sm;

        auto& tr = trails[(size_t) i];
        if (tr.empty() || std::abs (tr.back().x - n.pos.x) + std::abs (tr.back().y - n.pos.y) + std::abs (tr.back().z - n.pos.z) > 0.01f)
        {
            tr.push_back (n.pos);
            if (tr.size() > 48)
                tr.erase (tr.begin());
        }

        nodes.push_back (std::move (n));
    }

    if (selectedSlot >= 0 && findNode (selectedSlot) == nullptr)
        selectedSlot = -1;
}

SpaceView::Node* SpaceView::findNode (int slot) noexcept
{
    for (auto& n : nodes)
        if (n.slot == slot)
            return &n;
    return nullptr;
}

bool SpaceView::canMove (int slot) const
{
    return proc.isHub() || slot == proc.getSelfSlotIndex();
}

//==============================================================================
void SpaceView::computePanels()
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    numPanels = 1;

    switch (viewMode)
    {
        case ViewMode::top:         panels[0] = { b, &camTop, 0 };   break;
        case ViewMode::front:       panels[0] = { b, &camFront, 1 }; break;
        case ViewMode::perspective: panels[0] = { b, &cam3D, 2 };    break;
        case ViewMode::split:
        {
            auto left = b.removeFromLeft (b.getWidth() * 0.5f - 3.0f);
            b.removeFromLeft (6.0f);
            panels[0] = { left, &camTop, 0 };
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

//==============================================================================
void SpaceView::paint (juce::Graphics& g)
{
    computePanels();
    hits.clear();

    g.fillAll (juce::Colour (0xff070a10));

    for (int i = 0; i < numPanels; ++i)
        drawPanel (g, panels[i], i);

    if (nodes.empty())
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (fontOf (14.0f, true));
        g.drawText ("No nodes yet", r.withSizeKeepingCentre (r.getWidth(), 20.0f).translated (0.0f, 90.0f), juce::Justification::centred, false);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (fontOf (12.0f));
        g.drawText ("Insert 3D SPACE on your tracks / groups and set Mode = Node",
                    r.withSizeKeepingCentre (r.getWidth(), 20.0f).translated (0.0f, 112.0f), juce::Justification::centred, false);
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x2630d5ff), cx, cy,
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

    // plane: 0 = floor (XZ), 1 = front (XY), 2 = side (ZY)
    auto circle3 = [&] (int plane, float r, float alpha, float thick)
    {
        juce::Path path;
        bool started = false;
        for (int i = 0; i <= 96; ++i)
        {
            const float a = kTwoPi * (float) i / 96.0f;
            const float s = r * std::sin (a), c = r * std::cos (a);
            const Vec3 w = plane == 0 ? Vec3 { s, 0.0f, c } : (plane == 1 ? Vec3 { s, c, 0.0f } : Vec3 { 0.0f, s, c });
            const auto p = proj (w);
            if (! p.ok) { started = false; continue; }
            if (! started) { path.startNewSubPath (p.x, p.y); started = true; }
            else path.lineTo (p.x, p.y);
        }
        g.setColour (lineCol.withAlpha (alpha));
        g.strokePath (path, juce::PathStrokeType (thick));
    };

    auto tag3 = [&] (const juce::String& t, Vec3 w, float alpha)
    {
        const auto p = proj (w);
        if (p.ok)
            drawTag (g, t, p.x, p.y - 6.0f * ui, 11.0f * ui, juce::Colour (0xffa9bdd6).withAlpha (alpha));
    };

    // ---- grid -----------------------------------------------------------------------------
    if (P.kind == 1)    // front view: rings in the XY plane, like a target
    {
        for (float r : { 0.25f, 0.5f, 0.75f })
            circle3 (1, r, 0.10f, 1.0f);
        circle3 (1, 1.0f, 0.35f, 1.2f);
        line3 ({ -1, 0, 0 }, { 1, 0, 0 }, 0.18f, 1.0f);
        line3 ({ 0, -1, 0 }, { 0, 1, 0 }, 0.18f, 1.0f);
        tag3 ("L", { -1.15f, 0, 0 }, 0.7f);
        tag3 ("R", { 1.15f, 0, 0 }, 0.7f);
        tag3 ("UP", { 0, 1.12f, 0 }, 0.7f);
        tag3 ("DOWN", { 0, -1.22f, 0 }, 0.7f);
    }
    else
    {
        for (float r : { 0.25f, 0.5f, 0.75f })
            circle3 (0, r, 0.10f, 1.0f);
        circle3 (0, 1.0f, 0.35f, 1.2f);

        for (int k = 0; k < 12; ++k)
        {
            const float a = space::deg2rad (30.0f * (float) k);
            line3 ({ 0, 0, 0 }, { std::sin (a), 0, std::cos (a) }, k % 3 == 0 ? 0.18f : 0.07f, 1.0f);
        }

        if (P.kind == 2)
        {
            circle3 (1, 1.0f, 0.14f, 1.0f);
            circle3 (2, 1.0f, 0.14f, 1.0f);
            line3 ({ 0, -1, 0 }, { 0, 1, 0 }, 0.12f, 1.0f);
            tag3 ("UP", { 0, 1.12f, 0 }, 0.6f);
        }

        tag3 ("FRONT", { 0, 0, 1.17f }, 0.8f);
        tag3 ("BACK",  { 0, 0, -1.17f }, 0.6f);
        tag3 ("L", { -1.12f, 0, 0 }, 0.7f);
        tag3 ("R", {  1.12f, 0, 0 }, 0.7f);
    }

    // ---- listener ---------------------------------------------------------------------------
    {
        const auto o = proj ({ 0, 0, 0 });
        const auto f = proj ({ 0, 0, 0.22f });
        if (o.ok)
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            if (f.ok)
            {
                const float dx = f.x - o.x, dy = f.y - o.y, len = std::sqrt (dx * dx + dy * dy);
                if (len > 4.0f)
                {
                    const float ux = dx / len, uy = dy / len, hs = 7.0f * ui;
                    g.drawLine (o.x, o.y, f.x, f.y, 2.0f);
                    juce::Path head;
                    head.addTriangle (f.x + ux * hs, f.y + uy * hs,
                                      f.x - ux * hs * 0.2f - uy * hs * 0.7f, f.y - uy * hs * 0.2f + ux * hs * 0.7f,
                                      f.x - ux * hs * 0.2f + uy * hs * 0.7f, f.y - uy * hs * 0.2f - ux * hs * 0.7f);
                    g.fillPath (head);
                }
            }
            g.fillEllipse (o.x - 5.0f * ui, o.y - 5.0f * ui, 10.0f * ui, 10.0f * ui);
            g.drawEllipse (o.x - 9.0f * ui, o.y - 9.0f * ui, 18.0f * ui, 18.0f * ui, 1.2f);
        }
    }

    // ---- nodes ------------------------------------------------------------------------------
    struct Item { const Node* n; space::Projected p, fp; };
    std::vector<Item> items;
    items.reserve (nodes.size());

    for (const auto& n : nodes)
        if (n.visible)
            items.push_back ({ &n, proj (n.pos), proj ({ n.pos.x, 0.0f, n.pos.z }) });

    std::sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.p.depth > b.p.depth; });

    // underlay: trails, links, drop lines
    for (const auto& it : items)
    {
        if (! it.p.ok) continue;
        const Node& n = *it.n;
        const juce::Colour base = n.muted ? juce::Colour (0xff7b8494) : space::groupColour (n.group);

        if (showTrails)
        {
            const auto& tr = trails[(size_t) n.slot];
            if (tr.size() > 1)
            {
                juce::Path path;
                bool started = false;
                for (const auto& w : tr)
                {
                    const auto p = proj (w);
                    if (! p.ok) continue;
                    if (! started) { path.startNewSubPath (p.x, p.y); started = true; }
                    else path.lineTo (p.x, p.y);
                }
                g.setColour (base.withAlpha (0.28f));
                g.strokePath (path, juce::PathStrokeType (1.4f));
            }
        }

        if (showLinks)
        {
            const auto o = proj ({ 0, 0, 0 });
            if (o.ok)
            {
                g.setColour (base.withAlpha (0.05f + 0.35f * n.lvl));
                g.drawLine (o.x, o.y, it.p.x, it.p.y, 1.0f + 2.0f * n.lvl);
            }
        }

        if (P.kind != 0 && it.fp.ok && std::abs (n.pos.y) > 0.01f)
        {
            const float dashes[] = { 3.0f, 3.0f };
            g.setColour (base.withAlpha (0.35f));
            g.drawDashedLine (juce::Line<float> (it.p.x, it.p.y, it.fp.x, it.fp.y), dashes, 2, 1.0f);

            if (P.kind == 2)
            {
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                const float r = 7.0f * ui * it.fp.scale;
                g.fillEllipse (it.fp.x - r, it.fp.y - r * 0.45f, r * 2.0f, r * 0.9f);
            }
        }
    }

    // spheres + labels
    for (const auto& it : items)
    {
        if (! it.p.ok) continue;
        const Node& n = *it.n;

        const float lvl   = n.lvl;
        const juce::Colour base = n.muted ? juce::Colour (0xff7b8494) : space::groupColour (n.group);
        const float alpha = n.muted ? 0.55f : 1.0f;
        const float persp = P.cam->ortho ? 1.0f : it.p.scale;
        const float rad   = (6.5f + 11.0f * lvl) * ui * persp;
        const float x = it.p.x, y = it.p.y;

        g.setColour (base.withAlpha (alpha * (0.08f + 0.22f * lvl)));
        g.fillEllipse (x - rad * 2.0f, y - rad * 2.0f, rad * 4.0f, rad * 4.0f);

        g.setGradientFill (juce::ColourGradient (base.brighter (0.8f).withAlpha (alpha), x - rad * 0.4f, y - rad * 0.45f,
                                                 base.darker (0.7f).withAlpha (alpha),  x + rad * 0.7f, y + rad * 0.8f, true));
        g.fillEllipse (x - rad, y - rad, rad * 2.0f, rad * 2.0f);

        if (lvl > 0.01f)
        {
            juce::Path arc;
            const float ar = rad + 4.0f * ui;
            arc.addCentredArc (x, y, ar, ar, 0.0f, 0.0f, kTwoPi * lvl, true);
            g.setColour (base.brighter (0.3f).withAlpha (0.9f * alpha));
            g.strokePath (arc, juce::PathStrokeType (2.0f * ui));
        }

        if (n.slot == selectedSlot)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawEllipse (x - rad - 8.0f * ui, y - rad - 8.0f * ui, (rad + 8.0f * ui) * 2.0f, (rad + 8.0f * ui) * 2.0f, 1.5f);
        }

        if (n.isSelf)
        {
            const float dashes[] = { 4.0f, 3.0f };
            juce::Path ring;
            ring.addEllipse (x - rad - 13.0f * ui, y - rad - 13.0f * ui, (rad + 13.0f * ui) * 2.0f, (rad + 13.0f * ui) * 2.0f);
            juce::Path dashed;
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, ring, dashes, 2);
            g.setColour (juce::Colour (0xff33d0d6).withAlpha (0.9f));
            g.fillPath (dashed);
        }

        float ty = y + rad + 6.0f * ui;
        if (showLabels)
        {
            drawTag (g, n.isSelf ? n.name + "  (this)" : n.name, x, ty, 11.5f * ui, juce::Colours::white.withAlpha (0.92f * alpha), true);
            ty += 14.0f * ui;
        }
        if (showLevels)
        {
            juce::String t = dbString (n.levelDb);
            if (P.kind == 0 && std::abs (n.el) >= 1.0f)
                t += "   el " + juce::String (juce::roundToInt (n.el)) + juce::String::charToString ((juce::juce_wchar) 0x00b0);
            drawTag (g, t, x, ty, 10.5f * ui, base.brighter (0.4f).withAlpha (0.85f * alpha));
        }

        hits.push_back ({ n.slot, panelIndex, { x, y }, rad });
    }

    // ---- HUD --------------------------------------------------------------------------------
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (fontOf (11.0f, true));
    const char* title = P.kind == 0 ? "2D  TOP VIEW" : (P.kind == 1 ? "2D  FRONT VIEW" : "3D  VIEW");
    g.drawText (title, P.bounds.reduced (12.0f, 8.0f), juce::Justification::topLeft, false);

    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.setFont (fontOf (10.5f));
    juce::String hint = proc.isHub() ? "drag a node to move it   |   shift+drag: height   |   wheel: zoom"
                                     : "drag your node (dashed ring)   |   shift+drag: height   |   wheel: zoom";
    if (P.kind == 2) hint += "   |   drag empty space: orbit";
    g.drawText (hint, P.bounds.reduced (12.0f, 8.0f), juce::Justification::bottomLeft, false);
}

//==============================================================================
void SpaceView::mouseDown (const juce::MouseEvent& e)
{
    computePanels();
    dragSlot = -1;
    orbiting = false;
    activePanel = panelAt (e.position);

    if (activePanel < 0)
        return;

    int best = -1;
    float bestDist = 1.0e9f;

    for (const auto& h : hits)
    {
        if (h.panel != activePanel)
            continue;
        const float d = h.centre.getDistanceFrom (e.position);
        if (d <= h.radius + 8.0f && d < bestDist)
        {
            best = h.slot;
            bestDist = d;
        }
    }

    selectedSlot = best;

    if (best >= 0)
    {
        if (canMove (best))
            if (auto* n = findNode (best))
            {
                dragSlot = best;
                dragStartPos = n->pos;
                dragStartMouse = e.position;
                dragVertical = e.mods.isShiftDown();
                dragAz = n->az;
                dragEl = n->el;
                dragDist = n->dist;
            }
    }
    else if (panels[activePanel].kind == 2)
    {
        orbiting = true;
        orbitStartYaw = cam3D.yaw;
        orbitStartElev = cam3D.elev;
    }
}

void SpaceView::mouseDrag (const juce::MouseEvent& e)
{
    if (activePanel < 0 || activePanel >= numPanels)
        return;

    const Panel& P = panels[activePanel];

    if (dragSlot >= 0)
    {
        Vec3 np = dragStartPos;
        const float S = std::max (1.0f, P.scale());

        if (dragVertical)
        {
            np.y = juce::jlimit (-1.0f, 1.0f, dragStartPos.y - (e.position.y - dragStartMouse.y) / S);
        }
        else
        {
            const bool ok = (P.kind == 1)
                ? space::rayToPlane (*P.cam, S, P.cx(), P.cy(), e.position.x, e.position.y, 2, dragStartPos.z, np)
                : space::rayToPlane (*P.cam, S, P.cx(), P.cy(), e.position.x, e.position.y, 1, dragStartPos.y, np);
            if (! ok)
                return;
        }

        const auto sph = space::toSpherical (np, dragAz);
        dragAz = sph.az;
        dragEl = sph.el;
        dragDist = sph.dist;
        proc.requestMove (dragSlot, dragAz, dragEl, dragDist);
    }
    else if (orbiting)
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

    dragSlot = -1;
    orbiting = false;
}

void SpaceView::mouseDoubleClick (const juce::MouseEvent& e)
{
    computePanels();
    const int pi = panelAt (e.position);
    if (pi < 0)
        return;

    for (const auto& h : hits)
        if (h.panel == pi && h.centre.getDistanceFrom (e.position) <= h.radius + 8.0f)
            return;

    if (panels[pi].kind == 2) { cam3D.yaw = 0.55f; cam3D.elev = 0.5f; }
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
