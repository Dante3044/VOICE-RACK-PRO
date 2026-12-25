#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>

#include "DspModules.h"

//==============================================================================
//  IDs de parametros (APVTS). Mantenerlos estables: son parte del estado guardado.
//==============================================================================
namespace ids
{
    // Globales
    inline constexpr const char* input        = "input";
    inline constexpr const char* output       = "output";
    inline constexpr const char* mix          = "mix";
    inline constexpr const char* hpf          = "hpf";
    inline constexpr const char* mode         = "mode";
    inline constexpr const char* gainMatch    = "gain_match";
    inline constexpr const char* oversampling = "oversampling";
    inline constexpr const char* bypass       = "bypass";

    // De-Boxy
    inline constexpr const char* deboxyOn     = "deboxy_on";
    inline constexpr const char* deboxyAmount = "deboxy_amount";
    inline constexpr const char* deboxyFreq   = "deboxy_freq";

    // De-Harsher
    inline constexpr const char* deharshOn     = "deharsh_on";
    inline constexpr const char* deharshAmount = "deharsh_amount";

    // De-Esser
    inline constexpr const char* deessOn   = "deess_on";
    inline constexpr const char* deessSens = "deess_sens";

    // Compresor
    inline constexpr const char* compOn     = "comp_on";
    inline constexpr const char* compAmount = "comp_amount";
    inline constexpr const char* compSmooth = "comp_smooth";   // false = FAST, true = SMOOTH
    inline constexpr const char* compAuto   = "comp_auto";

    // Saturador
    inline constexpr const char* satOn    = "sat_on";
    inline constexpr const char* satDrive = "sat_drive";
    inline constexpr const char* satTube  = "sat_tube";        // false = TAPE, true = TUBE

    // Fresh Air
    inline constexpr const char* airOn      = "air_on";
    inline constexpr const char* airAmount  = "air_amount";
    inline constexpr const char* airClarity = "air_clarity";

    // Width / Double
    inline constexpr const char* widthOn     = "width_on";
    inline constexpr const char* widthAmount = "width_amount";

    // Delay
    inline constexpr const char* delayOn       = "delay_on";
    inline constexpr const char* delayTime     = "delay_time";
    inline constexpr const char* delayFeedback = "delay_feedback";
    inline constexpr const char* delayMix      = "delay_mix";
    inline constexpr const char* delayDuck     = "delay_duck";

    // Reverb
    inline constexpr const char* revOn   = "rev_on";
    inline constexpr const char* revSize = "rev_size";
    inline constexpr const char* revMix  = "rev_mix";
    inline constexpr const char* revDuck = "rev_duck";
}

//==============================================================================
class VoiceRackAudioProcessor : public juce::AudioProcessor,
                                private juce::AudioProcessorValueTreeState::Listener,
                                private juce::AsyncUpdater
{
public:
    VoiceRackAudioProcessor();
    ~VoiceRackAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Voice Rack Pro"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static int getNumFactoryPresets();
    static juce::String getFactoryPresetName (int index);
    void applyFactoryPreset (int index);

    juce::AudioProcessorValueTreeState apvts;

    // Medidores (leidos por el editor)
    std::atomic<float> inputLevelDb  { -100.0f };
    std::atomic<float> outputLevelDb { -100.0f };
    std::atomic<float> deEssGrDb     { 0.0f };
    std::atomic<float> compGrDb      { 0.0f };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;

    void applyModePreset (int modeIndex);
    void setParameterReal (const char* id, float realValue);
    void processChunk (juce::AudioBuffer<float>& chunk);

    struct ParamPointers
    {
        std::atomic<float> *input, *output, *mix, *hpf, *gainMatch, *oversampling, *bypass;
        std::atomic<float> *deboxyOn, *deboxyAmount, *deboxyFreq;
        std::atomic<float> *deharshOn, *deharshAmount;
        std::atomic<float> *deessOn, *deessSens;
        std::atomic<float> *compOn, *compAmount, *compSmooth, *compAuto;
        std::atomic<float> *satOn, *satDrive, *satTube;
        std::atomic<float> *airOn, *airAmount, *airClarity;
        std::atomic<float> *widthOn, *widthAmount;
        std::atomic<float> *delayOn, *delayTime, *delayFeedback, *delayMix, *delayDuck;
        std::atomic<float> *revOn, *revSize, *revMix, *revDuck;
    } p {};

    // Cadena DSP (orden fijo)
    vrp::InputStage inputStage;
    vrp::SplitBandDynamics deBoxy  { vrp::SplitBandDynamics::Mode::relative };
    vrp::SplitBandDynamics deHarsh { vrp::SplitBandDynamics::Mode::relative };
    vrp::SplitBandDynamics deEss   { vrp::SplitBandDynamics::Mode::absolute };
    vrp::VocalCompressor compressor;
    vrp::Saturator saturator;
    vrp::FreshAir freshAir;
    vrp::StereoWidener widener;
    vrp::StereoDelay delay;
    vrp::FdnReverb reverb;

    // Mezcla global
    vrp::Ring dryRing[2];
    juce::AudioBuffer<float> dryBuffer, voiceBuffer;
    vrp::Smoothed mixSm, bypassSm, outSm, matchSm;

    double currentSampleRate = 44100.0;
    int maxBlockSize = 512;
    int latencySamples = 0;
    bool prepared = false;

    float inMeterMs = 0.0f, outMeterMs = 0.0f;
    float msInAvg = 0.0f, msOutAvg = 0.0f, matchDb = 0.0f;

    std::atomic<int> pendingMode { 0 };
    std::atomic<bool> suppressModeChange { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceRackAudioProcessor)
};
