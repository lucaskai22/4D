#include "PluginEditor.h"

namespace
{
    const juce::Colour kBg      (0xff080b11);
    const juce::Colour kPanel   (0xff111723);
    const juce::Colour kAccent  (0xff33d0d6);
    const juce::Colour kText    (0xffc7d2e0);

    juce::Font fontOf (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
SpaceLookAndFeel::SpaceLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, kBg);

    setColour (juce::Slider::thumbColourId, kAccent);
    setColour (juce::Slider::trackColourId, kAccent.withAlpha (0.55f));
    setColour (juce::Slider::backgroundColourId, juce::Colour (0xff1c2535));
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0d121b));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff263145));

    setColour (juce::Label::textColourId, kText);

    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff161d2b));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2a3548));
    setColour (juce::ComboBox::arrowColourId, kAccent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141a27));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);

    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff161d2b));
    setColour (juce::TextButton::buttonOnColourId, kAccent.withAlpha (0.85f));
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff04121a));

    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, kAccent);
    setColour (juce::ToggleButton::tickDisabledColourId, juce::Colours::grey);

    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d121b));
    setColour (juce::TextEditor::textColourId, juce::Colours::white);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff263145));
    setColour (juce::TextEditor::focusedOutlineColourId, kAccent);
    setColour (juce::TextEditor::highlightColourId, kAccent.withAlpha (0.4f));
}

//==============================================================================
void NodeListComponent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    g.setColour (juce::Colour (0xff0d121b));
    g.fillRoundedRectangle (b.toFloat(), 6.0f);

    const auto& nodes = view.getNodes();

    if (nodes.empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (fontOf (12.0f));
        g.drawFittedText ("No nodes yet.\nSet other instances of 3D SPACE to Mode = Node.",
                          b.reduced (12), juce::Justification::centred, 3);
        return;
    }

    const int total = (int) nodes.size() * rowH;
    scroll = juce::jlimit (0.0f, (float) std::max (0, total - getHeight()), scroll);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (b);

    for (size_t i = 0; i < nodes.size(); ++i)
    {
        const auto& n = nodes[i];
        const int y = (int) i * rowH - (int) scroll;
        if (y + rowH < 0 || y > getHeight())
            continue;

        const juce::Rectangle<int> row (0, y, getWidth(), rowH);
        const auto col = n.muted ? juce::Colour (0xff7b8494) : space::groupColour (n.group);

        if (n.slot == view.getSelected())
        {
            g.setColour (kAccent.withAlpha (0.18f));
            g.fillRect (row);
        }

        g.setColour (col);
        g.fillEllipse ((float) row.getX() + 9.0f, (float) row.getCentreY() - 5.0f, 10.0f, 10.0f);

        g.setColour (juce::Colours::white.withAlpha (n.visible ? 0.92f : 0.35f));
        g.setFont (fontOf (12.5f, true));
        g.drawText (n.isSelf ? n.name + " (this)" : n.name, row.withTrimmedLeft (26).withTrimmedRight (74),
                    juce::Justification::centredLeft, true);

        g.setColour (col.brighter (0.4f).withAlpha (0.9f));
        g.setFont (fontOf (11.5f));
        g.drawText (n.levelDb <= -59.9f ? juce::String ("-inf") : juce::String (n.levelDb, 1) + " dB",
                    row.withTrimmedRight (8), juce::Justification::centredRight, false);

        g.setColour (col.withAlpha (0.8f));
        g.fillRect (row.getX() + 26, row.getBottom() - 4, (int) ((float) (row.getWidth() - 36) * n.lvl), 2);
    }
}

void NodeListComponent::mouseDown (const juce::MouseEvent& e)
{
    const auto& nodes = view.getNodes();
    const int idx = (int) ((float) e.y + scroll) / rowH;
    if (idx >= 0 && idx < (int) nodes.size())
        view.setSelected (nodes[(size_t) idx].slot);
}

void NodeListComponent::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    scroll -= w.deltaY * 120.0f;
    repaint();
}

//==============================================================================
int GroupChips::chipAt (juce::Point<int> p) const
{
    const int cell = getWidth() / 8;
    return cell > 0 ? juce::jlimit (0, 7, p.x / cell) : 0;
}

void GroupChips::paint (juce::Graphics& g)
{
    const int mask = proc.getUiInt ("groupMask", 255);
    const int cell = getWidth() / 8;

    for (int i = 0; i < 8; ++i)
    {
        const auto r = juce::Rectangle<float> ((float) (i * cell) + 2.0f, 2.0f, (float) cell - 4.0f, (float) getHeight() - 4.0f);
        const bool on = (mask & (1 << i)) != 0;
        const auto c = space::groupColour (i);

        g.setColour (on ? c : c.withAlpha (0.12f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? juce::Colour (0xff06101a) : c.withAlpha (0.5f));
        g.setFont (fontOf (12.0f, true));
        g.drawText (juce::String (i + 1), r, juce::Justification::centred, false);
    }
}

void GroupChips::mouseDown (const juce::MouseEvent& e)
{
    const int mask = proc.getUiInt ("groupMask", 255);
    proc.setUiValue ("groupMask", mask ^ (1 << chipAt (e.getPosition())));
    repaint();
}

//==============================================================================
ThreeDSpaceEditor::ThreeDSpaceEditor (ThreeDSpaceProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), view (p), nodeList (view), groupChips (p)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (view);

    // ---- header -----------------------------------------------------------------------------
    modeBox.addItemList (juce::StringArray { "Hub", "Node" }, 1);
    addAndMakeVisible (modeBox);
    modeAtt = std::make_unique<ComboAtt> (proc.apvts, "mode", modeBox);

    const char* viewNames[4] = { "2D Top", "2D Front", "3D", "2D + 3D" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = viewButtons[i];
        b.setButtonText (viewNames[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i]
        {
            proc.setUiValue ("viewMode", i);
            syncFromState();
        };
        addAndMakeVisible (b);
    }

    // ---- hub panel ---------------------------------------------------------------------------
    heading (headDisplay, "DISPLAY");
    heading (headGroups,  "GROUPS  (click to show / hide)");
    heading (headNodes,   "NODES");

    toggleOption (tgLabels, "showLabels");
    toggleOption (tgLevels, "showLevels");
    toggleOption (tgLinks,  "showLinks");
    toggleOption (tgTrails, "showTrails");
    toggleOption (tgRotate, "autoRotate");

    sizeByLabel.setText ("Size by", juce::dontSendNotification);
    addAndMakeVisible (sizeByLabel);
    sizeBy.addItem ("Audio level", 1);
    sizeBy.addItem ("Fader value", 2);
    sizeBy.onChange = [this] { proc.setUiValue ("levelFader", sizeBy.getSelectedId() == 2 ? 1 : 0); };
    addAndMakeVisible (sizeBy);

    addAndMakeVisible (groupChips);
    addAndMakeVisible (nodeList);

    // ---- node panel --------------------------------------------------------------------------
    heading (headNode, "THIS CHANNEL");

    nameEditor.setMultiLine (false);
    nameEditor.setReturnKeyStartsNewLine (false);
    nameEditor.setTextToShowWhenEmpty ("Name (auto)", juce::Colours::grey);
    nameEditor.setText (proc.getCustomName(), false);
    nameEditor.onTextChange = [this] { proc.setCustomName (nameEditor.getText()); };
    addAndMakeVisible (nameEditor);

    groupBox.addItemList (groupNames(), 1);
    addAndMakeVisible (groupBox);
    groupAtt = std::make_unique<ComboAtt> (proc.apvts, "group", groupBox);

    setupSlider (faderSlider, faderLabel, "Fader");
    setupSlider (azSlider,    azLabel,    "Azimuth");
    setupSlider (elSlider,    elLabel,    "Elevation");
    setupSlider (distSlider,  distLabel,  "Distance");

    faderSlider.textFromValueFunction = [] (double v) { return v <= -59.9 ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    faderSlider.valueFromTextFunction = [] (const juce::String& t)
    {
        return t.containsIgnoreCase ("inf") ? -60.0 : t.retainCharacters ("-0123456789.").getDoubleValue();
    };
    azSlider.setTextValueSuffix (" deg");
    elSlider.setTextValueSuffix (" deg");
    distSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    distSlider.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 100.0; };

    faderAtt = std::make_unique<SliderAtt> (proc.apvts, "fader", faderSlider);
    azAtt    = std::make_unique<SliderAtt> (proc.apvts, "azimuth", azSlider);
    elAtt    = std::make_unique<SliderAtt> (proc.apvts, "elevation", elSlider);
    distAtt  = std::make_unique<SliderAtt> (proc.apvts, "distance", distSlider);

    addAndMakeVisible (muteButton);
    addAndMakeVisible (applyButton);
    muteAtt  = std::make_unique<ButtonAtt> (proc.apvts, "mute", muteButton);
    applyAtt = std::make_unique<ButtonAtt> (proc.apvts, "applyToAudio", applyButton);

    helpLabel.setText ("Link the Fader parameter to this track's volume (parameter mapping / automation in your DAW) "
                       "so the hub sees the real fader. Or turn on 'Apply to audio' and use this fader as the channel fader.",
                       juce::dontSendNotification);
    helpLabel.setFont (fontOf (11.0f));
    helpLabel.setColour (juce::Label::textColourId, kText.withAlpha (0.55f));
    helpLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (helpLabel);

    statusLabel.setFont (fontOf (11.5f, true));
    statusLabel.setColour (juce::Label::textColourId, kAccent);
    addAndMakeVisible (statusLabel);

    // ---- window ------------------------------------------------------------------------------
    setResizable (true, true);
    setResizeLimits (780, 500, 2200, 1300);
    setSize (juce::jlimit (780, 2200, proc.getUiInt ("edW", 1000)),
             juce::jlimit (500, 1300, proc.getUiInt ("edH", 640)));

    lastHub = ! proc.isHub();   // force the first layout pass
    syncFromState();
    updateModeLayout();
    startTimerHz (10);
}

ThreeDSpaceEditor::~ThreeDSpaceEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ThreeDSpaceEditor::heading (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setFont (fontOf (11.0f, true));
    l.setColour (juce::Label::textColourId, kAccent.withAlpha (0.85f));
    addAndMakeVisible (l);
}

void ThreeDSpaceEditor::setupSlider (juce::Slider& s, juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setFont (fontOf (12.0f));
    addAndMakeVisible (l);

    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 20);
    s.setDoubleClickReturnValue (true, text == "Fader" ? 0.0 : (text == "Distance" ? 0.6 : 0.0));
    addAndMakeVisible (s);
}

void ThreeDSpaceEditor::toggleOption (juce::ToggleButton& b, const char* id)
{
    b.onClick = [this, &b, id] { proc.setUiValue (id, b.getToggleState() ? 1 : 0); };
    addAndMakeVisible (b);
}

//==============================================================================
void ThreeDSpaceEditor::syncFromState()
{
    const int mode = juce::jlimit (0, 3, proc.getUiInt ("viewMode", 3));
    for (int i = 0; i < 4; ++i)
        viewButtons[i].setToggleState (i == mode, juce::dontSendNotification);

    tgLabels.setToggleState (proc.getUiInt ("showLabels", 1) != 0, juce::dontSendNotification);
    tgLevels.setToggleState (proc.getUiInt ("showLevels", 1) != 0, juce::dontSendNotification);
    tgLinks .setToggleState (proc.getUiInt ("showLinks", 1) != 0,  juce::dontSendNotification);
    tgTrails.setToggleState (proc.getUiInt ("showTrails", 1) != 0, juce::dontSendNotification);
    tgRotate.setToggleState (proc.getUiInt ("autoRotate", 0) != 0, juce::dontSendNotification);
    sizeBy.setSelectedId (proc.getUiInt ("levelFader", 0) != 0 ? 2 : 1, juce::dontSendNotification);
}

void ThreeDSpaceEditor::updateModeLayout()
{
    const bool hub = proc.isHub();

    for (juce::Component* c : { (juce::Component*) &headDisplay, (juce::Component*) &headGroups, (juce::Component*) &headNodes,
                                (juce::Component*) &sizeByLabel, (juce::Component*) &tgLabels, (juce::Component*) &tgLevels,
                                (juce::Component*) &tgLinks, (juce::Component*) &tgTrails, (juce::Component*) &tgRotate,
                                (juce::Component*) &sizeBy, (juce::Component*) &groupChips, (juce::Component*) &nodeList })
        c->setVisible (hub);

    for (juce::Component* c : { (juce::Component*) &headNode, (juce::Component*) &nameEditor, (juce::Component*) &groupBox,
                                (juce::Component*) &faderLabel, (juce::Component*) &azLabel, (juce::Component*) &elLabel,
                                (juce::Component*) &distLabel, (juce::Component*) &faderSlider, (juce::Component*) &azSlider,
                                (juce::Component*) &elSlider, (juce::Component*) &distSlider, (juce::Component*) &muteButton,
                                (juce::Component*) &applyButton, (juce::Component*) &helpLabel, (juce::Component*) &statusLabel })
        c->setVisible (! hub);

    resized();
    repaint();
}

void ThreeDSpaceEditor::timerCallback()
{
    const bool hub = proc.isHub();
    if (hub != lastHub)
    {
        lastHub = hub;
        updateModeLayout();
    }

    syncFromState();

    const int count = (int) view.getNodes().size();
    if (hub)
    {
        headNodes.setText ("NODES  (" + juce::String (count) + ")", juce::dontSendNotification);
    }
    else
    {
        const bool linked = proc.getSelfSlotIndex() >= 0;
        statusLabel.setText (linked ? juce::String (count) + " node(s) visible to the hub"
                                    : juce::String ("Not connected (registry full?)"),
                             juce::dontSendNotification);

        const auto placeholder = proc.getDisplayName();
        if (placeholder != lastPlaceholder)
        {
            lastPlaceholder = placeholder;
            nameEditor.setTextToShowWhenEmpty (placeholder + "  (auto)", juce::Colours::grey);
            nameEditor.repaint();
        }

        if (! nameEditor.hasKeyboardFocus (true) && nameEditor.getText() != proc.getCustomName())
            nameEditor.setText (proc.getCustomName(), false);
    }
}

//==============================================================================
void ThreeDSpaceEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);

    auto header = getLocalBounds().removeFromTop (50);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff111a28), 0.0f, 0.0f, kBg, 0.0f, 50.0f, false));
    g.fillRect (header);
    g.setColour (juce::Colour (0xff1f2a3c));
    g.drawHorizontalLine (50, 0.0f, (float) getWidth());

    juce::AttributedString title;
    title.append ("3D", fontOf (26.0f, true), kAccent);
    title.append (" SPACE", fontOf (26.0f, true), juce::Colours::white);
    title.draw (g, juce::Rectangle<float> (16.0f, 6.0f, 240.0f, 38.0f));

    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.setFont (fontOf (11.0f));
    g.drawText (proc.isHub() ? "HUB  -  sees every node" : "NODE  -  reports to the hub",
                juce::Rectangle<int> (190, 16, 260, 20), juce::Justification::centredLeft, false);

    // side panel background
    auto side = getLocalBounds().withTrimmedTop (58).withTrimmedBottom (8).removeFromRight (272).withTrimmedRight (8);
    g.setColour (kPanel);
    g.fillRoundedRectangle (side.toFloat(), 8.0f);
}

void ThreeDSpaceEditor::resized()
{
    proc.setUiValue ("edW", getWidth());
    proc.setUiValue ("edH", getHeight());

    auto r = getLocalBounds();
    auto header = r.removeFromTop (50);

    modeBox.setBounds (header.removeFromRight (150).reduced (10, 11));

    const int vbW = 80, gap = 4;
    auto vbArea = header.removeFromRight (4 * vbW + 3 * gap + 16).reduced (8, 11);
    for (auto& b : viewButtons)
    {
        b.setBounds (vbArea.removeFromLeft (vbW));
        vbArea.removeFromLeft (gap);
    }

    r.removeFromTop (8);
    r.removeFromBottom (8);
    r.removeFromLeft (8);
    r.removeFromRight (8);

    auto side = r.removeFromRight (264);
    r.removeFromRight (8);
    view.setBounds (r);

    auto s = side.reduced (10, 10);

    if (proc.isHub())
    {
        headDisplay.setBounds (s.removeFromTop (18));
        auto row = s.removeFromTop (24);
        tgLabels.setBounds (row.removeFromLeft (row.getWidth() / 2));
        tgLevels.setBounds (row);
        row = s.removeFromTop (24);
        tgLinks.setBounds (row.removeFromLeft (row.getWidth() / 2));
        tgTrails.setBounds (row);
        tgRotate.setBounds (s.removeFromTop (24));
        s.removeFromTop (4);
        row = s.removeFromTop (26);
        sizeByLabel.setBounds (row.removeFromLeft (64));
        sizeBy.setBounds (row);
        s.removeFromTop (12);

        headGroups.setBounds (s.removeFromTop (18));
        groupChips.setBounds (s.removeFromTop (26));
        s.removeFromTop (12);

        headNodes.setBounds (s.removeFromTop (18));
        nodeList.setBounds (s);
    }
    else
    {
        headNode.setBounds (s.removeFromTop (18));
        nameEditor.setBounds (s.removeFromTop (26));
        s.removeFromTop (6);
        groupBox.setBounds (s.removeFromTop (26));
        s.removeFromTop (10);

        auto place = [&s] (juce::Label& l, juce::Slider& sl)
        {
            auto row = s.removeFromTop (30);
            l.setBounds (row.removeFromLeft (66));
            sl.setBounds (row);
        };
        place (faderLabel, faderSlider);
        place (azLabel, azSlider);
        place (elLabel, elSlider);
        place (distLabel, distSlider);

        s.removeFromTop (6);
        auto row = s.removeFromTop (24);
        muteButton.setBounds (row.removeFromLeft (80));
        applyButton.setBounds (row);
        s.removeFromTop (10);

        statusLabel.setBounds (s.removeFromTop (20));
        s.removeFromTop (4);
        helpLabel.setBounds (s.removeFromTop (110));
    }
}
