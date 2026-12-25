#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <vector>

//==============================================================================
//  VOICE RACK PRO - modulos DSP propios (header-only)
//  Todos los modulos asumen audio estereo y usan suavizado de parametros
//  para evitar clicks. No hay reservas de memoria dentro de process().
//==============================================================================
namespace vrp
{
using Smoothed = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

/** Coeficiente de un filtro de un polo para un tiempo en ms. */
inline float timeCoeff (float sampleRate, float ms) noexcept
{
    return 1.0f - std::exp (-1.0f / (0.001f * ms * sampleRate));
}

inline int nextPow2 (int v) noexcept
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

inline void setSmoothed (Smoothed& s, float value, bool snap) noexcept
{
    if (snap)
        s.setCurrentAndTargetValue (value);
    else
        s.setTargetValue (value);
}

//==============================================================================
/** Biquad RBJ (forma transpuesta II). */
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    void makeLowPass (double sr, double f, double q) noexcept
    {
        double cw, alpha;
        prep (sr, f, q, cw, alpha);
        set ((1.0 - cw) * 0.5, 1.0 - cw, (1.0 - cw) * 0.5, 1.0 + alpha, -2.0 * cw, 1.0 - alpha);
    }

    void makeHighPass (double sr, double f, double q) noexcept
    {
        double cw, alpha;
        prep (sr, f, q, cw, alpha);
        set ((1.0 + cw) * 0.5, -(1.0 + cw), (1.0 + cw) * 0.5, 1.0 + alpha, -2.0 * cw, 1.0 - alpha);
    }

    /** Pasa-banda con ganancia 0 dB en el centro. */
    void makeBandPass (double sr, double f, double q) noexcept
    {
        double cw, alpha;
        prep (sr, f, q, cw, alpha);
        set (alpha, 0.0, -alpha, 1.0 + alpha, -2.0 * cw, 1.0 - alpha);
    }

private:
    static void prep (double sr, double f, double q, double& cw, double& alpha) noexcept
    {
        f = std::min (std::max (f, 10.0), sr * 0.45);
        const double w0 = 2.0 * 3.14159265358979323846 * f / sr;
        cw = std::cos (w0);
        alpha = std::sin (w0) / (2.0 * std::max (q, 0.05));
    }

    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
    {
        b0 = (float) (nb0 / a0);
        b1 = (float) (nb1 / a0);
        b2 = (float) (nb2 / a0);
        a1 = (float) (na1 / a0);
        a2 = (float) (na2 / a0);
    }
};

//==============================================================================
/** Seguidor de envolvente (attack / release). */
struct EnvFollower
{
    float env = 0.0f, atk = 1.0f, rel = 1.0f;

    void setTimes (float sampleRate, float attackMs, float releaseMs) noexcept
    {
        atk = timeCoeff (sampleRate, attackMs);
        rel = timeCoeff (sampleRate, releaseMs);
    }

    void reset() noexcept { env = 0.0f; }

    inline float process (float x) noexcept
    {
        env += (x > env ? atk : rel) * (x - env);
        return env;
    }
};

//==============================================================================
/** Buffer circular con lectura interpolada. Convencion: leer ANTES de escribir. */
struct Ring
{
    std::vector<float> data;
    int mask = 0;
    int w = 0;

    void init (int minSize)
    {
        const int s = nextPow2 (std::max (minSize, 8));
        data.assign ((size_t) s, 0.0f);
        mask = s - 1;
        w = 0;
    }

    void clear() noexcept
    {
        std::fill (data.begin(), data.end(), 0.0f);
        w = 0;
    }

    inline void push (float x) noexcept
    {
        data[(size_t) w] = x;
        w = (w + 1) & mask;
    }

    /** Devuelve la muestra escrita hace `d` pushes (d >= 1), con interpolacion lineal. */
    inline float read (float d) const noexcept
    {
        const float size = (float) (mask + 1);
        float rp = (float) w - d;
        if (rp < 0.0f)
            rp += size;
        const int i0 = ((int) rp) & mask;
        const float fr = rp - std::floor (rp);
        const int i1 = (i0 + 1) & mask;
        return data[(size_t) i0] + fr * (data[(size_t) i1] - data[(size_t) i0]);
    }

    /** Muestra escrita hace `d` pushes (entero, d >= 1). */
    inline float readInt (int d) const noexcept { return data[(size_t) ((w - d) & mask)]; }
};

//==============================================================================
//  1) INPUT GAIN + LOW CUT (Butterworth 12 dB/oct)
//==============================================================================
class InputStage
{
public:
    void prepare (double sr)
    {
        for (int c = 0; c < 2; ++c)
        {
            hp80[c].makeHighPass (sr, 80.0, 0.70710678);
            hp120[c].makeHighPass (sr, 120.0, 0.70710678);
            hp80[c].reset();
            hp120[c].reset();
        }
        gainSm.reset (sr, 0.03);
        wOff.reset (sr, 0.05);
        w80.reset (sr, 0.05);
        w120.reset (sr, 0.05);
        first = true;
    }

    /** hpfIndex: 0 = Off, 1 = 80 Hz, 2 = 120 Hz */
    void setParams (float gainDb, int hpfIndex)
    {
        setSmoothed (gainSm, dbToGain (gainDb), first);
        setSmoothed (wOff, hpfIndex == 0 ? 1.0f : 0.0f, first);
        setSmoothed (w80, hpfIndex == 1 ? 1.0f : 0.0f, first);
        setSmoothed (w120, hpfIndex == 2 ? 1.0f : 0.0f, first);
        first = false;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

        for (int i = 0; i < n; ++i)
        {
            const float g = gainSm.getNextValue();
            const float a = wOff.getNextValue();
            const float b = w80.getNextValue();
            const float c = w120.getNextValue();

            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = d[ch][i] * g;
                d[ch][i] = a * x + b * hp80[ch].process (x) + c * hp120[ch].process (x);
            }
        }
    }

private:
    Biquad hp80[2], hp120[2];
    Smoothed gainSm, wOff, w80, w120;
    bool first = true;
};

//==============================================================================
//  2/3/4) De-Boxy, De-Harsher, De-Esser  ->  procesador dinamico de banda dividida
//
//  y = x - r * BP(x)       (r = fraccion de la banda que se resta, 0..1)
//
//  Modo "relative": la reduccion depende de cuanta energia hay en la banda en
//  relacion a la senal completa (independiente del nivel de entrada).
//  Modo "absolute": clasico de-esser con umbral en dB sobre la banda.
//==============================================================================
class SplitBandDynamics
{
public:
    enum class Mode { relative, absolute };

    explicit SplitBandDynamics (Mode m) : mode (m) {}

    void prepare (double sr)
    {
        sampleRate = (float) sr;
        for (auto& f : band)
            f.reset();
        bandEnv.reset();
        fullEnv.reset();
        enableSm.reset (sr, 0.04);
        freqSm.reset (sr, 0.06);
        first = true;
        grBlock = 0.0f;
    }

    void configureRelative (float freq, float q, float attackMs, float releaseMs,
                            float thresholdDb, float staticFrac, float dynFrac)
    {
        bandQ = q;
        thr = thresholdDb;
        staticPart = staticFrac;
        dynPart = dynFrac;
        bandEnv.setTimes (sampleRate, attackMs, releaseMs);
        fullEnv.setTimes (sampleRate, attackMs, releaseMs);
        freqSm.setCurrentAndTargetValue (freq);
        applyFrequency (freq);
    }

    void configureAbsolute (float freq, float q, float attackMs, float releaseMs,
                            float reductionSlope, float maxReductionDb)
    {
        bandQ = q;
        slope = reductionSlope;
        maxRed = maxReductionDb;
        bandEnv.setTimes (sampleRate, attackMs, releaseMs);
        freqSm.setCurrentAndTargetValue (freq);
        applyFrequency (freq);
    }

    void setFrequency (float hz) { freqSm.setTargetValue (hz); }

    /** Modo relative: cantidad 0..1 + on/off. */
    void setAmount (float amount01, bool on)
    {
        setSmoothed (enableSm, on ? amount01 : 0.0f, first);
        first = false;
    }

    /** Modo absolute: umbral en dB + on/off. */
    void setThresholdDb (float thresholdDb, bool on)
    {
        thr = thresholdDb;
        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        first = false;
    }

    float getGainReductionDb() const noexcept { return grBlock; }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
        float grMax = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            if ((i & 15) == 0 && freqSm.isSmoothing())
                applyFrequency (freqSm.skip (16));

            const float en = enableSm.getNextValue();

            float bnd[2];
            float bandAbs = 0.0f, fullAbs = 0.0f;

            for (int c = 0; c < 2; ++c)
            {
                const float x = d[c][i];
                bnd[c] = band[c].process (x);
                bandAbs = std::max (bandAbs, std::abs (bnd[c]));
                fullAbs = std::max (fullAbs, std::abs (x));
            }

            float r = 0.0f;

            if (mode == Mode::relative)
            {
                const float b = bandEnv.process (bandAbs);
                const float f = fullEnv.process (fullAbs);
                const float ratioDb = gainToDb ((b + 1.0e-7f) / (f + 1.0e-7f));
                const float dyn = juce::jlimit (0.0f, 1.0f, (ratioDb - thr) / 6.0f);
                r = en * (staticPart + dynPart * dyn);
                grMax = std::max (grMax, -gainToDb (1.0f - juce::jlimit (0.0f, 0.95f, r)));
            }
            else
            {
                const float e = bandEnv.process (bandAbs);
                const float over = gainToDb (e + 1.0e-9f) - thr;
                const float redDb = juce::jlimit (0.0f, maxRed, over * slope);
                r = en * (1.0f - dbToGain (-redDb));
                grMax = std::max (grMax, redDb * en);
            }

            for (int c = 0; c < 2; ++c)
                d[c][i] -= r * bnd[c];
        }

        grBlock = grMax;
    }

private:
    void applyFrequency (float hz)
    {
        for (auto& f : band)
            f.makeBandPass ((double) sampleRate, (double) hz, (double) bandQ);
    }

    Mode mode;
    float sampleRate = 44100.0f;
    float bandQ = 1.0f;
    float thr = -10.0f, staticPart = 0.2f, dynPart = 0.5f;
    float slope = 0.8f, maxRed = 12.0f;
    float grBlock = 0.0f;
    bool first = true;

    Biquad band[2];
    EnvFollower bandEnv, fullEnv;
    Smoothed enableSm, freqSm;
};

//==============================================================================
//  5) COMPRESOR (FAST = estilo FET / SMOOTH = estilo optico)
//==============================================================================
class VocalCompressor
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        gainDb = 0.0f;
        avgGr = 0.0f;
        slowCoeff = timeCoeff (sampleRate, 1500.0f);
        enableSm.reset (sr, 0.04);
        makeupSm.reset (sr, 0.25);
        first = true;
        grBlock = 0.0f;
    }

    void setParams (float amount, bool smoothMode, bool autoGain, bool on)
    {
        // Un solo control interno -> threshold / ratio / makeup
        threshold = -6.0f - 24.0f * amount;
        ratio = smoothMode ? 1.5f + 2.5f * amount : 1.5f + 3.5f * amount;
        smooth = smoothMode;
        autoMakeup = autoGain;
        manualMakeupDb = amount * 2.0f;

        if (smoothMode)
        {
            atkCoeff = timeCoeff (sampleRate, 12.0f);
        }
        else
        {
            atkCoeff = timeCoeff (sampleRate, 1.5f);
            relCoeff = timeCoeff (sampleRate, 70.0f);
        }

        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        first = false;
    }

    float getGainReductionDb() const noexcept { return grBlock; }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

        // Release dependiente del programa para el modo optico
        if (smooth)
        {
            const float t = juce::jlimit (0.0f, 1.0f, -gainDb / 12.0f);
            relCoeff = timeCoeff (sampleRate, 900.0f + (220.0f - 900.0f) * t);
        }

        const float makeupDb = autoMakeup ? -0.9f * avgGr : manualMakeupDb;
        makeupSm.setTargetValue (dbToGain (juce::jlimit (0.0f, 18.0f, makeupDb)));

        const float knee = 8.0f;
        const float slopeFactor = 1.0f / ratio - 1.0f;
        float grMax = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const float en = enableSm.getNextValue();
            const float mk = makeupSm.getNextValue();

            const float level = std::max (std::abs (d[0][i]), std::abs (d[1][i]));
            const float lvlDb = gainToDb (level);
            const float over = lvlDb - threshold;

            float target = 0.0f;
            if (2.0f * over > knee)
                target = slopeFactor * over;
            else if (2.0f * over > -knee)
            {
                const float k = over + knee * 0.5f;
                target = slopeFactor * (k * k) / (2.0f * knee);
            }

            gainDb += (target < gainDb ? atkCoeff : relCoeff) * (target - gainDb);

            if (lvlDb > -50.0f)
                avgGr += slowCoeff * (gainDb - avgGr);

            const float g = dbToGain (gainDb) * mk;

            for (int c = 0; c < 2; ++c)
            {
                const float x = d[c][i];
                d[c][i] = x + en * (x * g - x);
            }

            grMax = std::max (grMax, -gainDb * en);
        }

        grBlock = grMax;
    }

private:
    float sampleRate = 44100.0f;
    float threshold = -18.0f, ratio = 3.0f;
    float atkCoeff = 0.01f, relCoeff = 0.001f, slowCoeff = 0.0001f;
    float gainDb = 0.0f, avgGr = 0.0f;
    float manualMakeupDb = 0.0f;
    float grBlock = 0.0f;
    bool smooth = false, autoMakeup = true, first = true;
    Smoothed enableSm, makeupSm;
};

//==============================================================================
//  6) SATURADOR (TAPE asimetrico / TUBE simetrico) con oversampling 4x opcional
//
//  La latencia del sobremuestreo es constante: cuando el oversampling esta
//  desactivado la senal pasa por una linea de retardo equivalente, y el cambio
//  entre ambos modos se hace con un crossfade.
//==============================================================================
class Saturator
{
public:
    Saturator() = default;

    void prepare (double sr, int maxBlock)
    {
        sampleRate = (float) sr;
        maxBlockSize = maxBlock;

        oversampler.initProcessing ((size_t) maxBlock);
        oversampler.reset();
        latency = juce::roundToInt (oversampler.getLatencyInSamples());

        for (auto& r : ring)
            r.init (latency + 16);

        delayed.setSize (2, maxBlock, false, true, true);
        gArr.assign ((size_t) maxBlock, 1.0f);
        postArr.assign ((size_t) maxBlock, 1.0f);
        mixArr.assign ((size_t) maxBlock, 0.0f);

        driveSm.reset (sr, 0.04);
        enableSm.reset (sr, 0.04);
        osBlend.reset (sr, 0.05);
        dcR = 1.0f - kTwoPi * 10.0f / sampleRate;
        for (int c = 0; c < 2; ++c)
            dcX[c][0] = dcX[c][1] = dcY[c][0] = dcY[c][1] = 0.0f;
        first = true;
    }

    int getLatencySamples() const noexcept { return latency; }

    void setParams (float drive01, bool useTube, bool on, bool useOversampling)
    {
        tube = useTube;
        osTarget = useOversampling ? 1.0f : 0.0f;
        setSmoothed (driveSm, drive01, first);
        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        setSmoothed (osBlend, osTarget, first);
        first = false;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2 || n > maxBlockSize || n <= 0)
            return;

        float* io[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
        float* dl[2] = { delayed.getWritePointer (0), delayed.getWritePointer (1) };

        for (int i = 0; i < n; ++i)
        {
            const float dr = driveSm.getNextValue();
            const float en = enableSm.getNextValue();
            gArr[(size_t) i] = dbToGain (dr * 16.0f);
            postArr[(size_t) i] = dbToGain (-0.85f * dr * 16.0f);
            mixArr[(size_t) i] = en * (0.25f + 0.75f * dr);
        }

        // Copia compensada en latencia (siempre se alimenta la linea de retardo)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                ring[c].push (io[c][i]);
                dl[c][i] = ring[c].readInt (latency + 1);
            }

        const bool blending = osBlend.isSmoothing();
        const bool needOS = osTarget > 0.5f || blending;
        const bool needDirect = osTarget < 0.5f || blending;

        if (needOS)
        {
            juce::dsp::AudioBlock<float> block (buffer);
            auto upBlock = oversampler.processSamplesUp (block);
            const size_t numUp = upBlock.getNumSamples();
            const size_t factor = std::max<size_t> (1, numUp / (size_t) n);

            for (int c = 0; c < 2; ++c)
            {
                float* p = upBlock.getChannelPointer ((size_t) c);
                for (size_t j = 0; j < numUp; ++j)
                {
                    const size_t idx = std::min ((size_t) n - 1, j / factor);
                    p[j] = shapeSample (p[j], gArr[idx], postArr[idx], mixArr[idx]);
                }
            }

            oversampler.processSamplesDown (block);

            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    io[c][i] = dcBlock (c, 0, io[c][i]);
        }

        if (needDirect)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const size_t idx = (size_t) i;
                    const float y = shapeSample (dl[c][i], gArr[idx], postArr[idx], mixArr[idx]);
                    dl[c][i] = dcBlock (c, 1, y);
                }
        }

        if (needOS && needDirect)
        {
            for (int i = 0; i < n; ++i)
            {
                const float b = osBlend.getNextValue();
                for (int c = 0; c < 2; ++c)
                    io[c][i] = b * io[c][i] + (1.0f - b) * dl[c][i];
            }
        }
        else if (needDirect)
        {
            for (int c = 0; c < 2; ++c)
                std::copy (dl[c], dl[c] + n, io[c]);
        }
    }

private:
    inline float shapeSample (float x, float g, float post, float mix) const noexcept
    {
        const float v = x * g;
        float y;

        if (tube)   // simetrico, suave (arcotangente)
            y = (2.0f / kPi) * std::atan (v * (kPi * 0.5f));
        else        // asimetrico (bias) -> armonicos pares, calido
            y = std::tanh (v + 0.18f) - 0.17806f;

        y *= post;
        return x + mix * (y - x);
    }

    inline float dcBlock (int ch, int path, float x) noexcept
    {
        const float y = x - dcX[ch][path] + dcR * dcY[ch][path];
        dcX[ch][path] = x;
        dcY[ch][path] = y;
        return y;
    }

    float sampleRate = 44100.0f;
    int maxBlockSize = 512;
    int latency = 0;
    bool tube = false;
    bool first = true;
    float osTarget = 1.0f;
    float dcR = 0.999f;
    float dcX[2][2] = {}, dcY[2][2] = {};

    juce::dsp::Oversampling<float> oversampler { 2, 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    Ring ring[2];
    juce::AudioBuffer<float> delayed;
    std::vector<float> gArr, postArr, mixArr;
    Smoothed driveSm, enableSm, osBlend;
};

//==============================================================================
//  7) FRESH AIR: shelf agudo dinamico + excitador de armonicos (10-16 kHz)
//==============================================================================
class FreshAir
{
public:
    void prepare (double sr)
    {
        for (int c = 0; c < 2; ++c)
        {
            airHp[c].makeHighPass (sr, 9000.0, 0.70710678);
            srcHp[c].makeHighPass (sr, 4000.0, 0.70710678);
            srcLp[c].makeLowPass (sr, 8000.0, 0.70710678);
            exHp1[c].makeHighPass (sr, 10000.0, 0.54119610);
            exHp2[c].makeHighPass (sr, 10000.0, 1.30656296);
            airHp[c].reset();
            srcHp[c].reset();
            srcLp[c].reset();
            exHp1[c].reset();
            exHp2[c].reset();
        }
        hfEnv.setTimes ((float) sr, 2.0f, 60.0f);
        hfEnv.reset();
        amountSm.reset (sr, 0.04);
        claritySm.reset (sr, 0.04);
        enableSm.reset (sr, 0.04);
        first = true;
    }

    void setParams (float amount, float clarity, bool on)
    {
        setSmoothed (amountSm, amount, first);
        setSmoothed (claritySm, clarity, first);
        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        first = false;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

        for (int i = 0; i < n; ++i)
        {
            const float en = enableSm.getNextValue();
            const float a = amountSm.getNextValue() * en;
            const float cl = claritySm.getNextValue() * en;

            float air[2], hfLevel = 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                air[c] = airHp[c].process (d[c][i]);
                hfLevel = std::max (hfLevel, std::abs (air[c]));
            }

            // Menos aire cuando ya hay mucha energia en agudos (sibilancia)
            const float envDb = gainToDb (hfEnv.process (hfLevel) + 1.0e-9f);
            const float dynG = juce::jlimit (0.3f, 1.0f, 1.0f - (envDb + 34.0f) / 16.0f);

            for (int c = 0; c < 2; ++c)
            {
                const float x = d[c][i];
                const float src = srcLp[c].process (srcHp[c].process (x));
                const float t = std::tanh (6.0f * src + 0.2f) - 0.19738f;
                const float h = exHp2[c].process (exHp1[c].process (t));

                d[c][i] = x + a * 0.9f * dynG * air[c] + cl * 6.0f * dynG * h;
            }
        }
    }

private:
    Biquad airHp[2], srcHp[2], srcLp[2], exHp1[2], exHp2[2];
    EnvFollower hfEnv;
    Smoothed amountSm, claritySm, enableSm;
    bool first = true;
};

//==============================================================================
//  8) WIDTH / DOUBLE
//  Ensanchador "solo lados": el centro (mono) no se toca. Se genera una senal
//  lateral a partir de dos copias con micro-modulacion de tono (chorus/Haas)
//  filtradas en agudos (HPF) y se anade como L+S / R-S.
//==============================================================================
class StereoWidener
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        ring.init ((int) (sampleRate * 0.06f));
        ring.clear();
        hp.makeHighPass (sr, 450.0, 0.70710678);
        hp.reset();
        lp.makeLowPass (sr, 14000.0, 0.70710678);
        lp.reset();
        phase1 = 0.0f;
        phase2 = 1.7f;
        inc1 = kTwoPi * 0.37f / sampleRate;
        inc2 = kTwoPi * 0.53f / sampleRate;
        amountSm.reset (sr, 0.05);
        enableSm.reset (sr, 0.05);
        first = true;
    }

    void setParams (float amount, bool on)
    {
        setSmoothed (amountSm, amount, first);
        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        first = false;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);

        const float base1 = 0.012f * sampleRate;
        const float base2 = 0.0175f * sampleRate;
        const float depth = 0.0010f * sampleRate;

        for (int i = 0; i < n; ++i)
        {
            const float a = amountSm.getNextValue() * enableSm.getNextValue();

            const float m = 0.5f * (L[i] + R[i]);
            const float s = 0.5f * (L[i] - R[i]);

            const float h = lp.process (hp.process (m));

            const float d1 = ring.read (base1 + depth * std::sin (phase1));
            const float d2 = ring.read (base2 + depth * std::sin (phase2));
            ring.push (h);

            phase1 += inc1;
            phase2 += inc2;
            if (phase1 > kTwoPi) phase1 -= kTwoPi;
            if (phase2 > kTwoPi) phase2 -= kTwoPi;

            const float sOut = s * (1.0f + 0.35f * a) + 0.55f * a * (d1 - d2);

            L[i] = m + sOut;
            R[i] = m - sOut;
        }
    }

private:
    float sampleRate = 44100.0f;
    Ring ring;
    Biquad hp, lp;
    float phase1 = 0.0f, phase2 = 0.0f, inc1 = 0.0f, inc2 = 0.0f;
    Smoothed amountSm, enableSm;
    bool first = true;
};

//==============================================================================
//  Utilidad de ducking: nivel de la voz (0..1) -> cantidad de reduccion
//==============================================================================
struct Ducker
{
    EnvFollower env;

    void prepare (float sampleRate)
    {
        env.setTimes (sampleRate, 10.0f, 220.0f);
        env.reset();
    }

    inline float process (float level) noexcept
    {
        const float e = env.process (level);
        return juce::jlimit (0.0f, 1.0f, (gainToDb (e + 1.0e-9f) + 44.0f) / 22.0f);
    }
};

//==============================================================================
//  9) DELAY ESTEREO (ping-pong suave) con feedback filtrado y ducking
//==============================================================================
class StereoDelay
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        for (auto& r : ring)
        {
            r.init ((int) (sampleRate * 2.2f));
            r.clear();
        }
        maxDelay = (float) (ring[0].mask - 4);
        lpState[0] = lpState[1] = 0.0f;
        dampCoeff = timeCoeff (sampleRate, 0.045f);   // ~3.5 kHz
        ducker.prepare (sampleRate);

        timeSm.reset (sr, 0.20);
        fbSm.reset (sr, 0.05);
        mixSm.reset (sr, 0.05);
        enableSm.reset (sr, 0.05);
        duckSm.reset (sr, 0.05);
        first = true;
    }

    void setParams (float timeMs, float feedback, float mix, bool duck, bool on)
    {
        setSmoothed (timeSm, timeMs, first);
        setSmoothed (fbSm, juce::jlimit (0.0f, 0.88f, feedback), first);
        setSmoothed (mixSm, mix, first);
        setSmoothed (duckSm, duck ? 1.0f : 0.0f, first);
        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        first = false;
    }

    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& voice)
    {
        if (buffer.getNumChannels() < 2 || voice.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        const float* vL = voice.getReadPointer (0);
        const float* vR = voice.getReadPointer (1);

        for (int i = 0; i < n; ++i)
        {
            const float d = juce::jlimit (1.0f, maxDelay, timeSm.getNextValue() * 0.001f * sampleRate);
            const float fb = fbSm.getNextValue();
            const float wetGain = mixSm.getNextValue() * enableSm.getNextValue();
            const float duckOn = duckSm.getNextValue();

            const float duckAmt = ducker.process (std::max (std::abs (vL[i]), std::abs (vR[i])));
            const float g = wetGain * (1.0f - 0.85f * duckOn * duckAmt);

            const float wetL = ring[0].read (d);
            const float wetR = ring[1].read (d);

            lpState[0] += dampCoeff * (wetL - lpState[0]);
            lpState[1] += dampCoeff * (wetR - lpState[1]);

            const float inMono = 0.5f * (L[i] + R[i]);

            ring[0].push (inMono + fb * lpState[1]);   // ping-pong: R realimenta a L
            ring[1].push (lpState[0]);

            L[i] += g * wetL * 0.8f;
            R[i] += g * wetR * 0.8f;
        }
    }

private:
    float sampleRate = 44100.0f;
    float maxDelay = 1000.0f;
    float dampCoeff = 0.5f;
    float lpState[2] = { 0.0f, 0.0f };
    Ring ring[2];
    Ducker ducker;
    Smoothed timeSm, fbSm, mixSm, enableSm, duckSm;
    bool first = true;
};

//==============================================================================
//  10) REVERB (plate/hall suave): difusion de entrada + FDN de 8 lineas con
//      matriz de Householder, amortiguacion y modulacion. Con ducking.
//==============================================================================
class FdnReverb
{
public:
    static constexpr int N = 8;

    void prepare (double sr)
    {
        sampleRate = (float) sr;
        const float msToSamples = sampleRate * 0.001f;
        modDepth = 0.0004f * sampleRate;

        for (int k = 0; k < N; ++k)
        {
            lenSamples[k] = lineMs[k] * msToSamples;
            lines[k].init ((int) (lenSamples[k] + modDepth + 16.0f));
            lines[k].clear();
            lpState[k] = 0.0f;
            phase[k] = 0.7853f * (float) k;
            phaseInc[k] = kTwoPi * (0.11f + 0.043f * (float) k) / sampleRate;
            fbGain[k] = 0.5f;
        }

        for (int a = 0; a < 4; ++a)
        {
            ap[a].len = std::max (2, (int) (apMs[a] * msToSamples));
            ap[a].buf.assign ((size_t) ap[a].len, 0.0f);
            ap[a].w = 0;
        }

        hpIn.makeHighPass (sr, 180.0, 0.70710678);
        lpIn.makeLowPass (sr, 9000.0, 0.70710678);
        hpIn.reset();
        lpIn.reset();

        ducker.prepare (sampleRate);
        sizeSm.reset (sr, 0.15);
        mixSm.reset (sr, 0.05);
        enableSm.reset (sr, 0.05);
        duckSm.reset (sr, 0.05);
        first = true;
        updateFeedback (0.4f);
    }

    void setParams (float size01, float mix, bool duck, bool on)
    {
        setSmoothed (sizeSm, size01, first);
        setSmoothed (mixSm, mix, first);
        setSmoothed (duckSm, duck ? 1.0f : 0.0f, first);
        setSmoothed (enableSm, on ? 1.0f : 0.0f, first);
        first = false;
    }

    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& voice)
    {
        if (buffer.getNumChannels() < 2 || voice.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        const float* vL = voice.getReadPointer (0);
        const float* vR = voice.getReadPointer (1);

        for (int i = 0; i < n; ++i)
        {
            const float sz = sizeSm.getNextValue();
            if ((i & 31) == 0)
                updateFeedback (sz);

            const float wetGain = mixSm.getNextValue() * enableSm.getNextValue();
            const float duckOn = duckSm.getNextValue();
            const float duckAmt = ducker.process (std::max (std::abs (vL[i]), std::abs (vR[i])));
            const float g = wetGain * (1.0f - 0.85f * duckOn * duckAmt);

            // Entrada mono filtrada + difusion
            float x = lpIn.process (hpIn.process (0.5f * (L[i] + R[i])));
            for (int a = 0; a < 4; ++a)
                x = ap[a].process (x);

            float v[N];
            float sum = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                const float mod = std::sin (phase[k]) * modDepth;
                phase[k] += phaseInc[k];
                if (phase[k] > kTwoPi)
                    phase[k] -= kTwoPi;

                const float tap = lines[k].read (lenSamples[k] + mod);
                lpState[k] += damp * (tap - lpState[k]);
                v[k] = lpState[k] * fbGain[k];
                sum += v[k];
            }

            const float m = sum * (2.0f / (float) N);
            for (int k = 0; k < N; ++k)
                lines[k].push (v[k] - m + 0.4f * x);

            const float outL = 0.35f * (lpState[0] + lpState[2] + lpState[4] + lpState[6]);
            const float outR = 0.35f * (lpState[1] + lpState[3] + lpState[5] + lpState[7]);

            L[i] += g * outL;
            R[i] += g * outR;
        }
    }

private:
    struct Allpass
    {
        std::vector<float> buf;
        int len = 2, w = 0;
        float g = 0.65f;

        inline float process (float x) noexcept
        {
            const float d = buf[(size_t) w];
            const float y = d - g * x;
            buf[(size_t) w] = x + g * d;
            if (++w >= len)
                w = 0;
            return y;
        }
    };

    void updateFeedback (float size01)
    {
        // RT60 entre ~0.4 s y 4 s
        const float rt60 = 0.4f + 3.6f * size01 * size01;
        for (int k = 0; k < N; ++k)
        {
            const float lenSec = lenSamples[k] / sampleRate;
            fbGain[k] = std::pow (10.0f, -3.0f * lenSec / rt60);
        }
        damp = 0.55f - 0.2f * size01;
    }

    static constexpr float lineMs[N] = { 31.3f, 37.9f, 43.1f, 47.7f, 53.9f, 59.3f, 67.1f, 73.7f };
    static constexpr float apMs[4] = { 5.1f, 7.7f, 11.3f, 13.9f };

    float sampleRate = 44100.0f;
    float modDepth = 10.0f;
    float damp = 0.45f;
    float lenSamples[N] = {};
    float lpState[N] = {};
    float phase[N] = {};
    float phaseInc[N] = {};
    float fbGain[N] = {};
    Ring lines[N];
    Allpass ap[4];
    Biquad hpIn, lpIn;
    Ducker ducker;
    Smoothed sizeSm, mixSm, enableSm, duckSm;
    bool first = true;
};

}   // namespace vrp
