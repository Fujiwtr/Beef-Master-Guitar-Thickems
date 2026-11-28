// =============================================================================
//  BEEF MASTER — guitar enhancer DSP core
//  Header-only, no dependencies, no allocations in process(), no oversampling.
//  Low CPU by design:
//    * Core runs in MONO (guitar is a mono source); stereo only at the widener.
//    * Filters are TPT state-variable filters; coefficients update every 32
//      samples, never per sample.
//    * Nonlinearities are polynomials with 1st-order antiderivative
//      anti-aliasing (ADAA), which cuts aliasing without oversampling.
//
//  Signal flow:
//   In -> Gate -> Tight HPF -+-> 4-band Saturator -> [Clip Me Daddy x1..3]
//                            |        -> Fizz LPF -> Make Room -> (+Octave)
//                            +-> Octave detector -> Pure Octave ----^
//   -> Make Me Wet ;) (mono-compatible M/S widener) + Fuck Me doubler -> Output
// =============================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace beef {

constexpr float kPi = 3.14159265358979f;
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// ---------------------------------------------------------------- filters ----
struct SVF   // Zavalishin TPT state-variable filter
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1.414f, ic1 = 0, ic2 = 0;

    void set (float fc, float q, float sr)
    {
        fc = std::clamp (fc, 10.0f, sr * 0.45f);
        const float g = std::tan (kPi * fc / sr);
        k  = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }

    inline void tick (float v0, float& lp, float& bp, float& hp)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
    inline float lp (float x) { float l, b, h; tick (x, l, b, h); return l; }
    inline float hp (float x) { float l, b, h; tick (x, l, b, h); return h; }
    inline float bpNorm (float x) { float l, b, h; tick (x, l, b, h); return b * k; } // 0 dB peak
};

struct DCBlock
{
    float x1 = 0, y1 = 0, R = 0.999f;
    void set (float sr) { R = 1.0f - (2.0f * kPi * 8.0f / sr); }
    void reset() { x1 = y1 = 0; }
    inline float process (float x) { const float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
};

// ---------------------------------------------------------------- shapers ----
// All shapers have unity small-signal gain and a ceiling of +/-1.
enum ClipMode { kSoft = 0, kHard = 1, kDiode = 2 };

namespace shape
{
    // Soft: cubic knee, x - (4/27)x^3 for |x| < 1.5, saturates at +/-1.
    inline double softF  (double x) { const double a = std::fabs (x); if (a >= 1.5) return x > 0 ? 1.0 : -1.0; return x - (4.0 / 27.0) * x * x * x; }
    inline double softAD (double x) { const double a = std::fabs (x); if (a >= 1.5) return a - 0.375; return 0.5 * x * x - (1.0 / 27.0) * x * x * x * x; }
    // Hard: brickwall.
    inline double hardF  (double x) { return std::clamp (x, -1.0, 1.0); }
    inline double hardAD (double x) { const double a = std::fabs (x); return a <= 1.0 ? 0.5 * x * x : a - 0.5; }
    // Diode: soft on the positive side, harder & lower on the negative side
    // (asymmetry = even harmonics, like a germanium/LED pair).
    constexpr double kNeg = 0.55;
    inline double diodeF  (double x) { return x >= 0 ? softF (x) : kNeg * softF (x / kNeg); }
    inline double diodeAD (double x) { return x >= 0 ? softAD (x) : kNeg * kNeg * softAD (x / kNeg); }

    inline double f  (double x, int m) { return m == kHard ? hardF (x)  : m == kDiode ? diodeF (x)  : softF (x); }
    inline double AD (double x, int m) { return m == kHard ? hardAD (x) : m == kDiode ? diodeAD (x) : softAD (x); }
}

struct ADAA1   // first-order antiderivative anti-aliasing
{
    double x1 = 0, F1 = 0; int mode = kSoft;
    void reset() { x1 = 0; F1 = 0; }
    void setMode (int m) { if (m != mode) { mode = m; F1 = shape::AD (x1, mode); } }
    inline float process (double x)
    {
        const double F = shape::AD (x, mode);
        const double d = x - x1;
        const double y = std::fabs (d) > 1.0e-5 ? (F - F1) / d : shape::f (0.5 * (x + x1), mode);
        x1 = x; F1 = F;
        return (float) y;
    }
};

// ---------------------------------------------------------------- helpers ----
struct Smooth   // one-pole parameter smoother
{
    float cur = 0, target = 0, c = 0.01f;
    void init (float v, float sr, float ms) { cur = target = v; c = 1.0f - std::exp (-1.0f / (0.001f * ms * sr)); }
    inline float next() { cur += c * (target - cur); return cur; }
};

inline float envCoef (float ms, float sr) { return 1.0f - std::exp (-1.0f / (0.001f * ms * sr)); }

// ---------------------------------------------------------------- params -----
struct Params
{
    // Input
    float inputDb   = 0.0f;     // -24..+24
    float gateDb    = -90.0f;   // -90 (off) .. -20
    float tightHz   = 80.0f;    // 20..400

    // 4-band saturator ("movable": crossovers + Shift move the bands)
    float xover[3]  = { 160.0f, 800.0f, 3200.0f };
    float shiftOct  = 0.0f;     // -1..+1 octave, moves all crossovers together
    float bandDrive[4] = { 3.0f, 6.0f, 6.0f, 2.0f };   // dB 0..24
    float bandLevel[4] = { 0.0f, 0.0f, 0.0f, 0.0f };   // dB -24..+12
    float satChar   = 0.3f;     // 0 = symmetric (tape), 1 = asymmetric (tube)
    float satMix    = 1.0f;     // 0..1

    // Pure low octave
    float octBlend  = 0.0f;     // 0..1
    float octGrowl  = 0.25f;    // 0..1, bass-amp grind for definition
    bool  octPreClip = false;   // feed octave into the clippers

    // Clip Me Daddy
    int   clipStages = 1;       // 0..3
    float clipDriveDb[3]  = { 6.0f, 6.0f, 6.0f };   // 0..24
    float clipCeilDb[3]   = { -1.0f, -1.0f, -1.0f };// -18..0
    float clipTrimDb[3]   = { 0.0f, 0.0f, 0.0f };   // -12..+12
    int   clipMode[3]     = { kSoft, kDiode, kHard };

    // Output section
    float fizzHz    = 9000.0f;  // 2k..20k
    float wet       = 0.0f;     // "Make Me Wet ;)" 0..1
    float wetSize   = 0.5f;     // 0..1
    float outputDb  = 0.0f;     // -24..+12

    // "Fuck Me" doubler
    bool  fuckMe    = false;
    float fuckBlend = 1.0f;     // 0..1, default 100%
};

// ---------------------------------------------------------------- engine -----
class BeefMasterDSP
{
public:
    static constexpr int kChunk = 32;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        int size = 1; while (size < (int) (0.05f * sr) + 4) size <<= 1;
        delay.assign ((size_t) size, 0.0f); mask = size - 1; wpos = 0;
        reset();
        applyParams (true);
    }

    void reset()
    {
        for (auto* f : { &tightF, &x1F, &x2F, &x3F, &fizzF, &roomF, &det1F, &det2F, &octHP, &octLP, &octLP2, &octMud, &growlBP, &sideHP, &sideLP, &dblHPA, &dblHPB, &dblLPA, &dblLPB })
            f->reset();
        for (auto& a : satAD) a.reset();
        for (auto& a : clipAD) a.reset();
        satDC.reset(); clipDC.reset(); octDC.reset();
        std::fill (delay.begin(), delay.end(), 0.0f);
        gateEnv = 0; gateGain = 0; gateOpen = false;
        detEnv = 0; sinceToggle = 0; flip = 1.0f; armed = false; prevDet = 0; octEnv = 0; octLevel = 1; octMute = 0;
        fastEnv = slowEnv = 0; lfoPhase = 0; lfoPrev = 0;
        for (int v = 0; v < 4; ++v) dblPhase[v] = 0.25f * (float) v;
        dblPrev[0] = dblPrev[1] = 0;
    }

    void setParams (const Params& np) { p = np; }

    // inR may be nullptr (mono input). outL/outR must be valid.
    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        int done = 0;
        while (done < n)
        {
            const int len = std::min (kChunk, n - done);
            applyParams (false);
            processChunk (inL + done, inR ? inR + done : nullptr, outL + done, outR + done, len);
            done += len;
        }
    }

private:
    // ------------------------------------------------------------------------
    void applyParams (bool snap)
    {
        // Gains: per-sample smoothers (targets only here)
        auto setS = [snap, this] (Smooth& s, float v, float ms)
        {
            if (snap) s.init (v, sr, ms); else s.target = v;
        };
        setS (sInput, dbToGain (p.inputDb), 20);
        setS (sOutput, dbToGain (p.outputDb), 20);
        setS (sSatMix, p.satMix, 20);
        setS (sOct, p.octBlend, 20);
        setS (sGrowl, p.octGrowl, 20);
        setS (sWet, p.wet, 30);
        setS (sFuck, p.fuckMe ? p.fuckBlend : 0.0f, 40);
        setS (sChar, p.satChar * 0.35f, 30);
        for (int b = 0; b < 4; ++b)
        {
            const float d = dbToGain (p.bandDrive[b]);
            setS (sDrive[b], d, 20);
            setS (sComp[b], 1.0f / std::sqrt (d), 20);
            setS (sLevel[b], dbToGain (p.bandLevel[b]), 20);
        }
        for (int s = 0; s < 3; ++s)
        {
            const bool on = s < p.clipStages;
            setS (sClipDrive[s], on ? dbToGain (p.clipDriveDb[s]) : 1.0f, 20);
            setS (sClipCeil[s], dbToGain (p.clipCeilDb[s]), 20);
            setS (sClipInvCeil[s], 1.0f / dbToGain (p.clipCeilDb[s]), 20);
            setS (sClipTrim[s], on ? dbToGain (p.clipTrimDb[s]) : 1.0f, 20);
            setS (sClipOn[s], on ? 1.0f : 0.0f, 15);
            clipAD[s].setMode (p.clipMode[s]);
        }

        // Frequencies: smoothed per chunk, coefficients recomputed only on change
        const float shift = std::exp2 (std::clamp (p.shiftOct, -1.0f, 1.0f));
        float x1 = std::clamp (p.xover[0] * shift, 40.0f, 1200.0f);
        float x2 = std::clamp (std::max (p.xover[1] * shift, x1 * 1.5f), 100.0f, 6000.0f);
        float x3 = std::clamp (std::max (p.xover[2] * shift, x2 * 1.5f), 400.0f, 16000.0f);
        float sz = 6.0f + 16.0f * std::clamp (p.wetSize, 0.0f, 1.0f);   // 6..22 ms

        const float tgt[6] = { p.tightHz, x1, x2, x3, p.fizzHz, sz };
        bool changed = snap;
        for (int i = 0; i < 6; ++i)
        {
            const float nv = snap ? tgt[i] : fCur[i] + 0.25f * (tgt[i] - fCur[i]);
            if (std::fabs (nv - fCur[i]) > 1.0e-3f * fCur[i] || snap) { fCur[i] = nv; changed = true; }
        }
        if (changed)
        {
            tightF.set (fCur[0], 0.707f, sr);
            x1F.set (fCur[1], 0.707f, sr);
            x2F.set (fCur[2], 0.707f, sr);
            x3F.set (fCur[3], 0.707f, sr);
            fizzF.set (fCur[4], 0.6f, sr);
            delaySamples = fCur[5] * 0.001f * sr;
        }

        if (snap)
        {
            // fixed filters
            roomF.set (130.0f, 0.6f, sr);
            det1F.set (300.0f, 0.55f, sr);
            det2F.set (300.0f, 0.55f, sr);
            octHP.set (32.0f, 0.7f, sr);
            octLP.set (200.0f, 0.55f, sr);
            octLP2.set (200.0f, 0.55f, sr);
            octMud.set (230.0f, 1.2f, sr);
            growlBP.set (950.0f, 0.8f, sr);
            sideHP.set (320.0f, 0.707f, sr);
            sideLP.set (7000.0f, 0.707f, sr);
            dblHPA.set (170.0f, 0.707f, sr); dblHPB.set (170.0f, 0.707f, sr);
            dblLPA.set (6500.0f, 0.707f, sr); dblLPB.set (6500.0f, 0.707f, sr);
            satDC.set (sr); clipDC.set (sr); octDC.set (sr);
            gAtt = envCoef (0.5f, sr);  gRel = envCoef (60.0f, sr);
            ggAtt = envCoef (1.0f, sr); ggRel = envCoef (90.0f, sr);
            dAtt = envCoef (2.0f, sr);  dRel = envCoef (60.0f, sr);
            oAtt = envCoef (5.0f, sr);  oRel = envCoef (150.0f, sr);
            muteC = envCoef (8.0f, sr);
            fAtt = envCoef (1.0f, sr);  fRel = envCoef (40.0f, sr);
            slAtt = envCoef (25.0f, sr); slRel = envCoef (250.0f, sr);
            lfoInc = 0.31f / sr * (float) kChunk;
        }
        gateThresh = p.gateDb <= -89.9f ? 0.0f : dbToGain (p.gateDb);
    }

    // ------------------------------------------------------------------------
    void processChunk (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        // LFO for the widener: evaluated once per chunk, interpolated per sample
        lfoPhase += lfoInc; if (lfoPhase > 1.0f) lfoPhase -= 1.0f;
        const float lfoNow = std::sin (2.0f * kPi * lfoPhase);
        const float lfoStep = (lfoNow - lfoPrev) / (float) n;
        float lfo = lfoPrev; lfoPrev = lfoNow;
        const float modDepth = 0.00025f * sr;   // +/-0.25 ms

        // doubler: 2 voices x 2 slow LFOs at unrelated rates -> drifting, human timing/pitch
        static constexpr float rates[4] = { 0.13f, 0.29f, 0.17f, 0.37f };
        float dblStart[2], dblStep[2];
        for (int v = 0; v < 4; ++v)
        {
            dblPhase[v] += rates[v] / sr * (float) n; if (dblPhase[v] > 1.0f) dblPhase[v] -= 1.0f;
        }
        for (int v = 0; v < 2; ++v)
        {
            const float now = 0.65f * std::sin (2.0f * kPi * dblPhase[2 * v]) + 0.35f * std::sin (2.0f * kPi * dblPhase[2 * v + 1]);
            dblStart[v] = dblPrev[v]; dblStep[v] = (now - dblPrev[v]) / (float) n; dblPrev[v] = now;
        }
        const float dblBaseA = 0.0115f * sr, dblBaseB = 0.0185f * sr, dblDepth = 0.0012f * sr;

        for (int i = 0; i < n; ++i)
        {
            // ---- input (mono core)
            float x = inR ? 0.5f * (inL[i] + inR[i]) : inL[i];
            x *= sInput.next();

            // ---- noise gate (hysteresis, smooth)
            const float ax = std::fabs (x);
            gateEnv += (ax > gateEnv ? gAtt : gRel) * (ax - gateEnv);
            if (gateThresh <= 0.0f) gateOpen = true;
            else if (gateEnv > gateThresh) gateOpen = true;
            else if (gateEnv < gateThresh * 0.5f) gateOpen = false;
            const float gt = gateOpen ? 1.0f : 0.0f;
            gateGain += (gt > gateGain ? ggAtt : ggRel) * (gt - gateGain);
            x *= gateGain;

            // ---- tight
            x = tightF.hp (x);
            const float clean = x;

            // ---- 4-band saturator (complementary split: sums back perfectly flat)
            const float b0 = x1F.lp (x);  const float r1 = x - b0;
            const float b1 = x2F.lp (r1); const float r2 = r1 - b1;
            const float b2 = x3F.lp (r2); const float b3 = r2 - b2;
            const float bands[4] = { b0, b1, b2, b3 };
            const float bias = sChar.next();
            const float biasOut = (float) shape::softF (bias);
            float sat = 0.0f;
            for (int b = 0; b < 4; ++b)
            {
                const float d = sDrive[b].next();
                const float lv = sLevel[b].next();
                const float y = satAD[b].process ((double) (d * bands[b] + bias)) - biasOut;
                sat += lv * y * sComp[b].next();
            }
            sat = satDC.process (sat);
            const float mix = sSatMix.next();
            x = clean + mix * (sat - clean);

            // ---- pure octave (OC-2 style divider, cleaned up to sound like a bass)
            float oct = makeOctave (clean);
            const float blend = sOct.next();
            const float octSig = oct * blend * 2.2f;

            // ---- Clip Me Daddy
            if (p.octPreClip) x += octSig;
            for (int s = 0; s < 3; ++s)
            {
                const float on = sClipOn[s].next();
                const float g = sClipDrive[s].next();
                const float c = sClipCeil[s].next();
                const float t = sClipTrim[s].next();
                if (on < 1.0e-4f && sClipOn[s].target == 0.0f) continue;
                const float ic = sClipInvCeil[s].next();
                const float y = c * clipAD[s].process ((double) (g * x * ic)) * t;
                x += on * (y - x);
            }
            x = clipDC.process (x);

            // ---- fizz + make room for the octave (guitar lows step aside)
            x = fizzF.lp (x);
            x -= (0.65f * blend) * roomF.lp (x);
            if (! p.octPreClip) x += octSig;

            // ---- Make Me Wet ;)  — mono-compatible: L = M + S, R = M - S
            const float outG = sOutput.next();
            const float wet = sWet.next();
            delay[(size_t) wpos] = x;
            const float dpos = delaySamples + lfo * modDepth; lfo += lfoStep;
            float rp = (float) wpos - dpos; if (rp < 0) rp += (float) (mask + 1);
            const int i0 = (int) rp; const float fr = rp - (float) i0;
            const float d0 = delay[(size_t) (i0 & mask)], d1 = delay[(size_t) ((i0 + 1) & mask)];
            float side = sideLP.lp (sideHP.hp (d0 + fr * (d1 - d0)));

            // transient-aware width: attacks stay centred & punchy, sustain blooms wide
            const float am = std::fabs (x);
            fastEnv += (am > fastEnv ? fAtt : fRel) * (am - fastEnv);
            slowEnv += (am > slowEnv ? slAtt : slRel) * (am - slowEnv);
            const float ratio = fastEnv / (slowEnv + 1.0e-6f);
            const float duck = std::clamp (1.0f - 0.6f * (ratio - 1.2f), 0.4f, 1.0f);
            side *= wet * 0.85f * duck;

            // ---- Fuck Me: double-tracking. Two drifting voices, hard-ish L/R,
            //      lows kept out (mono stays tight), mostly in the sides so it
            //      thickens without clouding the centre.
            float dL = 0.0f, dR = 0.0f;
            const float fk = sFuck.next();
            if (fk > 1.0e-4f || sFuck.target > 0.0f)
            {
                const float A = dblLPA.lp (dblHPA.hp (readDelay (dblBaseA + dblStart[0] * dblDepth)));
                const float B = dblLPB.lp (dblHPB.hp (readDelay (dblBaseB + dblStart[1] * dblDepth)));
                const float dS = 0.5f * (A - B), dM = 0.5f * (A + B);
                const float g = fk * 0.9f * (0.55f + 0.45f * duck);   // attacks stay centred
                dL = g * (dS + 0.3f * dM);
                dR = g * (-dS + 0.3f * dM);
            }
            dblStart[0] += dblStep[0]; dblStart[1] += dblStep[1];

            outL[i] = (x + side + dL) * outG;
            outR[i] = (x - side + dR) * outG;
            wpos = (wpos + 1) & mask;
        }
    }

    // ------------------------------------------------------------------------
    inline float makeOctave (float in)
    {
        // isolate the fundamental
        const float det = det2F.lp (det1F.lp (in));
        const float ad = std::fabs (det);
        detEnv += (ad > detEnv ? dAtt : dRel) * (ad - detEnv);

        // flip-flop: arm below -thr, toggle at the next rising zero crossing.
        // Toggling exactly at zero keeps the product click-free.
        const float thr = 0.3f * detEnv;
        if (det < -thr) armed = true;
        ++sinceToggle;
        if (armed && prevDet < 0.0f && det >= 0.0f)
        {
            flip = -flip; armed = false;
            // pitch-tracking lowpass: two input periods = one sub period
            if (flip > 0.0f)
            {
                const float subHz = sr / (float) std::max (sinceToggle, 1);
                if (subHz > 25.0f && subHz < 600.0f)
                {
                    const float fc = std::clamp (subHz * 1.35f, 45.0f, 420.0f);
                    octLP.set (fc, 0.55f, sr); octLP2.set (fc, 0.55f, sr);
                }
                sinceToggle = 0;
            }
        }
        prevDet = det;

        float o = det * flip;                    // half-frequency waveform
        o = octLP2.lp (octLP.lp (octHP.hp (o))); // 24 dB/oct tracking LP -> near-pure sine sub
        o -= 0.5f * octMud.bpNorm (o);           // anti-wool dip around 230 Hz

        // bass-amp grind for note definition (bass-like, not mushy)
        const float gAmt = sGrowl.next();
        const float gr = growlBP.bpNorm ((float) shape::softF (o * 6.0f));
        o += gAmt * 0.6f * gr;
        o = octDC.process (o);

        // gentle 2:1 leveller — bass-steady sustain
        const float ao = std::fabs (o);
        octEnv += (ao > octEnv ? oAtt : oRel) * (ao - octEnv);
        const float tgtLevel = std::clamp (std::sqrt (0.12f / (octEnv + 1.0e-4f)), 0.5f, 3.0f);
        octLevel += 0.002f * (tgtLevel - octLevel);

        // silence below a floor so the divider never chatters on noise
        const float alive = detEnv > 0.0015f ? 1.0f : 0.0f;
        octMute += muteC * (alive - octMute);
        return o * octLevel * octMute;
    }

    // ------------------------------------------------------------------------
    float sr = 48000.0f;
    Params p;

    Smooth sInput, sOutput, sSatMix, sOct, sGrowl, sWet, sChar;
    Smooth sDrive[4], sLevel[4], sComp[4];
    Smooth sClipDrive[3], sClipCeil[3], sClipInvCeil[3], sClipTrim[3], sClipOn[3];

    float fCur[6] = { 80, 160, 800, 3200, 9000, 14 };

    SVF tightF, x1F, x2F, x3F, fizzF, roomF;
    SVF det1F, det2F, octHP, octLP, octLP2, octMud, growlBP;
    int sinceToggle = 0;
    SVF sideHP, sideLP;
    ADAA1 satAD[4], clipAD[3];
    DCBlock satDC, clipDC, octDC;

    // gate
    float gateThresh = 0, gateEnv = 0, gateGain = 0; bool gateOpen = false;
    float gAtt = 0, gRel = 0, ggAtt = 0, ggRel = 0;
    // octave
    float detEnv = 0, flip = 1, prevDet = 0, octEnv = 0, octLevel = 1, octMute = 0;
    bool armed = false;
    float dAtt = 0, dRel = 0, oAtt = 0, oRel = 0, muteC = 0;
    // widener
    std::vector<float> delay; int mask = 0, wpos = 0; float delaySamples = 600;
    float fastEnv = 0, slowEnv = 0, fAtt = 0, fRel = 0, slAtt = 0, slRel = 0;
    float lfoPhase = 0, lfoPrev = 0, lfoInc = 0;
    // doubler
    Smooth sFuck;
    SVF dblHPA, dblHPB, dblLPA, dblLPB;
    float dblPhase[4] = { 0, 0.25f, 0.5f, 0.75f }, dblPrev[2] = { 0, 0 };

    inline float readDelay (float d) const
    {
        float rp = (float) wpos - d; if (rp < 0) rp += (float) (mask + 1);
        const int i0 = (int) rp; const float fr = rp - (float) i0;
        const float a = delay[(size_t) (i0 & mask)], b = delay[(size_t) ((i0 + 1) & mask)];
        return a + fr * (b - a);
    }
};

} // namespace beef
