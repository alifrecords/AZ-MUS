// =============================================================================
//  AZ-4000 — master kanal uchun ko'p polosali dinamika va mastering limiter
//  · 4 polosa: Linkwitz-Riley 24 dB/okt crossover (X1, X2, X3), fazasi to'g'rilangan yig'indi (tekis javob)
//  · har polosada: GATE / EXP / COMP, threshold, ratio, knee, attack, release, range, gain, M / S
//  · limiter: THRESHOLD (kirish kuchi), CEILING, KNEE, RELEASE, 4 rejim (CLEAN, SMOOTH, DYNAMIC, LOUD)
//    lookahead (1.5 ms) + sirpanuvchi minimum + silliq rampa: ceiling hech qachon oshmaydi; true-peak (namunalar orasi) aniqlash
//  · IN / GR / OUT metrlar, har polosa uchun GR va daraja
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include <array>
#include <deque>

namespace az4000
{
using namespace juce;

struct Band
{
    float gain = 0, thr = -18, ratio = 2.5f, knee = 6, attack = 20, release = 200, gthr = -60, range = 12;
    bool gate = false, exp = false, comp = true, mute = false, solo = false;
};
struct Params
{
    bool on = false, multiband = true, truePeak = true;
    float x[3] { 120.0f, 1100.0f, 7000.0f };
    Band band[4];
    float threshold = -6.0f, ceiling = -0.3f, knee = 0.0f, release = 60.0f;
    int mode = 0;            // 0 CLEAN, 1 SMOOTH, 2 DYNAMIC, 3 LOUD
    String preset { "Default" };
};
inline const char* modeName (int m) { static const char* n[] = { "CLEAN", "SMOOTH", "DYNAMIC", "LOUD" }; return n[jlimit (0, 3, m)]; }

// ----------------------------------------------------------------------------- tayyor sozlamalar
inline Params preset (int i)
{
    Params p; p.on = true;
    auto B = [&p] (int b, float thr, float ratio, float att, float rel, float gain = 0, float knee = 6)
    { auto& x = p.band[b]; x.thr = thr; x.ratio = ratio; x.attack = att; x.release = rel; x.gain = gain; x.knee = knee; x.comp = true; };
    switch (i)
    {
        case 0: p.preset = "Default"; B (0, -18, 2.0f, 30, 250); B (1, -18, 2.0f, 20, 200); B (2, -18, 2.0f, 10, 150); B (3, -18, 2.0f, 5, 120); p.threshold = -4; break;
        case 1: p.preset = "Transparent Master"; B (0, -14, 1.6f, 35, 300); B (1, -16, 1.5f, 25, 250); B (2, -18, 1.5f, 15, 200); B (3, -20, 1.4f, 8, 150);
                p.threshold = -3; p.release = 80; p.mode = 1; break;
        case 2: p.preset = "Pop Loud"; B (0, -18, 2.5f, 25, 220, 0.5f); B (1, -20, 2.2f, 18, 180); B (2, -22, 2.4f, 10, 140, 0.5f); B (3, -24, 2.0f, 4, 110, 1.0f);
                p.threshold = -8; p.release = 50; p.mode = 1; break;
        case 3: p.preset = "Hip-Hop / Trap"; p.x[0] = 90; B (0, -16, 3.0f, 40, 300, 1.0f); B (1, -18, 2.4f, 20, 200); B (2, -20, 2.2f, 8, 140); B (3, -22, 1.8f, 3, 100, 0.5f);
                p.threshold = -9; p.release = 40; p.mode = 3; break;
        case 4: p.preset = "Sharq / O'zbek pop"; p.x[0] = 140; p.x[1] = 1400; B (0, -18, 2.4f, 30, 260, 0.5f); B (1, -20, 2.0f, 15, 180, 0.0f); B (2, -22, 2.6f, 6, 120, -0.5f);
                B (3, -24, 2.0f, 3, 100, 0.5f); p.threshold = -7; p.release = 55; p.mode = 1; break;
        case 5: p.preset = "EDM / Dance Loud"; p.x[0] = 110; B (0, -20, 3.5f, 30, 200, 0.5f); B (1, -22, 3.0f, 15, 150); B (2, -24, 2.8f, 6, 100, 0.5f); B (3, -26, 2.4f, 2, 80, 1.0f);
                p.threshold = -11; p.release = 30; p.mode = 3; break;
        case 6: p.preset = "Vokal yumshoq"; B (0, -16, 1.8f, 40, 300, -0.5f); B (1, -20, 2.2f, 15, 180); B (2, -24, 3.0f, 5, 90, 0.0f); B (3, -22, 2.0f, 3, 80, -0.5f);
                p.threshold = -4; p.release = 90; p.mode = 0; break;
        case 7: p.preset = "Akustik / Jonli"; B (0, -14, 1.5f, 40, 350); B (1, -16, 1.4f, 30, 300); B (2, -18, 1.4f, 20, 250); B (3, -20, 1.3f, 10, 200);
                p.threshold = -2; p.release = 120; p.mode = 2; break;
        case 8: p.preset = "Faqat limiter"; p.multiband = false; p.threshold = -6; p.release = 60; break;
        default: break;
    }
    return p;
}
constexpr int numPresets = 9;

// ----------------------------------------------------------------------------- filtrlar
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (bool high, double f, double sr)
    {
        const double w = MathConstants<double>::twoPi * jlimit (10.0, sr * 0.45, f) / sr, q = MathConstants<double>::sqrt2 * 0.5;
        const double cs = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
        if (high) { b0 = (float) ((1 + cs) / 2 / a0); b1 = (float) (-(1 + cs) / a0); b2 = b0; }
        else      { b0 = (float) ((1 - cs) / 2 / a0); b1 = (float) ((1 - cs) / a0); b2 = b0; }
        a1 = (float) (-2 * cs / a0); a2 = (float) ((1 - al) / a0);
    }
    float p (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};
// Linkwitz-Riley 4: ikki Butterworth ketma-ket
struct LR4
{
    Biquad lp[2], hp[2];
    void set (double f, double sr) { for (auto& b : lp) b.set (false, f, sr); for (auto& b : hp) b.set (true, f, sr); }
    void split (float x, float& lo, float& hi) { lo = lp[1].p (lp[0].p (x)); hi = hp[1].p (hp[0].p (x)); }
    float allpass (float x) { float a, b; split (x, a, b); return a + b; }   // LP + HP = allpass (fazani tenglash uchun)
    void reset() { for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset(); }
};

// ----------------------------------------------------------------------------- dinamika hisoblagichi
inline float compGr (float x, float thr, float ratio, float knee)
{   // dB kirish -> dB kamaytirish (<= 0)
    const float slope = 1.0f / jmax (1.0f, ratio) - 1.0f, d = x - thr;
    if (knee > 0.01f && std::abs (d) <= knee * 0.5f) return slope * (d + knee * 0.5f) * (d + knee * 0.5f) / (2 * knee);
    return d > 0 ? slope * d : 0.0f;
}

class Processor
{
public:
    // metrlar (UI o'qiydi)
    std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 }, limGr { 0 };   // chiziqli peak / GR dB (<= 0)
    std::atomic<float> bandGr[4] { {0}, {0}, {0}, {0} }, bandLvl[4] { {0}, {0}, {0}, {0} }, bandIn[4] { {0}, {0}, {0}, {0} };

    void prepare (double rate, int /*maxBlock*/)
    {
        sr = rate > 0 ? rate : 48000.0;
        la = jmax (1, (int) std::round (0.0015 * sr));
        for (auto& d : delay) d.assign ((size_t) la, 0.0f);
        winG.assign ((size_t) la + 1, 1.0f); winSum = (double) (la + 1);
        dq.clear(); dIdx = 0; wIdx = 0; sampleIdx = 0;
        for (auto& h : hist) h.fill (0.0f);
        hPos = 0;
        // 4x true-peak: Kaiser oynali sinc, faza 1/4, 2/4, 3/4 (har biri 2*tpHalf koeffitsient)
        for (int ph = 0; ph < 3; ++ph)
        {
            const double t = (ph + 1) / 4.0; double sum = 0;
            for (int j = 0; j < 2 * tpHalf; ++j)
            {
                const double d = t - (j - tpHalf + 1);                       // namuna (j - tpHalf + 1) ga nisbatan masofa
                const double sinc = std::abs (d) < 1e-12 ? 1.0 : std::sin (MathConstants<double>::pi * d) / (MathConstants<double>::pi * d);
                const double x = d / (tpHalf + 0.5), w = std::abs (x) >= 1 ? 0.0 : std::cosh (0.0) * (0.42 + 0.5 * std::cos (MathConstants<double>::pi * x) + 0.08 * std::cos (2 * MathConstants<double>::pi * x));
                tpK[ph][(size_t) j] = (float) (sinc * w); sum += sinc * w;
            }
            for (auto& k : tpK[ph]) k = (float) (k / sum);
        }
        g = 1; slow = 0;
        for (auto& b : env) b = 0;
        coefsFor = {};
        applyPending (true);
        for (auto& c : ch) { c.x1.reset(); c.x2.reset(); c.x3.reset(); c.ap1.reset(); c.ap3.reset(); }
    }
    int latency() const { return la + tpLag; }

    // xabar oqimi
    void setParams (const Params& np) { const SpinLock::ScopedLockType l (pLock); pending = np; dirty = true; }
    Params params() const { const SpinLock::ScopedLockType l (pLock); return pending; }
    bool isOn() const { return active.load(); }

    void process (AudioBuffer<float>& buf, int n)
    {
        applyPending (false);
        float* L = buf.getWritePointer (0); float* R = buf.getNumChannels() > 1 ? buf.getWritePointer (1) : L;
        float il = 0, ir = 0;
        for (int i = 0; i < n; ++i) { il = jmax (il, std::abs (L[i])); ir = jmax (ir, std::abs (R[i])); }
        inL = jmax (il, inL.load() * 0.92f); inR = jmax (ir, inR.load() * 0.92f);
        if (! p.on)
        {
            active = false;
            outL = inL.load(); outR = inR.load(); limGr = 0;
            for (int b = 0; b < 4; ++b) { bandGr[b] = 0; bandLvl[b] = bandLvl[b].load() * 0.9f; }
            return;
        }
        if (! active.load()) { for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f); g = 1; for (auto& e : env) e = 0; }
        active = true;
        const float drive = Decibels::decibelsToGain (-p.threshold);
        const float ceilDb = p.ceiling, ceilLin = Decibels::decibelsToGain (ceilDb);
        const float relMs = p.release * (p.mode == 2 ? 0.45f : p.mode == 3 ? 0.65f : 1.0f);
        const float relC = (float) std::exp (-1.0 / (jmax (1.0f, relMs) * 0.001 * sr));
        const float slowC = (float) std::exp (-1.0 / (0.8 * sr));
        bool anySolo = false; for (auto& b : p.band) anySolo |= b.solo;
        float bandPk[4] {}, bandInPk[4] {}, minGr[4] { 0, 0, 0, 0 };
        float ol = 0, orr = 0, minG = 1;
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { L[i], R[i] };
            // ---- ko'p polosali dinamika
            if (p.multiband)
            {
                float bs[2][4];
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = ch[c];
                    float lo, hi; s.x2.split (x[c], lo, hi);
                    lo = s.ap3.allpass (lo); hi = s.ap1.allpass (hi);      // faza tenglash: yig'indi tekis
                    s.x1.split (lo, bs[c][0], bs[c][1]); s.x3.split (hi, bs[c][2], bs[c][3]);
                }
                x[0] = x[1] = 0;
                for (int b = 0; b < 4; ++b)
                {
                    const auto& bp = p.band[b];
                    const float pk = jmax (std::abs (bs[0][b]), std::abs (bs[1][b]));
                    bandInPk[b] = jmax (bandInPk[b], pk);
                    const float lv = Decibels::gainToDecibels (pk + 1e-9f, -120.0f);
                    float tgt = 0;
                    if (bp.comp) tgt += compGr (lv, bp.thr, bp.ratio, bp.knee);
                    if (bp.gate && lv < bp.gthr) tgt -= bp.range;
                    else if (bp.exp && lv < bp.gthr) tgt += jmax (-bp.range, (lv - bp.gthr) * 1.0f);
                    auto& e = env[b];
                    const float co = tgt < e ? atkC[b] : relCb[b];
                    e = tgt + co * (e - tgt);
                    minGr[b] = jmin (minGr[b], e);
                    const bool audible = ! bp.mute && (! anySolo || bp.solo);
                    const float gn = audible ? Decibels::decibelsToGain (e + bp.gain) : 0.0f;
                    const float a = bs[0][b] * gn, bb = bs[1][b] * gn;
                    x[0] += a; x[1] += bb;
                    bandPk[b] = jmax (bandPk[b], std::abs (a), std::abs (bb));
                }
            }
            // ---- limiter
            for (int c = 0; c < 2; ++c)
            {
                float v = x[c] * drive;
                if (p.mode == 3)
                {   // LOUD: ceiling atrofida yumshoq to'yinish (tranzientlar silliqlanadi, zichlik oshadi)
                    const float t = ceilLin * 1.12f;
                    v = std::abs (v) < t * 0.7f ? v : std::copysign (t * 0.7f + (t * 0.3f) * std::tanh ((std::abs (v) - t * 0.7f) / (t * 0.3f)), v);
                }
                x[c] = v;
            }
            // detektor: namuna va uning ikki yonidagi namunalar orasidagi cho'qqilar (4x sinc interpolyatsiya, ITU-R BS.1770 kabi)
            hPos = (hPos + 1) & (hN - 1);
            for (int c = 0; c < 2; ++c) hist[c][(size_t) hPos] = x[c];
            auto H = [this] (int c, int back) { return hist[c][(size_t) ((hPos - back) & (hN - 1))]; };   // back = 0 — eng yangi
            float pkd = 0;
            for (int c = 0; c < 2; ++c)
            {
                pkd = jmax (pkd, std::abs (H (c, tpLag)));
                if (p.truePeak)
                    for (int seg = 0; seg < 2; ++seg)          // (m-1, m) va (m, m+1) oraliqlari
                    {
                        const int base = tpLag + 1 - seg;      // oraliq boshi namunasi (back)
                        for (int ph = 0; ph < 3; ++ph)
                        {
                            float y = 0;
                            for (int j = 0; j < 2 * tpHalf; ++j) y += tpK[ph][(size_t) j] * H (c, base - (j - tpHalf + 1));
                            pkd = jmax (pkd, std::abs (y));
                        }
                    }
            }
            float greq = 1.0f;
            if (pkd > 1e-9f)
            {
                const float lv = Decibels::gainToDecibels (pkd), k = p.knee;
                float gr = 0;
                if (k > 0.01f)
                {
                    const float T = ceilDb - k * 0.5f, d = lv - T;
                    gr = d <= -k * 0.5f ? 0.0f : d < k * 0.5f ? -(d + k * 0.5f) * (d + k * 0.5f) / (2 * k) : -d;
                }
                else gr = jmin (0.0f, ceilDb - lv);
                greq = Decibels::decibelsToGain (gr);
            }
            // sirpanuvchi minimum (lookahead oynasi) + boxcar o'rtacha: cho'qqiga yetguncha silliq tushadi
            const int64 idx = sampleIdx++;
            while (! dq.empty() && dq.back().second >= greq) dq.pop_back();
            dq.emplace_back (idx, greq);
            while (dq.front().first <= idx - (la + 1)) dq.pop_front();
            const float wmin = dq.front().second;
            winSum += wmin - winG[(size_t) wIdx]; winG[(size_t) wIdx] = wmin; wIdx = (wIdx + 1) % (la + 1);
            const float gAtt = (float) jlimit (0.0, 1.0, winSum / (la + 1));
            // release: SMOOTH — uzoq siqilishda sekinroq (pompalamaydi)
            float rc = relC;
            if (p.mode == 1) { slow = (1 - g) + slowC * (slow - (1 - g)); rc = (float) std::pow (relC, 1.0 / (1.0 + 6.0 * jlimit (0.0f, 1.0f, slow * 4))); }
            g = gAtt < g ? gAtt : gAtt + rc * (g - gAtt);
            minG = jmin (minG, g);
            // kechikish: detektor 1 namuna ortda, lookahead la namuna
            for (int c = 0; c < 2; ++c)
            {
                auto& d = delay[c];
                const float out = d[(size_t) dIdx];
                d[(size_t) dIdx] = H (c, tpLag);        // detektor namunasi bilan bir vaqtdagi signal
                float y = out * g;
                y = jlimit (-ceilLin, ceilLin, y);       // xavfsizlik: ceiling hech qachon oshmaydi
                (c == 0 ? L : R)[i] = y;
                (c == 0 ? ol : orr) = jmax (c == 0 ? ol : orr, std::abs (y));
            }
            dIdx = (dIdx + 1) % la;
        }
        outL = jmax (ol, outL.load() * 0.92f); outR = jmax (orr, outR.load() * 0.92f);
        limGr = jmin (Decibels::gainToDecibels (minG), limGr.load() * 0.9f);
        for (int b = 0; b < 4; ++b)
        {
            bandGr[b] = jmin (minGr[b], bandGr[b].load() * 0.85f);
            bandLvl[b] = jmax (bandPk[b], bandLvl[b].load() * 0.9f);
            bandIn[b] = jmax (bandInPk[b], bandIn[b].load() * 0.9f);
        }
    }

private:
    void applyPending (bool force)
    {
        if (! dirty.load() && ! force) return;
        {
            const SpinLock::ScopedTryLockType l (pLock);
            if (! l.isLocked()) return;
            p = pending; dirty = false;
        }
        // crossoverlar o'zgarganda koeffitsientlar (holat saqlanadi)
        const std::array<float, 3> xs { jlimit (30.0f, 500.0f, p.x[0]), jlimit (200.0f, 6000.0f, p.x[1]), jlimit (1500.0f, 18000.0f, p.x[2]) };
        float a = xs[0], b = jmax (xs[1], a * 1.5f), c = jmax (xs[2], b * 1.5f);
        if (coefsFor != std::array<float, 3> { a, b, c })
        {
            coefsFor = { a, b, c };
            for (auto& s : ch) { s.x1.set (a, sr); s.x2.set (b, sr); s.x3.set (c, sr); s.ap1.set (a, sr); s.ap3.set (c, sr); }
        }
        for (int i = 0; i < 4; ++i)
        {
            atkC[i] = (float) std::exp (-1.0 / (jmax (0.1f, p.band[i].attack) * 0.001 * sr));
            relCb[i] = (float) std::exp (-1.0 / (jmax (5.0f, p.band[i].release) * 0.001 * sr));
        }
    }
    struct Chan { LR4 x1, x2, x3, ap1, ap3; };
    Chan ch[2];
    Params p, pending;
    mutable SpinLock pLock;
    std::atomic<bool> dirty { true }, active { false };
    std::array<float, 3> coefsFor {};
    double sr = 48000;
    int la = 72, dIdx = 0, wIdx = 0;
    int64 sampleIdx = 0;
    std::vector<float> delay[2], winG;
    double winSum = 0;
    std::deque<std::pair<int64, float>> dq;
    static constexpr int tpHalf = 8, tpLag = tpHalf + 1, hN = 32;
    std::array<float, hN> hist[2] {};
    int hPos = 0;
    std::array<float, 2 * tpHalf> tpK[3] {};
    float g = 1, slow = 0, env[4] {}, atkC[4] {}, relCb[4] {};
};

inline ValueTree toTree (const Params& p)
{
    ValueTree v ("AZ4000");
    v.setProperty ("on", p.on, nullptr); v.setProperty ("mb", p.multiband, nullptr); v.setProperty ("tp", p.truePeak, nullptr);
    for (int i = 0; i < 3; ++i) v.setProperty ("x" + String (i + 1), p.x[i], nullptr);
    v.setProperty ("thr", p.threshold, nullptr); v.setProperty ("ceil", p.ceiling, nullptr); v.setProperty ("knee", p.knee, nullptr);
    v.setProperty ("rel", p.release, nullptr); v.setProperty ("mode", p.mode, nullptr); v.setProperty ("preset", p.preset, nullptr);
    for (int b = 0; b < 4; ++b)
    {
        const auto& x = p.band[b]; ValueTree c ("BAND");
        c.setProperty ("gain", x.gain, nullptr); c.setProperty ("thr", x.thr, nullptr); c.setProperty ("ratio", x.ratio, nullptr); c.setProperty ("knee", x.knee, nullptr);
        c.setProperty ("atk", x.attack, nullptr); c.setProperty ("rel", x.release, nullptr); c.setProperty ("gthr", x.gthr, nullptr); c.setProperty ("range", x.range, nullptr);
        c.setProperty ("gate", x.gate, nullptr); c.setProperty ("exp", x.exp, nullptr); c.setProperty ("comp", x.comp, nullptr);
        c.setProperty ("mute", x.mute, nullptr); c.setProperty ("solo", x.solo, nullptr);
        v.appendChild (c, nullptr);
    }
    return v;
}
inline Params fromTree (const ValueTree& v)
{
    Params p;
    if (! v.isValid()) return p;
    auto f = [&v] (const char* k, float d) { return (float) (double) v.getProperty (k, d); };
    p.on = (bool) v.getProperty ("on", false); p.multiband = (bool) v.getProperty ("mb", true); p.truePeak = (bool) v.getProperty ("tp", true);
    for (int i = 0; i < 3; ++i) p.x[i] = f (("x" + String (i + 1)).toRawUTF8(), p.x[i]);
    p.threshold = f ("thr", p.threshold); p.ceiling = f ("ceil", p.ceiling); p.knee = f ("knee", p.knee); p.release = f ("rel", p.release);
    p.mode = (int) v.getProperty ("mode", 0); p.preset = v.getProperty ("preset", p.preset).toString();
    for (int b = 0; b < 4 && b < v.getNumChildren(); ++b)
    {
        auto c = v.getChild (b); auto& x = p.band[b];
        auto g = [&c] (const char* k, float d) { return (float) (double) c.getProperty (k, d); };
        x.gain = g ("gain", x.gain); x.thr = g ("thr", x.thr); x.ratio = g ("ratio", x.ratio); x.knee = g ("knee", x.knee);
        x.attack = g ("atk", x.attack); x.release = g ("rel", x.release); x.gthr = g ("gthr", x.gthr); x.range = g ("range", x.range);
        x.gate = (bool) c["gate"]; x.exp = (bool) c["exp"]; x.comp = (bool) c.getProperty ("comp", true); x.mute = (bool) c["mute"]; x.solo = (bool) c["solo"];
    }
    return p;
}
} // namespace az4000
