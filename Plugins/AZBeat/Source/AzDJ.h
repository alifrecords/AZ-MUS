// =============================================================================
//  AZ DJ — AZ BEAT ichidagi DJ bo'limi (dvigatel)
//  · 2 deka: trek yuklash (MP3 / WAV / FLAC / OGG / AIFF), avtomatik BPM va beat grid, waveform (3 polosa)
//  · CUE, PLAY, SYNC, MASTER, TEMPO (±6/10/16/50%), KEY LOCK, SLIP, REVERSE, jog (vinyl scratch / pitch bend)
//  · LOOP: Auto beat loop, ½X, 2X, IN, OUT, RELOOP/EXIT · BEAT JUMP · QUANTIZE
//  · Pad rejimlari: HOT CUE, PAD FX, BEAT JUMP, SLICER, SAMPLER (AZ BEAT kit padlari), ROLL + SEQUENCER
//  · Mikser: A · BEAT · B kanallari — TRIM, HI/MID/LOW (kill), COLOR FX, fader, crossfader
//  · BEAT FX: Delay, Echo, Ping Pong, Spiral, Reverb, Trans, Filter, Flanger, Phaser, Pitch, Roll, Crush
//  Audio oqimida qulf yo'q: buyruqlar FIFO orqali, holat atomik qiymatlarda.
// =============================================================================
#pragma once

namespace azdj
{
using namespace juce;

constexpr int numDecks = 2, numPadsDJ = 8, numHot = 8;
enum Ch { chA = 0, chBeat = 1, chB = 2, numCh = 3 };
enum PadMode { pmHotCue = 0, pmPadFx, pmBeatJump, pmSlicer, pmSampler, pmRoll, numPadModes };
inline const char* padModeName (int m)
{
    static const char* n[] = { "HOT CUE", "PAD FX", "BEAT JUMP", "SLICER", "SAMPLER", "ROLL" };
    return n[jlimit (0, numPadModes - 1, m)];
}
enum ColorFx { cfFilter = 0, cfSpace, cfDubEcho, cfCrush, cfNoise, numColorFx };
inline const char* colorFxName (int t) { static const char* n[] = { "FILTER", "SPACE", "DUB ECHO", "CRUSH", "NOISE" }; return n[jlimit (0, numColorFx - 1, t)]; }
enum BeatFx { bfDelay = 0, bfEcho, bfPingPong, bfSpiral, bfReverb, bfTrans, bfFilter, bfFlanger, bfPhaser, bfPitch, bfRoll, bfCrush, numBeatFx };
inline const char* beatFxName (int t)
{
    static const char* n[] = { "DELAY", "ECHO", "PING PONG", "SPIRAL", "REVERB", "TRANS", "FILTER", "FLANGER", "PHASER", "PITCH", "ROLL", "CRUSH" };
    return n[jlimit (0, numBeatFx - 1, t)];
}
inline const double fxBeats[] = { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 3.0 / 4, 1, 2, 4, 8, 16 };
constexpr int numFxBeats = 10;
inline String beatLabel (double b)
{
    if (b >= 1) return String ((int) b);
    if (std::abs (b - 0.75) < 1e-6) return "3/4";
    return "1/" + String (roundToInt (1.0 / b));
}
inline const double rollBeats[] = { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1, 2, 4, 8 };
inline const int jumpBeats[] = { -1, -2, -4, -8, 1, 2, 4, 8 };
inline const double tempoRanges[] = { 0.06, 0.10, 0.16, 0.50 };
inline const char* padFxName (int i) { static const char* n[] = { "ROLL 1/4", "ROLL 1/8", "ROLL 1/16", "TRANS 1/8", "ECHO 1/2", "HPF SWEEP", "BRAKE", "REVERSE" }; return n[jlimit (0, 7, i)]; }
inline const Colour hotColours[] = { Colour (0xffff3347), Colour (0xffff9a4a), Colour (0xffffc04a), Colour (0xff3ddc97),
                                     Colour (0xff4ad6ff), Colour (0xff5a62e8), Colour (0xffb98aff), Colour (0xffff5ab4) };

// ----------------------------------------------------------------------------- yordamchilar
inline void atomicAdd (std::atomic<double>& a, double d) { double o = a.load(); while (! a.compare_exchange_weak (o, o + d)) {} }

inline float dbToGain (float db) { return db <= -25.5f ? 0.0f : std::pow (10.0f, db / 20.0f); }

struct OnePole   // oddiy LP/HP
{
    float a = 0, z = 0;
    void setLP (float fc, double sr) { a = (float) std::exp (-MathConstants<double>::twoPi * fc / sr); }
    float lp (float x) { z = x + a * (z - x); return z; }
    float hp (float x) { return x - lp (x); }
};

struct SVF   // Cytomic SVF (filtr, rezonans)
{
    float ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void set (float fc, float q, double sr)
    {
        fc = jlimit (15.0f, (float) (sr * 0.45), fc);
        g = (float) std::tan (MathConstants<double>::pi * fc / sr); k = 1.0f / jmax (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    inline void tick (float v0, float& lp, float& bp, float& hp)
    {
        const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
};

// granular pitch shifter (KEY LOCK va PITCH FX uchun) — ikki tap, sin² oyna
struct PitchShifter
{
    std::vector<float> buf[2]; int size = 0, w = 0; double d = 0; float win = 2048;
    void prepare (double sr) { size = 1 << 15; for (auto& b : buf) b.assign ((size_t) size, 0.0f); win = (float) (sr * 0.045); w = 0; d = 0; }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); d = 0; }
    inline float read (int ch, double delay) const
    {
        double rp = (double) w - delay; while (rp < 0) rp += size;
        const int i0 = (int) rp; const float f = (float) (rp - i0);
        const float a = buf[ch][(size_t) (i0 & (size - 1))], b = buf[ch][(size_t) ((i0 + 1) & (size - 1))];
        return a + (b - a) * f;
    }
    void process (float& l, float& r, double ratio)
    {
        if (size == 0) return;
        buf[0][(size_t) w] = l; buf[1][(size_t) w] = r;
        d += 1.0 - ratio; while (d < 0) d += win; while (d >= win) d -= win;
        double d2 = d + win * 0.5; if (d2 >= win) d2 -= win;
        const float g1 = (float) std::sin (MathConstants<double>::pi * d / win), g2 = (float) std::sin (MathConstants<double>::pi * d2 / win);
        const float w1 = g1 * g1, w2 = g2 * g2;
        l = read (0, d + 2) * w1 + read (0, d2 + 2) * w2;
        r = read (1, d + 2) * w1 + read (1, d2 + 2) * w2;
        w = (w + 1) & (size - 1);
    }
};

struct DelayLine
{
    std::vector<float> b[2]; int size = 0, w = 0;
    void prepare (int n) { size = nextPowerOfTwo (jmax (64, n)); for (auto& x : b) x.assign ((size_t) size, 0.0f); w = 0; }
    void clear() { for (auto& x : b) std::fill (x.begin(), x.end(), 0.0f); }
    inline float read (int ch, double dly) const
    {
        dly = jlimit (1.0, (double) size - 2, dly);
        double rp = (double) w - dly; if (rp < 0) rp += size;
        const int i0 = (int) rp; const float f = (float) (rp - i0);
        const float a = b[ch][(size_t) (i0 & (size - 1))], c = b[ch][(size_t) ((i0 + 1) & (size - 1))];
        return a + (c - a) * f;
    }
    inline void write (float l, float r) { b[0][(size_t) w] = l; b[1][(size_t) w] = r; w = (w + 1) & (size - 1); }
};

// ============================================================================= trek (yuklangandan keyin o'zgarmaydi)
struct Track
{
    std::vector<int16_t> pcm;          // interleaved stereo
    int64 frames = 0; double sr = 44100;
    double bpm = 120, firstBeat = 0;   // firstBeat: soniya
    std::vector<uint8_t> wLo, wMid, wHi;   // waveform: har wfHop kadrda bitta qiymat
    int wfHop = 300;
    String path, title, artist;
    double cue = 0;                    // kadrlarda (yuklashda saqlangan joydan)
    int key = -1; bool minor = true;   // tonallik (0 = C ... 11 = B), -1 = aniqlanmadi
    std::array<double, numHot> hot {};

    double lengthSec() const { return frames / sr; }
    double beatLen() const { return 60.0 / jmax (40.0, bpm) * sr; }
    double beatsAt (double pos) const { return (pos - firstBeat * sr) / beatLen(); }
    double posAtBeats (double b) const { return firstBeat * sr + b * beatLen(); }
    inline void frame (double pos, float& l, float& r) const   // Hermite interpolatsiya
    {
        const int64 i = (int64) std::floor (pos); const float t = (float) (pos - (double) i);
        auto s = [this] (int64 k, int c) -> float { return (k < 0 || k >= frames) ? 0.0f : pcm[(size_t) (k * 2 + c)] * (1.0f / 32768.0f); };
        for (int c = 0; c < 2; ++c)
        {
            const float y0 = s (i - 1, c), y1 = s (i, c), y2 = s (i + 1, c), y3 = s (i + 2, c);
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            (c == 0 ? l : r) = ((c3 * t + c2) * t + c1) * t + y1;
        }
    }
};

// ----------------------------------------------------------------------------- tahlil: BPM, birinchi beat, waveform
inline void analyseTrack (Track& t)
{
    const int64 N = t.frames; if (N < 2048) return;
    // waveform: 150 qiymat/soniya, 3 polosa
    t.wfHop = jmax (64, (int) (t.sr / 150.0));
    const int64 nw = N / t.wfHop + 1;
    t.wLo.assign ((size_t) nw, 0); t.wMid.assign ((size_t) nw, 0); t.wHi.assign ((size_t) nw, 0);
    OnePole lp1, lp2, hp1; lp1.setLP (220, t.sr); lp2.setLP (2400, t.sr); hp1.setLP (2400, t.sr);
    float mLo = 0, mMid = 0, mHi = 0;
    for (int64 i = 0; i < N; ++i)
    {
        const float x = (t.pcm[(size_t) (i * 2)] + t.pcm[(size_t) (i * 2 + 1)]) * (0.5f / 32768.0f);
        const float lo = lp1.lp (x), up = lp2.lp (x), mid = up - lo, hi = x - up;
        mLo = jmax (mLo, std::abs (lo)); mMid = jmax (mMid, std::abs (mid)); mHi = jmax (mHi, std::abs (hi));
        if ((i + 1) % t.wfHop == 0 || i == N - 1)
        {
            const auto k = (size_t) (i / t.wfHop);
            t.wLo[k] = (uint8_t) jlimit (0, 255, (int) (std::sqrt (mLo) * 255)); t.wMid[k] = (uint8_t) jlimit (0, 255, (int) (std::sqrt (mMid) * 290));
            t.wHi[k] = (uint8_t) jlimit (0, 255, (int) (std::sqrt (mHi) * 330)); mLo = mMid = mHi = 0;
        }
    }
    juce::ignoreUnused (hp1);
    // ---- onset: spektral oqim (~11 kHz, FFT 512, hop 64 ≈ 172 kadr/s)
    const int ds = jmax (1, (int) std::round (t.sr / 11025.0));
    const double sr2 = t.sr / ds;
    const int64 n2 = N / ds;
    std::vector<float> x2 ((size_t) n2);
    for (int64 i = 0; i < n2; ++i)
    {
        float acc = 0;
        for (int k = 0; k < ds; ++k) { const auto j = (size_t) ((i * ds + k) * 2); acc += t.pcm[j] + t.pcm[j + 1]; }
        x2[(size_t) i] = acc * (0.5f / 32768.0f) / ds;
    }
    constexpr int fftOrder = 9, F = 1 << fftOrder, hop = 64;
    const int64 ne = (n2 - F) / hop;
    if (ne < 64) return;
    dsp::FFT fft (fftOrder);
    std::vector<float> win ((size_t) F), buf ((size_t) F * 2), prev ((size_t) F / 2 + 1, 0.0f);
    for (int i = 0; i < F; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * i / (F - 1));
    std::vector<float> on ((size_t) ne, 0.0f), lowE ((size_t) ne, 0.0f);
    const int lowBins = jmax (2, (int) (150.0 / (sr2 / F)));
    for (int64 f = 0; f < ne; ++f)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < F; ++i) buf[(size_t) i] = x2[(size_t) (f * hop + i)] * win[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        float flux = 0, lowS = 0;
        for (int k = 0; k <= F / 2; ++k)
        {
            const float m = std::log1p (1000.0f * buf[(size_t) k]);
            flux += jmax (0.0f, m - prev[(size_t) k]); prev[(size_t) k] = m;
            if (k >= 1 && k <= lowBins) lowS += buf[(size_t) k];
        }
        on[(size_t) f] = f > 0 ? flux : 0.0f; lowE[(size_t) f] = std::log1p (lowS * 10.0f);
    }
    const double fps = sr2 / hop;
    { // lokal o'rtachani (0.5 s) olib tashlash
        const int K = jmax (3, (int) (fps * 0.5));
        std::vector<float> cs ((size_t) ne + 1, 0.0f);
        for (int64 i = 0; i < ne; ++i) cs[(size_t) i + 1] = cs[(size_t) i] + on[(size_t) i];
        std::vector<float> o2 ((size_t) ne);
        for (int64 i = 0; i < ne; ++i)
        {
            const int64 a0 = std::max<int64> (0, i - K / 2), a1 = std::min<int64> (ne, i + K / 2 + 1);
            o2[(size_t) i] = jmax (0.0f, on[(size_t) i] - (cs[(size_t) a1] - cs[(size_t) a0]) / (float) (a1 - a0));
        }
        on.swap (o2);
    }
    std::vector<float> onz (on);   // global o'rtachasiz (avtokorrelyatsiya uchun)
    { double m = 0; for (auto v : onz) m += v; m /= (double) ne; for (auto& v : onz) v = (float) (v - m); }
    const int64 maxFrames = std::min<int64> (ne, (int64) (fps * 180));
    const int64 start = std::min<int64> (ne - maxFrames, (int64) (fps * 15));
    auto ac = [&] (double lag)
    {
        double s = 0; const int L = (int) lag; const float fr = (float) (lag - L); int64 cnt = 0;
        for (int64 k = start; k + L + 1 < start + maxFrames; ++k, ++cnt)
            s += onz[(size_t) k] * (onz[(size_t) (k + L)] * (1 - fr) + onz[(size_t) (k + L + 1)] * fr);
        return cnt > 0 ? s / (double) cnt : 0.0;
    };
    auto score = [&] (double b) { const double lag = fps * 60.0 / b; return ac (lag) + 0.5 * ac (lag * 2) + 0.25 * ac (lag * 4); };
    double best = -1e30, bestBpm = 120;
    for (double b = 60; b <= 200; b += 0.25)
    {
        const double w = std::exp (-0.5 * std::pow (std::log2 (b / 120.0), 2.0));
        const double sc = score (b) * w;
        if (sc > best) { best = sc; bestBpm = b; }
    }
    // aniqlash: butun trek bo'ylab beat to'ri (comb) eng izchil tushadigan temp
    auto comb = [&] (double bpmC, double* phOut)
    {
        const double Pc = fps * 60.0 / bpmC; double bestS = -1, bestP = 0;
        for (int s = 0; s < 48; ++s)
        {
            const double ph = Pc * s / 48.0; double sum = 0;
            for (double k = ph; k < (double) ne - 2; k += Pc) { const auto i = (size_t) std::llround (k); sum += on[i] + 0.5 * (on[i + 1] + (i > 0 ? on[i - 1] : 0.0f)); }
            if (sum > bestS) { bestS = sum; bestP = ph; }
        }
        if (phOut) *phOut = bestP;
        return bestS;
    };
    double fine = bestBpm, fb = -1e30;
    for (double b = bestBpm - 0.5; b <= bestBpm + 0.5; b += 0.01)
        if (const double sc = comb (b, nullptr); sc > fb) { fb = sc; fine = b; }
    if (std::abs (fine - std::round (fine)) < 0.07) fine = std::round (fine);
    else if (std::abs (fine * 2 - std::round (fine * 2)) < 0.05) fine = std::round (fine * 2) / 2;
    t.bpm = fine;
    // ---- faza: beat to'ri onsetlarga eng ko'p tushadigan siljish
    const double P = fps * 60.0 / fine; double bestPh = 0, bs = -1;
    for (int s = 0; s < 96; ++s)
    {
        const double ph = P * s / 96.0; double sum = 0;
        for (double k = ph; k < (double) ne - 2; k += P)
        {
            const auto i = (size_t) std::llround (k);
            sum += on[i] + 0.5 * (on[i + 1] + (i > 0 ? on[i - 1] : 0.0f));
        }
        if (sum > bs) { bs = sum; bestPh = ph; }
    }
    // ---- birinchi zarb (downbeat): 4 variantdan past chastota eng kuchlisi
    double bestDb = bestPh, bds = -1;
    for (int o = 0; o < 4; ++o)
    {
        double sum = 0; const double ph = bestPh + o * P;
        for (double k = ph; k < (double) ne - 2; k += P * 4) { const auto i = (size_t) std::llround (k); sum += jmax (0.0f, lowE[i + 1] - (i > 0 ? lowE[i - 1] : lowE[i])); }
        if (sum > bds) { bds = sum; bestDb = ph; }
    }
    // FFT oynasi markazi (F/2) — kadr vaqti tuzatmasi
    const double frameOffset = (F * 0.5) / sr2;
    double fbSec = bestDb / fps + frameOffset + 0.016;
    const double beatSec = 60.0 / fine;
    while (fbSec - 4 * beatSec >= 0) fbSec -= 4 * beatSec;
    t.firstBeat = fbSec;
}

// ----------------------------------------------------------------------------- tonallik (xromagramma + Krumhansl profillari)
inline const char* keyNames[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
inline String keyLabel (int k, bool minor) { return k < 0 ? String ("--") : String (keyNames[k % 12]) + (minor ? "m" : ""); }
inline void detectKey (Track& t)
{
    const int ds = jmax (1, (int) std::round (t.sr / 11025.0));
    const double sr2 = t.sr / ds;
    const int64 n2 = t.frames / ds;
    constexpr int order = 13, F = 1 << order, hop = F / 2;
    if (n2 < F * 2) return;
    const int64 a = n2 / 20, b = std::min<int64> (n2, a + (int64) (sr2 * 150));
    std::vector<float> x ((size_t) (b - a));
    for (int64 i = a; i < b; ++i)
    {
        float acc = 0; for (int k = 0; k < ds; ++k) { const auto j = (size_t) ((i * ds + k) * 2); acc += t.pcm[j] + t.pcm[j + 1]; }
        x[(size_t) (i - a)] = acc / (65536.0f * ds);
    }
    dsp::FFT fft (order);
    std::vector<float> buf ((size_t) F * 2), win ((size_t) F);
    for (int i = 0; i < F; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * i / (F - 1));
    std::vector<int> pcOf ((size_t) F / 2 + 1, -1);
    for (int k = 1; k <= F / 2; ++k)
    {
        const double f = k * sr2 / F;
        if (f >= 55 && f <= 2000) pcOf[(size_t) k] = (((int) std::lround (69 + 12 * std::log2 (f / 440.0))) % 12 + 12) % 12;
    }
    double chroma[12] {};
    for (size_t f0 = 0; f0 + F <= x.size(); f0 += hop)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < F; ++i) buf[(size_t) i] = x[f0 + (size_t) i] * win[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data());
        double fr[12] {}, tot = 0;
        for (int k = 1; k <= F / 2; ++k) if (pcOf[(size_t) k] >= 0) { const double m = std::sqrt (buf[(size_t) k]); fr[pcOf[(size_t) k]] += m; tot += m; }
        if (tot > 1e-6) for (int c = 0; c < 12; ++c) chroma[c] += fr[c] / tot;   // har kadr teng og'irlikda
    }
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    auto corr = [&] (const double* prof, int root)
    {
        double mx = 0, my = 0; for (int i = 0; i < 12; ++i) { mx += chroma[(i + root) % 12]; my += prof[i]; }
        mx /= 12; my /= 12;
        double sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i) { const double dx = chroma[(i + root) % 12] - mx, dy = prof[i] - my; sxy += dx * dy; sxx += dx * dx; syy += dy * dy; }
        return sxx > 0 && syy > 0 ? sxy / std::sqrt (sxx * syy) : -1.0;
    };
    double best = -2; int bk = -1; bool bm = true;
    for (int r = 0; r < 12; ++r)
    {
        if (const double c = corr (maj, r); c > best) { best = c; bk = r; bm = false; }
        if (const double c = corr (mnr, r); c > best) { best = c; bk = r; bm = true; }
    }
    if (best > 0.2) { t.key = bk; t.minor = bm; }
}

inline std::shared_ptr<Track> loadTrackFile (const File& f, AudioFormatManager& fm)
{
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0) return {};
    auto t = std::make_shared<Track>();
    t->sr = r->sampleRate;
    t->frames = std::min<int64> (r->lengthInSamples, (int64) (r->sampleRate * 60 * 20));   // 20 daqiqagacha
    t->pcm.resize ((size_t) t->frames * 2);
    AudioBuffer<float> tmp (2, 65536);
    for (int64 p = 0; p < t->frames; p += 65536)
    {
        const int n = (int) std::min<int64> (65536, t->frames - p);
        tmp.clear();
        r->read (&tmp, 0, n, p, true, true);
        const float* L = tmp.getReadPointer (0); const float* R = r->numChannels > 1 ? tmp.getReadPointer (1) : L;
        for (int i = 0; i < n; ++i)
        {
            t->pcm[(size_t) ((p + i) * 2)]     = (int16_t) jlimit (-32767, 32767, (int) std::lrint (L[i] * 32767.0f));
            t->pcm[(size_t) ((p + i) * 2 + 1)] = (int16_t) jlimit (-32767, 32767, (int) std::lrint (R[i] * 32767.0f));
        }
    }
    t->path = f.getFullPathName();
    t->title = r->metadataValues.getValue ("title", r->metadataValues.getValue ("TITLE", {}));
    t->artist = r->metadataValues.getValue ("artist", r->metadataValues.getValue ("ARTIST", {}));
    if (t->title.isEmpty()) t->title = f.getFileNameWithoutExtension();
    analyseTrack (*t);
    detectKey (*t);
    t->cue = t->firstBeat * t->sr;
    t->hot.fill (-1.0);
    return t;
}

// ============================================================================= buyruqlar
enum CmdType { cPlay, cCueDown, cCueUp, cPadDown, cPadUp, cLoopAuto, cLoopHalf, cLoopDouble, cLoopIn, cLoopOut, cReloop,
               cJump, cSync, cMaster, cSeek, cTempoReset, cHotDelete, cSetLoopBeats, cSeqClear, cBpmAdjust, cGridShift };
struct Cmd { int type = 0, deck = 0, a = 0; double v = 0; };

// ============================================================================= deka
struct Deck
{
    // ---- UI → audio (atomik)
    std::atomic<float> tempo { 0 };            // -1..1 (fader)
    std::atomic<int>   tempoRange { 1 };
    std::atomic<bool>  keyLock { true }, slip { false }, reverse { false }, vinyl { true };
    std::atomic<int>   padMode { pmHotCue };
    std::atomic<bool>  jogTouch { false };
    std::atomic<double> jogDelta { 0 };        // scratch: kadrlarda to'plangan siljish
    std::atomic<double> bendDelta { 0 };       // pitch bend: aylanma tezlik

    // ---- audio → UI
    std::atomic<double> uiPos { 0 }, uiBpm { 0 }, uiLoopIn { -1 }, uiLoopOut { -1 }, uiCue { 0 }, uiSlipPos { -1 }, uiSlicerStart { -1 };
    std::atomic<bool>  uiPlaying { false }, uiLoop { false }, uiSync { false }, uiMaster { false }, uiSlipActive { false };
    std::atomic<int>   uiPadHeld { -1 };
    std::atomic<double> uiHot[numHot];
    std::atomic<Track*> uiTrack { nullptr };
    std::atomic<float> uiLevel { 0 };
    std::atomic<double> uiLoopBeats { 4 };

    // ---- yuklash (message thread)
    std::atomic<Track*> pending { nullptr };
    std::vector<std::shared_ptr<Track>> keep;   // eski treklar audio oqimidan chiqib ketguncha saqlanadi

    // ---- audio holati
    Track* tr = nullptr;
    double pos = 0, slipPos = 0, cue = 0, loopIn = -1, loopOut = -1, loopBeats = 4;
    bool playing = false, loopOn = false, sync = false, master = false, cuePreview = false, cueHeld = false;
    bool slipActive = false, rollOn = false, sliceOn = false, brakeOn = false, revPad = false, transOn = false, echoHold = false, hpfOn = false;
    double rollIn = 0, rollLen = 0, sliceIn = 0, sliceLen = 0, slicerStart = -1, brake = 1, hpfPhase = 0, transBeats = 0.125;
    double scratchTarget = 0, bendRate = 0, smRate = 1;
    int heldPad = -1;
    double hot[numHot];
    PitchShifter keyShift; DelayLine echo; SVF hpf[2];
    double devSr = 48000;

    Deck() { for (auto& h : hot) h = -1; for (auto& h : uiHot) h = -1; }
    void prepare (double sr) { devSr = sr; keyShift.prepare (sr); echo.prepare ((int) (sr * 2.2)); for (auto& f : hpf) f.reset(); }

    double beatLen() const { return tr ? tr->beatLen() : devSr / 2; }
    double beatsAt (double p) const { return tr ? tr->beatsAt (p) : 0; }
    double posAt (double b) const { return tr ? tr->posAtBeats (b) : 0; }
    double tempoRatio() const { return 1.0 + tempo.load() * tempoRanges[jlimit (0, 3, tempoRange.load())]; }
    double effBpm() const { return tr ? tr->bpm * tempoRatio() : 0; }
    double quantize (double p, double gridBeats = 1) const
    {
        if (! tr) return p;
        return posAt (std::round (beatsAt (p) / gridBeats) * gridBeats);
    }
    void startSlip() { if (! slipActive) { slipActive = true; slipPos = pos; } }
    void endSlip (bool forceReturn)
    {
        if (! slipActive) return;
        slipActive = false;
        if (slip.load() || forceReturn) pos = slipPos;
    }
    bool slipHeld() const { return rollOn || sliceOn || brakeOn || revPad || (jogTouch.load() && vinyl.load()); }
};

// ============================================================================= mikser kanali
struct Channel
{
    std::atomic<float> trim { 0 }, hi { 0 }, mid { 0 }, lo { 0 }, color { 0 }, fader { 1 };
    std::atomic<int> xf { 1 };                  // 0 = A, 1 = THRU, 2 = B
    std::atomic<float> uiLevel { 0 };
    // DSP
    dsp::LinkwitzRileyFilter<float> lpLo, hpLo, lpHi, hpHi;
    SVF cflt[2]; DelayLine dub; Reverb space; float crushHold[2] {}; int crushCnt = 0; Random rnd;
    float gHi = 1, gMid = 1, gLo = 1, gTrim = 1, gFader = 1, gX = 1, colSm = 0;
    void prepare (double sr, int block)
    {
        dsp::ProcessSpec spec { sr, (uint32) block, 2 };
        for (auto* f : { &lpLo, &hpLo }) { f->prepare (spec); f->setCutoffFrequency (250.0f); }
        for (auto* f : { &lpHi, &hpHi }) { f->prepare (spec); f->setCutoffFrequency (3200.0f); }
        lpLo.setType (dsp::LinkwitzRileyFilterType::lowpass); hpLo.setType (dsp::LinkwitzRileyFilterType::highpass);
        lpHi.setType (dsp::LinkwitzRileyFilterType::lowpass); hpHi.setType (dsp::LinkwitzRileyFilterType::highpass);
        dub.prepare ((int) (sr * 1.5)); space.setSampleRate (sr);
        Reverb::Parameters p; p.roomSize = 0.85f; p.damping = 0.35f; p.width = 1.0f; p.wetLevel = 1.0f; p.dryLevel = 0.0f; space.setParameters (p);
        for (auto& c : cflt) c.reset();
    }
};

// ============================================================================= dvigatel
class Engine
{
public:
    Deck deck[numDecks];
    Channel ch[numCh];
    // global
    std::atomic<float> xfader { 0 }, masterLevel { 0.85f };
    std::atomic<int> xfCurve { 0 };              // 0 = silliq, 1 = keskin (scratch)
    std::atomic<bool> quantizeOn { true };
    std::atomic<int> colorType { cfFilter };
    std::atomic<int> fxType { bfEcho }, fxBeatIdx { 3 }, fxCh { 3 };   // fxCh: 0=A 1=BEAT 2=B 3=MASTER
    std::atomic<float> fxDepth { 0.5f };
    std::atomic<bool> fxOn { false }, fxRelease { false };
    std::atomic<bool> beatSync { false };        // AZ BEAT temp/fazasini master dekaga bog'lash
    // vokal / trek yuklanganda AZ BEAT va AZ SYNTH unga moslashadi (BPM, tonallik)
    std::atomic<bool> autoAdapt { true };
    std::atomic<int> adaptKey { 0 };             // tonallikni qo'shimcha surish (yarim ton)
    std::atomic<double> adaptMul { 1.0 };        // BPM ×½ / ×2
    std::function<void (int)> onTrackReady;      // foydalanuvchi trek yuklagach (message thread)
    std::shared_ptr<Track> lastTrack (int d) const { return deck[d].keep.empty() ? nullptr : deck[d].keep.back(); }
    std::atomic<bool> seqRec { false }, seqPlay { false };
    std::atomic<int> samplerBank { 0 };         // sampler padlari: 0 = 1-8, 1 = 9-16, 2 = 17-20
    std::atomic<uint32_t> seqGrid[8];           // har pad uchun 16 bit
    std::atomic<float> uiMaster { 0 }, uiMasterR { 0 };
    std::atomic<double> uiMasterBpm { 0 }, uiSeqStep { -1 };
    std::atomic<bool> everUsed { false };        // DJ bir marta ishlatilgandan keyin mikser yoqiladi
    // AZ BEAT ga so'rovlar (processor bajaradi)
    std::atomic<double> beatTempoRequest { 0 }, beatPhaseRequest { -1 };

    Engine() { for (auto& g : seqGrid) g = 0; fm.registerBasicFormats(); fifo.setTotalSize (512); }

    // ------------------------------------------------------------- message thread
    void send (int type, int d = 0, int a = 0, double v = 0)
    {
        everUsed = true;
        int s1, n1, s2, n2; fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) cmds[(size_t) s1] = { type, d, a, v }; else if (n2 > 0) cmds[(size_t) s2] = { type, d, a, v };
        fifo.finishedWrite (n1 + n2);
    }
    void sampler (int pad, int vel) { everUsed = true; int s1, n1, s2, n2; smpFifo.prepareToWrite (1, s1, n1, s2, n2); if (n1 > 0) smp[(size_t) s1] = pad * 1000 + vel; else if (n2 > 0) smp[(size_t) s2] = pad * 1000 + vel; smpFifo.finishedWrite (n1 + n2); }

    AudioFormatManager& formats() { return fm; }
    String wildcard() const { return "*.mp3;*.wav;*.aif;*.aiff;*.flac;*.ogg;*.m4a"; }

    // trekni orqa oqimda yuklaydi; tugaganda done(true) message thread'da
    void loadTrack (int d, const File& f, std::function<void (bool)> done = {}, std::array<double, numHot> hotIn = {}, double cueIn = -1, double bpmIn = 0, double fbIn = -1)
    {
        everUsed = true;
        loading[d] = true;
        pool.addJob ([this, d, f, done, hotIn, cueIn, bpmIn, fbIn, alive = std::weak_ptr<int> (aliveFlag)]
        {
            auto t = loadTrackFile (f, fm);
            if (t != nullptr)
            {
                bool anyHot = false; for (auto h : hotIn) anyHot |= h > 0;
                if (anyHot) t->hot = hotIn;
                if (cueIn >= 0) t->cue = cueIn;
                if (bpmIn > 30) t->bpm = bpmIn;
                if (fbIn >= 0) t->firstBeat = fbIn;
            }
            MessageManager::callAsync ([this, d, t, done, alive]
            {
                if (alive.expired()) return;
                loading[d] = false;
                if (t != nullptr)
                {
                    auto& dk = deck[d];
                    dk.keep.push_back (t);
                    while (dk.keep.size() > 3) dk.keep.erase (dk.keep.begin());
                    dk.pending.store (t.get());
                }
                if (done) done (t != nullptr);
                if (t != nullptr && done && onTrackReady) onTrackReady (d);   // faqat foydalanuvchi yuklaganda (loyiha tiklanishida emas)
            });
        });
    }
    bool isLoading (int d) const { return loading[d].load(); }

    // ------------------------------------------------------------- holat (message thread)
    ValueTree saveState() const
    {
        ValueTree v ("AZDJ");
        v.setProperty ("xf", xfader.load(), nullptr); v.setProperty ("master", masterLevel.load(), nullptr); v.setProperty ("xfc", xfCurve.load(), nullptr);
        v.setProperty ("quant", quantizeOn.load(), nullptr); v.setProperty ("color", colorType.load(), nullptr);
        v.setProperty ("fxType", fxType.load(), nullptr); v.setProperty ("fxBeat", fxBeatIdx.load(), nullptr); v.setProperty ("fxCh", fxCh.load(), nullptr);
        v.setProperty ("fxDepth", fxDepth.load(), nullptr); v.setProperty ("used", everUsed.load(), nullptr); v.setProperty ("beatSync", beatSync.load(), nullptr);
        v.setProperty ("autoAdapt", autoAdapt.load(), nullptr); v.setProperty ("adaptKey", adaptKey.load(), nullptr); v.setProperty ("adaptMul", adaptMul.load(), nullptr);
        String sq; for (auto& g : seqGrid) sq << String::toHexString ((int) g.load()) << ","; v.setProperty ("seq", sq, nullptr);
        for (int c = 0; c < numCh; ++c)
        {
            ValueTree k ("CH"); auto& C = ch[c];
            k.setProperty ("trim", C.trim.load(), nullptr); k.setProperty ("hi", C.hi.load(), nullptr); k.setProperty ("mid", C.mid.load(), nullptr);
            k.setProperty ("lo", C.lo.load(), nullptr); k.setProperty ("col", C.color.load(), nullptr); k.setProperty ("fader", C.fader.load(), nullptr); k.setProperty ("xf", C.xf.load(), nullptr);
            v.appendChild (k, nullptr);
        }
        for (int d = 0; d < numDecks; ++d)
        {
            ValueTree k ("DECK"); auto& D = deck[d];
            k.setProperty ("tempo", D.tempo.load(), nullptr); k.setProperty ("range", D.tempoRange.load(), nullptr); k.setProperty ("key", D.keyLock.load(), nullptr);
            k.setProperty ("slip", D.slip.load(), nullptr); k.setProperty ("pm", D.padMode.load(), nullptr); k.setProperty ("vinyl", D.vinyl.load(), nullptr);
            if (auto* t = D.uiTrack.load())
            {
                k.setProperty ("path", t->path, nullptr); k.setProperty ("cue", D.uiCue.load(), nullptr);
                k.setProperty ("bpm", t->bpm, nullptr); k.setProperty ("fb", t->firstBeat, nullptr);
                String hs; for (auto& h : D.uiHot) hs << String (h.load(), 1) << ","; k.setProperty ("hot", hs, nullptr);
            }
            v.appendChild (k, nullptr);
        }
        return v;
    }
    void restoreState (const ValueTree& v)
    {
        if (! v.hasType ("AZDJ")) return;
        xfader = (float) v.getProperty ("xf", 0.0f); masterLevel = (float) v.getProperty ("master", 0.85f); xfCurve = (int) v.getProperty ("xfc", 0);
        quantizeOn = (bool) v.getProperty ("quant", true); colorType = (int) v.getProperty ("color", 0);
        fxType = (int) v.getProperty ("fxType", (int) bfEcho); fxBeatIdx = (int) v.getProperty ("fxBeat", 3); fxCh = (int) v.getProperty ("fxCh", 3);
        fxDepth = (float) v.getProperty ("fxDepth", 0.5f); everUsed = (bool) v.getProperty ("used", false); beatSync = (bool) v.getProperty ("beatSync", false);
        autoAdapt = (bool) v.getProperty ("autoAdapt", true); adaptKey = (int) v.getProperty ("adaptKey", 0); adaptMul = (double) v.getProperty ("adaptMul", 1.0);
        auto sq = StringArray::fromTokens (v.getProperty ("seq").toString(), ",", {});
        for (int i = 0; i < 8; ++i) seqGrid[i] = i < sq.size() ? (uint32_t) sq[i].getHexValue32() : 0u;
        int c = 0, d = 0;
        for (auto k : v)
        {
            if (k.hasType ("CH") && c < numCh)
            {
                auto& C = ch[c++];
                C.trim = (float) k.getProperty ("trim", 0.0f); C.hi = (float) k.getProperty ("hi", 0.0f); C.mid = (float) k.getProperty ("mid", 0.0f);
                C.lo = (float) k.getProperty ("lo", 0.0f); C.color = (float) k.getProperty ("col", 0.0f); C.fader = (float) k.getProperty ("fader", 1.0f); C.xf = (int) k.getProperty ("xf", 1);
            }
            else if (k.hasType ("DECK") && d < numDecks)
            {
                const int di = d++; auto& D = deck[di];
                D.tempo = (float) k.getProperty ("tempo", 0.0f); D.tempoRange = (int) k.getProperty ("range", 1); D.keyLock = (bool) k.getProperty ("key", true);
                D.slip = (bool) k.getProperty ("slip", false); D.padMode = (int) k.getProperty ("pm", 0); D.vinyl = (bool) k.getProperty ("vinyl", true);
                const File f (k.getProperty ("path").toString());
                if (k.getProperty ("path").toString().isNotEmpty() && f.existsAsFile() && D.uiTrack.load() == nullptr)
                {
                    std::array<double, numHot> hs; hs.fill (-1);
                    auto toks = StringArray::fromTokens (k.getProperty ("hot").toString(), ",", {});
                    for (int i = 0; i < numHot && i < toks.size(); ++i) hs[(size_t) i] = toks[i].getDoubleValue();
                    loadTrack (di, f, {}, hs, (double) k.getProperty ("cue", -1.0), (double) k.getProperty ("bpm", 0.0), (double) k.getProperty ("fb", -1.0));
                }
            }
        }
    }

    // ------------------------------------------------------------- audio
    void prepare (double sr, int block)
    {
        devSr = sr; maxBlock = block;
        for (auto& d : deck) d.prepare (sr);
        for (auto& c : ch) c.prepare (sr, block);
        for (auto& b : chBuf) b.setSize (2, block, false, true, true);
        fxDelay.prepare ((int) (sr * 8.5)); fxRoll.prepare ((int) (sr * 8.5)); fxShift.prepare (sr);
        fxRev.setSampleRate (sr);
        { Reverb::Parameters p; p.roomSize = 0.9f; p.damping = 0.3f; p.width = 1.0f; p.wetLevel = 1.0f; p.dryLevel = 0.0f; fxRev.setParameters (p); }
        for (auto& s : fxSvf) s.reset();
        for (auto& a : fxAp) a.prepare ((int) (sr * 0.06));
        fxMod.prepare ((int) (sr * 0.03));
    }

    bool neutral() const { return ! everUsed.load(); }

    // AZ BEAT'ga qo'shiladigan MIDI (sampler padlari, sequencer). blockStartBeats: master beat pozitsiyasi
    template <typename AddNote>
    void collectMidi (int n, AddNote&& add)
    {
        int s1, n1, s2, n2; smpFifo.prepareToRead (smpFifo.getNumReady(), s1, n1, s2, n2);
        auto take = [&] (int v)
        {
            const int pad = v / 1000, vel = v % 1000;
            add (pad, vel, 0);
            if (seqRec.load() && seqPlay.load() && pad >= 0 && pad < 8 + 12)
            {
                const int step = (int) std::llround (seqBeats * 4.0) & 15;
                const int lane = pad % 8;
                seqGrid[lane] = seqGrid[lane].load() | (1u << step);
            }
        };
        for (int i = 0; i < n1; ++i) take (smp[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) take (smp[(size_t) (s2 + i)]);
        smpFifo.finishedRead (n1 + n2);
        // sequencer: 16 step (1 takt) master tempida
        if (seqPlay.load() && ! seqWasPlaying) { seqBeats = std::fmod (jmax (0.0, masterBeats), 4.0); }
        seqWasPlaying = seqPlay.load();
        if (seqPlay.load())
        {
            const double bpm = jmax (40.0, masterBpm), b0 = seqBeats, b1 = b0 + n / devSr * bpm / 60.0;
            for (double s = std::ceil (b0 * 4.0 - 1e-9); s < b1 * 4.0; s += 1.0)
            {
                const int step = ((int) s) & 15;
                const int off = jlimit (0, n - 1, (int) ((s / 4.0 - b0) * 60.0 / bpm * devSr));
                for (int lane = 0; lane < 8; ++lane)
                    if (seqGrid[lane].load() & (1u << step)) add (lane + 8 * jlimit (0, 2, samplerBank.load()), 105, off);
            }
            seqBeats = b1; while (seqBeats >= 4.0) seqBeats -= 4.0;
            uiSeqStep = seqBeats * 4.0;
        }
        else { uiSeqStep = -1; }
    }

    // io: kirishda AZ BEAT stereo signali, chiqishda DJ mikser natijasi
    void process (AudioBuffer<float>& io, int n, double hostBpm, double beatPpq, bool beatPlaying)
    {
        if (n <= 0 || n > chBuf[0].getNumSamples() || io.getNumSamples() < n) return;   // prepare() chaqirilmagan
        // ---- buyruqlar
        int s1, n1, s2, n2; fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) handle (cmds[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) handle (cmds[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);

        // ---- master tempo / faza
        beatBpm = hostBpm; beatPhase = beatPpq; beatRunning = beatPlaying;
        int mDeck = -1;
        for (int d = 0; d < numDecks; ++d) if (deck[d].master && deck[d].tr != nullptr) mDeck = d;
        if (mDeck < 0) for (int d = 0; d < numDecks; ++d) if (deck[d].playing && deck[d].tr != nullptr && ! deck[d].sync) { mDeck = d; break; }
        if (mDeck >= 0 && ! (beatRunning && ! beatSync.load()))
        {
            masterBpm = deck[mDeck].effBpm(); masterBeats = deck[mDeck].beatsAt (deck[mDeck].pos);
        }
        else { masterBpm = beatBpm; masterBeats = beatPhase; mDeck = -1; }
        uiMasterBpm = masterBpm;
        for (int d = 0; d < numDecks; ++d) deck[d].uiMaster = (d == mDeck);
        // BEAT SYNC: AZ BEAT master dekaga ergashadi
        if (beatSync.load() && mDeck >= 0) { beatTempoRequest = masterBpm; beatPhaseRequest = masterBeats - std::floor (masterBeats); }
        else { beatTempoRequest = 0; beatPhaseRequest = -1; }

        // ---- kanallar
        chBuf[chBeat].copyFrom (0, 0, io, 0, 0, n); chBuf[chBeat].copyFrom (1, 0, io, jmin (1, io.getNumChannels() - 1), 0, n);
        for (int d = 0; d < numDecks; ++d) renderDeck (d, chBuf[d == 0 ? chA : chB], n, mDeck);
        for (int c = 0; c < numCh; ++c) processChannel (c, chBuf[c], n);

        // ---- BEAT FX (kanalda yoki masterda)
        const int fc = fxCh.load();
        if (fc >= 0 && fc < 3) processBeatFx (chBuf[fc == 0 ? chA : fc == 1 ? chBeat : chB], n);

        // ---- crossfader va yig'ish
        const float x = xfader.load();
        const float p01 = jlimit (0.0f, 1.0f, (x + 1.0f) * 0.5f);
        float gA, gB;
        if (xfCurve.load() == 1) { gA = jlimit (0.0f, 1.0f, (1.0f - p01) * 14.0f); gB = jlimit (0.0f, 1.0f, p01 * 14.0f); }   // keskin (scratch)
        else { gA = jmin (1.0f, std::cos (p01 * MathConstants<float>::halfPi) * 1.4142f); gB = jmin (1.0f, std::sin (p01 * MathConstants<float>::halfPi) * 1.4142f); }
        io.clear (0, 0, n); if (io.getNumChannels() > 1) io.clear (1, 0, n);
        for (int c = 0; c < numCh; ++c)
        {
            const int a = ch[c].xf.load();
            const float tg = a == 0 ? gA : a == 2 ? gB : 1.0f;
            const float g0 = ch[c].gX; ch[c].gX = tg;
            for (int k = 0; k < 2 && k < io.getNumChannels(); ++k) io.addFromWithRamp (k, 0, chBuf[c].getReadPointer (k), n, g0, tg);
        }
        if (fc == 3) processBeatFx (io, n);

        // ---- master: daraja + limiter
        const float ml = masterLevel.load();
        float pkL = 0, pkR = 0;
        for (int i = 0; i < n; ++i)
        {
            float l = io.getSample (0, i) * ml, r = (io.getNumChannels() > 1 ? io.getSample (1, i) : l) * ml;
            const float pk = jmax (std::abs (l), std::abs (r));
            limEnv = pk > limEnv ? pk : limEnv * 0.99985f + pk * 0.00015f;
            const float g = limEnv > 0.97f ? 0.97f / limEnv : 1.0f;
            l *= g; r *= g;
            io.setSample (0, i, l); if (io.getNumChannels() > 1) io.setSample (1, i, r);
            pkL = jmax (pkL, std::abs (l)); pkR = jmax (pkR, std::abs (r));
        }
        uiMaster = jmax (pkL, uiMaster.load() * 0.9f); uiMasterR = jmax (pkR, uiMasterR.load() * 0.9f);
    }

    double devSr = 48000;

private:
    AudioFormatManager fm;
    ThreadPool pool { 1 };
    std::shared_ptr<int> aliveFlag = std::make_shared<int> (1);
    std::atomic<bool> loading[numDecks] { false, false };
    AbstractFifo fifo { 512 }; std::array<Cmd, 512> cmds;
    AbstractFifo smpFifo { 256 }; std::array<int, 256> smp {};
    int maxBlock = 2048;
    AudioBuffer<float> chBuf[numCh];
    double masterBpm = 120, masterBeats = 0, beatBpm = 120, beatPhase = 0, seqBeats = 0;
    bool beatRunning = false, seqWasPlaying = false;
    float limEnv = 0;
    // beat fx
    DelayLine fxDelay, fxRoll, fxMod; PitchShifter fxShift; Reverb fxRev; SVF fxSvf[2];
    struct Allpass { DelayLine d; void prepare (int n) { d.prepare (n); } } fxAp[4];
    double fxLfo = 0, fxRollStart = 0; bool fxRollCap = false; int64 fxRollPos = 0, fxRollLen = 0, fxRollW = 0;
    float fxWet = 0, fxPh[2][6] {}; float crushH[2] {}; int crushC = 0;

    // ------------------------------------------------------------- buyruqni bajarish
    void handle (const Cmd& c)
    {
        if (c.type == cSeqClear) { for (auto& g : seqGrid) g = 0; return; }
        if (c.deck < 0 || c.deck >= numDecks) return;
        auto& d = deck[c.deck];
        const bool q = quantizeOn.load();
        switch (c.type)
        {
            case cPlay:
                if (d.tr == nullptr) break;
                d.playing = ! d.playing; d.cuePreview = false;
                if (d.playing && d.sync) alignPhase (d);
                break;
            case cCueDown:
                if (d.tr == nullptr) break;
                d.cueHeld = true;
                if (d.playing && ! d.cuePreview) { d.playing = false; d.pos = d.cue; }
                else if (std::abs (d.pos - d.cue) > 64) { d.cue = q ? d.quantize (d.pos) : d.pos; d.pos = d.cue; }
                else { d.cuePreview = true; d.playing = true; }
                break;
            case cCueUp:
                d.cueHeld = false;
                if (d.cuePreview) { d.cuePreview = false; d.playing = false; d.pos = d.cue; }
                break;
            case cPadDown: padDown (d, c.a, c.v); break;
            case cPadUp:   padUp (d, c.a); break;
            case cHotDelete: if (c.a >= 0 && c.a < numHot) d.hot[c.a] = -1; break;
            case cLoopAuto:
                if (d.tr == nullptr) break;
                if (d.loopOn && std::abs ((d.loopOut - d.loopIn) / d.beatLen() - d.loopBeats) < 0.01) { d.loopOn = false; break; }
                d.loopIn = q ? d.posAt (std::floor (d.beatsAt (d.pos) + 0.02)) : d.pos;
                d.loopOut = d.loopIn + d.loopBeats * d.beatLen(); d.loopOn = true;
                break;
            case cSetLoopBeats: d.loopBeats = jlimit (1.0 / 32, 32.0, c.v); break;
            case cLoopHalf: case cLoopDouble:
            {
                const double f = c.type == cLoopHalf ? 0.5 : 2.0;
                d.loopBeats = jlimit (1.0 / 32, 32.0, d.loopBeats * f);
                if (d.loopIn >= 0 && d.loopOut > d.loopIn)
                {
                    d.loopOut = d.loopIn + (d.loopOut - d.loopIn) * f;
                    if (d.loopOn && d.pos >= d.loopOut) d.pos = d.loopIn + std::fmod (d.pos - d.loopIn, d.loopOut - d.loopIn);
                }
                break;
            }
            case cLoopIn:
                if (d.tr == nullptr) break;
                d.loopIn = q ? d.quantize (d.pos) : d.pos; d.loopOn = false; d.loopOut = -1;
                break;
            case cLoopOut:
                if (d.tr == nullptr || d.loopIn < 0) break;
                {
                    double o = q ? d.quantize (d.pos, 0.25) : d.pos;
                    if (o <= d.loopIn + d.beatLen() / 16) o = d.loopIn + d.beatLen() * (q ? 1.0 : 0.25);
                    d.loopOut = o; d.loopOn = true; d.loopBeats = (o - d.loopIn) / d.beatLen();
                }
                break;
            case cReloop:
                if (d.loopOn) d.loopOn = false;
                else if (d.loopIn >= 0 && d.loopOut > d.loopIn) { d.loopOn = true; d.pos = d.loopIn; }
                break;
            case cJump:
                if (d.tr == nullptr) break;
                {
                    const double dl = c.v * d.beatLen();
                    d.pos = jmax (0.0, d.pos + dl);
                    if (d.loopOn) { d.loopIn += dl; d.loopOut += dl; }
                }
                break;
            case cSync:
                d.sync = ! d.sync;
                if (d.sync) { d.master = false; alignPhase (d); }
                break;
            case cMaster:
                for (auto& o : deck) o.master = false;
                d.master = true; d.sync = false;
                break;
            case cSeek:
                if (d.tr == nullptr) break;
                d.pos = jlimit (0.0, (double) d.tr->frames - 1, c.v * d.tr->frames);
                if (d.loopOn && (d.pos < d.loopIn || d.pos > d.loopOut)) d.loopOn = false;
                break;
            case cTempoReset: d.tempo = 0; break;
            case cBpmAdjust: if (d.tr) d.tr->bpm = jlimit (40.0, 250.0, c.v); break;   // trek ob'ekti faqat shu yerda o'zgaradi
            case cGridShift: if (d.tr) d.tr->firstBeat += c.v; break;
            default: break;
        }
    }

    void alignPhase (Deck& d)
    {
        if (d.tr == nullptr) return;
        const double mb = masterBeats;
        const double b = d.beatsAt (d.pos);
        double diff = (mb - std::floor (mb)) - (b - std::floor (b));
        diff -= std::round (diff);
        d.pos = jmax (0.0, d.pos + diff * d.beatLen());
    }

    void padDown (Deck& d, int i, double vel)
    {
        const int m = d.padMode.load();
        d.heldPad = i;
        if (m == pmSampler) { sampler (i + 8 * jlimit (0, 2, samplerBank.load()), jlimit (1, 127, (int) vel)); return; }
        if (d.tr == nullptr) return;
        const bool q = quantizeOn.load();
        switch (m)
        {
            case pmHotCue:
                if (d.hot[i] < 0) d.hot[i] = q ? d.quantize (d.pos) : d.pos;
                else
                {
                    double p = d.hot[i];
                    if (q && d.playing) { const double b = d.beatsAt (d.pos), hb = d.beatsAt (p); p += ((b - std::floor (b)) - (hb - std::floor (hb))) * d.beatLen(); }
                    d.pos = jmax (0.0, p);
                    if (d.loopOn && (d.pos < d.loopIn || d.pos >= d.loopOut)) d.loopOn = false;
                    if (! d.playing) { d.cue = d.hot[i]; }
                }
                break;
            case pmBeatJump: handle ({ cJump, (int) (&d - deck), 0, (double) jumpBeats[i] }); break;
            case pmRoll: startRoll (d, rollBeats[i]); break;
            case pmSlicer:
            {
                const double b = d.beatsAt (d.pos);
                if (d.slicerStart < 0 || b < d.slicerStart || b >= d.slicerStart + 8) d.slicerStart = std::floor (b / 8.0) * 8.0;
                d.startSlip();
                d.sliceOn = true; d.sliceLen = d.beatLen();
                d.sliceIn = d.posAt (d.slicerStart + i);
                d.pos = d.sliceIn + (q ? (b - std::floor (b)) * d.beatLen() : 0.0);
                break;
            }
            case pmPadFx:
                switch (i)
                {
                    case 0: startRoll (d, 0.25); break;
                    case 1: startRoll (d, 0.125); break;
                    case 2: startRoll (d, 1.0 / 16); break;
                    case 3: d.transOn = true; d.transBeats = 0.125; break;
                    case 4: d.echoHold = true; break;
                    case 5: d.hpfOn = true; d.hpfPhase = 0; break;
                    case 6: d.startSlip(); d.brakeOn = true; d.brake = 1; break;
                    case 7: d.startSlip(); d.revPad = true; break;
                    default: break;
                }
                break;
            default: break;
        }
    }
    void padUp (Deck& d, int i)
    {
        if (d.heldPad == i) d.heldPad = -1;
        const int m = d.padMode.load();
        if (m == pmRoll || (m == pmPadFx && i <= 2)) { if (d.rollOn) { d.rollOn = false; d.endSlip (true); } }
        else if (m == pmSlicer) { if (d.heldPad < 0 && d.sliceOn) { d.sliceOn = false; d.endSlip (true); } }
        else if (m == pmPadFx)
        {
            if (i == 3) d.transOn = false;
            if (i == 4) d.echoHold = false;
            if (i == 5) d.hpfOn = false;
            if (i == 6 && d.brakeOn) { d.brakeOn = false; d.brake = 1; d.endSlip (true); }
            if (i == 7 && d.revPad) { d.revPad = false; d.endSlip (true); }
        }
    }
    void startRoll (Deck& d, double beats)
    {
        const double b = d.beatsAt (d.pos);
        d.startSlip();
        d.rollOn = true; d.rollLen = beats * d.beatLen();
        d.rollIn = d.posAt (std::floor (b / beats) * beats);
    }

    // ------------------------------------------------------------- deka render
    void renderDeck (int di, AudioBuffer<float>& out, int n, int mDeck)
    {
        auto& d = deck[di];
        out.clear (0, 0, n); out.clear (1, 0, n);
        if (auto* p = d.pending.exchange (nullptr))
        {
            d.tr = p; d.playing = false; d.loopOn = false; d.loopIn = d.loopOut = -1; d.rollOn = d.sliceOn = d.brakeOn = d.revPad = false;
            d.slipActive = false; d.slicerStart = -1;
            d.cue = p->cue; d.pos = p->cue; for (int h = 0; h < numHot; ++h) d.hot[h] = p->hot[(size_t) h];
            d.sync = false; d.keyShift.reset(); d.echo.clear();
            d.uiTrack = p;
        }
        Track* t = d.tr;
        if (t == nullptr) { publish (d); return; }

        // tempo (sync bo'lsa master BPM ga)
        double ratio = d.tempoRatio();
        if (d.sync && mDeck != di && masterBpm > 30) ratio = masterBpm / t->bpm;
        // faza tuzatish (sync)
        double corr = 0;
        if (d.sync && d.playing && mDeck != di && ! d.slipActive && ! d.loopOn)
        {
            const double b = d.beatsAt (d.pos);
            double e = (masterBeats - std::floor (masterBeats)) - (b - std::floor (b));
            e -= std::round (e);
            corr = jlimit (-0.03, 0.03, e * 0.25);
        }
        const double base = ratio * (1.0 + corr) * t->sr / devSr;
        // jog
        const bool scratching = d.jogTouch.load() && d.vinyl.load();
        const double jd = d.jogDelta.exchange (0.0);
        const double bend = d.bendDelta.exchange (0.0);
        d.bendRate = d.bendRate * 0.8 + bend * 0.2;
        if (scratching)
        {
            if (! d.slipActive) d.startSlip();
            d.scratchTarget += jd;
        }
        else { d.scratchTarget = d.pos; if (d.slipActive && ! d.slipHeld()) d.endSlip (false); }
        if (! scratching && jd != 0 && ! d.playing) d.pos = jlimit (0.0, (double) t->frames, d.pos + jd);   // to'xtaganda jog = qidirish

        const bool rev = d.reverse.load() || d.revPad;
        const bool key = d.keyLock.load() && ! scratching && std::abs (ratio * (1 + corr) - 1.0) > 0.002;
        const double bl = d.beatLen();
        float pk = 0;
        auto* L = out.getWritePointer (0); auto* R = out.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            double step;
            if (scratching)
            {
                const double want = (d.scratchTarget - d.pos) * 0.0035 * (48000.0 / devSr) * 8.0;
                d.smRate += (want - d.smRate) * 0.08;
                step = d.smRate;
            }
            else
            {
                double target = d.playing ? base * (rev ? -1.0 : 1.0) * (1.0 + d.bendRate) : 0.0;
                if (d.brakeOn) { d.brake = jmax (0.0, d.brake - 1.0 / (bl / base)); target *= d.brake; }
                d.smRate += (target - d.smRate) * (d.playing || d.brakeOn ? 0.02 : 0.004);   // start / stop yumshoq
                step = d.smRate;
            }
            float l, r; t->frame (d.pos, l, r);
            if (key) { d.keyShift.process (l, r, 1.0 / (ratio * (1 + corr))); }
            // pad fx: trans
            if (d.transOn) { const double b = d.beatsAt (d.pos); const double ph = std::fmod (b / d.transBeats, 1.0); if (ph > 0.5) { l *= 0.02f; r *= 0.02f; } }
            // pad fx: echo (1/2 beat)
            {
                const double dly = jlimit (64.0, (double) d.echo.size - 4, 0.5 * bl / (t->sr / devSr) / jmax (0.25, ratio));
                const float el = d.echo.read (0, dly), er = d.echo.read (1, dly);
                const float inS = d.echoHold ? 1.0f : 0.0f;
                d.echo.write (l * inS + er * 0.62f, r * inS + el * 0.62f);
                l += el * 0.8f; r += er * 0.8f;
            }
            // pad fx: HPF sweep (2 beat)
            if (d.hpfOn)
            {
                d.hpfPhase = jmin (1.0, d.hpfPhase + 1.0 / (2 * bl / jmax (1e-6, std::abs (base))));
                if ((i & 15) == 0) for (auto& f : d.hpf) f.set ((float) (30.0 * std::pow (200.0, d.hpfPhase)), 1.4f, devSr);
                float lp, bp, hp; d.hpf[0].tick (l, lp, bp, hp); l = hp; d.hpf[1].tick (r, lp, bp, hp); r = hp;
            }
            L[i] = l; R[i] = r; pk = jmax (pk, std::abs (l), std::abs (r));

            // pozitsiya
            d.pos += step;
            if (d.slipActive) d.slipPos += d.playing ? base : 0.0;
            if (d.rollOn && d.rollLen > 1) { while (d.pos >= d.rollIn + d.rollLen) d.pos -= d.rollLen; while (d.pos < d.rollIn) d.pos += d.rollLen; }
            else if (d.sliceOn && d.sliceLen > 1) { while (d.pos >= d.sliceIn + d.sliceLen) d.pos -= d.sliceLen; }
            else if (d.loopOn && d.loopOut > d.loopIn)
            {
                const double len = d.loopOut - d.loopIn;
                if (step > 0 && d.pos >= d.loopOut) d.pos -= len;
                else if (step < 0 && d.pos < d.loopIn) d.pos += len;
            }
            if (d.pos >= (double) t->frames) { d.pos = (double) t->frames - 1; d.playing = false; }
            if (d.pos < 0) d.pos = 0;
        }
        d.uiLevel = jmax (pk, d.uiLevel.load() * 0.88f);
        publish (d);
    }
    void publish (Deck& d)
    {
        d.uiPos = d.pos; d.uiPlaying = d.playing; d.uiLoop = d.loopOn; d.uiLoopIn = d.loopIn; d.uiLoopOut = d.loopOut;
        d.uiCue = d.cue; d.uiSync = d.sync; d.uiSlipActive = d.slipActive; d.uiSlipPos = d.slipActive ? d.slipPos : -1.0;
        d.uiBpm = d.tr ? (d.sync && masterBpm > 30 && ! d.uiMaster.load() ? masterBpm : d.effBpm()) : 0.0;
        d.uiPadHeld = d.heldPad; d.uiSlicerStart = d.slicerStart; d.uiLoopBeats = d.loopBeats;
        for (int h = 0; h < numHot; ++h) d.uiHot[h] = d.hot[h];
    }

    // ------------------------------------------------------------- kanal: trim, EQ, color fx, fader
    void processChannel (int ci, AudioBuffer<float>& b, int n)
    {
        auto& c = ch[ci];
        const float tTrim = dbToGain (c.trim.load()), tHi = dbToGain (c.hi.load()), tMid = dbToGain (c.mid.load()), tLo = dbToGain (c.lo.load());
        const float fv = jlimit (0.0f, 1.0f, c.fader.load()), tF = fv * fv * (3 - 2 * fv);
        const float col = c.color.load(); const int ct = colorType.load();
        auto* L = b.getWritePointer (0); auto* R = b.getWritePointer (1);
        const float a = 1.0f / (float) jmax (1, n);
        float pk = 0;
        for (int i = 0; i < n; ++i)
        {
            c.gTrim += (tTrim - c.gTrim) * a * 4; c.gHi += (tHi - c.gHi) * a * 4; c.gMid += (tMid - c.gMid) * a * 4; c.gLo += (tLo - c.gLo) * a * 4;
            c.gFader += (tF - c.gFader) * a * 4; c.colSm += (col - c.colSm) * 0.002f;
            float s[2] = { L[i] * c.gTrim, R[i] * c.gTrim };
            if (std::abs (c.gHi - 1) > 1e-4f || std::abs (c.gMid - 1) > 1e-4f || std::abs (c.gLo - 1) > 1e-4f)
                for (int k = 0; k < 2; ++k)
                {
                    const float lo = c.lpLo.processSample (k, s[k]), rest = c.hpLo.processSample (k, s[k]);
                    const float mid = c.lpHi.processSample (k, rest), hi = c.hpHi.processSample (k, rest);
                    s[k] = lo * c.gLo + mid * c.gMid + hi * c.gHi;
                }
            // COLOR FX (markazda o'chiq)
            const float cv = c.colSm;
            if (std::abs (cv) > 0.02f)
            {
                const float amt = std::abs (cv);
                if (ct == cfFilter)
                {
                    if ((i & 7) == 0)
                        for (auto& f : c.cflt) f.set (cv < 0 ? 18000.0f * std::pow (0.0028f, amt) : 20.0f * std::pow (400.0f, amt), 0.9f + amt * 1.2f, devSr);
                    for (int k = 0; k < 2; ++k) { float lp, bp, hp; c.cflt[k].tick (s[k], lp, bp, hp); s[k] = cv < 0 ? lp : hp; }
                }
                else if (ct == cfSpace)
                {
                    float wl = s[0] * amt, wr = s[1] * amt; c.space.processStereo (&wl, &wr, 1);
                    if (cv > 0) { s[0] += wl * 0.9f; s[1] += wr * 0.9f; } else { s[0] = s[0] * (1 - amt * 0.5f) + wl; s[1] = s[1] * (1 - amt * 0.5f) + wr; }
                }
                else if (ct == cfDubEcho)
                {
                    const double dly = 60.0 / jmax (60.0, masterBpm) * devSr * 0.75;
                    const float el = c.dub.read (0, dly), er = c.dub.read (1, dly);
                    if ((i & 7) == 0) for (auto& f : c.cflt) f.set (cv < 0 ? 900.0f : 2500.0f, 0.8f, devSr);
                    float lp, bp, hp; c.cflt[0].tick (el, lp, bp, hp); const float fl = bp * 1.6f; c.cflt[1].tick (er, lp, bp, hp); const float fr = bp * 1.6f;
                    c.dub.write (s[0] * amt + fr * (0.55f + amt * 0.35f), s[1] * amt + fl * (0.55f + amt * 0.35f));
                    s[0] += el * 0.85f; s[1] += er * 0.85f;
                }
                else if (ct == cfCrush)
                {
                    const int hold = 1 + (int) (amt * 28); const float bits = std::pow (2.0f, 12.0f - amt * 9.0f);
                    if (c.crushCnt++ % hold == 0) { c.crushHold[0] = std::round (s[0] * bits) / bits; c.crushHold[1] = std::round (s[1] * bits) / bits; }
                    s[0] = cv > 0 ? c.crushHold[0] : s[0] * (1 - amt) + c.crushHold[0] * amt; s[1] = cv > 0 ? c.crushHold[1] : s[1] * (1 - amt) + c.crushHold[1] * amt;
                }
                else if (ct == cfNoise)
                {
                    const float nz = (c.rnd.nextFloat() * 2 - 1) * amt * 0.18f;
                    if ((i & 7) == 0) for (auto& f : c.cflt) f.set (cv < 0 ? 600.0f + 6000 * (1 - amt) : 1500.0f + 12000 * amt, 1.0f, devSr);
                    for (int k = 0; k < 2; ++k) { float lp, bp, hp; c.cflt[k].tick (s[k] + nz, lp, bp, hp); s[k] = cv < 0 ? lp : hp + s[k] * (1 - amt); }
                }
            }
            L[i] = s[0] * c.gFader; R[i] = s[1] * c.gFader;
            pk = jmax (pk, std::abs (L[i]), std::abs (R[i]));
        }
        c.uiLevel = jmax (pk, c.uiLevel.load() * 0.88f);
    }

    // ------------------------------------------------------------- BEAT FX
    void processBeatFx (AudioBuffer<float>& b, int n)
    {
        if (! (fxType.load() == bfRoll && fxOn.load()))   // roll buferi doim yoziladi (yoqilganda oxirgi N beat tayyor bo'lsin)
            for (int i = 0; i < n; ++i) fxRoll.write (b.getSample (0, i), b.getSample (1, i));
        const bool on = fxOn.load() || fxRelease.load();
        const float target = fxOn.load() ? 1.0f : 0.0f;
        if (! on && fxWet < 1e-4f && fxType.load() != bfDelay && fxType.load() != bfEcho && fxType.load() != bfPingPong && fxType.load() != bfSpiral && fxType.load() != bfReverb && fxType.load() != bfRoll)
        { fxRollCap = false; return; }
        const int t = fxType.load();
        const double beats = fxBeats[jlimit (0, numFxBeats - 1, fxBeatIdx.load())];
        const double bpm = jmax (50.0, masterBpm), beatSmp = 60.0 / bpm * devSr;
        const float depth = fxDepth.load();
        const bool rel = fxRelease.load();
        auto* L = b.getWritePointer (0); auto* R = b.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            fxWet += (target - fxWet) * 0.0015f;
            float l = L[i], r = R[i], wl = 0, wr = 0;
            const float sendG = rel ? 0.0f : fxWet;
            switch (t)
            {
                case bfDelay: case bfEcho: case bfPingPong: case bfSpiral:
                {
                    double dly = beats * beatSmp;
                    if (t == bfSpiral) { fxLfo += 1.0 / (beatSmp * 4); dly *= 1.0 + 0.04 * std::sin (fxLfo * MathConstants<double>::twoPi); }
                    const float fb = t == bfDelay ? 0.18f + depth * 0.25f : t == bfSpiral ? 0.82f + depth * 0.15f : 0.45f + depth * 0.45f;
                    const float dl = fxDelay.read (0, dly), dr = fxDelay.read (1, dly);
                    if (t == bfPingPong) fxDelay.write ((l + r) * 0.5f * sendG + dr * fb, dl * fb);
                    else fxDelay.write (l * sendG + dl * fb, r * sendG + dr * fb);
                    wl = dl; wr = dr;
                    l += wl * (0.4f + depth * 0.6f); r += wr * (0.4f + depth * 0.6f);
                    break;
                }
                case bfReverb:
                {
                    float a2 = l * sendG * (0.3f + depth), b2 = r * sendG * (0.3f + depth);
                    fxRev.processStereo (&a2, &b2, 1);
                    l = l * (rel ? 0.0f : 1.0f) + a2 * 0.9f; r = r * (rel ? 0.0f : 1.0f) + b2 * 0.9f;
                    break;
                }
                case bfTrans:
                {
                    fxLfo += 1.0 / (beats * beatSmp); if (fxLfo >= 1) fxLfo -= 1;
                    const float g = fxLfo < 0.5 ? 1.0f : 1.0f - depth;
                    l = l * (1 - fxWet) + l * g * fxWet; r = r * (1 - fxWet) + r * g * fxWet;
                    break;
                }
                case bfFilter:
                {
                    fxLfo += 1.0 / (beats * beatSmp * 2); if (fxLfo >= 1) fxLfo -= 1;
                    const float sw = 0.5f + 0.5f * (float) std::sin (fxLfo * MathConstants<double>::twoPi);
                    if ((i & 7) == 0) for (auto& f : fxSvf) f.set (200.0f * std::pow (60.0f, sw), 1.0f + depth * 4, devSr);
                    float lp, bp, hp; fxSvf[0].tick (l, lp, bp, hp); const float fl = lp; fxSvf[1].tick (r, lp, bp, hp); const float fr = lp;
                    l = l * (1 - fxWet) + fl * fxWet; r = r * (1 - fxWet) + fr * fxWet;
                    break;
                }
                case bfFlanger:
                {
                    fxLfo += 1.0 / (beats * beatSmp * 4); if (fxLfo >= 1) fxLfo -= 1;
                    const double dly = (0.6 + 4.0 * (0.5 + 0.5 * std::sin (fxLfo * MathConstants<double>::twoPi))) * devSr / 1000.0;
                    const float ml = fxMod.read (0, dly), mr = fxMod.read (1, dly);
                    fxMod.write (l + ml * (0.3f + depth * 0.6f), r + mr * (0.3f + depth * 0.6f));
                    l = l + ml * fxWet * 0.8f; r = r + mr * fxWet * 0.8f;
                    break;
                }
                case bfPhaser:
                {
                    fxLfo += 1.0 / (beats * beatSmp * 4); if (fxLfo >= 1) fxLfo -= 1;
                    const float fc = 300.0f * std::pow (12.0f, 0.5f + 0.5f * (float) std::sin (fxLfo * MathConstants<double>::twoPi));
                    const float tn = std::tan (MathConstants<float>::pi * fc / (float) devSr), co = (tn - 1) / (tn + 1);
                    float in[2] = { l, r };
                    for (int k = 0; k < 2; ++k)
                    {
                        float x = in[k] + fxPh[k][5] * (0.3f + depth * 0.5f);
                        for (int s = 0; s < 4; ++s) { const float y = co * x + fxPh[k][s]; fxPh[k][s] = x - co * y; x = y; }
                        fxPh[k][5] = x;
                        in[k] = in[k] * (1 - fxWet * 0.5f) + x * fxWet * 0.5f;
                    }
                    l = in[0]; r = in[1];
                    break;
                }
                case bfPitch:
                {
                    float pl = l, pr = r;
                    fxShift.process (pl, pr, std::pow (2.0, (depth * 2 - 1)));   // ±1 oktava
                    l = l * (1 - fxWet) + pl * fxWet; r = r * (1 - fxWet) + pr * fxWet;
                    break;
                }
                case bfRoll:
                {
                    // yoqilganda oxirgi N beat muzlatiladi va aylanadi; o'chganda yozuv davom etadi
                    if (fxOn.load())
                    {
                        if (! fxRollCap)
                        {
                            fxRollCap = true; fxRollPos = 0;
                            fxRollLen = jlimit<int64> (64, fxRoll.size - 8, (int64) (beats * beatSmp));
                            fxRollW = fxRoll.w;
                        }
                        const auto idx = (size_t) ((fxRollW - fxRollLen + fxRollPos + fxRoll.size * 4) & (fxRoll.size - 1));
                        const float rl = fxRoll.b[0][idx], rr = fxRoll.b[1][idx];
                        if (++fxRollPos >= fxRollLen) fxRollPos = 0;
                        l = l * (1 - fxWet) + rl * fxWet; r = r * (1 - fxWet) + rr * fxWet;
                    }
                    else fxRollCap = false;
                    break;
                }
                case bfCrush:
                {
                    const int hold = 1 + (int) (depth * 24); const float bits = std::pow (2.0f, 11.0f - depth * 8.0f);
                    if (crushC++ % hold == 0) { crushH[0] = std::round (l * bits) / bits; crushH[1] = std::round (r * bits) / bits; }
                    l = l * (1 - fxWet) + crushH[0] * fxWet; r = r * (1 - fxWet) + crushH[1] * fxWet;
                    break;
                }
                default: break;
            }
            if (rel && t != bfReverb && (t == bfDelay || t == bfEcho || t == bfPingPong || t == bfSpiral)) { l = wl; r = wr; }
            L[i] = l; R[i] = r;
        }
    }
};
} // namespace azdj
