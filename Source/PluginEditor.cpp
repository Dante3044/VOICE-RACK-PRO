#include "PluginEditor.h"

namespace
{
    constexpr int kWidth  = 1100;
    constexpr int kHeight = 620;

    // Geometria de las zonas
    const juce::Rectangle<int> headerArea  { 30, 8, 1040, 96 };
    const juce::Rectangle<int> label1Area  { 36, 108, 700, 22 };
    const juce::Rectangle<int> row1Area    { 30, 132, 1040, 176 };
    const juce::Rectangle<int> label2Area  { 36, 312, 700, 22 };
    const juce::Rectangle<int> row2Area    { 30, 336, 1040, 176 };
    const juce::Rectangle<int> bottomArea  { 30, 520, 1040, 84 };

    juce::Rectangle<int> row1Module (int i) { return { row1Area.getX() + i * 260, row1Area.getY(), 260, row1Area.getHeight() }; }
    juce::Rectangle<int> row2Module (int i) { return { row2Area.getX() + i * 208, row2Area.getY(), 208, row2Area.getHeight() }; }

    void drawInsetPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 6.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), corner);

        g.setGradientFill (juce::ColourGradient (vrp::ui::col::chassisLight.brighter (0.05f), r.getX(), r.getY(),
                                                 vrp::ui::col::chassis.darker (0.05f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);
        vrp::ui::drawBrushedLines (g, r.reduced (2.0f), 0.025f);

        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (r.reduced (1.0f), corner, 1.0f);
        g.setColour (juce::Colour (0xff17150F));
        g.drawRoundedRectangle (r, corner, 1.5f);
    }

    void drawModuleTitle (juce::Graphics& g, juce::Rectangle<int> m, const juce::String& title)
    {
        g.setFont (vrp::ui::makeFont (15.0f, true));
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawText (title, m.getX(), m.getY() + 8, m.getWidth(), 20, juce::Justification::centred, false);
        g.setColour (vrp::ui::col::cream);
        g.drawText (title, m.getX(), m.getY() + 7, m.getWidth(), 20, juce::Justification::centred, false);
    }

    void drawDivider (juce::Graphics& g, int x, int y, int h)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawVerticalLine (x, (float) y, (float) (y + h));
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine (x + 1, (float) y, (float) (y + h));
    }

    void tintModule (juce::Graphics& g, juce::Rectangle<int> m, juce::Colour c, float alpha, bool radial)
    {
        const auto r = m.toFloat().reduced (3.0f);
        if (radial)
            g.setGradientFill (juce::ColourGradient (c.withAlpha (alpha), r.getCentreX() - 40.0f, r.getCentreY() + 5.0f,
                                                     c.withAlpha (0.0f), r.getCentreX() + 60.0f, r.getBottom(), true));
        else
            g.setGradientFill (juce::ColourGradient (c.withAlpha (alpha), r.getX(), r.getY(),
                                                     c.withAlpha (0.0f), r.getRight(), r.getBottom(), false));
        g.fillRect (r);
    }

    void drawSectionLabel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, const juce::String& sub)
    {
        juce::AttributedString text;
        text.setJustification (juce::Justification::centredLeft);
        text.append (title + "  ", vrp::ui::makeFont (14.5f, true), vrp::ui::col::cream);
        text.append (sub, vrp::ui::makeFont (12.0f), vrp::ui::col::cream.withAlpha (0.65f));
        text.draw (g, area.toFloat());
    }
}

//==============================================================================
VoiceRackAudioProcessorEditor::VoiceRackAudioProcessorEditor (VoiceRackAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (kWidth, kHeight);
    setResizable (false, false);

    for (auto* c : std::initializer_list<juce::Component*> {
             &modeSel, &hpfSel, &vuIn, &vuOut, &presetsBtn, &osBtn, &bypassBtn,
             &deboxyAmount, &deboxyFreq, &deboxyOn,
             &deharshAmount, &deharshOn, &harshCurve,
             &deessSens, &deessOn, &deessLeds,
             &compAmount, &compOn, &compSpeed, &compAuto, &compBar,
             &satDrive, &satOn, &satType,
             &airAmount, &airClarity, &airOn,
             &widthAmount, &widthOn,
             &delayMix, &delayTime, &delayFeedback, &delayOn, &delayDuck,
             &revMix, &revSize, &revOn, &revDuck,
             &inputSlider, &outputSlider, &gainMatch, &globalMix })
        addAndMakeVisible (c);

    // Botones superiores
    osBtn.setClickingTogglesState (true);
    bypassBtn.setClickingTogglesState (true);
    osBtn.setColour (juce::TextButton::buttonOnColourId, vrcol::amber);
    osBtn.setColour (juce::TextButton::textColourOnId, vrcol::amber);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, vrcol::red);
    bypassBtn.setColour (juce::TextButton::textColourOnId, vrcol::red);
    osAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, ids::oversampling, osBtn);
    bypassAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, ids::bypass, bypassBtn);
    presetsBtn.onClick = [this] { showPresetMenu(); };

    // Sliders INPUT / OUTPUT
    for (auto* s : { &inputSlider, &outputSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setPopupDisplayEnabled (true, false, this);
    }
    inputAttachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, ids::input, inputSlider);
    outputAttachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, ids::output, outputSlider);
    inputSlider.setDoubleClickReturnValue (true, 0.0);
    outputSlider.setDoubleClickReturnValue (true, 0.0);

    startTimerHz (30);
}

VoiceRackAudioProcessorEditor::~VoiceRackAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void VoiceRackAudioProcessorEditor::timerCallback()
{
    vuIn.setLevelDb (proc.inputLevelDb.load());
    vuOut.setLevelDb (proc.outputLevelDb.load());
    deessLeds.setGrDb (proc.deEssGrDb.load());
    compBar.setGrDb (proc.compGrDb.load());

    if (auto* a = proc.apvts.getRawParameterValue (ids::deharshAmount))
        harshCurve.setAmount (a->load());
}

void VoiceRackAudioProcessorEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    for (int i = 0; i < VoiceRackAudioProcessor::getNumFactoryPresets(); ++i)
        menu.addItem (i + 1, VoiceRackAudioProcessor::getFactoryPresetName (i));

    juce::Component::SafePointer<VoiceRackAudioProcessorEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetsBtn),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                safe->proc.applyFactoryPreset (result - 1);
                        });
}

//==============================================================================
void VoiceRackAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace vrp::ui;
    const auto full = getLocalBounds().toFloat();

    // ---- Chasis
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff403C32), 0.0f, 0.0f,
                                             juce::Colour (0xff2D2A23), 0.0f, full.getBottom(), false));
    g.fillAll();
    drawBrushedLines (g, full, 0.02f);

    // ---- Rieles laterales con ranuras y tornillos
    for (int side = 0; side < 2; ++side)
    {
        const auto rail = juce::Rectangle<float> (side == 0 ? 0.0f : (float) kWidth - 24.0f, 0.0f, 24.0f, (float) kHeight);
        g.setGradientFill (juce::ColourGradient (col::chassisLight.brighter (0.1f), rail.getX(), 0.0f,
                                                 col::chassisLight.darker (0.3f), rail.getRight(), 0.0f, false));
        g.fillRect (rail);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawVerticalLine (side == 0 ? 23 : kWidth - 24, 0.0f, (float) kHeight);

        const float cx = rail.getCentreX();
        const juce::Rectangle<float> slot (cx - 8.0f, 118.0f, 16.0f, 8.0f);
        g.setColour (juce::Colour (0xff12110D));
        g.fillRoundedRectangle (slot, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (slot, 4.0f, 1.0f);

        drawScrew (g, { cx, 18.0f }, 6.0f, 0.5f + (float) side);
        drawScrew (g, { cx, (float) kHeight - 18.0f }, 6.0f, 1.1f + (float) side);
    }

    // ---- Barra superior
    drawInsetPanel (g, headerArea.toFloat(), 6.0f);
    drawScrew (g, { 43.0f, 20.0f }, 4.5f, 0.3f);
    drawScrew (g, { 1057.0f, 20.0f }, 4.5f, 1.2f);

    g.setFont (makeFont (31.0f, true));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawText ("VOICE RACK PRO", 50, 24, 330, 40, juce::Justification::centredLeft, false);
    g.setColour (col::cream);
    g.drawText ("VOICE RACK PRO", 48, 22, 330, 40, juce::Justification::centredLeft, false);

    g.setFont (makeFont (10.5f));
    g.setColour (col::cream.withAlpha (0.85f));
    g.drawText ("ALL-IN-ONE VOCAL PRODUCTION CHAIN", 50, 62, 320, 16, juce::Justification::centredLeft, false);

    drawDivider (g, 360, 22, 68);

    // ---- Fila 1
    drawSectionLabel (g, label1Area, "CLEANING & DYNAMICS", "(The Prep Chain)");
    drawInsetPanel (g, row1Area.toFloat());
    drawScrew (g, { 1052.0f, 120.0f }, 4.0f, 0.9f);

    const char* titles1[] = { "DE-BOXY", "DE-HARSHER", "DE-ESSER", "COMPRESOR" };
    for (int i = 0; i < 4; ++i)
    {
        const auto m = row1Module (i);
        drawModuleTitle (g, m, titles1[i]);
        if (i > 0)
            drawDivider (g, m.getX(), m.getY() + 12, m.getHeight() - 24);
    }

    // ---- Fila 2
    drawSectionLabel (g, label2Area, "TONE, DEPTH & SPACE", "(The Modern Polish)");
    drawInsetPanel (g, row2Area.toFloat());
    drawScrew (g, { 1052.0f, 324.0f }, 4.0f, 0.2f);

    tintModule (g, row2Module (0), juce::Colour (0xffC0714A), 0.16f, true);   // Saturador: cobre
    tintModule (g, row2Module (1), juce::Colour (0xffFFF2CF), 0.10f, true);   // Fresh Air: crema
    tintModule (g, row2Module (1), vrcol::cyan, 0.07f, true);                 // halo azulado

    const char* titles2[] = { "SATURADOR", "FRESH AIR", "WIDTH / DOUBLE", "DELAY", "REVERB" };
    for (int i = 0; i < 5; ++i)
    {
        const auto m = row2Module (i);
        drawModuleTitle (g, m, titles2[i]);
        if (i > 0)
            drawDivider (g, m.getX(), m.getY() + 12, m.getHeight() - 24);
    }

    // ---- Barra inferior
    drawInsetPanel (g, bottomArea.toFloat());
    drawScrew (g, { 44.0f, 534.0f }, 4.0f, 0.4f);
    drawScrew (g, { 1056.0f, 534.0f }, 4.0f, 1.0f);

    g.setFont (makeFont (13.0f, true));
    g.setColour (col::cream);
    g.drawText ("INPUT", 62, 550, 50, 24, juce::Justification::centredLeft, false);
    g.drawText ("OUTPUT", 300, 550, 60, 24, juce::Justification::centredLeft, false);

    g.setFont (makeFont (20.0f, true));
    g.drawText ("MIX", 726, 546, 60, 30, juce::Justification::centredLeft, false);

    g.setFont (makeFont (8.5f, true));
    g.setColour (col::cream.withAlpha (0.7f));
    g.drawText ("DRY", 628, 582, 34, 12, juce::Justification::centredRight, false);
    g.drawText ("WET", 706, 582, 34, 12, juce::Justification::centredLeft, false);

    g.setFont (makeFont (10.5f));
    g.setColour (col::cream.withAlpha (0.8f));
    g.drawText ("44.1 / 48 kHz  -  ZERO LATENCY ENGINE",
                784, 552, 270, 18, juce::Justification::centredRight, false);
}

//==============================================================================
void VoiceRackAudioProcessorEditor::resized()
{
    // ---- Barra superior
    modeSel.setBounds (372, 34, 276, 44);
    vuIn.setBounds (660, 12, 98, 82);
    vuOut.setBounds (762, 12, 98, 82);
    hpfSel.setBounds (866, 12, 78, 82);
    presetsBtn.setBounds (952, 17, 114, 23);
    osBtn.setBounds (952, 44, 114, 23);
    bypassBtn.setBounds (952, 71, 114, 23);

    // ---- Fila 1
    {
        const auto m = row1Module (0);
        deboxyAmount.setBounds (m.getX() + 8, m.getY() + 30, 124, 118);
        deboxyOn.setBounds (m.getX() + 140, m.getY() + 36, 56, 88);
        deboxyFreq.setBounds (m.getX() + 200, m.getY() + 60, 56, 62);
    }
    {
        const auto m = row1Module (1);
        deharshAmount.setBounds (m.getX() + 8, m.getY() + 30, 124, 118);
        deharshOn.setBounds (m.getX() + 150, m.getY() + 30, 56, 88);
        harshCurve.setBounds (m.getX() + 148, m.getY() + 126, 60, 36);
    }
    {
        const auto m = row1Module (2);
        deessSens.setBounds (m.getX() + 8, m.getY() + 30, 124, 112);
        deessOn.setBounds (m.getX() + 150, m.getY() + 36, 56, 88);
        deessLeds.setBounds (m.getX() + 20, m.getY() + 146, 112, 28);
    }
    {
        const auto m = row1Module (3);
        compAmount.setBounds (m.getX() + 4, m.getY() + 30, 124, 112);
        compSpeed.setBounds (m.getX() + 6, m.getY() + 148, 124, 20);
        compBar.setBounds (m.getX() + 132, m.getY() + 34, 48, 128);
        compOn.setBounds (m.getX() + 192, m.getY() + 32, 56, 88);
        compAuto.setBounds (m.getX() + 180, m.getY() + 134, 80, 22);
    }

    // ---- Fila 2
    {
        const auto m = row2Module (0);
        satDrive.setBounds (m.getX() + 4, m.getY() + 30, 124, 112);
        satOn.setBounds (m.getX() + 136, m.getY() + 36, 56, 88);
        satType.setBounds (m.getX() + 6, m.getY() + 148, 124, 20);
    }
    {
        const auto m = row2Module (1);
        airAmount.setBounds (m.getX() + 4, m.getY() + 30, 124, 112);
        airOn.setBounds (m.getX() + 138, m.getY() + 30, 56, 88);
        airClarity.setBounds (m.getX() + 138, m.getY() + 120, 56, 54);
    }
    {
        const auto m = row2Module (2);
        widthAmount.setBounds (m.getX() + 4, m.getY() + 30, 124, 112);
        widthOn.setBounds (m.getX() + 136, m.getY() + 36, 56, 88);
    }
    {
        const auto m = row2Module (3);
        delayMix.setBounds (m.getX() + 4, m.getY() + 30, 124, 90);
        delayTime.setBounds (m.getX() + 8, m.getY() + 124, 56, 50);
        delayFeedback.setBounds (m.getX() + 66, m.getY() + 124, 64, 50);
        delayOn.setBounds (m.getX() + 138, m.getY() + 30, 56, 88);
        delayDuck.setBounds (m.getX() + 132, m.getY() + 138, 74, 22);
    }
    {
        const auto m = row2Module (4);
        revMix.setBounds (m.getX() + 4, m.getY() + 30, 124, 90);
        revSize.setBounds (m.getX() + 36, m.getY() + 124, 56, 50);
        revOn.setBounds (m.getX() + 138, m.getY() + 30, 56, 88);
        revDuck.setBounds (m.getX() + 132, m.getY() + 138, 74, 22);
    }

    // ---- Barra inferior
    inputSlider.setBounds (114, 544, 170, 36);
    outputSlider.setBounds (364, 544, 170, 36);
    gainMatch.setBounds (546, 548, 110, 28);
    globalMix.setBounds (662, 528, 62, 60);
}
