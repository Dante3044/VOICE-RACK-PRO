#pragma once

#include "CustomLookAndFeel.h"
#include "PluginProcessor.h"

namespace vrcol = vrp::ui::col;

//==============================================================================
/** ToggleButton ligado a un parametro bool, con estilo definido por el LookAndFeel. */
class ParamToggle : public juce::ToggleButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
                 const juce::String& text, const char* kind, juce::Colour ledColour,
                 const juce::String& leftLabel = {}, const juce::String& rightLabel = {})
    {
        setButtonText (text);
        getProperties().set ("kind", kind);
        getProperties().set ("led", ledColour.toString());
        getProperties().set ("left", leftLabel);
        getProperties().set ("right", rightLabel);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, paramId, *this);
    }

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
class VoiceRackAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit VoiceRackAudioProcessorEditor (VoiceRackAudioProcessor&);
    ~VoiceRackAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPresetMenu();

    using APVTS = juce::AudioProcessorValueTreeState;
    using Knob = vrp::ui::Knob;

    VoiceRackAudioProcessor& proc;
    vrp::ui::RackLookAndFeel laf;

    // ---- Barra superior
    vrp::ui::ChoiceSelector modeSel { *proc.apvts.getParameter (ids::mode),
                                      vrp::ui::ChoiceSelector::Kind::modeButtons,
                                      juce::StringArray { "LEAD", "AD-LIB", "BG VOCALS" } };
    vrp::ui::ChoiceSelector hpfSel  { *proc.apvts.getParameter (ids::hpf),
                                      vrp::ui::ChoiceSelector::Kind::hpfSwitch,
                                      juce::StringArray { "Off", "80Hz", "120Hz" } };
    vrp::ui::VuMeter vuIn  { "INPUT" };
    vrp::ui::VuMeter vuOut { "OUTPUT" };

    juce::TextButton presetsBtn { "PRESETS" };
    juce::TextButton osBtn      { "OVERSAMPLING (4X)" };
    juce::TextButton bypassBtn  { "BYPASS" };
    std::unique_ptr<APVTS::ButtonAttachment> osAttachment, bypassAttachment;

    // ---- Fila 1: CLEANING & DYNAMICS
    Knob deboxyAmount  { proc.apvts, ids::deboxyAmount, "AMOUNT", "250-400 Hz", 0, 80, this };
    Knob deboxyFreq    { proc.apvts, ids::deboxyFreq, "FREQ", "", 7, 38, this };
    ParamToggle deboxyOn { proc.apvts, ids::deboxyOn, "", "power", vrcol::amber };

    Knob deharshAmount { proc.apvts, ids::deharshAmount, "DE-HARSHER", "2-4 kHz", 1, 80, this };
    ParamToggle deharshOn { proc.apvts, ids::deharshOn, "", "power", vrcol::green };
    vrp::ui::CurveDisplay harshCurve;

    Knob deessSens     { proc.apvts, ids::deessSens, "SENSITIVITY", "5-8 kHz", 2, 80, this };
    ParamToggle deessOn { proc.apvts, ids::deessOn, "", "power", vrcol::cyan };
    vrp::ui::LedStrip deessLeds;

    Knob compAmount    { proc.apvts, ids::compAmount, "COMP", "", 3, 80, this };
    ParamToggle compOn { proc.apvts, ids::compOn, "", "power", vrcol::amber };
    ParamToggle compSpeed { proc.apvts, ids::compSmooth, "", "slide", vrcol::amber, "FAST", "SMOOTH" };
    ParamToggle compAuto  { proc.apvts, ids::compAuto, "AUTO GAIN", "led", vrcol::amber };
    vrp::ui::BarMeter compBar;

    // ---- Fila 2: TONE, DEPTH & SPACE
    Knob satDrive      { proc.apvts, ids::satDrive, "SATURADOR", juce::String ("DE ARM") + juce::String::fromUTF8 ("\xC3\x93") + "NICOS", 4, 80, this };
    ParamToggle satOn  { proc.apvts, ids::satOn, "", "power", vrcol::amber };
    ParamToggle satType { proc.apvts, ids::satTube, "", "slide", vrcol::amber, "TAPE", "TUBE" };

    Knob airAmount     { proc.apvts, ids::airAmount, "FRESH AIR", "(AIR & BRILLO)", 5, 80, this };
    Knob airClarity    { proc.apvts, ids::airClarity, "CLARITY", "", 7, 36, this };
    ParamToggle airOn  { proc.apvts, ids::airOn, "", "power", vrcol::cyan };

    Knob widthAmount   { proc.apvts, ids::widthAmount, "STEREO WIDTH", "", 6, 80, this };
    ParamToggle widthOn { proc.apvts, ids::widthOn, "", "power", vrcol::blue };

    Knob delayMix      { proc.apvts, ids::delayMix, "MIX", "", 7, 70, this };
    Knob delayTime     { proc.apvts, ids::delayTime, "TIME", "", 7, 36, this };
    Knob delayFeedback { proc.apvts, ids::delayFeedback, "FEEDBACK", "", 7, 36, this };
    ParamToggle delayOn { proc.apvts, ids::delayOn, "", "power", vrcol::cyan };
    ParamToggle delayDuck { proc.apvts, ids::delayDuck, "DUCKING", "led", vrcol::cyan };

    Knob revMix        { proc.apvts, ids::revMix, "MIX", "", 8, 70, this };
    Knob revSize       { proc.apvts, ids::revSize, "SIZE", "", 7, 36, this };
    ParamToggle revOn  { proc.apvts, ids::revOn, "", "power", vrcol::blue };
    ParamToggle revDuck { proc.apvts, ids::revDuck, "DUCKING", "led", vrcol::blue };

    // ---- Barra inferior
    juce::Slider inputSlider, outputSlider;
    std::unique_ptr<APVTS::SliderAttachment> inputAttachment, outputAttachment;
    ParamToggle gainMatch { proc.apvts, ids::gainMatch, "GAIN MATCH", "led", vrcol::amber };
    Knob globalMix     { proc.apvts, ids::mix, "", "", 7, 58, this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceRackAudioProcessorEditor)
};
