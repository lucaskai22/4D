// g++ -std=c++17 -O2 -I../Source test_analyzer.cpp -o t && ./t
#include "Analyzer.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <vector>

using space::StereoAnalyzer;

static int failures = 0;
static void check (bool ok, const char* what, double value = 0.0)
{
    std::printf ("%s  %-52s %g\n", ok ? "ok  " : "FAIL", what, value);
    if (! ok) ++failures;
}

template <typename Gen>
static void run (StereoAnalyzer& a, double sr, double seconds, Gen gen)
{
    a.prepare (sr);
    a.setTilt (0.0f);
    const long n = (long) (sr * seconds);
    for (long i = 0; i < n; ++i)
    {
        float l, r;
        gen (i, l, r);
        a.pushSample (l, r);
    }
}

static int strongest (const StereoAnalyzer& a)
{
    int best = 0;
    for (int b = 1; b < StereoAnalyzer::numBands; ++b)
        if (a.level[b] > a.level[best]) best = b;
    return best;
}

static double totalDb (const StereoAnalyzer& a)
{
    double p = 0.0;
    for (int b = 0; b < StereoAnalyzer::numBands; ++b) p += std::pow (10.0, a.level[b] / 10.0);
    return 10.0 * std::log10 (p);
}

int main()
{
    auto a = std::make_unique<StereoAnalyzer>();
    const double pi2 = 6.283185307179586;

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("--- sample rate %.0f ---\n", sr);

        // 1) 1 kHz sine, left only, amplitude 0.5
        run (*a, sr, 2.0, [&] (long i, float& l, float& r) { l = (float) (0.5 * std::sin (pi2 * 1000.0 * i / sr)); r = 0.0f; });
        int b = strongest (*a);
        check (std::abs (a->centre[b] - 1000.0f) < 160.0f, "L-only 1 kHz: strongest band near 1 kHz", a->centre[b]);
        check (a->pan[b] < -0.95f, "L-only: pan = hard left", a->pan[b]);
        check (a->coherence[b] > 0.95f, "L-only: single source counts as focused", a->coherence[b]);
        check (std::abs (totalDb (*a) - (-6.02)) < 1.0, "L-only: total level = -6 dB", totalDb (*a));

        // 2) same sine in both channels
        run (*a, sr, 2.0, [&] (long i, float& l, float& r) { l = r = (float) (0.5 * std::sin (pi2 * 1000.0 * i / sr)); });
        b = strongest (*a);
        check (std::abs (a->pan[b]) < 0.03f, "mono: pan = centre", a->pan[b]);
        check (a->coherence[b] > 0.98f && a->correlation[b] > 0.98f, "mono: coherent, in phase", a->correlation[b]);
        check (a->globalCorrelation > 0.98f, "mono: global correlation +1", a->globalCorrelation);

        // 3) out of phase
        run (*a, sr, 2.0, [&] (long i, float& l, float& r) { l = (float) (0.5 * std::sin (pi2 * 1000.0 * i / sr)); r = -l; });
        b = strongest (*a);
        check (a->correlation[b] < -0.98f, "inverted: correlation -1", a->correlation[b]);
        check (a->globalCorrelation < -0.98f, "inverted: global correlation -1", a->globalCorrelation);

        // 4) panned: R twice as loud as L -> pan = 1/3
        run (*a, sr, 2.0, [&] (long i, float& l, float& r) { const float s = (float) std::sin (pi2 * 2000.0 * i / sr); l = 0.25f * s; r = 0.5f * s; });
        b = strongest (*a);
        check (std::abs (a->pan[b] - 0.3333f) < 0.05f, "R = 2 x L: pan = +0.33", a->pan[b]);
        check (a->coherence[b] > 0.98f, "panned mono source is coherent", a->coherence[b]);
        check (a->globalBalance > 0.2f, "global balance leans right", a->globalBalance);

        // 5) frequency -> band, low and high tones
        double lastFreq = 0.0;
        for (double f : { 80.0, 250.0, 1000.0, 4000.0, 12000.0 })
        {
            run (*a, sr, 1.5, [&] (long i, float& l, float& r) { l = r = (float) (0.5 * std::sin (pi2 * f * i / sr)); });
            b = strongest (*a);
            const double c = a->centre[b];
            char msg[96];
            std::snprintf (msg, sizeof msg, "tone %.0f Hz lands in a band centred near it", f);
            check (std::abs (c - f) / f < 0.25 && c > lastFreq, msg, c);
            lastFreq = c;
        }

        // 6) independent noise in L and R must look much more diffuse than a mono signal
        {
            std::mt19937 rng (1234);
            std::uniform_real_distribution<float> d (-0.3f, 0.3f);
            run (*a, sr, 6.0, [&] (long, float& l, float& r) { l = d (rng); r = d (rng); });
            double mc = 0, mcor = 0;
            for (int k = 0; k < StereoAnalyzer::numBands; ++k) { mc += a->coherence[k]; mcor += std::abs (a->correlation[k]); }
            mc /= StereoAnalyzer::numBands; mcor /= StereoAnalyzer::numBands;
            check (mc < 0.6, "independent noise: mean coherence is low", mc);
            check (mcor < 0.4, "independent noise: mean |correlation| is low", mcor);
            check (std::abs (a->globalCorrelation) < 0.15f, "independent noise: global correlation ~ 0", a->globalCorrelation);

            run (*a, sr, 6.0, [&] (long, float& l, float& r) { l = r = d (rng); });
            mc = 0;
            for (int k = 0; k < StereoAnalyzer::numBands; ++k) mc += a->coherence[k];
            mc /= StereoAnalyzer::numBands;
            check (mc > 0.97, "mono noise: mean coherence ~ 1", mc);
        }

        // 7) silence must not produce NaN
        run (*a, sr, 1.0, [&] (long, float& l, float& r) { l = r = 0.0f; });
        bool finite = true;
        for (int k = 0; k < StereoAnalyzer::numBands; ++k)
            finite &= std::isfinite (a->level[k]) && std::isfinite (a->pan[k]) && std::isfinite (a->coherence[k]);
        check (finite, "silence: all values finite");
    }

    std::printf (failures == 0 ? "\nALL OK\n" : "\n%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
