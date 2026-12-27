// =============================================================================
//  AZ SYNTH — trek effektlari: Saturation · Doubler · Chorus · Phaser · Delay · Reverb
//  Har trekka alohida zanjir; sozlamalar trek bilan saqlanadi (sample almashsa ham qoladi).
//  Faqat juce_audio_basics ishlatiladi (AZ MUS DAW'da ham yig'iladi).
// =============================================================================
#pragma once

namespace az::synth
{
struct FxSat { bool on = false; float drive = 0.3f, mix = 1.0f; };
struct FxDbl { bool on = false; float width = 0.7f, mix = 0.5f; };
struct FxCho { bool on = false; float rate = 0.8f, depth = 0.4f, mix = 0.4f; };
struct FxPha { bool on = false; float rate = 0.3f, depth = 0.7f, fb = 0.5f, mix = 0.5f; };
struct FxDly { bool on = false; int sync = 3; float fb = 0.35f, mix = 0.22f, tone = 0.6f; bool ping = true; };
struct FxRev { bool on = false; float size = 0.7f, damp = 0.4f, pre = 20.0f, width = 1.0f, mix = 0.25f, low = 150.0f, high = 9000.0f; };
struct FxParams
{
    FxSat sat; FxDbl dbl; FxCho cho; FxPha pha; FxDly dly; FxRev rev; float out = 0.0f;
    bool any() const { return sat.on || dbl.on || cho.on || pha.on || dly.on || rev.on; }
};

inline const char* dlySyncNames[] = { "1/2", "1/4", "1/4 T", "1/8 D", "1/8", "1/8 T", "1/16", "1/16 D" };
inline const float dlySyncBeats[] = { 2.0f, 1.0f, 2.0f / 3.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 0.375f };
constexpr int numDlySync = 8;

// ---------------------------------------------------------------- tayyor sozlamalar (Space uslubidagi bo'limlar)
struct FxPreset { const char* cat; const char* name; FxParams p; };
inline FxParams fxRev (float size, float damp, float pre, float mix, float low = 150, float high = 9000, float width = 1)
{ FxParams p; p.rev = { true, size, damp, pre, width, mix, low, high }; return p; }
inline FxParams withDly (FxParams p, int sync, float fb, float mix, float tone = 0.6f, bool ping = true) { p.dly = { true, sync, fb, mix, tone, ping }; return p; }
inline FxParams withCho (FxParams p, float rate, float depth, float mix) { p.cho = { true, rate, depth, mix }; return p; }
inline FxParams withDbl (FxParams p, float width, float mix) { p.dbl = { true, width, mix }; return p; }
inline FxParams withPha (FxParams p, float rate, float depth, float fb, float mix) { p.pha = { true, rate, depth, fb, mix }; return p; }
inline FxParams withSat (FxParams p, float drive, float mix) { p.sat = { true, drive, mix }; return p; }
inline FxParams noRev() { return {}; }

inline const std::vector<FxPreset>& fxPresets()
{
    static const std::vector<FxPreset> v = {
        { "01 \xe2\x80\x94 Halls",            "Concert Hall",        fxRev (0.86f, 0.35f, 28, 0.30f) },
        { "01 \xe2\x80\x94 Halls",            "Large Hall",          fxRev (0.93f, 0.30f, 40, 0.32f) },
        { "01 \xe2\x80\x94 Halls",            "Vocal Hall",          fxRev (0.80f, 0.50f, 45, 0.24f, 220, 8000) },
        { "01 \xe2\x80\x94 Halls",            "Dark Hall",           fxRev (0.90f, 0.75f, 30, 0.30f, 120, 4500) },
        { "02 \xe2\x80\x94 Churches",         "Cathedral",           fxRev (0.98f, 0.30f, 60, 0.36f, 120, 7000) },
        { "02 \xe2\x80\x94 Churches",         "Stone Church",        fxRev (0.94f, 0.20f, 35, 0.32f) },
        { "03 \xe2\x80\x94 Rooms",            "Studio Room",         fxRev (0.42f, 0.45f, 6, 0.18f) },
        { "03 \xe2\x80\x94 Rooms",            "Live Room",           fxRev (0.55f, 0.30f, 10, 0.22f) },
        { "03 \xe2\x80\x94 Rooms",            "Drum Room",           fxRev (0.35f, 0.25f, 3, 0.20f, 200, 10000) },
        { "04 \xe2\x80\x94 Chambers",         "Echo Chamber",        fxRev (0.70f, 0.40f, 18, 0.26f) },
        { "04 \xe2\x80\x94 Chambers",         "Vocal Chamber",       fxRev (0.62f, 0.55f, 22, 0.22f, 250, 8500) },
        { "05 \xe2\x80\x94 Plates",           "Bright Plate",        fxRev (0.72f, 0.10f, 12, 0.26f, 300, 12000) },
        { "05 \xe2\x80\x94 Plates",           "Vintage Plate",       fxRev (0.68f, 0.40f, 15, 0.26f, 250, 7000) },
        { "05 \xe2\x80\x94 Plates",           "Vocal Plate",         fxRev (0.66f, 0.25f, 35, 0.22f, 300, 10000) },
        { "06 \xe2\x80\x94 Springs",          "Spring Tank",         withCho (fxRev (0.55f, 0.15f, 8, 0.26f, 400, 6000, 0.6f), 4.0f, 0.15f, 0.25f) },
        { "06 \xe2\x80\x94 Springs",          "Surf Spring",         withCho (fxRev (0.62f, 0.10f, 5, 0.32f, 500, 5500, 0.5f), 5.5f, 0.2f, 0.3f) },
        { "07 \xe2\x80\x94 Digital Reverbs",  "80s Digital",         withCho (fxRev (0.88f, 0.20f, 25, 0.30f, 200, 11000), 0.6f, 0.35f, 0.3f) },
        { "07 \xe2\x80\x94 Digital Reverbs",  "Ambient Wash",        withDly (withCho (fxRev (0.99f, 0.45f, 50, 0.45f, 180, 8000), 0.3f, 0.6f, 0.4f), 3, 0.5f, 0.2f, 0.4f) },
        { "08 \xe2\x80\x94 Post Production",  "Corridor",            fxRev (0.50f, 0.35f, 14, 0.24f, 200, 7000, 0.4f) },
        { "08 \xe2\x80\x94 Post Production",  "Bathroom",            fxRev (0.30f, 0.05f, 2, 0.26f, 300, 12000, 0.5f) },
        { "09 \xe2\x80\x94 Tiny Spaces",      "Vocal Booth",         fxRev (0.15f, 0.60f, 1, 0.14f, 250, 9000, 0.4f) },
        { "09 \xe2\x80\x94 Tiny Spaces",      "Closet",              fxRev (0.10f, 0.70f, 0, 0.16f, 300, 6000, 0.3f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Pop Vocal Space",  withDbl (withDly (fxRev (0.66f, 0.30f, 35, 0.20f, 300, 10000), 3, 0.30f, 0.16f), 0.6f, 0.3f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Trap Lead",        withCho (withDly (fxRev (0.60f, 0.40f, 20, 0.16f), 1, 0.40f, 0.24f, 0.55f, true), 0.9f, 0.3f, 0.25f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Wide Pluck",       withCho (withDbl (fxRev (0.50f, 0.30f, 12, 0.18f), 0.9f, 0.5f), 1.2f, 0.3f, 0.3f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Synthwave Pad",    withCho (withDly (fxRev (0.92f, 0.35f, 30, 0.34f), 3, 0.35f, 0.18f, 0.5f), 0.5f, 0.6f, 0.45f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Lo-fi Tape",       withCho (withSat (fxRev (0.40f, 0.70f, 8, 0.18f, 200, 5000), 0.45f, 0.8f), 0.4f, 0.5f, 0.35f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Dub Delay",        withDly (fxRev (0.55f, 0.50f, 10, 0.14f), 3, 0.62f, 0.32f, 0.35f, true) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Phaser Sweep",     withPha (fxRev (0.50f, 0.40f, 10, 0.14f), 0.25f, 0.85f, 0.6f, 0.55f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Afro Bell Echo",   withDly (fxRev (0.45f, 0.30f, 8, 0.14f), 5, 0.35f, 0.22f, 0.7f, true) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Hyperpop Shine",   withCho (withSat (withDly (fxRev (0.75f, 0.10f, 15, 0.24f, 400, 14000), 6, 0.30f, 0.18f, 0.8f), 0.35f, 0.6f), 2.0f, 0.4f, 0.35f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "808 Warm",         withSat (noRev(), 0.40f, 1.0f) },
        { "10 \xe2\x80\x94 Effects (zamonaviy)", "Doubler (keng)",   withDbl (noRev(), 1.0f, 0.6f) },
    };
    return v;
}

// ---------------------------------------------------------------- DSP (audio oqimi)
class TrackFx
{
public:
    void prepare (double sr, int maxBlock)
    {
        rate = sr;
        mod.assign (2, std::vector<float> ((size_t) modLen, 0.0f));
        dlyLen = juce::nextPowerOfTwo ((int) (sr * 2.1)); dly.assign (2, std::vector<float> ((size_t) dlyLen, 0.0f));
        preLen = juce::nextPowerOfTwo ((int) (sr * 0.25) + 4); pre.assign (2, std::vector<float> ((size_t) preLen, 0.0f));
        wl.assign ((size_t) maxBlock, 0.0f); wr.assign ((size_t) maxBlock, 0.0f);
        reverb.setSampleRate (sr); reverb.reset();
        reset();
    }
    void reset()
    {
        for (auto& b : mod) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : dly) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : pre) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& c : ap) for (auto& s : c) s = 0;
        mw = dw = pw = 0; lfo1 = lfo2 = lfoP = 0; phFb[0] = phFb[1] = 0; dTone[0] = dTone[1] = 0;
        rLo[0] = rLo[1] = rHi[0] = rHi[1] = 0; reverb.reset();
    }
    void process (float* L, float* R, int n, const FxParams& p, double bpm)
    {
        if (n > (int) wl.size() || mod.empty()) return;
        const float sr = (float) rate;
        // ---- saturation (iliq lenta)
        if (p.sat.on)
        {
            const float d = 1.0f + p.sat.drive * 9.0f, norm = 1.0f / std::tanh (d);
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * (1 - p.sat.mix) + std::tanh (L[i] * d) * norm * 0.7f * p.sat.mix;
                R[i] = R[i] * (1 - p.sat.mix) + std::tanh (R[i] * d) * norm * 0.7f * p.sat.mix;
            }
        }
        // ---- doubler va chorus (modulyatsiyalangan qisqa kechikish)
        if (p.dbl.on || p.cho.on)
        {
            const float choInc = juce::MathConstants<float>::twoPi * juce::jmax (0.05f, p.cho.rate) / sr;
            const float dblInc = juce::MathConstants<float>::twoPi * 0.17f / sr;
            for (int i = 0; i < n; ++i)
            {
                mod[0][(size_t) mw] = L[i]; mod[1][(size_t) mw] = R[i];
                float ol = L[i], orr = R[i];
                if (p.dbl.on)
                {   // har kanal boshqa kechikishda va kanal almashtirilib — "ikki marta yozilgan" kenglik
                    const float dl = 0.0115f * sr + 0.0009f * sr * std::sin (lfo2), dr = 0.0175f * sr + 0.0011f * sr * std::sin (lfo2 * 1.37f + 1.0f);
                    const float a = readMod (1, dl), b = readMod (0, dr);
                    ol += a * p.dbl.mix * p.dbl.width; orr += b * p.dbl.mix * p.dbl.width;
                    ol += b * p.dbl.mix * (1 - p.dbl.width) * 0.5f; orr += a * p.dbl.mix * (1 - p.dbl.width) * 0.5f;
                }
                if (p.cho.on)
                {
                    const float base = 0.007f * sr, dep = 0.0055f * sr * p.cho.depth;
                    const float a = readMod (0, base + dep * (0.5f + 0.5f * std::sin (lfo1)));
                    const float b = readMod (1, base + dep * (0.5f + 0.5f * std::sin (lfo1 + 1.5708f)));
                    ol = ol * (1 - p.cho.mix * 0.4f) + a * p.cho.mix; orr = orr * (1 - p.cho.mix * 0.4f) + b * p.cho.mix;
                }
                L[i] = ol; R[i] = orr;
                mw = (mw + 1) & (modLen - 1);
                lfo1 += choInc; if (lfo1 > juce::MathConstants<float>::twoPi) lfo1 -= juce::MathConstants<float>::twoPi;
                lfo2 += dblInc; if (lfo2 > 100.0f) lfo2 -= 100.0f;
            }
        }
        // ---- phaser (6 allpass)
        if (p.pha.on)
        {
            const float inc = juce::MathConstants<float>::twoPi * juce::jmax (0.02f, p.pha.rate) / sr;
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f + 0.5f * std::sin (lfoP);
                const float f = 200.0f * std::pow (16.0f * (0.2f + 0.8f * p.pha.depth), m);
                const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (f, sr * 0.45f) / sr), a = (1 - t) / (1 + t);
                float* x[2] = { &L[i], &R[i] };
                for (int c = 0; c < 2; ++c)
                {
                    float y = *x[c] + phFb[c] * p.pha.fb * 0.7f;
                    for (int k = 0; k < 6; ++k) { const float o = -a * y + ap[c][k]; ap[c][k] = y + a * o; y = o; }
                    phFb[c] = y;
                    *x[c] = *x[c] * (1 - p.pha.mix * 0.5f) + y * p.pha.mix;
                }
                lfoP += inc; if (lfoP > juce::MathConstants<float>::twoPi) lfoP -= juce::MathConstants<float>::twoPi;
            }
        }
        // ---- delay (temp bilan, ping-pong, ohang)
        if (p.dly.on)
        {
            const double beats = dlySyncBeats[juce::jlimit (0, numDlySync - 1, p.dly.sync)];
            const float d = (float) juce::jlimit (16.0, (double) dlyLen - 4, beats * 60.0 / juce::jmax (40.0, bpm) * rate);
            const float tc = std::exp (-juce::MathConstants<float>::twoPi * (800.0f + p.dly.tone * 11000.0f) / sr);
            for (int i = 0; i < n; ++i)
            {
                const float a = readDly (0, d), b = readDly (1, d);
                dTone[0] = a + tc * (dTone[0] - a); dTone[1] = b + tc * (dTone[1] - b);
                const float fbk = juce::jlimit (0.0f, 0.92f, p.dly.fb);
                float inL = L[i], inR = R[i];
                if (p.dly.ping) { const float mono = (inL + inR) * 0.5f; dly[0][(size_t) dw] = mono + dTone[1] * fbk; dly[1][(size_t) dw] = dTone[0] * fbk; }
                else { dly[0][(size_t) dw] = inL + dTone[0] * fbk; dly[1][(size_t) dw] = inR + dTone[1] * fbk; }
                L[i] += dTone[0] * p.dly.mix; R[i] += dTone[1] * p.dly.mix;
                dw = (dw + 1) & (dlyLen - 1);
            }
        }
        // ---- reverb (predelay → xona → past/yuqori kesish)
        if (p.rev.on)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = juce::jlimit (0.0f, 1.0f, p.rev.size); rp.damping = juce::jlimit (0.0f, 1.0f, p.rev.damp);
            rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = juce::jlimit (0.0f, 1.0f, p.rev.width); rp.freezeMode = 0;
            if (std::memcmp (&rp, &lastRp, sizeof (rp)) != 0) { reverb.setParameters (rp); lastRp = rp; }
            const int pd = juce::jlimit (0, preLen - 2, (int) (p.rev.pre * 0.001f * sr));
            for (int i = 0; i < n; ++i)
            {
                pre[0][(size_t) pw] = L[i]; pre[1][(size_t) pw] = R[i];
                const int rp2 = (pw - pd) & (preLen - 1);
                wl[(size_t) i] = pre[0][(size_t) rp2]; wr[(size_t) i] = pre[1][(size_t) rp2];
                pw = (pw + 1) & (preLen - 1);
            }
            reverb.processStereo (wl.data(), wr.data(), n);
            const float lo = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (20.0f, 2000.0f, p.rev.low) / sr);
            const float hi = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (1000.0f, 20000.0f, p.rev.high) / sr);
            for (int i = 0; i < n; ++i)
            {
                float a = wl[(size_t) i], b = wr[(size_t) i];
                rHi[0] = a + hi * (rHi[0] - a); rHi[1] = b + hi * (rHi[1] - b); a = rHi[0]; b = rHi[1];
                rLo[0] = a + lo * (rLo[0] - a); rLo[1] = b + lo * (rLo[1] - b); a -= rLo[0]; b -= rLo[1];
                L[i] += a * p.rev.mix * 0.6f; R[i] += b * p.rev.mix * 0.6f;
            }
        }
        if (std::abs (p.out) > 0.01f) { const float g = juce::Decibels::decibelsToGain (p.out); for (int i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; } }
        for (int i = 0; i < n; ++i) if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) { reset(); juce::FloatVectorOperations::clear (L, n); juce::FloatVectorOperations::clear (R, n); break; }
    }
private:
    static constexpr int modLen = 4096;
    double rate = 48000;
    std::vector<std::vector<float>> mod, dly, pre;
    std::vector<float> wl, wr;
    int mw = 0, dw = 0, pw = 0, dlyLen = 1 << 18, preLen = 1 << 14;
    float lfo1 = 0, lfo2 = 0, lfoP = 0, ap[2][6] {}, phFb[2] {}, dTone[2] {}, rLo[2] {}, rHi[2] {};
    juce::Reverb reverb; juce::Reverb::Parameters lastRp { -1, -1, -1, -1, -1, -1 };
    float readMod (int c, float d) const
    {
        float rp = (float) mw - d; while (rp < 0) rp += (float) modLen;
        const int i0 = (int) rp; const float f = rp - (float) i0;
        const auto& b = mod[(size_t) c];
        return b[(size_t) (i0 & (modLen - 1))] * (1 - f) + b[(size_t) ((i0 + 1) & (modLen - 1))] * f;
    }
    float readDly (int c, float d) const
    {
        float rp = (float) dw - d; while (rp < 0) rp += (float) dlyLen;
        const int i0 = (int) rp; const float f = rp - (float) i0;
        const auto& b = dly[(size_t) c];
        return b[(size_t) (i0 & (dlyLen - 1))] * (1 - f) + b[(size_t) ((i0 + 1) & (dlyLen - 1))] * f;
    }
};

// ---------------------------------------------------------------- ValueTree <-> FxParams
inline void fxToTree (const FxParams& p, juce::ValueTree v)
{
    auto s = [&] (const char* k, const juce::var& x) { v.setProperty (k, x, nullptr); };
    s ("satOn", p.sat.on); s ("satDrive", p.sat.drive); s ("satMix", p.sat.mix);
    s ("dblOn", p.dbl.on); s ("dblWidth", p.dbl.width); s ("dblMix", p.dbl.mix);
    s ("choOn", p.cho.on); s ("choRate", p.cho.rate); s ("choDepth", p.cho.depth); s ("choMix", p.cho.mix);
    s ("phaOn", p.pha.on); s ("phaRate", p.pha.rate); s ("phaDepth", p.pha.depth); s ("phaFb", p.pha.fb); s ("phaMix", p.pha.mix);
    s ("dlyOn", p.dly.on); s ("dlySync", p.dly.sync); s ("dlyFb", p.dly.fb); s ("dlyMix", p.dly.mix); s ("dlyTone", p.dly.tone); s ("dlyPing", p.dly.ping);
    s ("revOn", p.rev.on); s ("revSize", p.rev.size); s ("revDamp", p.rev.damp); s ("revPre", p.rev.pre); s ("revWidth", p.rev.width);
    s ("revMix", p.rev.mix); s ("revLow", p.rev.low); s ("revHigh", p.rev.high); s ("out", p.out);
}
inline FxParams fxFromTree (const juce::ValueTree& v)
{
    FxParams p, d;
    if (! v.isValid()) return p;
    auto b = [&] (const char* k, bool def) { return (bool) v.getProperty (k, def); };
    auto f = [&] (const char* k, float def) { return (float) (double) v.getProperty (k, def); };
    p.sat = { b ("satOn", false), f ("satDrive", d.sat.drive), f ("satMix", d.sat.mix) };
    p.dbl = { b ("dblOn", false), f ("dblWidth", d.dbl.width), f ("dblMix", d.dbl.mix) };
    p.cho = { b ("choOn", false), f ("choRate", d.cho.rate), f ("choDepth", d.cho.depth), f ("choMix", d.cho.mix) };
    p.pha = { b ("phaOn", false), f ("phaRate", d.pha.rate), f ("phaDepth", d.pha.depth), f ("phaFb", d.pha.fb), f ("phaMix", d.pha.mix) };
    p.dly = { b ("dlyOn", false), juce::jlimit (0, numDlySync - 1, (int) v.getProperty ("dlySync", d.dly.sync)), f ("dlyFb", d.dly.fb), f ("dlyMix", d.dly.mix), f ("dlyTone", d.dly.tone), b ("dlyPing", true) };
    p.rev = { b ("revOn", false), f ("revSize", d.rev.size), f ("revDamp", d.rev.damp), f ("revPre", d.rev.pre), f ("revWidth", d.rev.width), f ("revMix", d.rev.mix), f ("revLow", d.rev.low), f ("revHigh", d.rev.high) };
    p.out = f ("out", 0.0f);
    return p;
}
} // namespace az::synth
