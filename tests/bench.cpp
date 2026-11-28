#include "../Source/BeefMasterDSP.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <xmmintrin.h>
#include <pmmintrin.h>

using namespace beef;

// Karplus-Strong "guitar" with a sequence of notes
static std::vector<float> guitar (float sr, float seconds, std::vector<float> notes)
{
    std::vector<float> out ((size_t) (sr * seconds), 0.0f);
    std::mt19937 rng (1); std::uniform_real_distribution<float> u (-1, 1);
    const size_t per = out.size() / notes.size();
    for (size_t n = 0; n < notes.size(); ++n)
    {
        int L = (int) (sr / notes[n]); std::vector<float> buf ((size_t) L);
        for (auto& b : buf) b = u (rng) * 0.5f;
        float lp = 0; int idx = 0;
        for (size_t i = 0; i < per; ++i)
        {
            float a = buf[(size_t) idx], b = buf[(size_t) ((idx + 1) % L)];
            float v = 0.4985f * (a + b);
            lp += 0.5f * (v - lp);
            buf[(size_t) idx] = v; idx = (idx + 1) % L;
            out[n * per + i] = a + 0.0005f * u (rng); // tiny noise floor
        }
    }
    return out;
}

static void writeRaw (const char* path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = fopen (path, "wb");
    for (size_t i = 0; i < L.size(); ++i) { fwrite (&L[i], 4, 1, f); fwrite (&R[i], 4, 1, f); }
    fclose (f);
}

static void render (BeefMasterDSP& d, const std::vector<float>& in, std::vector<float>& L, std::vector<float>& R, int block = 256)
{
    L.assign (in.size(), 0); R.assign (in.size(), 0);
    for (size_t i = 0; i < in.size(); i += (size_t) block)
    {
        int n = (int) std::min ((size_t) block, in.size() - i);
        d.process (in.data() + i, nullptr, L.data() + i, R.data() + i, n);
    }
}

int main()
{
    _mm_setcsr (_mm_getcsr() | 0x8040); // FTZ/DAZ like a DAW
    const float sr = 48000.0f;
    auto in = guitar (sr, 8.0f, { 82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f, 110.0f, 82.41f });

    // ---------- CPU benchmark: everything on, 3 clip stages, octave + wet
    Params p;
    p.gateDb = -60; p.octBlend = 0.8f; p.octGrowl = 0.5f; p.clipStages = 3;
    p.clipDriveDb[0] = 12; p.clipDriveDb[1] = 6; p.clipDriveDb[2] = 3; p.wet = 1.0f; p.fuckMe = true;
    for (auto& d : p.bandDrive) d = 12;
    BeefMasterDSP dsp; dsp.prepare (sr); dsp.setParams (p);
    std::vector<float> L, R;
    render (dsp, in, L, R); // warmup
    const int reps = 20;
    auto t0 = std::chrono::high_resolution_clock::now();
    for (int r = 0; r < reps; ++r) { dsp.setParams (p); render (dsp, in, L, R); }
    auto t1 = std::chrono::high_resolution_clock::now();
    double secs = std::chrono::duration<double> (t1 - t0).count();
    double audio = reps * in.size() / sr;
    printf ("CPU: %.1f s audio in %.3f s  -> %.0fx realtime, %.3f%% of one core @48k\n",
            audio, secs, audio / secs, 100.0 * secs / audio);
    double ns = secs * 1e9 / (reps * in.size());
    printf ("     %.1f ns per sample\n", ns);

    // sanity: finite, peak
    float pk = 0; bool finite = true;
    for (size_t i = 0; i < L.size(); ++i) { pk = std::max (pk, std::fabs (L[i])); pk = std::max (pk, std::fabs (R[i])); if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) finite = false; }
    printf ("Full chain: finite=%d peak=%.3f\n", finite, pk);
    writeRaw ("full.raw", L, R);

    // ---------- Transparency: everything neutral should be ~ dry (minus tight HPF)
    {
        Params q; q.tightHz = 20; q.satMix = 0; q.clipStages = 0; q.fizzHz = 20000; q.wet = 0;
        BeefMasterDSP d2; d2.prepare (sr); d2.setParams (q); render (d2, in, L, R);
        double e = 0, s = 0; for (size_t i = 4800; i < in.size(); ++i) { double df = L[i] - in[i]; e += df * df; s += in[i] * in[i]; }
        printf ("Neutral (sat mix 0): error %.1f dB rel. signal\n", 10 * std::log10 (e / s + 1e-30));
        q.satMix = 1; for (auto& d : q.bandDrive) d = 0; q.satChar = 0;
        BeefMasterDSP d3; d3.prepare (sr); d3.setParams (q); render (d3, in, L, R);
        float pk2 = 0, pki = 0; for (size_t i = 0; i < in.size(); ++i) { pk2 = std::max (pk2, std::fabs (L[i])); pki = std::max (pki, std::fabs (in[i])); }
        printf ("Saturator at 0 dB drive: in peak %.3f out peak %.3f\n", pki, pk2);
    }

    // ---------- Octave check: steady A2 (110 Hz), octave only path
    {
        auto a2 = guitar (sr, 2.0f, { 110.0f });
        Params q; q.satMix = 0; q.clipStages = 0; q.wet = 0; q.octBlend = 1.0f; q.octGrowl = 0; q.tightHz = 20;
        BeefMasterDSP d4; d4.prepare (sr); d4.setParams (q); render (d4, a2, L, R);
        Params q0 = q; q0.octBlend = 0;
        std::vector<float> L0, R0; BeefMasterDSP d5; d5.prepare (sr); d5.setParams (q0); render (d5, a2, L0, R0);
        std::vector<float> diff (L.size()); for (size_t i = 0; i < L.size(); ++i) diff[i] = L[i] - L0[i];
        writeRaw ("oct.raw", diff, a2);
    }

    // ---------- Mono compatibility of Make Me Wet
    {
        Params q; q.wet = 1.0f; BeefMasterDSP d6; d6.prepare (sr); d6.setParams (q); render (d6, in, L, R);
        Params q0 = q; q0.wet = 0; std::vector<float> L0, R0; BeefMasterDSP d7; d7.prepare (sr); d7.setParams (q0); render (d7, in, L0, R0);
        double e = 0, s = 0, side = 0;
        for (size_t i = 0; i < L.size(); ++i) { double m = 0.5 * (L[i] + R[i]); e += (m - L0[i]) * (m - L0[i]); s += L0[i] * L0[i]; double sd = 0.5 * (L[i] - R[i]); side += sd * sd; }
        printf ("Make Me Wet: mono-sum error %.1f dB, side/mid ratio %.1f dB\n", 10 * std::log10 (e / s + 1e-30), 10 * std::log10 (side / s));
    }
    // ---------- Fuck Me doubler: mono fold-down stays clean, adds width
    {
        Params q; q.fuckMe = true; q.fuckBlend = 1.0f; BeefMasterDSP a; a.prepare (sr); a.setParams (q); render (a, in, L, R);
        Params q0; std::vector<float> L0, R0; BeefMasterDSP b; b.prepare (sr); b.setParams (q0); render (b, in, L0, R0);
        double mono = 0, base = 0, side = 0;
        for (size_t i = 0; i < L.size(); ++i) { double m = 0.5 * (L[i] + R[i]); mono += m * m; base += L0[i] * L0[i]; double sd = 0.5 * (L[i] - R[i]); side += sd * sd; }
        printf ("Fuck Me: mono level change %+.2f dB, side/mid %.1f dB\n", 10 * std::log10 (mono / base), 10 * std::log10 (side / base));
    }
    return 0;
}
