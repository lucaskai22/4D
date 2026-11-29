#pragma once
// Stereo-field analyser (pure C++, no JUCE, so it can be unit-tested anywhere).
//
// One complex FFT of z = L + iR gives both channel spectra. The spectrum is grouped into 48 bands and,
// for each band, we measure:
//   level       band energy in dB (with an optional tilt so highs are visible)
//   pan         -1 (hard left) .. +1 (hard right), from the L/R amplitude ratio
//   coherence   0..1, how alike L and R are (1 = one focused source, 0 = wide / diffuse)
//   correlation -1..+1, signed version (negative = out of phase)

#include <algorithm>
#include <cmath>

namespace space
{
constexpr float freqMin = 40.0f;
constexpr float freqMax = 18000.0f;

inline float freqToY01 (float f) noexcept
{
    const float t = std::log (std::max (f, freqMin) / freqMin) / std::log (freqMax / freqMin);
    return std::min (1.0f, std::max (0.0f, t));
}

class StereoAnalyzer
{
public:
    static constexpr int fftOrder = 12;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int hopSize  = 1024;
    static constexpr int numBands = 48;
    static constexpr int minBinsPerBand = 3;

    // ---- results (valid after pushSample() returned true) ------------------------------------
    float level[numBands] {}, pan[numBands] {}, coherence[numBands] {}, correlation[numBands] {}, centre[numBands] {};
    float globalCorrelation = 1.0f, globalBalance = 0.0f;

    StereoAnalyzer()
    {
        buildTables();
        prepare (44100.0);
    }

    void prepare (double sr)
    {
        sampleRate = sr > 8000.0 ? sr : 44100.0;
        hopSeconds = (float) hopSize / (float) sampleRate;
        aAttack = 1.0f - std::exp (-hopSeconds / 0.020f);
        aCross  = 1.0f - std::exp (-hopSeconds / 0.220f);
        setReleaseMs (releaseMs, true);
        buildBands();
        reset();
    }

    void reset()
    {
        std::fill (ringL, ringL + fftSize, 0.0f);
        std::fill (ringR, ringR + fftSize, 0.0f);
        pos = filled = sinceFrame = 0;

        for (int b = 0; b < numBands; ++b)
        {
            level[b] = -120.0f;
            pan[b] = 0.0f;
            coherence[b] = 0.5f;
            correlation[b] = 0.0f;
            sPL[b] = sPR[b] = sCre[b] = sCim[b] = 0.0f;
        }
        globalCorrelation = 1.0f;
        globalBalance = 0.0f;
    }

    void setReleaseMs (float ms, bool force = false)
    {
        ms = std::max (10.0f, ms);
        if (! force && ms == releaseMs)
            return;
        releaseMs = ms;
        aRelease = 1.0f - std::exp (-hopSeconds / (ms * 0.001f));
    }

    void setTilt (float dbPerOctave) noexcept { tilt = dbPerOctave; }

    // Feed one stereo sample. Returns true when a new analysis frame has been computed.
    bool pushSample (float l, float r) noexcept
    {
        ringL[pos] = l;
        ringR[pos] = r;
        pos = (pos + 1) & (fftSize - 1);
        if (filled < fftSize)
            ++filled;

        if (++sinceFrame >= hopSize)
        {
            sinceFrame = 0;
            if (filled >= fftSize)
            {
                analyse();
                return true;
            }
        }
        return false;
    }

private:
    double sampleRate = 44100.0;
    float hopSeconds = 0.02f, aAttack = 0.5f, aRelease = 0.1f, aCross = 0.1f;
    float releaseMs = 300.0f, tilt = 0.0f;

    float ringL[fftSize] {}, ringR[fftSize] {};
    int pos = 0, filled = 0, sinceFrame = 0;

    float re[fftSize] {}, im[fftSize] {};
    float win[fftSize] {}, cosT[fftSize / 2] {}, sinT[fftSize / 2] {};
    int rev[fftSize] {};
    float scale2 = 1.0f;

    int edge[numBands + 1] {};
    float tiltTerm[numBands] {};
    float sPL[numBands] {}, sPR[numBands] {}, sCre[numBands] {}, sCim[numBands] {};

    void buildTables()
    {
        const double twoPi = 6.283185307179586;
        double sum = 0.0;
        for (int i = 0; i < fftSize; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (twoPi * i / fftSize);   // periodic Hann
            win[i] = (float) w;
            sum += w;
        }
        // amplitude normalisation, and /1.5 = equivalent noise bandwidth of the Hann window,
        // so that the energy of a sine summed over its bins equals A^2 (full-scale sine = 0 dB)
        scale2 = (float) ((2.0 / sum) * (2.0 / sum) / 1.5);

        for (int k = 0; k < fftSize / 2; ++k)
        {
            cosT[k] = (float) std::cos (twoPi * k / fftSize);
            sinT[k] = (float) -std::sin (twoPi * k / fftSize);
        }

        for (int i = 0; i < fftSize; ++i)
        {
            int r = 0;
            for (int b = 0; b < fftOrder; ++b)
                if (i & (1 << b))
                    r |= 1 << (fftOrder - 1 - b);
            rev[i] = r;
        }
    }

    // Log-spaced bands, but never narrower than a few bins, otherwise the lows would be 1-bin wide.
    void buildBands()
    {
        const float binHz = (float) (sampleRate / fftSize);
        const float fmax = std::min (freqMax, (float) (0.45 * sampleRate));
        edge[0] = std::max (1, (int) std::ceil (freqMin / binHz));

        for (int b = 0; b < numBands; ++b)
        {
            const float f = freqMin * std::pow (fmax / freqMin, (float) (b + 1) / (float) numBands);
            int next = std::max (edge[b] + minBinsPerBand, (int) std::lround (f / binHz));
            next = std::min (next, fftSize / 2 - 1);
            edge[b + 1] = std::max (next, edge[b]);
        }

        for (int b = 0; b < numBands; ++b)
        {
            const float lo = (float) std::max (1, edge[b]);
            const float hi = (float) std::max (edge[b + 1] - 1, edge[b]);
            centre[b] = std::sqrt (lo * std::max (hi, lo)) * binHz;
            tiltTerm[b] = std::log2 (std::max (centre[b], 1.0f) / 1000.0f);
        }
    }

    void fft() noexcept
    {
        for (int i = 0; i < fftSize; ++i)
        {
            const int j = rev[i];
            if (j > i)
            {
                std::swap (re[i], re[j]);
                std::swap (im[i], im[j]);
            }
        }

        for (int len = 2; len <= fftSize; len <<= 1)
        {
            const int half = len >> 1, step = fftSize / len;
            for (int i = 0; i < fftSize; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = cosT[j * step], wi = sinT[j * step];
                    const int a = i + j, b = a + half;
                    const float tr = re[b] * wr - im[b] * wi;
                    const float ti = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - tr;  im[b] = im[a] - ti;
                    re[a] += tr;         im[a] += ti;
                }
        }
    }

    void analyse() noexcept
    {
        for (int i = 0; i < fftSize; ++i)
        {
            const int idx = (pos + i) & (fftSize - 1);     // oldest sample first
            re[i] = ringL[idx] * win[i];
            im[i] = ringR[idx] * win[i];
        }
        fft();

        float gPL = 0.0f, gPR = 0.0f, gCre = 0.0f;

        for (int b = 0; b < numBands; ++b)
        {
            float pl = 0.0f, pr = 0.0f, cre = 0.0f, cim = 0.0f;

            for (int k = edge[b]; k < edge[b + 1]; ++k)
            {
                const int nk = (fftSize - k) & (fftSize - 1);
                const float zr = re[k], zi = im[k];
                const float wr = re[nk], wi = -im[nk];              // conj (Z[N-k])

                const float lr = 0.5f * (zr + wr), li = 0.5f * (zi + wi);   // L = (Z + W) / 2
                const float dr = 0.5f * (zr - wr), di = 0.5f * (zi - wi);
                const float rr = di, ri = -dr;                              // R = (Z - W) / 2i

                pl  += lr * lr + li * li;
                pr  += rr * rr + ri * ri;
                cre += lr * rr + li * ri;                                   // L * conj (R)
                cim += li * rr - lr * ri;
            }

            pl *= scale2;  pr *= scale2;  cre *= scale2;  cim *= scale2;

            // level: fast attack, adjustable release
            const float db = 10.0f * std::log10 (pl + pr + 1.0e-12f) + tilt * tiltTerm[b];
            level[b] += (db - level[b]) * (db > level[b] ? aAttack : aRelease);

            // L/R statistics are averaged over time (otherwise a 1-bin band is always "coherent")
            sPL[b]  += (pl  - sPL[b])  * aCross;
            sPR[b]  += (pr  - sPR[b])  * aCross;
            sCre[b] += (cre - sCre[b]) * aCross;
            sCim[b] += (cim - sCim[b]) * aCross;

            const float total = sPL[b] + sPR[b];
            if (total < 1.0e-12f)
            {
                pan[b] = 0.0f;
                coherence[b] = 0.5f;
                correlation[b] = 0.0f;
            }
            else
            {
                const float aL = std::sqrt (sPL[b]), aR = std::sqrt (sPR[b]);
                pan[b] = (aR - aL) / (aR + aL + 1.0e-9f);

                const float den = std::sqrt (sPL[b] * sPR[b]);
                float coh = den > 1.0e-14f ? std::min (1.0f, std::sqrt (sCre[b] * sCre[b] + sCim[b] * sCim[b]) / den) : 1.0f;
                float cor = den > 1.0e-14f ? std::max (-1.0f, std::min (1.0f, sCre[b] / den)) : 0.0f;

                // a source sitting (almost) in one channel is a single point, not "diffuse"
                const float ratio = std::min (sPL[b], sPR[b]) / std::max (std::max (sPL[b], sPR[b]), 1.0e-20f);
                const float edgeAmt = std::max (0.0f, std::min (1.0f, (0.02f - ratio) / 0.02f));
                coh += (1.0f - coh) * edgeAmt;

                coherence[b] = coh;
                correlation[b] = cor;
            }

            gPL += sPL[b];  gPR += sPR[b];  gCre += sCre[b];
        }

        const float gden = std::sqrt (gPL * gPR);
        globalCorrelation = gden > 1.0e-14f ? std::max (-1.0f, std::min (1.0f, gCre / gden)) : 1.0f;
        const float gL = std::sqrt (gPL), gR = std::sqrt (gPR);
        globalBalance = (gR - gL) / (gR + gL + 1.0e-9f);
    }
};

} // namespace space
