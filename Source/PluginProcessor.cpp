#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <utility>
#include <vector>

//==============================================================================
//  Layout de parametros
//==============================================================================
namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

    void addFloat (Layout& layout, const char* id, const juce::String& name,
                   float lo, float hi, float def, float skew,
                   std::function<juce::String (float, int)> toText,
                   std::function<float (const juce::String&)> fromText)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, 0.0f, skew), def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction (std::move (toText))
                .withValueFromStringFunction (std::move (fromText))));
    }

    void addPercent (Layout& layout, const char* id, const juce::String& name, float def)
    {
        addFloat (layout, id, name, 0.0f, 1.0f, def, 1.0f,
                  [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; },
                  [] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    }

    void addDb (Layout& layout, const char* id, const juce::String& name, float lo, float hi, float def)
    {
        addFloat (layout, id, name, lo, hi, def, 1.0f,
                  [] (float v, int) { return juce::String (v, 1) + " dB"; },
                  [] (const juce::String& t) { return t.getFloatValue(); });
    }

    void addBool (Layout& layout, const char* id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }

    float readParam (std::atomic<float>* a) noexcept { return a->load(); }
    bool readBool (std::atomic<float>* a) noexcept   { return a->load() > 0.5f; }
}

juce::AudioProcessorValueTreeState::ParameterLayout VoiceRackAudioProcessor::createParameterLayout()
{
    Layout layout;

    // ---- Globales
    addDb (layout, ids::input,  "Input",  -18.0f, 18.0f, 0.0f);
    addDb (layout, ids::output, "Output", -18.0f, 18.0f, 0.0f);
    addPercent (layout, ids::mix, "Mix (Dry/Wet)", 1.0f);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ids::hpf, 1 }, "Low Cut / HPF",
        juce::StringArray { "Off", "80 Hz", "120 Hz" }, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ids::mode, 1 }, "Mode",
        juce::StringArray { "Lead", "Ad-Lib", "BG Vocals" }, 0));
    addBool (layout, ids::gainMatch, "Gain Match", false);
    addBool (layout, ids::oversampling, "Oversampling 4x", true);
    addBool (layout, ids::bypass, "Bypass", false);

    // ---- De-Boxy
    addBool (layout, ids::deboxyOn, "De-Boxy On", true);
    addPercent (layout, ids::deboxyAmount, "De-Boxy Amount", 0.4f);
    addFloat (layout, ids::deboxyFreq, "De-Boxy Freq", 250.0f, 400.0f, 320.0f, 1.0f,
              [] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; },
              [] (const juce::String& t) { return t.getFloatValue(); });

    // ---- De-Harsher
    addBool (layout, ids::deharshOn, "De-Harsher On", true);
    addPercent (layout, ids::deharshAmount, "De-Harsher Amount", 0.4f);

    // ---- De-Esser
    addBool (layout, ids::deessOn, "De-Esser On", true);
    addPercent (layout, ids::deessSens, "De-Esser Sensitivity", 0.5f);

    // ---- Compresor
    addBool (layout, ids::compOn, "Compressor On", true);
    addPercent (layout, ids::compAmount, "Compressor Amount", 0.4f);
    addBool (layout, ids::compSmooth, "Compressor Smooth (FAST/SMOOTH)", false);
    addBool (layout, ids::compAuto, "Compressor Auto Gain", true);

    // ---- Saturador
    addBool (layout, ids::satOn, "Saturator On", true);
    addPercent (layout, ids::satDrive, "Saturator Drive", 0.25f);
    addBool (layout, ids::satTube, "Saturator Tube (TAPE/TUBE)", false);

    // ---- Fresh Air
    addBool (layout, ids::airOn, "Fresh Air On", true);
    addPercent (layout, ids::airAmount, "Fresh Air", 0.4f);
    addPercent (layout, ids::airClarity, "Fresh Air Clarity", 0.3f);

    // ---- Width
    addBool (layout, ids::widthOn, "Width On", true);
    addPercent (layout, ids::widthAmount, "Stereo Width", 0.3f);

    // ---- Delay
    addBool (layout, ids::delayOn, "Delay On", true);
    addFloat (layout, ids::delayTime, "Delay Time", 30.0f, 1000.0f, 280.0f, 0.5f,
              [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; },
              [] (const juce::String& t) { return t.getFloatValue(); });
    addPercent (layout, ids::delayFeedback, "Delay Feedback", 0.3f);
    addPercent (layout, ids::delayMix, "Delay Mix", 0.12f);
    addBool (layout, ids::delayDuck, "Delay Ducking", true);

    // ---- Reverb
    addBool (layout, ids::revOn, "Reverb On", true);
    addPercent (layout, ids::revSize, "Reverb Size", 0.45f);
    addPercent (layout, ids::revMix, "Reverb Mix", 0.15f);
    addBool (layout, ids::revDuck, "Reverb Ducking", true);

    return layout;
}

//==============================================================================
VoiceRackAudioProcessor::VoiceRackAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOICE_RACK_PRO", createParameterLayout())
{
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    p.input = raw (ids::input);             p.output = raw (ids::output);
    p.mix = raw (ids::mix);                 p.hpf = raw (ids::hpf);
    p.gainMatch = raw (ids::gainMatch);     p.oversampling = raw (ids::oversampling);
    p.bypass = raw (ids::bypass);

    p.deboxyOn = raw (ids::deboxyOn);       p.deboxyAmount = raw (ids::deboxyAmount);
    p.deboxyFreq = raw (ids::deboxyFreq);

    p.deharshOn = raw (ids::deharshOn);     p.deharshAmount = raw (ids::deharshAmount);

    p.deessOn = raw (ids::deessOn);         p.deessSens = raw (ids::deessSens);

    p.compOn = raw (ids::compOn);           p.compAmount = raw (ids::compAmount);
    p.compSmooth = raw (ids::compSmooth);   p.compAuto = raw (ids::compAuto);

    p.satOn = raw (ids::satOn);             p.satDrive = raw (ids::satDrive);
    p.satTube = raw (ids::satTube);

    p.airOn = raw (ids::airOn);             p.airAmount = raw (ids::airAmount);
    p.airClarity = raw (ids::airClarity);

    p.widthOn = raw (ids::widthOn);         p.widthAmount = raw (ids::widthAmount);

    p.delayOn = raw (ids::delayOn);         p.delayTime = raw (ids::delayTime);
    p.delayFeedback = raw (ids::delayFeedback);
    p.delayMix = raw (ids::delayMix);       p.delayDuck = raw (ids::delayDuck);

    p.revOn = raw (ids::revOn);             p.revSize = raw (ids::revSize);
    p.revMix = raw (ids::revMix);           p.revDuck = raw (ids::revDuck);

    apvts.addParameterListener (ids::mode, this);
}

VoiceRackAudioProcessor::~VoiceRackAudioProcessor()
{
    cancelPendingUpdate();
    apvts.removeParameterListener (ids::mode, this);
}

//==============================================================================
bool VoiceRackAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void VoiceRackAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    maxBlockSize = std::max (samplesPerBlock, 128);

    inputStage.prepare (sampleRate);

    deBoxy.prepare (sampleRate);
    deBoxy.configureRelative (320.0f, 1.1f, 4.0f, 60.0f, -9.0f, 0.20f, 0.50f);

    deHarsh.prepare (sampleRate);
    deHarsh.configureRelative (3000.0f, 0.7f, 2.0f, 50.0f, -10.0f, 0.12f, 0.45f);

    deEss.prepare (sampleRate);
    deEss.configureAbsolute (6500.0f, 1.1f, 0.3f, 35.0f, 0.8f, 12.0f);

    compressor.prepare (sampleRate);
    saturator.prepare (sampleRate, maxBlockSize);
    freshAir.prepare (sampleRate);
    widener.prepare (sampleRate);
    delay.prepare (sampleRate);
    reverb.prepare (sampleRate);

    latencySamples = saturator.getLatencySamples();
    setLatencySamples (latencySamples);

    for (auto& r : dryRing)
    {
        r.init (latencySamples + 16);
        r.clear();
    }

    dryBuffer.setSize (2, maxBlockSize, false, true, true);
    voiceBuffer.setSize (2, maxBlockSize, false, true, true);

    mixSm.reset (sampleRate, 0.04);
    bypassSm.reset (sampleRate, 0.04);
    outSm.reset (sampleRate, 0.04);
    matchSm.reset (sampleRate, 0.15);
    mixSm.setCurrentAndTargetValue (p.mix->load());
    bypassSm.setCurrentAndTargetValue (p.bypass->load() > 0.5f ? 1.0f : 0.0f);
    outSm.setCurrentAndTargetValue (vrp::dbToGain (p.output->load()));
    matchSm.setCurrentAndTargetValue (1.0f);

    inMeterMs = outMeterMs = 0.0f;
    msInAvg = msOutAvg = 0.0f;
    matchDb = 0.0f;
    prepared = true;
}

//==============================================================================
void VoiceRackAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (! prepared || buffer.getNumChannels() < 2)
        return;

    const int total = buffer.getNumSamples();
    int pos = 0;

    while (pos < total)
    {
        const int len = std::min (maxBlockSize, total - pos);
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), 2, pos, len);
        processChunk (chunk);
        pos += len;
    }
}

void VoiceRackAudioProcessor::processChunk (juce::AudioBuffer<float>& buf)
{
    const int n = buf.getNumSamples();
    const float sr = (float) currentSampleRate;

    float* io[2] = { buf.getWritePointer (0), buf.getWritePointer (1) };
    float* dry[2] = { dryBuffer.getWritePointer (0), dryBuffer.getWritePointer (1) };

    // ---- Camino seco: entrada original compensada en latencia
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            dryRing[c].push (io[c][i]);
            dry[c][i] = dryRing[c].readInt (latencySamples + 1);
        }

    // ---- 1) Input + Low Cut
    inputStage.setParams (readParam (p.input), juce::roundToInt (readParam (p.hpf)));
    inputStage.process (buf);

    // Medidor de entrada (RMS suavizado, ~300 ms)
    {
        float acc = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                acc += io[c][i] * io[c][i];

        const float coeff = 1.0f - std::exp (-(float) n / (0.3f * sr));
        inMeterMs += coeff * (acc / (float) (2 * n) - inMeterMs);
        inputLevelDb.store (10.0f * std::log10 (inMeterMs + 1.0e-12f));
    }

    // ---- 2) De-Boxy
    deBoxy.setFrequency (readParam (p.deboxyFreq));
    deBoxy.setAmount (readParam (p.deboxyAmount), readBool (p.deboxyOn));
    deBoxy.process (buf);

    // ---- 3) De-Harsher
    deHarsh.setAmount (readParam (p.deharshAmount), readBool (p.deharshOn));
    deHarsh.process (buf);

    // ---- 4) De-Esser (sensibilidad -> umbral)
    {
        const float sens = readParam (p.deessSens);
        deEss.setThresholdDb (juce::jmap (sens, -14.0f, -42.0f), readBool (p.deessOn));
        deEss.process (buf);
        deEssGrDb.store (deEss.getGainReductionDb());
    }

    // ---- 5) Compresor
    compressor.setParams (readParam (p.compAmount), readBool (p.compSmooth),
                          readBool (p.compAuto), readBool (p.compOn));
    compressor.process (buf);
    compGrDb.store (compressor.getGainReductionDb());

    // ---- 6) Saturador (con oversampling 4x opcional)
    saturator.setParams (readParam (p.satDrive), readBool (p.satTube),
                         readBool (p.satOn), readBool (p.oversampling));
    saturator.process (buf);

    // ---- 7) Fresh Air
    freshAir.setParams (readParam (p.airAmount), readParam (p.airClarity), readBool (p.airOn));
    freshAir.process (buf);

    // ---- 8) Width / Double
    widener.setParams (readParam (p.widthAmount), readBool (p.widthOn));
    widener.process (buf);

    // Senal de la voz para el ducking de delay y reverb
    for (int c = 0; c < 2; ++c)
        juce::FloatVectorOperations::copy (voiceBuffer.getWritePointer (c), io[c], n);

    // ---- 9) Delay
    delay.setParams (readParam (p.delayTime), readParam (p.delayFeedback), readParam (p.delayMix),
                     readBool (p.delayDuck), readBool (p.delayOn));
    delay.process (buf, voiceBuffer);

    // ---- 10) Reverb
    reverb.setParams (readParam (p.revSize), readParam (p.revMix),
                      readBool (p.revDuck), readBool (p.revOn));
    reverb.process (buf, voiceBuffer);

    // ---- 11) Mezcla global, bypass, gain match y salida
    mixSm.setTargetValue (readParam (p.mix));
    bypassSm.setTargetValue (readBool (p.bypass) ? 1.0f : 0.0f);
    outSm.setTargetValue (vrp::dbToGain (readParam (p.output)));

    const bool gainMatchOn = readBool (p.gainMatch);

    float accIn = 0.0f, accWet = 0.0f, accOut = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float mx = mixSm.getNextValue();
        const float by = bypassSm.getNextValue();
        const float og = outSm.getNextValue();
        const float mg = matchSm.getNextValue();

        const float wetAmount = mx * (1.0f - by);
        const float gain = (og * mg) * (1.0f - by) + by;

        for (int c = 0; c < 2; ++c)
        {
            const float d = dry[c][i];
            const float w = io[c][i];
            const float mixed = d + (w - d) * wetAmount;

            accIn += d * d;
            accWet += mixed * mixed;

            const float out = mixed * gain;
            accOut += out * out;
            io[c][i] = out;
        }
    }

    const float nn = (float) (2 * n);
    const float slowCoeff = 1.0f - std::exp (-(float) n / (0.6f * sr));
    msInAvg += slowCoeff * (accIn / nn - msInAvg);
    msOutAvg += slowCoeff * (accWet / nn - msOutAvg);

    float targetDb = 0.0f;
    if (gainMatchOn && msInAvg > 1.0e-9f && msOutAvg > 1.0e-9f)
        targetDb = juce::jlimit (-12.0f, 12.0f, 10.0f * std::log10 (msInAvg / msOutAvg));

    matchDb += (1.0f - std::exp (-(float) n / (0.4f * sr))) * (targetDb - matchDb);
    matchSm.setTargetValue (vrp::dbToGain (matchDb));

    // Medidor de salida
    {
        const float coeff = 1.0f - std::exp (-(float) n / (0.3f * sr));
        outMeterMs += coeff * (accOut / nn - outMeterMs);
        outputLevelDb.store (10.0f * std::log10 (outMeterMs + 1.0e-12f));
    }
}

//==============================================================================
//  Estado
//==============================================================================
void VoiceRackAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VoiceRackAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            suppressModeChange = true;
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            suppressModeChange = false;
        }
    }
}

//==============================================================================
//  Modos rapidos (LEAD / AD-LIB / BG VOCALS) y presets de fabrica
//==============================================================================
void VoiceRackAudioProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ids::mode && ! suppressModeChange.load())
    {
        pendingMode = juce::roundToInt (newValue);
        triggerAsyncUpdate();
    }
}

void VoiceRackAudioProcessor::handleAsyncUpdate()
{
    applyModePreset (pendingMode.load());
}

void VoiceRackAudioProcessor::setParameterReal (const char* id, float realValue)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
        param->endChangeGesture();
    }
}

void VoiceRackAudioProcessor::applyModePreset (int modeIndex)
{
    struct Item { const char* id; float value; };
    std::vector<Item> items;

    switch (modeIndex)
    {
        case 1:  // AD-LIB
            items = { { ids::hpf, 2.0f }, { ids::widthOn, 1.0f }, { ids::widthAmount, 0.60f },
                      { ids::revOn, 1.0f }, { ids::revSize, 0.70f }, { ids::revMix, 0.30f },
                      { ids::delayOn, 1.0f }, { ids::delayMix, 0.28f }, { ids::delayFeedback, 0.45f } };
            break;
        case 2:  // BG VOCALS
            items = { { ids::hpf, 2.0f }, { ids::widthOn, 1.0f }, { ids::widthAmount, 0.80f },
                      { ids::revOn, 1.0f }, { ids::revSize, 0.60f }, { ids::revMix, 0.25f },
                      { ids::delayOn, 1.0f }, { ids::delayMix, 0.08f }, { ids::delayFeedback, 0.30f } };
            break;
        default: // LEAD
            items = { { ids::hpf, 1.0f }, { ids::widthOn, 1.0f }, { ids::widthAmount, 0.25f },
                      { ids::revOn, 1.0f }, { ids::revSize, 0.45f }, { ids::revMix, 0.15f },
                      { ids::delayOn, 1.0f }, { ids::delayMix, 0.10f }, { ids::delayFeedback, 0.30f } };
            break;
    }

    for (const auto& it : items)
        setParameterReal (it.id, it.value);
}

namespace
{
    struct PresetItem { const char* id; float value; };

    struct FactoryPreset
    {
        const char* name;
        std::vector<PresetItem> items;
    };

    const std::vector<FactoryPreset>& factoryPresets()
    {
        static const std::vector<FactoryPreset> presets =
        {
            { "Init / Default", {} },

            { "Reggaeton Cristalino",
              { { ids::mode, 0 }, { ids::hpf, 1 }, { ids::deboxyAmount, 0.45f }, { ids::deharshAmount, 0.40f },
                { ids::deessSens, 0.60f }, { ids::compAmount, 0.50f }, { ids::compSmooth, 0 },
                { ids::satDrive, 0.30f }, { ids::satTube, 0 }, { ids::airAmount, 0.60f }, { ids::airClarity, 0.45f },
                { ids::widthAmount, 0.35f }, { ids::delayTime, 280.0f }, { ids::delayFeedback, 0.30f },
                { ids::delayMix, 0.12f }, { ids::revSize, 0.40f }, { ids::revMix, 0.14f } } },

            { "Trap Melodico",
              { { ids::mode, 0 }, { ids::hpf, 2 }, { ids::deessSens, 0.55f }, { ids::compAmount, 0.60f },
                { ids::compSmooth, 0 }, { ids::satDrive, 0.45f }, { ids::satTube, 1 }, { ids::airAmount, 0.50f },
                { ids::airClarity, 0.35f }, { ids::widthAmount, 0.50f }, { ids::delayTime, 375.0f },
                { ids::delayFeedback, 0.45f }, { ids::delayMix, 0.20f }, { ids::revSize, 0.55f }, { ids::revMix, 0.20f } } },

            { "Pop Moderno Aireado",
              { { ids::mode, 0 }, { ids::hpf, 1 }, { ids::compAmount, 0.40f }, { ids::compSmooth, 1 },
                { ids::satDrive, 0.20f }, { ids::satTube, 1 }, { ids::airAmount, 0.75f }, { ids::airClarity, 0.50f },
                { ids::widthAmount, 0.40f }, { ids::delayMix, 0.10f }, { ids::revSize, 0.50f }, { ids::revMix, 0.18f } } },

            { "Ad-lib Espacial",
              { { ids::mode, 1 }, { ids::hpf, 2 }, { ids::compAmount, 0.55f }, { ids::widthAmount, 0.70f },
                { ids::delayTime, 420.0f }, { ids::delayFeedback, 0.55f }, { ids::delayMix, 0.30f },
                { ids::revSize, 0.75f }, { ids::revMix, 0.32f }, { ids::airAmount, 0.55f } } },

            { "Coros Anchos (BG)",
              { { ids::mode, 2 }, { ids::hpf, 2 }, { ids::compAmount, 0.45f }, { ids::compSmooth, 1 },
                { ids::widthAmount, 0.85f }, { ids::delayMix, 0.08f }, { ids::revSize, 0.60f },
                { ids::revMix, 0.25f }, { ids::airAmount, 0.35f } } },

            { "Voz Limpia Minimal",
              { { ids::mode, 0 }, { ids::deboxyAmount, 0.30f }, { ids::deharshAmount, 0.30f },
                { ids::deessSens, 0.50f }, { ids::compAmount, 0.30f }, { ids::compSmooth, 1 },
                { ids::satOn, 0 }, { ids::airAmount, 0.35f }, { ids::airClarity, 0.20f }, { ids::widthOn, 0 },
                { ids::delayOn, 0 }, { ids::revSize, 0.35f }, { ids::revMix, 0.10f } } }
        };

        return presets;
    }
}

int VoiceRackAudioProcessor::getNumFactoryPresets()
{
    return (int) factoryPresets().size();
}

juce::String VoiceRackAudioProcessor::getFactoryPresetName (int index)
{
    const auto& list = factoryPresets();
    if (index >= 0 && index < (int) list.size())
        return list[(size_t) index].name;
    return {};
}

void VoiceRackAudioProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size())
        return;

    // Evita que el cambio de "mode" dentro del preset sobrescriba los valores del preset
    suppressModeChange = true;

    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (ranged->paramID != juce::String (ids::bypass))
            {
                ranged->beginChangeGesture();
                ranged->setValueNotifyingHost (ranged->getDefaultValue());
                ranged->endChangeGesture();
            }

    for (const auto& item : list[(size_t) index].items)
        setParameterReal (item.id, item.value);

    suppressModeChange = false;
}

//==============================================================================
juce::AudioProcessorEditor* VoiceRackAudioProcessor::createEditor()
{
    return new VoiceRackAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoiceRackAudioProcessor();
}
