#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>

//==============================================================================
// Immutable audio data shared between the message thread, the render thread
// and the audio thread. Never modified after it has been published.
struct SampleData : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;

    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::String name;
};

//==============================================================================
// Simple RBJ biquad (TDF-II), stereo. No allocation, safe for the audio thread.
class Biquad
{
public:
    enum class Type { lowShelf, peak, highShelf };

    void set (Type type, double sr, double freq, double gainDb, double q)
    {
        freq = juce::jlimit (10.0, sr * 0.49, freq);
        const double A     = std::pow (10.0, gainDb / 40.0);
        const double w0    = juce::MathConstants<double>::twoPi * freq / sr;
        const double cosw  = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * q);
        const double sqA2a = 2.0 * std::sqrt (A) * alpha;

        double b0, b1, b2, a0, a1, a2;

        switch (type)
        {
            case Type::lowShelf:
                b0 =        A * ((A + 1) - (A - 1) * cosw + sqA2a);
                b1 =  2.0 * A * ((A - 1) - (A + 1) * cosw);
                b2 =        A * ((A + 1) - (A - 1) * cosw - sqA2a);
                a0 =             (A + 1) + (A - 1) * cosw + sqA2a;
                a1 = -2.0 *     ((A - 1) + (A + 1) * cosw);
                a2 =             (A + 1) + (A - 1) * cosw - sqA2a;
                break;

            case Type::highShelf:
                b0 =        A * ((A + 1) + (A - 1) * cosw + sqA2a);
                b1 = -2.0 * A * ((A - 1) + (A + 1) * cosw);
                b2 =        A * ((A + 1) + (A - 1) * cosw - sqA2a);
                a0 =             (A + 1) - (A - 1) * cosw + sqA2a;
                a1 =  2.0 *     ((A - 1) - (A + 1) * cosw);
                a2 =             (A + 1) - (A - 1) * cosw - sqA2a;
                break;

            case Type::peak:
            default:
                b0 = 1.0 + alpha * A;
                b1 = -2.0 * cosw;
                b2 = 1.0 - alpha * A;
                a0 = 1.0 + alpha / A;
                a1 = -2.0 * cosw;
                a2 = 1.0 - alpha / A;
                break;
        }

        c0 = (float) (b0 / a0); c1 = (float) (b1 / a0); c2 = (float) (b2 / a0);
        d1 = (float) (a1 / a0); d2 = (float) (a2 / a0);
    }

    void reset() noexcept { for (int ch = 0; ch < 2; ++ch) z1[ch] = z2[ch] = 0.0f; }

    void process (float* data, int num, int ch) noexcept
    {
        float s1 = z1[ch], s2 = z2[ch];
        for (int i = 0; i < num; ++i)
        {
            const float x = data[i];
            const float y = c0 * x + s1;
            s1 = c1 * x - d1 * y + s2;
            s2 = c2 * x - d2 * y;
            data[i] = y;
        }
        // flush denormals / blow-ups
        z1[ch] = std::isfinite (s1) && std::abs (s1) > 1.0e-20f ? s1 : 0.0f;
        z2[ch] = std::isfinite (s2) && std::abs (s2) > 1.0e-20f ? s2 : 0.0f;
    }

private:
    float c0 = 1, c1 = 0, c2 = 0, d1 = 0, d2 = 0;
    float z1[2] {}, z2[2] {};
};


//==============================================================================
// Per-pad noise gate + transient shaper (stereo-linked). Audio-thread safe.
class PadDynamics
{
public:
    void reset() noexcept
    {
        gateGain = 1.0f; gateOpen = true; holdLeft = 0;
        fastA = slowA = fastR = slowR = 0.0f;
        compEnv = 0.0f;
    }

    // thresholdDb <= -80 disables the gate. attack/sustain in -100..100 %.
    void process (float* L, float* R, int n, double sr,
                  float thresholdDb, float holdMs, float releaseMs,
                  float attackPct, float sustainPct, float compThrDb) noexcept
    {
        const bool gateOn = thresholdDb > -79.9f;
        const bool tsOn   = std::abs (attackPct) > 0.5f || std::abs (sustainPct) > 0.5f;

        if (! gateOn)
        {
            gateGain = 1.0f; gateOpen = true; holdLeft = 0;
        }

        const bool compOn = compThrDb < -0.1f;

        if (! gateOn && ! tsOn && ! compOn)
            return;

        auto coef = [sr] (float ms) { return std::exp (-1.0f / (juce::jmax (0.01f, ms) * 0.001f * (float) sr)); };

        const float thrOpen  = juce::Decibels::decibelsToGain (thresholdDb);
        const float thrClose = thrOpen * 0.63f;              // 4 dB hysteresis
        const int   holdSamples = (int) (holdMs * 0.001f * (float) sr);
        const float gAtt = coef (0.1f);
        const float relStep = 1.0f / juce::jmax (1.0f, releaseMs * 0.001f * (float) sr);

        const float cFast = coef (0.1f), cSlow = coef (15.0f);
        const float cRelA = coef (100.0f), cRelFast = coef (20.0f), cRelSlow = coef (250.0f);
        const float att = attackPct * 0.01f, sus = sustainPct * 0.01f;

        auto follow = [] (float& e, float x, float a, float r) { e = x + (e - x) * (x > e ? a : r); };

        // simple lo-fi compressor: fixed 4:1, 1 ms / 80 ms, partial auto make-up
        constexpr float ratio = 4.0f;
        const float cCompA = coef (1.0f), cCompR = coef (80.0f);
        const float makeupDb = -compThrDb * (1.0f - 1.0f / ratio) * 0.33f;

        for (int i = 0; i < n; ++i)
        {
            const float x = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            float g = 1.0f;

            if (gateOn)
            {
                if (x >= thrOpen)          { gateOpen = true; holdLeft = holdSamples; }
                else if (gateOpen)
                {
                    if (holdLeft > 0)       --holdLeft;
                    else if (x < thrClose)  gateOpen = false;
                }

                if (gateOpen)
                    gateGain = 1.0f + (gateGain - 1.0f) * gAtt;          // fast open
                else
                    gateGain = juce::jmax (0.0f, gateGain - relStep);    // linear close over 'release'
                g = gateGain;
            }

            if (tsOn)
            {
                follow (fastA, x, cFast, cRelA);
                follow (slowA, fastA, cSlow, cRelA);   // lags fastA only on rising edges
                follow (fastR, x, cFast, cRelFast);
                follow (slowR, x, cFast, cRelSlow);

                constexpr float eps = 1.0e-5f;
                const float attackDb  = juce::jmax (0.0f, 20.0f * std::log10 ((fastA + eps) / (slowA + eps))); // hits
                const float sustainDb = juce::jmax (0.0f, 20.0f * std::log10 ((slowR + eps) / (fastR + eps))); // tails
                const float aGain = juce::jlimit (-24.0f, 12.0f, att * attackDb * 0.5f);
                const float sGain = juce::jlimit (-30.0f, 12.0f, sus * sustainDb * 0.8f);
                const float gDb = aGain + sGain;
                g *= std::exp (gDb * 0.115129255f);
            }

            if (compOn)
            {
                const float y = x * g;   // level after gate / shaper
                follow (compEnv, y, cCompA, cCompR);
                const float levelDb = 20.0f * std::log10 (compEnv + 1.0e-6f);
                const float over = levelDb - compThrDb;
                const float grDb = over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f;
                g *= std::exp ((grDb + makeupDb) * 0.115129255f);
            }

            L[i] *= g;
            R[i] *= g;
        }

        if (! std::isfinite (fastA + slowA + fastR + slowR + gateGain + compEnv))
            reset();
    }

private:
    float gateGain = 1.0f;
    bool  gateOpen = true;
    int   holdLeft = 0;
    float fastA = 0, slowA = 0, fastR = 0, slowR = 0;
    float compEnv = 0;
};

//==============================================================================
namespace SampleDSP
{
    // WSOLA time stretch: changes length by 'factor' (2.0 = twice as long)
    // without changing pitch.
    inline juce::AudioBuffer<float> timeStretch (const juce::AudioBuffer<float>& in, double factor, double sr)
    {
        const int nIn = in.getNumSamples();
        const int nch = in.getNumChannels();

        if (nIn < 64 || std::abs (factor - 1.0) < 1.0e-4)
            return in;

        int W = juce::jlimit (256, 4096, (int) (sr * 0.025)); // ~25 ms window
        W &= ~1;
        const int    Ha  = W / 2;           // synthesis hop
        const double Hs  = Ha / factor;     // analysis hop
        const int    tol = W / 4;           // search range
        const int    nOut = (int) std::ceil (nIn * factor);

        std::vector<float> mono ((size_t) nIn, 0.0f);
        for (int ch = 0; ch < nch; ++ch)
        {
            const float* d = in.getReadPointer (ch);
            for (int i = 0; i < nIn; ++i)
                mono[(size_t) i] += d[i] / (float) nch;
        }

        auto monoAt = [&] (int i) { return (i >= 0 && i < nIn) ? mono[(size_t) i] : 0.0f; };

        std::vector<float> win ((size_t) W);
        for (int i = 0; i < W; ++i)
            win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) W);

        juce::AudioBuffer<float> out (nch, nOut + W);
        out.clear();
        std::vector<float> wsum ((size_t) (nOut + W), 0.0f);

        int prevPos = 0;

        for (int k = 0;; ++k)
        {
            const int outPos = k * Ha;
            if (outPos >= nOut)
                break;

            int pos = 0;

            if (k > 0)
            {
                const int nominal = (int) std::lround (k * Hs);
                const int natural = prevPos + Ha;   // where the previous frame "wants" to continue
                int best = juce::jlimit (0, juce::jmax (0, nIn - 1), nominal);
                double bestScore = -1.0e30;

                for (int d = -tol; d <= tol; d += 2)
                {
                    const int cand = nominal + d;
                    if (cand < 0) continue;
                    if (cand >= nIn) break;

                    double corr = 0.0, energy = 1.0e-9;
                    for (int j = 0; j < W; j += 4)
                    {
                        const float c = monoAt (cand + j);
                        corr   += (double) monoAt (natural + j) * c;
                        energy += (double) c * c;
                    }

                    const double score = corr / std::sqrt (energy);
                    if (score > bestScore) { bestScore = score; best = cand; }
                }

                pos = best;
            }

            for (int ch = 0; ch < nch; ++ch)
            {
                const float* src = in.getReadPointer (ch);
                float* dst = out.getWritePointer (ch);
                for (int j = 0; j < W; ++j)
                {
                    const int si = pos + j;
                    if (si >= nIn) break;
                    dst[outPos + j] += src[si] * win[(size_t) j];
                }
            }

            for (int j = 0; j < W; ++j)
                wsum[(size_t) (outPos + j)] += win[(size_t) j];

            prevPos = pos;
        }

        // normalise by the window sum (also restores the untouched attack at the start)
        for (int ch = 0; ch < nch; ++ch)
        {
            float* d = out.getWritePointer (ch);
            for (int i = 0; i < nOut; ++i)
                if (wsum[(size_t) i] > 1.0e-3f)
                    d[i] /= wsum[(size_t) i];
        }

        out.setSize (nch, nOut, true);
        return out;
    }

    // Builds the playback buffer: reverse -> time stretch -> short fade at the end.
    inline SampleData::Ptr render (const SampleData& original, bool reverse, double stretch)
    {
        SampleData::Ptr r = new SampleData();
        r->sampleRate = original.sampleRate;
        r->name       = original.name;

        juce::AudioBuffer<float> tmp (original.buffer);

        if (reverse)
            for (int ch = 0; ch < tmp.getNumChannels(); ++ch)
                tmp.reverse (ch, 0, tmp.getNumSamples());

        if (std::abs (stretch - 1.0) > 1.0e-3)
            r->buffer = timeStretch (tmp, stretch, original.sampleRate);
        else
            r->buffer = std::move (tmp);

        const int n    = r->buffer.getNumSamples();
        const int fade = juce::jmin (n, (int) (original.sampleRate * 0.002));
        if (fade > 0)
            r->buffer.applyGainRamp (n - fade, fade, 1.0f, 0.0f);

        return r;
    }
}
