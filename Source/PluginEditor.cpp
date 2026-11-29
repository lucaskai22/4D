#include "PluginEditor.h"

namespace
{
    const juce::Colour kBg     (0xff080b11);
    const juce::Colour kPanel  (0xff111723);
    const juce::Colour kAccent (0xff33d0d6);
    const juce::Colour kText   (0xffc7d2e0);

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
}

//==============================================================================
void MeterPanel::timerCallback()
{
    proc.getSnapshot (snap);
    corrSmooth += (snap.gCorr - corrSmooth) * 0.2f;
    balSmooth  += (snap.gBal  - balSmooth)  * 0.2f;
    repaint();
}

void MeterPanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0d121b));
    g.fillRoundedRectangle (b, 6.0f);
    b = b.reduced (10.0f, 8.0f);

    const float rowH = b.getHeight() / 4.0f;
    const float labelW = 74.0f;

    auto row = [&] (int i, const juce::String& name, const juce::String& value)
    {
        auto r = b.withY (b.getY() + rowH * (float) i).withHeight (rowH);
        g.setColour (kText.withAlpha (0.75f));
        g.setFont (fontOf (11.5f));
        g.drawText (name, r.withWidth (labelW), juce::Justification::centredLeft, false);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawText (value, r.removeFromRight (52.0f), juce::Justification::centredRight, false);
        r.removeFromLeft (labelW);
        r.removeFromRight (4.0f);
        return r.withSizeKeepingCentre (r.getWidth(), 8.0f);
    };

    auto peakRow = [&] (int i, const juce::String& name, float lin)
    {
        const float db = space::linToDb (lin);
        auto bar = row (i, name, db <= -59.9f ? juce::String ("-inf") : juce::String (db, 1));
        g.setColour (juce::Colour (0xff1c2535));
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (db > -1.0f ? juce::Colour (0xffff5a6a) : kAccent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * space::dbToNorm (db)), 4.0f);
    };

    peakRow (0, "Peak L", snap.peakL);
    peakRow (1, "Peak R", snap.peakR);

    // correlation: -1 .. +1, zero in the middle
    {
        auto bar = row (2, "Correlation", juce::String (corrSmooth, 2));
        g.setColour (juce::Colour (0xff1c2535));
        g.fillRoundedRectangle (bar, 4.0f);
        const float mid = bar.getCentreX();
        const float x = mid + corrSmooth * bar.getWidth() * 0.5f;
        g.setColour (corrSmooth < 0.0f ? juce::Colour (0xffff5a6a) : juce::Colour (0xff5ce08a));
        g.fillRect (juce::Rectangle<float> (std::min (mid, x), bar.getY(), std::abs (x - mid), bar.getHeight()));
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawVerticalLine ((int) mid, bar.getY() - 2.0f, bar.getBottom() + 2.0f);
    }

    // balance: L .. R
    {
        const int pct = juce::roundToInt (balSmooth * 100.0f);
        auto bar = row (3, "Balance", std::abs (pct) < 2 ? juce::String ("C") : (pct < 0 ? "L " : "R ") + juce::String (std::abs (pct)));
        g.setColour (juce::Colour (0xff1c2535));
        g.fillRoundedRectangle (bar, 4.0f);
        const float mid = bar.getCentreX();
        const float x = mid + balSmooth * bar.getWidth() * 0.5f;
        g.setColour (kAccent);
        g.fillRect (juce::Rectangle<float> (std::min (mid, x), bar.getY(), std::abs (x - mid), bar.getHeight()));
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawVerticalLine ((int) mid, bar.getY() - 2.0f, bar.getBottom() + 2.0f);
    }
}

//==============================================================================
ThreeDSpaceEditor::ThreeDSpaceEditor (ThreeDSpaceProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), view (p), meters (p)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (view);
    addAndMakeVisible (meters);

    const char* viewNames[4] = { "2D Front", "2D Top", "3D", "2D + 3D" };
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

    heading (headView,     "DISPLAY");
    heading (headResponse, "RESPONSE");
    heading (headMeters,   "STEREO");

    toggleOption (tgSpine,  "showSpine");
    toggleOption (tgTrails, "showTrails");
    toggleOption (tgLabels, "showLabels");
    toggleOption (tgRotate, "autoRotate");

    colorLabel.setText ("Color by", juce::dontSendNotification);
    addAndMakeVisible (colorLabel);
    colorBox.addItem ("Frequency", 1);
    colorBox.addItem ("Depth (focus)", 2);
    colorBox.addItem ("Phase", 3);
    colorBox.onChange = [this] { proc.setUiValue ("colorMode", colorBox.getSelectedId() - 1); };
    addAndMakeVisible (colorBox);

    setupSlider (gainSlider,    gainLabel,    "Gain",    12.0);
    setupSlider (floorSlider,   floorLabel,   "Floor",   -70.0);
    setupSlider (releaseSlider, releaseLabel, "Release", 300.0);
    setupSlider (tiltSlider,    tiltLabel,    "Tilt",    3.0);

    gainAtt    = std::make_unique<SliderAtt> (proc.apvts, "gain",    gainSlider);
    floorAtt   = std::make_unique<SliderAtt> (proc.apvts, "floor",   floorSlider);
    releaseAtt = std::make_unique<SliderAtt> (proc.apvts, "release", releaseSlider);
    tiltAtt    = std::make_unique<SliderAtt> (proc.apvts, "tilt",    tiltSlider);

    legend.setText ("Left / right = pan\n"
                    "Up / down = frequency (lows at the bottom)\n"
                    "Front / back = focused (same in L and R) to diffuse (wide, reverb, ambience)\n\n"
                    "Insert it on the channel where your routing ends. The audio is not modified.",
                    juce::dontSendNotification);
    legend.setFont (fontOf (11.0f));
    legend.setColour (juce::Label::textColourId, kText.withAlpha (0.55f));
    legend.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (legend);

    setResizable (true, true);
    setResizeLimits (800, 560, 2200, 1300);
    setSize (juce::jlimit (800, 2200, proc.getUiInt ("edW", 1040)),
             juce::jlimit (560, 1300, proc.getUiInt ("edH", 660)));

    syncFromState();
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

void ThreeDSpaceEditor::setupSlider (juce::Slider& s, juce::Label& l, const juce::String& text, double defaultValue)
{
    l.setText (text, juce::dontSendNotification);
    l.setFont (fontOf (12.0f));
    addAndMakeVisible (l);

    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 20);
    s.setDoubleClickReturnValue (true, defaultValue);
    addAndMakeVisible (s);
}

void ThreeDSpaceEditor::toggleOption (juce::ToggleButton& b, const char* id)
{
    b.onClick = [this, &b, id] { proc.setUiValue (id, b.getToggleState() ? 1 : 0); };
    addAndMakeVisible (b);
}

void ThreeDSpaceEditor::syncFromState()
{
    const int mode = juce::jlimit (0, 3, proc.getUiInt ("viewMode", 3));
    for (int i = 0; i < 4; ++i)
        viewButtons[i].setToggleState (i == mode, juce::dontSendNotification);

    tgSpine .setToggleState (proc.getUiInt ("showSpine", 1)  != 0, juce::dontSendNotification);
    tgTrails.setToggleState (proc.getUiInt ("showTrails", 1) != 0, juce::dontSendNotification);
    tgLabels.setToggleState (proc.getUiInt ("showLabels", 1) != 0, juce::dontSendNotification);
    tgRotate.setToggleState (proc.getUiInt ("autoRotate", 0) != 0, juce::dontSendNotification);
    colorBox.setSelectedId (juce::jlimit (0, 2, proc.getUiInt ("colorMode", 0)) + 1, juce::dontSendNotification);
}

void ThreeDSpaceEditor::timerCallback()
{
    syncFromState();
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
    g.drawText ("stereo field analyzer", juce::Rectangle<int> (190, 16, 220, 20), juce::Justification::centredLeft, false);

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

    const int vbW = 82, gap = 4;
    auto vbArea = header.removeFromRight (4 * vbW + 3 * gap + 20).reduced (8, 11);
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

    headView.setBounds (s.removeFromTop (18));
    auto row = s.removeFromTop (24);
    tgSpine.setBounds (row.removeFromLeft (row.getWidth() / 2));
    tgTrails.setBounds (row);
    row = s.removeFromTop (24);
    tgLabels.setBounds (row.removeFromLeft (row.getWidth() / 2));
    tgRotate.setBounds (row);
    s.removeFromTop (4);
    row = s.removeFromTop (26);
    colorLabel.setBounds (row.removeFromLeft (64));
    colorBox.setBounds (row);
    s.removeFromTop (14);

    headResponse.setBounds (s.removeFromTop (18));
    auto place = [&s] (juce::Label& l, juce::Slider& sl)
    {
        auto rw = s.removeFromTop (30);
        l.setBounds (rw.removeFromLeft (64));
        sl.setBounds (rw);
    };
    place (gainLabel, gainSlider);
    place (floorLabel, floorSlider);
    place (releaseLabel, releaseSlider);
    place (tiltLabel, tiltSlider);
    s.removeFromTop (14);

    headMeters.setBounds (s.removeFromTop (18));
    meters.setBounds (s.removeFromTop (116));
    s.removeFromTop (10);

    legend.setBounds (s);
}
