// =============================================================================
//  AZ MUS — AZ BEAT: beat yaratish treki
//  · Battery tuzilmasi: 4×5 = 20 pad (C1–G2), har padda sample, gain/pan/tune, start/end, attack/decay,
//    reverse, choke guruhi, mute/solo, temp bilan sinxron loop
//  · Xfer Nerve mexanizmi: har pad uchun step-sekvenser (velocity, ratchet), swing, uzunlik 16/32/64,
//    loopni transient bo'yicha 20 padga bo'lish (Slice) + patternni avtomatik yozish, Pattern → MIDI
// =============================================================================
#pragma once
#include <complex>
#include "SampleSync.h"
#include "BeatStyles.h"
#include "Theme.h"
#include "BeatSynth.h"

// AZ BEAT plagini: DEMO / PRO darvozasi va foydalanish statistikasi (AZ MUS ichida — bo'sh)
#if AZ_BEAT_PLUGIN
 #include "AzGate.h"
#else
namespace azgate
{
    inline bool allow (const char*) { return true; }
    inline void track (const char*, int = 1) {}
    inline void trackT (const char*) {}
    inline bool padAllowed (int) { return true; }
    inline bool slotAllowed (int) { return true; }
    inline bool styleAllowed (int) { return true; }
    inline bool synthLayerAllowed (int) { return true; }
    constexpr int freeVariants = 1 << 30;
}
#endif
#define AZ_GATE(f) do { if (! azgate::allow (f)) return; } while (0)

namespace az
{
namespace beat
{
constexpr int numPads = 20, maxSteps = 96, firstNote = 36, numBuses = 4, numLanes = 7;
// Nerve kabi step-lane'lar (velocity alohida — "steps"): har step uchun 0..127
inline const char* laneIds[]   = { "l_cut", "l_res", "l_pitch", "l_pan", "l_gate", "l_late", "l_fx" };
inline const char* laneNames[] = { "cutoff", "resonance", "pitch", "pan", "gate", "late", "fx send" };
inline const int   laneDef[]   = { 127, 0, 64, 64, 127, 0, 0 };
enum Lane { laneCut = 0, laneRes, lanePitch, lanePan, laneGate, laneLate, laneFx };
inline const juce::Identifier PAD ("PAD");
inline const char* rateNames[] = { "1/16", "1/8", "1/32", "1/16T", "1/8T" };
constexpr int numRates = 5;
// AUTO-PAN: tempo bilan sinxron chap-o'ng tebranish (zarblarda)
inline const char* apRateNames[] = { "4 takt", "2 takt", "1 takt", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T" };
inline const double apRateBeats[] = { 16, 8, 4, 2, 1, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0 };
constexpr int numApRates = 9;
inline double rateBeats (int r) { return r == 1 ? 0.5 : r == 2 ? 0.125 : r == 3 ? 0.25 * 2.0 / 3.0 : r == 4 ? 1.0 / 3.0 : 0.25; }

// ---------------------------------------------------------------- metrlar (o'lchov): kataklar soni, guruhlar, sanoq
struct Meter { const char* name; int steps, rate; int groups[8]; int ng; int sub; };   // sub: guruh ichidagi sanoq birligi (2 = 1/8, 4 = 1/4, 3 = triplet)
inline const Meter meters[] = {
    { "4/4",            16, 0, { 4, 4, 4, 4 },          4, 4 },
    { "3/4",            12, 0, { 4, 4, 4 },             3, 4 },
    { "6/8",            12, 0, { 6, 6 },                2, 2 },
    { "5/4",            20, 0, { 4, 4, 4, 4, 4 },       5, 4 },
    { "7/8 (2+2+3)",    14, 0, { 4, 4, 6 },             3, 2 },
    { "9/8 (2+2+2+3)",  18, 0, { 4, 4, 4, 6 },          4, 2 },
    { "12/8",           24, 0, { 6, 6, 6, 6 },          4, 2 },
    { "7/4",            28, 0, { 4, 4, 4, 4, 4, 4, 4 }, 7, 4 },
    { "4/4 triol (1/8T)",  12, 4, { 3, 3, 3, 3 },       4, 3 },
    { "4/4 triol (1/16T)", 24, 3, { 6, 6, 6, 6 },       4, 3 },
};
constexpr int numMeters = (int) std::size (meters);
// step turi: 3 = takt boshi, 2 = guruh (zarb) boshi, 1 = ikkinchi darajali (1/8), 0 = mayda
inline int stepLevel (int meter, int s)
{
    const auto& m = meters[juce::jlimit (0, numMeters - 1, meter)];
    const int sb = ((s % m.steps) + m.steps) % m.steps;
    if (sb == 0) return 3;
    int acc = 0;
    for (int g = 0; g < m.ng; ++g) { if (sb == acc) return 2; if (sb < acc + m.groups[g]) { const int in = sb - acc; return (m.sub == 3 ? false : in % 2 == 0) ? 1 : 0; } acc += m.groups[g]; }
    return 0;
}
// sanoq yorlig'i: 4/4 -> "1 e & a 2 ..."; 6/8 -> "1 & 2 & 3 & 4 ..."; triol -> "1 ta ta 2 ..."
inline juce::String countLabel (int meter, int s)
{
    const auto& m = meters[juce::jlimit (0, numMeters - 1, meter)];
    const int sb = ((s % m.steps) + m.steps) % m.steps;
    if (m.sub == 3) { const int per = m.steps / m.ng; return sb % per == 0 ? juce::String (sb / per + 1) : juce::String ((m.steps == 24 && sb % 2 == 1) ? "" : "ta"); }
    if (m.sub == 2) return sb % 2 == 0 ? juce::String (sb / 2 + 1) : juce::String ("&");
    const char* q[] = { "", "e", "&", "a" };
    return sb % 4 == 0 ? juce::String (sb / 4 + 1) : juce::String (q[sb % 4]);
}
inline float stepImportance (int meter, int s)
{
    switch (stepLevel (meter, s)) { case 3: return 1.0f; case 2: return 0.8f; case 1: return 0.5f; default: return 0.28f; }
}
// groove shablonlari: har step uchun kechikish (step ulushi) va velocity koeffitsienti
struct Groove { const char* name; int cycle; float off[6]; float vel[6]; };
inline const Groove grooves[] = {
    { "1/16 SW",          4, { 0, 0.33f, 0, 0.33f },             { 1, 0.78f, 0.92f, 0.8f } },
    { "1/8 SW",           4, { 0, 0.16f, 0.33f, 0.2f },          { 1, 0.85f, 0.85f, 0.8f } },
    { "Shuffle",          4, { 0, 0.5f, 0, 0.5f },               { 1, 0.7f, 0.95f, 0.7f } },
    { "Latino (push)",    4, { 0, -0.1f, 0.12f, -0.06f },        { 1, 0.72f, 0.9f, 0.78f } },
    { "Afro 6/8 (lilt)",  6, { 0, 0.14f, -0.05f, 0.1f, 0, 0.12f }, { 1, 0.74f, 0.86f, 0.8f, 0.95f, 0.76f } },
    { "MPC 58%",          4, { 0, 0.16f, 0, 0.16f },             { 1, 0.88f, 0.95f, 0.88f } },
};
constexpr int numGrooves = (int) std::size (grooves);

struct PadRT
{
    std::shared_ptr<const juce::AudioBuffer<float>> sample; double sampleRate = 48000;
    float gain = 1, pan = 0, tune = 0, start = 0, end = 1, attackMs = 0, decayMs = 30, delayMs = 0;
    float holdMs = 0, envDecMs = 0, sustain = 1;   // Battery amp envelope: Attack - Hold - Decay - Sustain (Release = decayMs, bo'lak oxirida)
    bool reverse = false, mute = false, solo = false; int choke = 0;
    float apDepth = 0; double apRate = 1; int apShape = 0;                     // AUTO-PAN (0 = o'chiq)
    // Battery: pitch envelope va filtr/EQ, chiqish shinasi
    float peAmt = 0, peD1 = 60, peBrk = 0.3f, peD2 = 300;
    int fType = 0, fSlope = 1; float fCut = 20000, fRes = 0.1f, fGain = 0;   // fType: 0 o'chiq, 1 LP, 2 HP, 3 BP; fSlope: 0=1P,1=2P,2=4P
    int bus = 0;                                                                // 0 = Master, 1..4 = Bus
    bool kick = false;                                                          // AZ SYNTH: sidechain va bass qulfi uchun
    juce::uint8 steps[maxSteps] {}, ratchet[maxSteps] {};
    juce::uint8 lane[numLanes][maxSteps] {};
};
struct Snapshot
{
    PadRT pads[numPads];
    bool seqOn = true, anySolo = false; int length = 16, rate = 0; float swing = 0, master = 1;
    int meter = 0, grooveType = 0; float groove = 0, simplify = 0, speed = 1; bool trigMode = false, latch = true;
    float busGain[numBuses] { 1, 1, 1, 1 }, fxReturn = 0.35f;
    float width = 1; bool bassMono = false;                                    // master imager
};

// ---------------------------------------------------------------- standart kit (sintez qilingan, birinchi ishga tushishda)
inline juce::File defaultKitFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AZ MUS").getChildFile ("AZ BEAT Kit");
}
inline juce::Array<juce::File> ensureDefaultKit()
{
    auto dir = defaultKitFolder(); dir.createDirectory();
    const char* names[] = { "Kick", "Snare", "Clap", "Closed Hat", "Open Hat", "Rim", "Tom Low", "Tom High",
                            "808", "Shaker", "Crash", "Perc", "Snap", "Kick 2", "Snare 2", "Ride",
                            "Conga", "Cowbell", "Tambourine", "FX Zap" };
    juce::Array<juce::File> files;
    juce::Random rnd (7);
    for (int p = 0; p < numPads; ++p)
    {
        auto f = dir.getChildFile (juce::String (p + 1).paddedLeft ('0', 2) + " " + names[p] + ".wav");
        files.add (f);
        if (f.existsAsFile()) continue;
        const int sr = 48000; const double dur = p == 4 || p == 10 || p == 15 ? 1.1 : p == 8 ? 1.4 : p == 19 ? 0.9 : 0.6;
        const int n = (int) (dur * sr);
        juce::AudioBuffer<float> b (2, n); b.clear();
        double ph = 0; float lp = 0, hp = 0, prev = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / sr; float v = 0;
            const float noise = rnd.nextFloat() * 2 - 1;
            hp = 0.92f * (hp + noise - prev); prev = noise;          // yuqori chastota shovqini
            lp += 0.25f * (noise - lp);
            switch (p)
            {
                case 0: case 13: { const double f = (p == 0 ? 48 : 56) + 140 * std::exp (-t * 38); ph += f / sr; v = (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t * (p == 0 ? 7 : 11))) + 0.25f * noise * (float) std::exp (-t * 300); break; }
                case 1: case 14: { ph += 190.0 / sr; v = 0.5f * (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t * 30)) + 0.6f * hp * (float) std::exp (-t * (p == 1 ? 16 : 24)); break; }
                case 2:  { const double e = std::exp (-std::fmod (t, 0.012) * 260) * (t < 0.036 ? 1 : 0) + std::exp (-(t - 0.036) * 18) * (t >= 0.036 ? 1 : 0); v = 0.7f * hp * (float) e; break; }
                case 3:  v = 0.55f * hp * (float) std::exp (-t * 60); break;
                case 4:  v = 0.45f * hp * (float) std::exp (-t * 5); break;
                case 5:  { ph += 1700.0 / sr; v = 0.6f * (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t * 120)) + 0.3f * hp * (float) std::exp (-t * 140); break; }
                case 6: case 7: { const double f = (p == 6 ? 95 : 150) * (1 + 0.5 * std::exp (-t * 25)); ph += f / sr; v = 0.8f * (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t * 9)); break; }
                case 8:  { const double f = 49 * (1 + 0.6 * std::exp (-t * 30)); ph += f / sr; v = (float) std::tanh (1.6 * std::sin (juce::MathConstants<double>::twoPi * ph)) * (float) std::exp (-t * 2.2) * 0.8f; break; }   // G1 808
                case 9:  v = 0.4f * hp * (float) (std::sin (juce::MathConstants<double>::pi * juce::jmin (1.0, t / 0.08)) * std::exp (-t * 25)); break;
                case 10: v = 0.4f * (hp + 0.3f * noise) * (float) std::exp (-t * 3.2); break;
                case 11: { ph += 520.0 / sr; v = 0.6f * (float) (std::sin (juce::MathConstants<double>::twoPi * ph + 2 * std::sin (juce::MathConstants<double>::twoPi * 760 * t)) * std::exp (-t * 40)); break; }
                case 12: v = 0.8f * hp * (float) std::exp (-t * 90); break;
                case 15: { ph += 3200.0 / sr; v = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * ph) * (float) std::exp (-t * 4) + 0.25f * hp * (float) std::exp (-t * 6); break; }
                case 16: { const double f = 210 * (1 + 0.25 * std::exp (-t * 40)); ph += f / sr; v = 0.75f * (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t * 14)); break; }   // conga
                case 17: { const double a1 = std::fmod (t * 540, 1.0) < 0.5 ? 1 : -1, a2 = std::fmod (t * 800, 1.0) < 0.5 ? 1 : -1; v = 0.22f * (float) ((a1 + a2) * std::exp (-t * 12)); break; }   // cowbell
                case 18: v = 0.5f * hp * (float) (std::exp (-std::fmod (t, 0.045) * 70) * std::exp (-t * 7)); break;   // tambourine
                case 19: { const double f = 2400 * std::exp (-t * 7) + 60; ph += f / sr; v = 0.5f * (float) (std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t * 4)); break; }   // zap

                default: break;
            }
            v = juce::jlimit (-1.0f, 1.0f, v * 0.9f);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        juce::WavAudioFormat wav;
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0)))
            w->writeFromAudioSampleBuffer (b, 0, n);
    }
    return files;
}

// ---------------------------------------------------------------- transient bo'yicha bo'lish (Slice)
inline juce::Array<double> detectOnsets (const juce::AudioBuffer<float>& b, double sr, int maxSlices)
{
    const int hop = (int) (sr * 0.005), win = hop * 2;
    std::vector<double> env;
    for (int s = 0; s + win < b.getNumSamples(); s += hop)
    {
        double sum = 0; for (int c = 0; c < b.getNumChannels(); ++c) { auto* d = b.getReadPointer (c, s); for (int i = 0; i < win; ++i) sum += d[i] * d[i]; }
        env.push_back (10 * std::log10 (juce::jmax (1e-12, sum / (win * b.getNumChannels()))));
    }
    juce::Array<double> on; on.add (0.0);
    const int minGap = (int) (0.07 / 0.005);
    int last = 0;
    for (int i = 4; i < (int) env.size(); ++i)
    {
        double before = -200; for (int k = 2; k <= 4; ++k) before = juce::jmax (before, env[(size_t) i - (size_t) k]);
        if (env[(size_t) i] > -45 && env[(size_t) i] - before > 6.0 && i - last > minGap) { on.add (i * 0.005); last = i; }
    }
    // juda ko'p bo'lsa: eng kuchli o'tishlarni qoldiramiz (bir tekis tanlash)
    while (on.size() > maxSlices)
    {
        int best = 1; double bg = 1e9;
        for (int i = 1; i < on.size(); ++i) if (on[i] - on[i - 1] < bg) { bg = on[i] - on[i - 1]; best = i; }
        on.remove (best);
    }
    return on;
}
} // namespace beat

// =============================================================================  AZ BEAT plagini
class AzBeatPlugin : public te::Plugin, private juce::Timer
{
public:
    static const char* getPluginName() { return "AZ BEAT"; }
    static inline const char* xmlTypeName = "azbeat";

    explicit AzBeatPlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        for (int i = 0; i < beat::numPads; ++i) { pad (i); padPos[i] = -1.0f; }
        if (! state.hasProperty ("seqOn")) { state.setProperty ("seqOn", true, nullptr); state.setProperty ("length", 16, nullptr); state.setProperty ("rate", 0, nullptr);
                                             state.setProperty ("swing", 0.0, nullptr); state.setProperty ("master", 0.0, nullptr); }
        synthEng.runInsert = [this] (int l, float* a, float* b, int n) { processInserts (l, a, b, n); };
        rebuildAll();
        startTimerHz (12);
    }
    ~AzBeatPlugin() override
    {
        stopTimer(); aliveToken.reset();
        for (auto& w : hostWins) w.reset();
        { const juce::ScopedLock sl (hostLock); for (auto& h : hosts) h.reset(); }
        for (auto& h : hostCur) h.reset();
        for (auto& a : insWins) for (auto& w : a) w.reset();
        { const juce::ScopedLock sl (hostLock); for (auto& a : insHosts) for (auto& h : a) h.reset(); }
        for (auto& a : insCur) for (auto& h : a) h.reset();
        graveyard.clear();
        notifyListenersOfDeletion();
    }

    juce::String getName() const override                 { return getPluginName(); }
    juce::String getPluginType() override                 { return xmlTypeName; }
    juce::String getSelectableDescription() override      { return getName(); }
    bool takesMidiInput() override                        { return true; }
    bool isSynth() override                               { return true; }
    bool producesAudioWhenNoAudioInput() override         { return true; }
    bool noTail() override                                { return false; }
    double getTailLength() const override                 { return 2.0; }
    int getNumOutputChannelsGivenInputs (int) override    { return 2; }
    BusLayout getBusses() const override                  { return BusLayout::singleStereoInOut(); }
    std::unique_ptr<EditorComponent> createEditor() override;

    void initialise (const te::PluginInitialisationInfo& info) override
    {
        outRate = info.sampleRate > 0 ? info.sampleRate : 48000.0; for (auto& v : voices) v.active = false;
        hostBlock = juce::jmax (512, info.blockSizeSamples);
        synthEng.prepare (outRate, juce::jmax (4096, hostBlock));
        {
            const juce::ScopedLock sl (hostLock);
            for (auto& h : hosts) if (h && h->inst) { h->inst->releaseResources(); h->inst->setRateAndBufferSizeDetails (outRate, hostBlock); h->inst->prepareToPlay (outRate, hostBlock);
                                                     if (h->buf.getNumSamples() < hostBlock) h->buf.setSize (h->buf.getNumChannels(), hostBlock); }
        }
        busBuf.setSize (12, juce::jmax (8192, info.blockSizeSamples * 2), false, false, true);
        reverb.setSampleRate (outRate);
        bassA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 120.0f / (float) outRate); sideLp = 0;
        juce::Reverb::Parameters rp; rp.roomSize = 0.62f; rp.damping = 0.45f; rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f; reverb.setParameters (rp); reverb.reset();
    }
    void deinitialise() override {}
    void reset() override { for (auto& v : voices) v.active = false; synthEng.allOff(); for (auto& h : hostCur) if (h) h->allOff = true; }

    // ---- model (ValueTree; xabar oqimida)
    juce::ValueTree pad (int i)
    {
        for (auto c : state) if (c.hasType (beat::PAD) && (int) c["idx"] == i) return c;
        juce::ValueTree p (beat::PAD);
        p.setProperty ("idx", i, nullptr); p.setProperty ("file", "", nullptr); p.setProperty ("name", "", nullptr);
        for (auto [k, v] : std::initializer_list<std::pair<const char*, double>> { { "gain", 0 }, { "pan", 0 }, { "tune", 0 }, { "fine", 0 }, { "start", 0 }, { "end", 1 }, { "attack", 0 }, { "decay", 30 }, { "delay", 0 },
                                                                                   { "hold", 0 }, { "env_dec", 0 }, { "sustain", 1 } })
            p.setProperty (k, v, nullptr);
        for (auto k : { "reverse", "mute", "solo", "sync", "norm" }) p.setProperty (k, false, nullptr);
        p.setProperty ("choke", 0, nullptr);
        for (auto [k, v] : std::initializer_list<std::pair<const char*, double>> { { "pe_amt", 0 }, { "pe_d1", 60 }, { "pe_brk", 0.3 }, { "pe_d2", 300 },
                                                                                    { "f_type", 0 }, { "f_slope", 1 }, { "f_cut", 20000 }, { "f_res", 0.1 }, { "f_gain", 0 }, { "bus", 0 } })
            p.setProperty (k, v, nullptr);
        p.setProperty ("steps", juce::String::repeatedString ("0,", beat::maxSteps), nullptr);
        p.setProperty ("ratchet", juce::String::repeatedString ("1,", beat::maxSteps), nullptr);
        state.addChild (p, -1, nullptr);
        return p;
    }
    static juce::Array<int> intList (const juce::String& s, int def)
    {
        juce::Array<int> r; for (auto& t : juce::StringArray::fromTokens (s, ",", {})) if (t.isNotEmpty()) r.add (t.getIntValue());
        while (r.size() < beat::maxSteps) r.add (def);
        return r;
    }
    static juce::String listString (const juce::Array<int>& a) { juce::String s; for (int i = 0; i < beat::maxSteps; ++i) s << juce::String (a[i]) << ","; return s; }
    int stepVel (int p, int s) { return intList (pad (p)["steps"], 0)[s]; }
    void setStep (int p, int s, int vel, juce::UndoManager* um = nullptr)
    {
        auto a = intList (pad (p)["steps"], 0); a.set (s, juce::jlimit (0, 127, vel)); pad (p).setProperty ("steps", listString (a), um);
    }
    int stepRatchet (int p, int s) { return juce::jlimit (1, 4, intList (pad (p)["ratchet"], 1)[s]); }
    void setRatchet (int p, int s, int r) { auto a = intList (pad (p)["ratchet"], 1); a.set (s, juce::jlimit (1, 4, r)); pad (p).setProperty ("ratchet", listString (a), nullptr); }
    int laneVal (int p, int lane, int s) { auto v = pad (p)[beat::laneIds[lane]]; return v.isVoid() ? beat::laneDef[lane] : juce::jlimit (0, 127, intList (v, beat::laneDef[lane])[s]); }
    void setLane (int p, int lane, int s, int val, juce::UndoManager* u = nullptr)
    {
        auto pv = pad (p); auto cur = pv[beat::laneIds[lane]];
        auto a = cur.isVoid() ? intList ({}, beat::laneDef[lane]) : intList (cur, beat::laneDef[lane]);
        a.set (s, juce::jlimit (0, 127, val)); pv.setProperty (beat::laneIds[lane], listString (a), u);
    }
    int length() const   { return juce::jlimit (1, beat::maxSteps, (int) state["length"]); }
    juce::UndoManager* um() { return getUndoManager(); }

    bool loadSample (int p, const juce::File& f, double startN = 0, double endN = 1)
    {
        if (! f.existsAsFile()) return false;
        auto v = pad (p);
        v.setProperty ("file", f.getFullPathName(), um()); v.setProperty ("name", f.getFileNameWithoutExtension(), um());
        v.setProperty ("start", startN, um()); v.setProperty ("end", endN, um());
        cache.erase (f.getFullPathName());
        rebuildAll();
        return true;
    }
    void clearPad (int p) { auto v = pad (p); v.setProperty ("file", "", um()); v.setProperty ("name", "", um()); }
    void loadDefaultKit (bool withPattern)
    {
        auto files = beat::ensureDefaultKit();
        for (int i = 0; i < beat::numPads; ++i) loadSample (i, files[i]);
        pad (3).setProperty ("choke", 1, nullptr); pad (4).setProperty ("choke", 1, nullptr);   // yopiq/ochiq hat
        if (withPattern)
        {
            const int kick[] = { 0, 6, 10 }, snare[] = { 4, 12 };
            for (int s : kick) setStep (0, s, 115);
            for (int s : snare) setStep (2, s, 110);
            for (int s = 0; s < 16; s += 2) setStep (3, s, s % 4 == 0 ? 100 : 72);
            setStep (4, 14, 90); setStep (3, 15, 60); setRatchet (3, 15, 3);
        }
        state.setProperty ("kit", "AZ Default", nullptr);
        rebuildAll();
    }

    // ---- Slice: loopni transientlar bo'yicha padlarga bo'lib, patternni yozadi
    juce::String sliceLoop (const juce::File& f, double projBpm)
    {
        juce::AudioBuffer<float> b; auto fi = sync::analyse (edit.engine, f, projBpm, &b);
        if (b.getNumSamples() == 0) return juce::String::fromUTF8 ("Faylni o'qib bo'lmadi");
        const double bpm = fi.bpm > 0 ? fi.bpm : projBpm;
        auto on = beat::detectOnsets (b, fi.sampleRate, beat::numPads);
        const double len = (double) b.getNumSamples() / fi.sampleRate;
        const double stepSec = 60.0 / bpm / 4.0;
        const int steps = juce::jlimit (16, beat::maxSteps, (int) std::ceil (len / stepSec / 16.0 - 1e-6) * 16);
        for (int p = 0; p < beat::numPads; ++p) { pad (p).setProperty ("steps", juce::String::repeatedString ("0,", beat::maxSteps), nullptr); clearPad (p); }
        for (int i = 0; i < on.size(); ++i)
        {
            const double a = on[i], z = i + 1 < on.size() ? on[i + 1] : len;
            loadSample (i, f, a / len, z / len);
            pad (i).setProperty ("name", f.getFileNameWithoutExtension().substring (0, 10) + " #" + juce::String (i + 1), nullptr);
            const int st = (int) std::round (a / stepSec);
            if (st < beat::maxSteps) setStep (i, st, 110);
        }
        state.setProperty ("length", steps, nullptr); state.setProperty ("rate", 0, nullptr);
        state.setProperty ("kit", f.getFileNameWithoutExtension() + " (slice)", nullptr);
        rebuildAll();
        return juce::String (on.size()) + juce::String::fromUTF8 (" bo'lak \xc2\xb7 ") + juce::String (bpm, 1) + " BPM" + (fi.bpm > 0 ? "" : juce::String::fromUTF8 (" (loyiha tempi)"));
    }

    // ---- UI'dan pad tinglash (lock-free navbat)
    void previewPad (int p, int vel = 110)
    {
        int s1, n1, s2, n2; uiFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) { uiQueue[(size_t) s1] = p * 1000 + vel; uiFifo.finishedWrite (1); }
    }
    std::atomic<int> playStep { -1 };
    std::atomic<juce::uint32> padHit[beat::numPads] {};
    // ---- DRUM-SEQ (Transfuser): 12 ta pattern sloti, nota bilan tanlash, yozish
    static constexpr int numSlots = 12, trigLo = 24;   // C0..B0
    std::atomic<int> pendingSlot { -1 }, trigHeld { 0 };
    std::atomic<bool> recArm { false };
    // ---- SYNTH: MIDI klaviaturadan jonli chalish va yozish (REC) — tanlangan trekka
    std::atomic<int> synthArm { -1 };
    std::atomic<int> soloRender { -1 };       // trekni alohida render qilish: faqat shu trek chalinadi          // qurollangan trek (-1 — yo'q): MIDI notalar shu trekka boradi
    struct LiveEv { int pitch, vel, off; double at; };   // vel 0 — qo'yib yuborish
    std::array<LiveEv, 256> liveEv {}; int numLive = 0;
    struct RecNote { int part, layer, pitch, vel; double start, len; };
    juce::AbstractFifo noteRecFifo { 512 }; std::array<RecNote, 512> recBuf {};
    std::array<double, 128> heldAt {}; std::array<int, 128> heldVel {}, heldPart {}; std::array<bool, 128> held {};
    std::atomic<int> recAdded { 0 };          // UI: yangi yozilgan notalar soni (qayta chizish uchun)
    void pushRecNote (const RecNote& r)
    {
        int a1, m1, a2, m2; noteRecFifo.prepareToWrite (1, a1, m1, a2, m2);
        if (m1 > 0) recBuf[(size_t) a1] = r; else if (m2 > 0) recBuf[(size_t) a2] = r;
        noteRecFifo.finishedWrite (m1 + m2);
    }
    // yozilgan notalarni trekka qo'shish (xabar oqimida)
    void drainRecNotes()
    {
        int a1, m1, a2, m2; noteRecFifo.prepareToRead (noteRecFifo.getNumReady(), a1, m1, a2, m2);
        if (m1 + m2 == 0) return;
        std::map<std::pair<int, int>, synth::NoteList> add;
        auto take = [&] (const RecNote& r)
        {
            synth::Note n; n.pitch = r.pitch; n.vel = r.vel; n.start = (float) r.start; n.len = (float) juce::jmax (1.0 / 32.0, r.len);
            add[{ r.part, r.layer }].push_back (n);
        };
        for (int i = 0; i < m1; ++i) take (recBuf[(size_t) (a1 + i)]);
        for (int i = 0; i < m2; ++i) take (recBuf[(size_t) (a2 + i)]);
        noteRecFifo.finishedRead (m1 + m2);
        const double loopB = synthBars() * (double) juce::jmax (2, (int) synthTree().getProperty ("bpb", 4));
        for (auto& [k, v] : add)
        {
            if (k.second >= synthTrackCount()) continue;
            auto cur = synthNotes (k.first, k.second);
            for (auto n : v)
            {
                if (n.start + n.len > loopB) n.len = (float) juce::jmax (1.0 / 32.0, loopB - n.start);
                cur.push_back (n);
            }
            std::sort (cur.begin(), cur.end(), [] (const synth::Note& a, const synth::Note& b) { return a.start < b.start; });
            setSynthNotes (k.first, k.second, cur);
        }
        recAdded += m1 + m2;
    }
    int currentSlot() const { return juce::jlimit (0, numSlots - 1, (int) state.getProperty ("patSlot", 0)); }
    juce::ValueTree bank()
    {
        auto b = state.getChildWithName ("BANK");
        if (! b.isValid()) { b = juce::ValueTree ("BANK"); state.addChild (b, -1, nullptr); }
        return b;
    }
    // joriy patternni (barcha padlar: steps, ratchet, lane'lar) ValueTree'ga yig'ish / undan tiklash
    juce::ValueTree capturePattern()
    {
        juce::ValueTree t ("PAT");
        for (int p = 0; p < beat::numPads; ++p)
        {
            auto v = pad (p);
            t.setProperty ("s" + juce::String (p), v["steps"], nullptr); t.setProperty ("r" + juce::String (p), v["ratchet"], nullptr);
            for (auto* l : beat::laneIds) if (v.hasProperty (l)) t.setProperty (juce::String (l) + juce::String (p), v[l], nullptr);
        }
        t.setProperty ("length", length(), nullptr); t.setProperty ("meter", state.getProperty ("meter", 0), nullptr); t.setProperty ("rate", state["rate"], nullptr);
        return t;
    }
    void applyPattern (const juce::ValueTree& t, juce::UndoManager* u)
    {
        for (int p = 0; p < beat::numPads; ++p)
        {
            auto v = pad (p);
            v.setProperty ("steps", t.getProperty ("s" + juce::String (p), juce::String::repeatedString ("0,", beat::maxSteps)), u);
            v.setProperty ("ratchet", t.getProperty ("r" + juce::String (p), juce::String::repeatedString ("1,", beat::maxSteps)), u);
            for (auto* l : beat::laneIds) { const auto k = juce::String (l) + juce::String (p); if (t.hasProperty (k)) v.setProperty (l, t[k], u); else v.removeProperty (l, u); }
        }
        if (t.hasProperty ("length")) { state.setProperty ("length", t["length"], u); state.setProperty ("meter", t["meter"], u); state.setProperty ("rate", t["rate"], u); }
    }
    static bool patternHasNotes (const juce::ValueTree& t)
    {
        for (int p = 0; p < beat::numPads; ++p) for (auto v : intList (t.getProperty ("s" + juce::String (p)).toString(), 0)) if (v > 0) return true;
        return false;
    }
    bool slotHasNotes (int i)
    {
        if (i == currentSlot()) return patternHasNotes (capturePattern());
        auto t = bank().getChildWithProperty ("i", i);
        return t.isValid() && patternHasNotes (t);
    }
    // slotga o'tish: joriy pattern o'z slotida saqlanadi, yangisi yuklanadi (bo'sh slot — bo'sh pattern)
    void selectSlot (int i, juce::UndoManager* u = nullptr)
    {
        i = juce::jlimit (0, numSlots - 1, i);
        const int cur = currentSlot();
        if (i == cur) return;
        auto b = bank();
        auto save = capturePattern(); save.setProperty ("i", cur, nullptr);
        if (auto old = b.getChildWithProperty ("i", cur); old.isValid()) b.removeChild (old, nullptr);
        b.addChild (save, -1, nullptr);
        auto t = b.getChildWithProperty ("i", i);
        if (t.isValid()) applyPattern (t, u);
        else { juce::ValueTree empty ("PAT"); empty.setProperty ("length", length(), nullptr); empty.setProperty ("meter", state.getProperty ("meter", 0), nullptr); empty.setProperty ("rate", state["rate"], nullptr); applyPattern (empty, u); }
        state.setProperty ("patSlot", i, u);
        rebuildAll();
    }
    void pushRec (int step, int p, int vel)
    {
        int s1, n1, s2, n2; recFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) { recQueue[(size_t) s1] = step * 100000 + p * 1000 + juce::jlimit (1, 127, vel); recFifo.finishedWrite (1); }
    }
    // metr tanlash: kataklar soni, tezlik (rate) va uzunlik (taktlar)
    void setMeter (int m, int bars, juce::UndoManager* u)
    {
        m = juce::jlimit (0, beat::numMeters - 1, m); bars = juce::jlimit (1, 4, bars);
        const auto& me = beat::meters[m];
        while (me.steps * bars > beat::maxSteps && bars > 1) --bars;
        state.setProperty ("meter", m, u); state.setProperty ("rate", me.rate, u); state.setProperty ("length", me.steps * bars, u);
    }
    // ritm kutubxonasidan uslub qo'yish (metr, groove va pattern)
    void applyStyle (int i, juce::UndoManager* u)
    {
        if (i < 0 || i >= beat::numStyles) return;
        const auto& st = beat::styles[i];
        setMeter (st.meter, 1, u);
        for (int p = 0; p < beat::numPads; ++p)
        {
            auto v = pad (p);
            v.setProperty ("steps", juce::String::repeatedString ("0,", beat::maxSteps), u);
            v.setProperty ("ratchet", juce::String::repeatedString ("1,", beat::maxSteps), u);
        }
        for (auto& r : st.rows)
        {
            if (r.pat == nullptr) break;
            const juce::String pat (r.pat);
            for (int k = 0; k < pat.length() && k < beat::maxSteps; ++k)
            {
                const char c = (char) pat[k];
                if (const int v = beat::patChar (c); v > 0) { setStep (r.pad, k, v, u); if (c == '2' || c == '3') setRatchet (r.pad, k, c - '0'); }
            }
        }
        state.setProperty ("grooveType", st.groove, u); state.setProperty ("groove", st.grooveAmt, u);
        state.setProperty ("styleName", juce::String (st.cat) + " / " + st.name, u);
        rebuildAll();
    }
    int bars() const { const auto& me = beat::meters[juce::jlimit (0, beat::numMeters - 1, (int) state.getProperty ("meter", 0))]; return juce::jmax (1, (int) std::round ((double) length() / me.steps)); }

    // ---- audio
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) return;
        auto& out = *fc.destBuffer;
        const int s0 = fc.bufferStartSample, n = fc.bufferNumSamples;
        for (int c = 0; c < out.getNumChannels(); ++c) out.clear (c, s0, n);
        std::shared_ptr<const beat::Snapshot> sn;
        { const juce::SpinLock::ScopedTryLockType l (snapLock); if (l.isLocked()) sn = snap; }
        if (sn == nullptr) return;
        // UI tinglash
        {
            int a1, m1, a2, m2; const int ready = uiFifo.getNumReady(); uiFifo.prepareToRead (ready, a1, m1, a2, m2);
            for (int i = 0; i < m1; ++i) trigger (*sn, uiQueue[(size_t) (a1 + i)] / 1000, uiQueue[(size_t) (a1 + i)] % 1000, 0);
            for (int i = 0; i < m2; ++i) trigger (*sn, uiQueue[(size_t) (a2 + i)] / 1000, uiQueue[(size_t) (a2 + i)] % 1000, 0);
            uiFifo.finishedRead (m1 + m2);
        }
        // MIDI kirish (C1 = pad 1)
        if (fc.bufferForMidiMessages != nullptr)
        {
            if (fc.bufferForMidiMessages->isAllNotesOff) for (auto& v : voices) v.releasing = true;
            const int arm = synthArm.load();
            for (auto& m : *fc.bufferForMidiMessages)
            {
                const int nn = m.getNoteNumber();
                if (arm >= 0 && (m.isNoteOn() || m.isNoteOff()))   // SYNTH trek qurollangan: klaviatura shu trekni chaladi
                {
                    if (numLive < (int) liveEv.size())
                        liveEv[(size_t) numLive++] = { nn, m.isNoteOn() ? (int) m.getVelocity() : 0,
                                                       juce::jlimit (0, n - 1, juce::roundToInt ((m.getTimeStamp() + fc.midiBufferOffset) * outRate)), 0.0 };
                    continue;
                }
                if (nn >= trigLo && nn < trigLo + numSlots)   // Transfuser: nota diapazoni patternni tanlaydi (C0..B0)
                {
                    if (m.isNoteOn()) { pendingSlot = nn - trigLo; trigHeld = trigHeld.load() + 1; }
                    else if (m.isNoteOff()) trigHeld = juce::jmax (0, trigHeld.load() - 1);
                    continue;
                }
                if (m.isNoteOn())
                {
                    const int p = nn - beat::firstNote;
                    if (p >= 0 && p < beat::numPads)
                    {
                        const int off = juce::jlimit (0, n - 1, juce::roundToInt ((m.getTimeStamp() + fc.midiBufferOffset) * outRate));
                        trigger (*sn, p, m.getVelocity(), off + juce::jmax (0, (int) (sn->pads[p].delayMs * 0.001 * outRate)));
                        if (recArm.load() && fc.isPlaying)   // ● yozish: urilgan pad eng yaqin stepga yoziladi
                        {
                            const double bpm = bpmCache.load(), rbr = beat::rateBeats (sn->rate) / juce::jmax (0.25f, sn->speed);
                            const double at = fc.editTime.getStart().inSeconds() * bpm / 60.0 + off / outRate * bpm / 60.0;
                            const int idx = (int) ((((long) std::llround (at / rbr)) % sn->length + sn->length) % sn->length);
                            pushRec (idx, p, m.getVelocity());
                        }
                    }
                }
            }
        }
        // ichki sekvenser (Nerve)
        const bool trigOk = ! sn->trigMode || sn->latch || trigHeld.load() > 0;
        if (sn->seqOn && fc.isPlaying && trigOk)
        {
            const double bpm = bpmCache.load();
            const double b0 = fc.editTime.getStart().inSeconds() * bpm / 60.0, b1 = fc.editTime.getEnd().inSeconds() * bpm / 60.0;
            const double rb = beat::rateBeats (sn->rate) / juce::jmax (0.25f, sn->speed);
            const int L = sn->length;
            const double maxShift = 0.25 * bpm / 60.0 + beat::rateBeats (sn->rate);   // delay +-250 ms + late
            if (b1 > b0)
            {
                for (long k = (long) std::floor ((b0 - maxShift) / rb) - 1; ; ++k)
                {
                    const double base = k * rb;
                    if (base >= b1 + maxShift) break;
                    if (base < 0) continue;
                    const int idx = (int) (((k % L) + L) % L);
                    const bool trip = sn->rate >= 3;
                    const double swing = (! trip && idx % 2 == 1) ? sn->swing * rb * 0.5 : 0.0;
                    const auto& gv = beat::grooves[sn->grooveType];
                    const int gi = idx % gv.cycle;
                    const double grooveOff = sn->groove * gv.off[gi] * rb;
                    const float grooveVel = 1.0f + (gv.vel[gi] - 1.0f) * sn->groove;
                    const float imp = beat::stepImportance (sn->meter, idx);
                    for (int p = 0; p < beat::numPads; ++p)
                    {
                        int vel = sn->pads[p].steps[idx];
                        if (vel == 0) continue;
                        if (sn->simplify > 0.001f && imp * 0.75f + vel / 127.0f * 0.25f < sn->simplify * 0.95f) continue;   // SIMPLIFY: mayda zarblar olib tashlanadi
                        vel = juce::jlimit (1, 127, juce::roundToInt (vel * grooveVel));
                        const int rat = juce::jmax (1, (int) sn->pads[p].ratchet[idx]);
                        for (int r = 0; r < rat; ++r)
                        {
                            const double late = sn->pads[p].lane[beat::laneLate][idx] / 127.0 * rb * 0.5;   // Nerve "late": step'ning yarmigacha
                            const double at = base + swing + grooveOff + late + r * rb / rat + sn->pads[p].delayMs * 0.001 * bpm / 60.0;
                            if (at < b0 || at >= b1) continue;
                            trigger (*sn, p, juce::jmax (1, vel - r * 12), juce::jlimit (0, n - 1, (int) ((at - b0) * 60.0 / bpm * outRate)), idx, rb * 60.0 / bpm);
                        }
                    }
                    if (base >= b0 && base < b1) playStep = idx;
                }
            }
        }
        else if (! fc.isPlaying) playStep = -1;
        {   // AUTO-PAN fazasi: transport yurayotganda takt boshiga bog'liq, to'xtaganda erkin
            const double bpm = bpmCache.load();
            apInc = bpm / 60.0 / outRate;
            apBeat0 = fc.isPlaying ? fc.editTime.getStart().inSeconds() * bpm / 60.0 : apFree;
            apFree += n * apInc;
        }
        runSynth (fc, n);
        render (*sn, out, s0, n);
    }

    void restorePluginStateFromValueTree (const juce::ValueTree& v) override
    {
        state.copyPropertiesFrom (v, nullptr);
        for (int i = state.getNumChildren(); --i >= 0;) if (state.getChild (i).hasType (beat::PAD)) state.removeChild (i, nullptr);
        for (auto c : v) if (c.hasType (beat::PAD)) state.addChild (c.createCopy(), -1, nullptr);
        if (auto sy = v.getChildWithName (SYNTH); sy.isValid())
        {
            for (int l = 0; l < synth::maxLayers; ++l) dropHost (l);   // VST holati loyihadan qayta tiklanadi
            if (auto old = state.getChildWithName (SYNTH); old.isValid()) state.removeChild (old, nullptr);
            state.addChild (sy.createCopy(), -1, nullptr);
        }
        for (int i = 0; i < beat::numPads; ++i) pad (i);
        rebuildAll();
    }

    // kit saqlash / yuklash (.azkit)
    bool saveKit (const juce::File& f) { if (auto x = state.createXml()) return x->writeTo (f); return false; }
    bool loadKit (const juce::File& f)
    {
        auto x = juce::XmlDocument::parse (f); if (! x) return false;
        auto v = juce::ValueTree::fromXml (*x); if (! v.isValid()) return false;
        restorePluginStateFromValueTree (v); state.setProperty ("kit", f.getFileNameWithoutExtension(), nullptr);
        return true;
    }
    void rebuildForTest() { rebuildAll(); }
    double sampleSeconds (int p)
    {
        auto it = cache.find (pad (p)["file"].toString());
        return it != cache.end() && it->second.buf ? it->second.buf->getNumSamples() / it->second.sr : 0.0;
    }
    std::shared_ptr<const juce::AudioBuffer<float>> sampleOf (int p, double& sr)
    {
        const juce::String file = pad (p)["file"];
        if (file.isEmpty()) return {};
        if (cache.find (file) == cache.end() || cache[file].buf == nullptr) rebuildAll();
        auto it = cache.find (file);
        if (it == cache.end()) return {};
        sr = it->second.sr; return it->second.buf;
    }

    // =====================================================================  AZ SYNTH (xabar oqimi)
    static inline const juce::Identifier SYNTH { "SYNTH" }, SLAYER { "SLAYER" };
    juce::ValueTree synthTree()
    {
        auto t = state.getChildWithName (SYNTH);
        if (! t.isValid())
        {
            t = juce::ValueTree (SYNTH);
            t.setProperty ("genre", -1, nullptr); t.setProperty ("key", 9, nullptr); t.setProperty ("mode", 0, nullptr); t.setProperty ("mood", 0, nullptr);
            t.setProperty ("seed", 1, nullptr); t.setProperty ("prog", "0,5,2,6", nullptr); t.setProperty ("songMode", false, nullptr);
            t.setProperty ("preview", 1, nullptr); t.setProperty ("enabled", true, nullptr); t.setProperty ("sel", 0, nullptr); t.setProperty ("autoKey", true, nullptr);
            state.addChild (t, -1, nullptr);
        }
        return t;
    }
    juce::ValueTree synthLayer (int l)
    {
        auto t = synthTree();
        for (auto c : t) if (c.hasType (SLAYER) && (int) c["idx"] == l) return c;
        juce::ValueTree c (SLAYER);
        const int pr = l < synth::numLayers ? l : synth::lKeys;
        c.setProperty ("idx", l, nullptr);
        if (l >= synth::numLayers) c.setProperty ("role", -1, nullptr);
        applyPresetTo (c, synth::firstPresetOf (pr), nullptr);
        c.setProperty ("level", synth::defaultLevelDb[pr], nullptr);
        for (auto k : { "mute", "solo", "human" }) c.setProperty (k, false, nullptr);
        for (auto k : { "on", "lock", "groove" }) c.setProperty (k, true, nullptr);
        c.setProperty ("sidechain", pr == synth::lBass || pr == synth::lPad ? 0.35 : 0.15, nullptr);
        t.addChild (c, -1, nullptr);
        return c;
    }
    // ---- treklar: 6 asosiy (Bass ... Keys) + foydalanuvchi qo'shganlari (maks. 16)
    int synthTrackCount() { return juce::jlimit (synth::numLayers, synth::maxLayers, (int) synthTree().getProperty ("tracks", synth::numLayers)); }
    int synthRole (int l) { return l < synth::numLayers ? l : juce::jlimit (-1, synth::numLayers - 1, (int) synthLayer (l).getProperty ("role", -1)); }
    int synthSource (int l) { return juce::jlimit (0, 2, (int) synthLayer (l).getProperty ("src", 0)); }
    juce::String synthTrackName (int l)
    {
        const auto n = synthLayer (l)["name"].toString();
        if (n.isNotEmpty()) return n;
        if (l < synth::numLayers) return juce::String::fromUTF8 (synth::layerNames[l]);
        return "Trek " + juce::String (l + 1);
    }
    static juce::String noteKey (int part, int l) { return "n" + juce::String (part) + "_" + juce::String (l); }
    int addSynthTrack (int role, const juce::String& name)
    {
        auto t = synthTree(); const int l = synthTrackCount();
        if (l >= synth::maxLayers) return -1;
        for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i).hasType (SLAYER) && (int) t.getChild (i)["idx"] >= l) t.removeChild (i, nullptr);
        dropHost (l);
        juce::ValueTree c (SLAYER);
        const int pr = role >= 0 ? role : synth::lKeys;
        c.setProperty ("idx", l, nullptr); c.setProperty ("role", role, nullptr); c.setProperty ("name", name, nullptr);
        applyPresetTo (c, synth::firstPresetOf (pr), nullptr);
        c.setProperty ("level", synth::defaultLevelDb[pr] - 2.0, nullptr);
        for (auto k : { "mute", "solo", "human" }) c.setProperty (k, false, nullptr);
        for (auto k : { "on", "lock", "groove" }) c.setProperty (k, true, nullptr);
        c.setProperty ("sidechain", pr == synth::lBass || pr == synth::lPad ? 0.35 : 0.15, nullptr);
        t.addChild (c, -1, nullptr);
        for (int part = 0; part < synth::numParts; ++part) t.removeProperty (noteKey (part, l), nullptr);
        t.setProperty ("tracks", l + 1, nullptr);
        if (role >= 0) synthGenerateTrack (l);
        return l;
    }
    void removeSynthTrack (int l)
    {
        const int cnt = synthTrackCount();
        if (l < synth::numLayers || l >= cnt) return;
        writeHostStates (state);   // VST effekt holatlari saqlanadi (insertlar qayta yaratiladi)
        dropHost (l);
        {
            const juce::ScopedLock sl (hostLock);
            for (int k = l; k < synth::maxLayers - 1; ++k) hosts[(size_t) k] = std::move (hosts[(size_t) k + 1]);
            hosts[synth::maxLayers - 1].reset();
        }
        for (int k = l; k < synth::maxLayers - 1; ++k) { hostWins[(size_t) k] = std::move (hostWins[(size_t) k + 1]); hostError[(size_t) k] = hostError[(size_t) k + 1]; hostFailed[(size_t) k] = hostFailed[(size_t) k + 1]; }
        hostWins[synth::maxLayers - 1].reset(); hostError[synth::maxLayers - 1] = {}; hostFailed[synth::maxLayers - 1] = {};
        for (int k = l; k < synth::maxLayers; ++k) hostPending[(size_t) k] = {};   // yuklanayotganlari qayta so'raladi
        for (int k = l; k < synth::maxLayers; ++k) for (int s2 = 0; s2 < numIns; ++s2) { dropInsert (k, s2); insFailed[(size_t) k][(size_t) s2] = {}; }   // qayta yaratiladi (holati treeda)
        auto t = synthTree();
        for (int i = t.getNumChildren(); --i >= 0;)
        {
            auto c = t.getChild (i); if (! c.hasType (SLAYER)) continue;
            const int idx = (int) c["idx"];
            if (idx == l) t.removeChild (i, nullptr); else if (idx > l) c.setProperty ("idx", idx - 1, nullptr);
        }
        for (int part = 0; part < synth::numParts; ++part)
        {
            for (int k = l; k < cnt - 1; ++k) t.setProperty (noteKey (part, k), t[noteKey (part, k + 1)], nullptr);
            t.removeProperty (noteKey (part, cnt - 1), nullptr);
        }
        t.setProperty ("tracks", cnt - 1, nullptr);
        if ((int) t["sel"] >= cnt - 1) t.setProperty ("sel", cnt - 2, nullptr);
        edit.getUndoManager().clearUndoHistory();
    }
    // ---- audio sample qatlam manbai sifatida
    std::shared_ptr<const juce::AudioBuffer<float>> synthSampleBuffer (const juce::String& file, double& sr)
    {
        if (file.isEmpty()) return {};
        auto& c = cache[file];
        if (c.buf == nullptr)
        {
            auto b = std::make_shared<juce::AudioBuffer<float>>();
            std::unique_ptr<juce::AudioFormatReader> r (edit.engine.getAudioFileFormatManager().readFormatManager.createReaderFor (juce::File (file)));
            if (r) { b->setSize (2, (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 30))); r->read (b.get(), 0, b->getNumSamples(), 0, true, true); c.sr = r->sampleRate; }
            c.buf = b;
        }
        sr = c.sr;
        return c.buf != nullptr && c.buf->getNumSamples() > 0 ? c.buf : nullptr;
    }
    bool setSynthSample (int l, const juce::File& f)
    {
        double sr = 0;
        auto b = synthSampleBuffer (f.getFullPathName(), sr);
        if (b == nullptr) { cache.erase (f.getFullPathName()); return false; }
        const int det = synth::detectRootNote (*b, sr);
        auto c = synthLayer (l);
        c.setProperty ("smp", f.getFullPathName(), nullptr); c.setProperty ("root", det >= 0 ? det : 60, nullptr); c.setProperty ("rootAuto", det >= 0, nullptr);
        c.setProperty ("src", (int) synth::srcSample, nullptr);
        c.setProperty ("cutoff", 14000.0, nullptr); c.setProperty ("reso", 0.1, nullptr); c.setProperty ("attack", 1.0, nullptr);
        c.setProperty ("release", 160.0, nullptr); c.setProperty ("drive", 0.0, nullptr); c.setProperty ("glide", 0.0, nullptr);
        c.setProperty ("oneShot", b->getNumSamples() / sr < 1.2, nullptr);
        c.setProperty ("smpStart", 0.0, nullptr); c.setProperty ("smpEnd", 1.0, nullptr); c.setProperty ("fadeIn", 2.0, nullptr); c.setProperty ("fadeOut", 10.0, nullptr);
        return true;
    }
    void applyPresetTo (juce::ValueTree c, int pi, juce::UndoManager* u)
    {
        const auto& P = synth::presets[juce::jlimit (0, synth::numPresets - 1, pi)];
        c.setProperty ("preset", pi, u);
        c.setProperty ("cutoff", P.cutoff, u); c.setProperty ("reso", P.reso, u); c.setProperty ("attack", P.a * 1000.0, u); c.setProperty ("release", P.r * 1000.0, u);
        c.setProperty ("glide", P.glide * 1000.0, u); c.setProperty ("drive", P.drive, u); c.setProperty ("width", P.width, u);
    }
    // terilgan beat tahlili (kick / snare / hat joylari, swing, kick tembri)
    std::vector<float> analyseBeatCached()
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (now - kickCacheAt > 700) { kickCache = analyseBeat (false).kicks; kickCacheAt = now; }
        return kickCache;
    }
    synth::BeatInfo analyseBeat (bool full = true)
    {
        synth::BeatInfo b;
        b.bpm = edit.tempoSequence.getTempo (0)->getBpm();
        const int meter = juce::jlimit (0, beat::numMeters - 1, (int) state.getProperty ("meter", 0));
        const double rb = beat::rateBeats ((int) state["rate"]);
        const auto& me = beat::meters[meter];
        b.bpb = juce::jmax (2, juce::roundToInt (me.steps * beat::rateBeats (me.rate)));
        b.swing = (float) (double) state["swing"];
        const int L = length();
        auto role = [this] (int p)
        {
            auto n = (pad (p)["name"].toString() + " " + juce::File (pad (p)["file"].toString()).getFileNameWithoutExtension()).toLowerCase();
            if (n.contains ("kick") || n.contains ("bd ") || n.contains ("bass drum")) return 1;
            if (n.contains ("snare") || n.contains ("clap") || n.contains ("rim") || n.contains ("snap")) return 2;
            if (n.contains ("hat") || n.contains ("shaker") || n.contains ("hh") || n.contains ("ride") || n.contains ("tamb")) return 3;
            return 0;
        };
        int hatCount = 0;
        for (int p = 0; p < beat::numPads; ++p)
        {
            const int r = role (p); if (r == 0) continue;
            for (int st = 0; st < L; ++st)
            {
                if (stepVel (p, st) <= 0) continue;
                const double at = st * rb;
                if (at >= b.bpb - 1e-6) { if (r == 3) ++hatCount; continue; }   // faqat birinchi takt joylari
                auto& v = r == 1 ? b.kicks : r == 2 ? b.snares : b.hats;
                v.push_back ((float) at); if (r == 3) ++hatCount;
            }
            if (full && r == 1 && b.kickRoot < 0) { double sr = 0; if (auto buf = sampleOf (p, sr)) b.kickRoot = synth::kickRootFromSample (*buf, sr); }
        }
        auto uniq = [] (std::vector<float>& v) { std::sort (v.begin(), v.end()); v.erase (std::unique (v.begin(), v.end(), [] (float a, float c) { return std::abs (a - c) < 1e-3f; }), v.end()); };
        uniq (b.kicks); uniq (b.snares); uniq (b.hats);
        const double bars = juce::jmax (1.0, L * rb / b.bpb);
        b.hatsPerBar = (int) std::round (hatCount / bars);
        int floor4 = 0; for (auto k : b.kicks) if (std::abs (k - std::round (k)) < 1e-3f) ++floor4;
        b.fourFloor = floor4 >= b.bpb && b.kicks.size() <= (size_t) b.bpb + 1;
        auto has = [] (const std::vector<float>& v, float x) { for (auto y : v) if (std::abs (y - x) < 0.05f) return true; return false; };
        b.dembow = has (b.snares, 0.75f) && has (b.snares, 1.5f) && (has (b.snares, 2.75f) || has (b.snares, 3.5f));
        return b;
    }
    // bitta trek uchun generatsiya (qo'shilgan trek yoki roli o'zgarganda)
    synth::GenParams synthGenParams (const synth::BeatInfo& info)
    {
        auto t = synthTree(); synth::GenParams gp;
        int g = (int) t["genre"]; if (g < 0) g = synth::guessGenre (info);
        gp.genre = juce::jlimit (0, synth::numGenres - 1, g); gp.key = (int) t["key"]; gp.mode = juce::jlimit (0, synth::numModes - 1, (int) t["mode"]);
        gp.mood = juce::jlimit (0, synth::numMoods - 1, (int) t["mood"]); gp.seed = (int) t["seed"]; gp.beat = info;
        if (! (bool) synthLayer (synth::lBass).getProperty ("lock", true)) gp.beat.kicks.clear();
        if (! (bool) synthLayer (synth::lPluck).getProperty ("lock", true)) gp.beat.hats.clear();
        readProg (t, gp);
        gp.bars = synthBars();
        return gp;
    }
    // akkordlar ketma-ketligi (har takt uchun, 16 tagacha): "prog" = "0,5,2,6[,...]"
    static void readProg (const juce::ValueTree& t, synth::GenParams& gp)
    {
        juce::StringArray a; a.addTokens (t["prog"].toString(), ",", ""); a.removeEmptyStrings();
        gp.progLen = juce::jlimit (1, synth::maxProg, a.size());
        if (a.isEmpty()) { gp.progLen = 4; return; }
        for (int i = 0; i < synth::maxProg; ++i) gp.prog[i] = juce::jlimit (0, 6, a[i % gp.progLen].getIntValue());
    }
    // takt soni oshganda akkordlar ro'yxati ham shu uzunlikkacha (takrorlab) kengayadi — har taktni alohida o'zgartirish mumkin
    void extendProg (int bars)
    {
        auto t = synthTree();
        juce::StringArray a; a.addTokens (t["prog"].toString(), ",", ""); a.removeEmptyStrings();
        if (a.isEmpty()) a.addArray ({ "0", "5", "2", "6" });
        const int n = a.size();
        if (n >= bars) return;
        for (int i = n; i < juce::jmin (bars, synth::maxProg); ++i) a.add (a[i % n]);
        t.setProperty ("prog", a.joinIntoString (","), um());
    }
    // notalar maydoni uzunligi (takt): 1, 2, 4, 8, 16
    int synthBars() { const int b = (int) synthTree().getProperty ("bars", synth::loopBars); return b == 1 || b == 2 || b == 8 || b == 16 ? b : 4; }
    void setSynthBars (int nb)
    {
        const int old = synthBars(); if (nb == old || (nb != 1 && nb != 2 && nb != 4 && nb != 8 && nb != 16)) return;
        auto t = synthTree();
        const int bpb = juce::jmax (2, (int) t.getProperty ("bpb", 4));
        const float oldLen = (float) (old * bpb), newLen = (float) (nb * bpb);
        for (int l = 0; l < synthTrackCount(); ++l)
            for (int part = 0; part < synth::numParts; ++part)
            {
                auto v = synth::notesFromString (t[noteKey (part, l)].toString());
                synth::NoteList r;
                if (nb > old) { for (int k = 0; k < nb / old; ++k) for (auto n : v) { n.start += k * oldLen; r.push_back (n); } }   // ko'paytirish: mavjud notalar takrorlanadi
                else for (auto n : v) if (n.start < newLen - 1e-4f) { n.len = juce::jmin (n.len, newLen - n.start); r.push_back (n); }   // kamaytirish: ortiqchasi kesiladi
                t.setProperty (noteKey (part, l), synth::notesToString (r), um());
            }
        t.setProperty ("bars", nb, um());
        if (nb > old) extendProg (nb);
    }
    void synthGenerateTrack (int l) { writeTrackNotes (l, synthGenParams (analyseBeat()), l < synth::numLayers); }
    int synthArp (int l)
    {
        const int a = (int) synthLayer (l).getProperty ("arp", 0);
        return synth::isBassArp (a) || synth::isChordArp (a) ? a : juce::jlimit (0, synth::numArpStyles - 1, a);
    }
    // ---- trek effektlari
    synth::FxParams synthFx (int l) { return synth::fxFromTree (synthLayer (l).getChildWithName ("FX")); }
    void setSynthFx (int l, const synth::FxParams& p)
    {
        auto c = synthLayer (l); auto fx = c.getChildWithName ("FX");
        if (! fx.isValid()) { fx = juce::ValueTree ("FX"); c.addChild (fx, -1, nullptr); }
        synth::fxToTree (p, fx);
    }
    // trek notalari: o'z roli bo'yicha yoki ARP bankidagi usul bilan
    void writeTrackNotes (int l, const synth::GenParams& base, bool sameSeed)
    {
        if (const auto ub = synthLayer (l)["userBank"].toString(); ub.isNotEmpty() && applyUserBank (l, ub)) return;   // foydalanuvchi banki: tonallik / taktga moslab qayta yoziladi
        const int r = synthRole (l), arp = synthArp (l);
        if (r < 0 && arp == 0) return;   // qo'lda chiziladigan trek — tegilmaydi
        auto g2 = base; if (! sameSeed) g2.seed = base.seed * 31 + l * 7;
        g2.arp = arp;
        const int from = synth::isBassArp (arp) ? (int) synth::lBass : synth::isChordArp (arp) ? (int) synth::lPluck : arp > 0 ? (int) synth::lArp : r;
        auto s2 = synth::generate (g2);
        auto t = synthTree();
        for (int part = 0; part < synth::numParts; ++part) t.setProperty (noteKey (part, l), synth::notesToString (s2.notes[part][from]), um());
    }
    // janrga mos beat uslubi (BeatStyles.h): -1 = topilmadi
    static int beatStyleForGenre (int g)
    {
        if (g < 0 || g >= synth::numGenres) return -1;
        for (int i = 0; i < beat::numStyles; ++i) if (juce::String (beat::styles[i].name) == synth::genreBeatStyle[g]) return i;
        return -1;
    }
    // generatsiya: janr/lad/akkord saqlanadi, notalar qatlamlarga yoziladi
    void synthGenerate (bool newSeed, bool keepProg = false)
    {
        auto t = synthTree();
        auto info = analyseBeat();
        int g = (int) t["genre"];
        if (g < 0) { g = synth::guessGenre (info); t.setProperty ("genre", g, nullptr); t.setProperty ("mode", synth::genres[g].mode, nullptr); }
        if ((bool) t.getProperty ("autoKey", true) && info.kickRoot >= 0) t.setProperty ("key", info.kickRoot, nullptr);
        if (newSeed) t.setProperty ("seed", (int) t["seed"] + 1, um());
        synth::GenParams gp;
        gp.genre = g; gp.key = (int) t["key"]; gp.mode = juce::jlimit (0, synth::numModes - 1, (int) t["mode"]);
        gp.mood = juce::jlimit (0, synth::numMoods - 1, (int) t["mood"]); gp.seed = (int) t["seed"]; gp.beat = info;
        if (! (bool) synthLayer (synth::lBass).getProperty ("lock", true)) gp.beat.kicks.clear();
        if (! (bool) synthLayer (synth::lPluck).getProperty ("lock", true)) gp.beat.hats.clear();
        if (keepProg) readProg (t, gp);
        else { gp.progLen = juce::jmax (4, synthBars()); for (int i = 0; i < synth::maxProg; ++i) gp.prog[i] = synth::genres[g].prog[gp.mood][i % 4]; }
        juce::StringArray ps; for (int i = 0; i < gp.progLen; ++i) ps.add (juce::String (gp.prog[i]));
        gp.arp = synthArp (synth::lArp); if (gp.arp >= 100) gp.arp = 0;
        gp.bars = synthBars();
        auto song = synth::generate (gp);
        edit.getUndoManager().beginNewTransaction ("AZ SYNTH");
        t.setProperty ("prog", ps.joinIntoString (","), um());
        t.removeProperty ("progX", um());   // qayta yaratilganda xromatik akkordlar lad akkordlariga qaytadi
        for (int part = 0; part < synth::numParts; ++part)
            for (int l = 0; l < synth::numLayers; ++l)
                t.setProperty ("n" + juce::String (part) + "_" + juce::String (l), synth::notesToString (song.notes[part][l]), um());
        t.setProperty ("bridgeProg", juce::String (song.bridgeProg[0]) + "," + juce::String (song.bridgeProg[1]) + "," + juce::String (song.bridgeProg[2]) + "," + juce::String (song.bridgeProg[3]), um());
        for (int l = 0; l < synthTrackCount(); ++l)
            if (l >= synth::numLayers || (l != synth::lArp && synthArp (l) > 0)) writeTrackNotes (l, gp, l < synth::numLayers);
        t.setProperty ("beatInfo", info.describe(), nullptr); t.setProperty ("bpb", info.bpb, nullptr);
    }
    void synthApplyGenre (int g)
    {
        auto t = synthTree();
        g = juce::jlimit (0, synth::numGenres - 1, g);
        t.setProperty ("genre", g, um()); t.setProperty ("mode", synth::genres[g].mode, um());
        for (int l = 0; l < synth::numLayers; ++l) applyPresetTo (synthLayer (l), synth::genres[g].preset[l], um());
        // beat ham janrga moslashadi (o'chirib qo'yish mumkin: "Beat ham" tugmasi)
        if ((bool) t.getProperty ("beatFollow", true))
            if (const int st = beatStyleForGenre (g); st >= 0 && azgate::styleAllowed (st)) applyStyle (st, um());
        synthGenerate (false);
    }
    // MIDI manba: trek boshqa trekning notalarini chalishi mumkin (bir MIDI ustida boshqa tovush)
    int synthNoteSrc (int l)
    {
        const int f = (int) synthLayer (l).getProperty ("follow", -1);
        return f >= 0 && f < synthTrackCount() && f != l && (int) synthLayer (f).getProperty ("follow", -1) < 0 ? f : l;
    }
    // ---- foydalanuvchi MIDI banklari (barcha loyihalar uchun umumiy; ARP ro'yxatida "Mening banklarim")
    struct UserBank { juce::String name; int key = 0, bars = 4, bpb = 4; juce::StringArray notes; };
    static juce::File userBankFile()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Azimxodjayev Music").getChildFile ("AZ BEAT");
        d.createDirectory(); return d.getChildFile ("midi_banks.json");
    }
    static juce::Array<UserBank> loadUserBanks()
    {
        juce::Array<UserBank> r;
        auto v = juce::JSON::parse (userBankFile());
        if (auto* a = v.getArray())
            for (auto& x : *a)
            {
                UserBank b; b.name = x["name"].toString(); b.key = (int) x["key"]; b.bars = juce::jmax (1, (int) x["bars"]); b.bpb = juce::jmax (2, (int) x["bpb"]);
                if (auto* n = x["notes"].getArray()) for (auto& s2 : *n) b.notes.add (s2.toString());
                if (b.name.isNotEmpty()) r.add (b);
            }
        return r;
    }
    static void saveUserBanks (const juce::Array<UserBank>& banks)
    {
        juce::Array<juce::var> arr;
        for (auto& b : banks)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", b.name); o->setProperty ("key", b.key); o->setProperty ("bars", b.bars); o->setProperty ("bpb", b.bpb);
            juce::Array<juce::var> ns; for (auto& n : b.notes) ns.add (n); o->setProperty ("notes", ns);
            arr.add (juce::var (o));
        }
        userBankFile().replaceWithText (juce::JSON::toString (juce::var (arr)));
    }
    // joriy trek notalarini (barcha bo'limlar) nom bilan bank qilib saqlash
    void saveUserBank (int l, const juce::String& name)
    {
        auto banks = loadUserBanks();
        UserBank b; b.name = name; b.key = (int) synthTree().getProperty ("key", 0); b.bars = synthBars(); b.bpb = juce::jmax (2, (int) synthTree().getProperty ("bpb", 4));
        const int src = synthNoteSrc (l);
        for (int part = 0; part < synth::numParts; ++part) b.notes.add (synthTree()[noteKey (part, src)].toString());
        for (int i = banks.size(); --i >= 0;) if (banks.getReference (i).name == name) banks.remove (i);
        banks.add (b); saveUserBanks (banks);
    }
    // bankni trekka qo'llash: joriy tonallikka transpozitsiya, joriy takt soniga moslash (takrorlash / kesish)
    bool applyUserBank (int l, const juce::String& name)
    {
        for (auto& b : loadUserBanks())
        {
            if (b.name != name) continue;
            int sh = (((int) synthTree().getProperty ("key", 0) - b.key) % 12 + 12) % 12; if (sh > 5) sh -= 12;
            const double bankB = b.bars * b.bpb, curB = synthBars() * juce::jmax (2, (int) synthTree().getProperty ("bpb", 4));
            auto t = synthTree();
            for (int part = 0; part < synth::numParts; ++part)
            {
                const auto src = synth::notesFromString (b.notes[juce::jmin (part, b.notes.size() - 1)]);
                synth::NoteList out;
                for (double off = 0; off < curB - 1e-6; off += bankB)
                    for (auto n : src)
                    {
                        n.start += off; n.pitch = juce::jlimit (0, 127, n.pitch + sh);
                        if (n.start >= curB - 1e-6) continue;
                        n.len = juce::jmin (n.len, (float) (curB - n.start));
                        out.push_back (n);
                    }
                t.setProperty (noteKey (part, l), synth::notesToString (out), um());
            }
            auto c = synthLayer (l); c.setProperty ("userBank", name, nullptr); c.setProperty ("arp", 0, nullptr);
            return true;
        }
        return false;
    }
    synth::NoteList synthNotes (int part, int l) { return synth::notesFromString (synthTree()["n" + juce::String (part) + "_" + juce::String (l)].toString()); }
    void setSynthNotes (int part, int l, const synth::NoteList& v) { synthTree().setProperty ("n" + juce::String (part) + "_" + juce::String (l), synth::notesToString (v), um()); }
    // UI tinglash: nota darhol chalinadi
    void auditionSynth (int layer, int pitch, int vel = 100)
    {
        int a1, m1, a2, m2; synthFifo.prepareToWrite (1, a1, m1, a2, m2);
        const int code = layer * 1000000 + pitch * 1000 + vel;
        if (m1 > 0) synthQueue[(size_t) a1] = code; else if (m2 > 0) synthQueue[(size_t) a2] = code;
        synthFifo.finishedWrite (m1 + m2);
    }
    float synthLayerPeak (int l) const { return juce::jmax (synthEng.layerPeak[l].load(), hostPeak[(size_t) l].load()); }
    double synthPlayBeat() const { return synthBeat.load(); }
    // butun qo'shiq (yoki tanlangan bo'lim) .mid fayl — har qatlam alohida kanal
    juce::File writeSynthMidi (bool wholeSong)
    {
        auto t = synthTree();
        const double bpm = edit.tempoSequence.getTempo (0)->getBpm(); const int bpb = juce::jmax (2, (int) t.getProperty ("bpb", 4));
        constexpr int tpq = 960;
        juce::MidiFile mf; mf.setTicksPerQuarterNote (tpq);
        for (int l = 0; l < synthTrackCount(); ++l)
        {
            if (! azgate::synthLayerAllowed (l)) continue;
            const int role = synthRole (l);
            juce::MidiMessageSequence seq;
            if (l == 0) seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60000000.0 / juce::jmax (20.0, bpm))), 0);
            seq.addEvent (juce::MidiMessage::textMetaEvent (3, synthTrackName (l)), 0);
            double secStart = 0;
            for (int si = 0; si < synth::numSections; ++si)
            {
                const auto& S = synth::sections[si];
                const bool use = wholeSong || si == (int) t["preview"];
                if (use && (role < 0 || (S.mask >> role & 1)))
                {
                    auto notes = synthNotes (S.part, l);
                    const double loopB = synthBars() * bpb, secB = S.bars * bpb;
                    for (double m = 0; m < secB - 1e-6; m += loopB)
                        for (auto& n : notes)
                        {
                            const double st = (wholeSong ? secStart : 0) + m + n.start;
                            if (m + n.start >= secB) continue;
                            seq.addEvent (juce::MidiMessage::noteOn (l % 16 + 1, n.pitch, (juce::uint8) n.vel), st * tpq);
                            seq.addEvent (juce::MidiMessage::noteOff (l % 16 + 1, n.pitch), (st + n.len) * tpq);
                        }
                }
                if (wholeSong) secStart += S.bars * bpb;
            }
            seq.updateMatchedPairs(); seq.sort();
            mf.addTrack (seq);
        }
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AZ BEAT")
                     .getChildFile (juce::String ("AZ SYNTH ") + (wholeSong ? "song" : synth::sections[juce::jlimit (0, synth::numSections - 1, (int) t["preview"])].name) + ".mid");
        f.getParentDirectory().createDirectory(); f.deleteFile();
        juce::FileOutputStream os (f); if (os.openedOk()) mf.writeTo (os);
        return f;
    }

    // =====================================================================  VST instrumentlar (Nexus, Spire, Serum ...) trek ichida
    struct SynthHost
    {
        std::unique_ptr<juce::AudioPluginInstance> inst;
        juce::String key, name;
        juce::AudioBuffer<float> buf;
        juce::MidiBuffer midi;
        struct Off { int pitch = 0; double at = 0; };
        std::array<Off, 512> offs {}; int numOffs = 0;
        float duck = 0; bool allOff = false;
        ~SynthHost() { if (inst) inst->releaseResources(); }
    };
    struct VstEntry { juce::String name, format, id; int kind = 0; };   // kind: 0 — noma'lum, 1 — instrument, 2 — effekt
    juce::AudioPluginFormatManager& pluginFormats()
    {
        if (fmtMgr == nullptr)
        {
            fmtMgr = std::make_unique<juce::AudioPluginFormatManager>();
           #ifdef JUCE_AUDIO_PROCESSORS_HEADLESS_H_INCLUDED
            juce::addDefaultFormatsToManager (*fmtMgr);   // JUCE 8.1+ (AZ MUS dvigateli)
           #else
            fmtMgr->addDefaultFormats();
           #endif
        }
        return *fmtMgr;
    }
    // kompyuterdagi instrumentlar ro'yxati — plaginlar yuklanmaydi (tez va xavfsiz), faqat fayl / komponent nomlari
    const std::vector<VstEntry>& listVstInstruments (bool refresh = false)
    {
        if (! vstList.empty() && ! refresh) return vstList;
        vstList.clear();
        for (auto* f : pluginFormats().getFormats())
        {
            if (! f->canScanForPlugins()) continue;
            const bool au = f->getName() == "AudioUnit";
            for (auto& id : f->searchPathsForPlugins (f->getDefaultLocationsToSearch(), true, false))
            {
                juce::String nm = au ? f->getNameOfPluginFromIdentifier (id) : juce::File (id).getFileNameWithoutExtension();
                if (nm.isEmpty()) nm = id;
                if (nm.startsWithIgnoreCase ("AZ BEAT")) continue;
                int kind = 0;
                if (au) kind = id.contains ("aumu") ? 1 : (id.contains ("aufx") || id.contains ("aumf")) ? 2 : 0;
                else kind = vstKind (id);
                vstList.push_back ({ nm, f->getName(), id, kind });
            }
        }
        std::sort (vstList.begin(), vstList.end(), [] (const VstEntry& a, const VstEntry& b) { return a.name.compareNatural (b.name) < 0; });
        return vstList;
    }
    // VST3 turi: avval plagin ichidagi moduleinfo.json (yangi VST3), bo'lmasa — avval tekshirilgan natija (kesh)
    static juce::File vstKindFile()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Azimxodjayev Music").getChildFile ("AZ BEAT");
        d.createDirectory(); return d.getChildFile ("vst_kinds.json");
    }
    juce::var& vstKindCache() { if (! kindCacheLoaded) { kindCache = juce::JSON::parse (vstKindFile()); if (! kindCache.isObject()) kindCache = new juce::DynamicObject(); kindCacheLoaded = true; } return kindCache; }
    int vstKind (const juce::String& id)
    {
        const juce::File f (id);
        auto mi = f.getChildFile ("Contents").getChildFile ("Resources").getChildFile ("moduleinfo.json");
        if (mi.existsAsFile())
        {
            auto v = juce::JSON::parse (mi);
            bool inst = false, fx = false;
            if (auto* cls = v["Classes"].getArray())
                for (auto& c : *cls)
                    if (c["Category"].toString() == "Audio Module Class")
                        if (auto* sc = c["Sub Categories"].getArray())
                            for (auto& x : *sc) { const auto t = x.toString(); if (t.containsIgnoreCase ("Instrument")) inst = true; if (t.containsIgnoreCase ("Fx")) fx = true; }
            if (inst) return 1;
            if (fx) return 2;
        }
        const auto key = f.getFullPathName() + "|" + juce::String (f.getLastModificationTime().toMilliseconds());
        return (int) vstKindCache().getProperty (key, 0);
    }
    // noma'lum VST3 turlarini fonda aniqlash (har plagin bir marta; qulab tushgani keyingi safar o'tkazib yuboriladi)
    std::atomic<int> kindScanLeft { 0 };
    void classifyUnknownVsts()
    {
        if (kindScanRunning.exchange (true)) return;
        std::vector<juce::String> todo;
        for (auto& e : vstList) if (e.kind == 0 && e.format == "VST3") todo.push_back (e.id);
        if (todo.empty()) { kindScanRunning = false; return; }
        kindScanLeft = (int) todo.size();
        juce::Thread::launch ([this, todo, w = std::weak_ptr<int> (aliveToken)]
        {
            auto pedal = vstKindFile().getSiblingFile ("vst_scanning.txt");
            juce::StringArray crashed; if (pedal.existsAsFile()) crashed.addLines (pedal.loadFileAsString());
            for (auto& id : todo)
            {
                if (w.expired()) return;
                const juce::File f (id);
                const auto key = f.getFullPathName() + "|" + juce::String (f.getLastModificationTime().toMilliseconds());
                int kind = 3;   // 3 — aniqlab bo'lmadi
                if (! crashed.contains (id))
                {
                    pedal.replaceWithText (id);
                    juce::OwnedArray<juce::PluginDescription> d;
                   #if JUCE_PLUGINHOST_VST3
                    juce::VST3PluginFormat vst3; vst3.findAllTypesForFile (d, id);
                   #endif
                    bool inst = false; for (auto* x : d) inst |= x->isInstrument;
                    kind = d.isEmpty() ? 3 : inst ? 1 : 2;
                    pedal.deleteFile();
                }
                juce::MessageManager::callAsync ([this, key, id, kind, w]
                {
                    if (w.expired()) return;
                    if (auto* o = vstKindCache().getDynamicObject()) o->setProperty (key, kind);
                    vstKindFile().replaceWithText (juce::JSON::toString (vstKindCache()));
                    for (auto& e : vstList) if (e.id == id) e.kind = kind;
                    --kindScanLeft;
                });
            }
            kindScanRunning = false;
        });
    }
    // tanlangan fayldan instrument(lar) tavsifi — faqat shu plagin o'qiladi
    juce::OwnedArray<juce::PluginDescription> describePlugin (const juce::String& format, const juce::String& id)
    {
        juce::OwnedArray<juce::PluginDescription> all, r;
        for (auto* f : pluginFormats().getFormats())
            if (format.isEmpty() || f->getName() == format)
                if (f->fileMightContainThisPluginType (id)) f->findAllTypesForFile (all, id);
        for (auto* d : all) if (d->isInstrument) r.add (new juce::PluginDescription (*d));
        if (r.isEmpty()) for (auto* d : all) r.add (new juce::PluginDescription (*d));   // instrument belgisi bo'lmasa ham
        return r;
    }
    juce::OwnedArray<juce::PluginDescription> describeEffect (const juce::String& format, const juce::String& id)
    {
        juce::OwnedArray<juce::PluginDescription> all, r;
        for (auto* f : pluginFormats().getFormats())
            if (format.isEmpty() || f->getName() == format)
                if (f->fileMightContainThisPluginType (id)) f->findAllTypesForFile (all, id);
        for (auto* d : all) if (! d->isInstrument) r.add (new juce::PluginDescription (*d));
        if (r.isEmpty()) for (auto* d : all) r.add (new juce::PluginDescription (*d));
        return r;
    }
    // ---- VST effekt insertlari (har trekda 2 ta, Effect oynasida): AZ effektlaridan oldin
    static constexpr int numIns = 2;
    static juce::String insKey (int s, const char* what) { return "ins" + juce::String (s + 1) + what; }
    void setInsert (int l, int s, const juce::PluginDescription* d)
    {
        auto c = synthLayer (l);
        dropInsert (l, s);
        insFailed[(size_t) l][(size_t) s] = {};
        if (d == nullptr) { c.removeProperty (insKey (s, "Desc"), nullptr); c.removeProperty (insKey (s, "State"), nullptr); c.removeProperty (insKey (s, "Name"), nullptr); }
        else if (auto x = d->createXml())
        {
            c.setProperty (insKey (s, "Desc"), x->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader()), nullptr);
            c.removeProperty (insKey (s, "State"), nullptr); c.setProperty (insKey (s, "Name"), d->name, nullptr); c.setProperty (insKey (s, "Byp"), false, nullptr);
        }
        syncInserts();
    }
    juce::String insertName (int l, int s) { return synthLayer (l)[insKey (s, "Name")].toString(); }
    bool insertBypassed (int l, int s) { return (bool) synthLayer (l)[insKey (s, "Byp")]; }
    void setInsertBypass (int l, int s, bool b) { synthLayer (l).setProperty (insKey (s, "Byp"), b, nullptr); insByp[(size_t) l][(size_t) s] = b; }
    int insertStatus (int l, int s)   // 0 yo'q, 1 yuklanmoqda, 2 tayyor, 3 xato
    {
        if (insertName (l, s).isEmpty()) return 0;
        { const juce::ScopedLock sl (hostLock); if (insHosts[(size_t) l][(size_t) s] && insHosts[(size_t) l][(size_t) s]->inst) return 2; }
        return insFailed[(size_t) l][(size_t) s].isNotEmpty() ? 3 : 1;
    }
    void showInsertWindow (int l, int s)
    {
        std::shared_ptr<SynthHost> h; { const juce::ScopedLock sl (hostLock); h = insHosts[(size_t) l][(size_t) s]; }
        if (h == nullptr || h->inst == nullptr) return;
        auto& w = insWins[(size_t) l][(size_t) s];
        if (w == nullptr)
        {
            w = std::make_unique<HostWindow> (juce::String::fromUTF8 ("AZ BEAT Â· ") + synthTrackName (l) + juce::String::fromUTF8 (" Â· FX ") + juce::String (s + 1) + juce::String::fromUTF8 (" Â· ") + h->name);
            juce::AudioProcessorEditor* ed = h->inst->hasEditor() ? h->inst->createEditorIfNeeded() : nullptr;
            if (ed == nullptr) ed = new juce::GenericAudioProcessorEditor (*h->inst);
            w->setContentOwned (ed, true); w->setResizable (ed->isResizable(), false); w->setAlwaysOnTop (true);
            w->centreWithSize (w->getWidth(), w->getHeight());
        }
        w->setVisible (true); w->toFront (true);
    }
    void dropInsert (int l, int s)
    {
        insWins[(size_t) l][(size_t) s].reset();
        insPending[(size_t) l][(size_t) s] = {};
        std::shared_ptr<SynthHost> old;
        { const juce::ScopedLock sl (hostLock); old = std::move (insHosts[(size_t) l][(size_t) s]); }
        if (old) graveyard.push_back (std::move (old));
    }
    void syncInserts()
    {
        const int cnt = synthTrackCount();
        for (int l = 0; l < synth::maxLayers; ++l)
            for (int s = 0; s < numIns; ++s)
            {
                juce::String want;
                if (l < cnt) { auto c = synthLayer (l); want = c[insKey (s, "Desc")].toString(); insByp[(size_t) l][(size_t) s] = (bool) c[insKey (s, "Byp")]; }
                std::shared_ptr<SynthHost> cur; { const juce::ScopedLock sl (hostLock); cur = insHosts[(size_t) l][(size_t) s]; }
                const juce::String have = cur ? cur->key : insPending[(size_t) l][(size_t) s];
                if (want == have) continue;
                if (want.isEmpty()) { dropInsert (l, s); continue; }
                if (want == insFailed[(size_t) l][(size_t) s]) continue;
                createInsert (l, s, want);
            }
    }
    void createInsert (int l, int s, const juce::String& descXml)
    {
        juce::PluginDescription d;
        auto x = juce::parseXML (descXml);
        if (x == nullptr || ! d.loadFromXml (*x)) { insFailed[(size_t) l][(size_t) s] = descXml; return; }
        dropInsert (l, s);
        insPending[(size_t) l][(size_t) s] = descXml;
        const double sr = outRate; const int bs = hostBlock;
        pluginFormats().createPluginInstanceAsync (d, sr, bs, [this, l, s, descXml, sr, bs, w = std::weak_ptr<int> (aliveToken)] (std::unique_ptr<juce::AudioPluginInstance> inst, const juce::String&)
        {
            if (w.expired() || insPending[(size_t) l][(size_t) s] != descXml) return;
            insPending[(size_t) l][(size_t) s] = {};
            if (inst == nullptr) { insFailed[(size_t) l][(size_t) s] = descXml; return; }
            auto h = std::make_shared<SynthHost>();
            h->key = descXml; h->name = inst->getName();
            inst->enableAllBuses();
            inst->setRateAndBufferSizeDetails (sr, bs);
            const auto st = synthLayer (l)[insKey (s, "State")].toString();
            if (st.isNotEmpty()) { juce::MemoryBlock mb; if (mb.fromBase64Encoding (st)) inst->setStateInformation (mb.getData(), (int) mb.getSize()); }
            inst->prepareToPlay (sr, bs);
            inst->setPlayHead (&hostPlayHead);
            h->buf.setSize (juce::jmax (2, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()), bs);
            h->midi.ensureSize (256);
            h->inst = std::move (inst);
            std::shared_ptr<SynthHost> old;
            { const juce::ScopedLock sl (hostLock); old = std::move (insHosts[(size_t) l][(size_t) s]); insHosts[(size_t) l][(size_t) s] = h; }
            if (old) graveyard.push_back (std::move (old));
        });
    }
    // audio oqimi: trek buferi insertlardan o'tadi
    void processInserts (int l, float* a, float* b, int n)
    {
        for (int s = 0; s < numIns; ++s)
        {
            auto* h = insCur[(size_t) l][(size_t) s].get();
            if (h == nullptr || h->inst == nullptr || insByp[(size_t) l][(size_t) s].load() || n > h->buf.getNumSamples()) continue;
            juce::AudioBuffer<float> view (h->buf.getArrayOfWritePointers(), h->buf.getNumChannels(), n);
            view.clear();
            view.copyFrom (0, 0, a, n); view.copyFrom (1, 0, b, n);
            h->inst->processBlock (view, h->midi);
            h->midi.clear();
            const float* oa = view.getReadPointer (0); const float* ob = view.getReadPointer (1);
            for (int i = 0; i < n; ++i) if (std::isfinite (oa[i]) && std::isfinite (ob[i])) { a[i] = oa[i]; b[i] = ob[i]; }
        }
    }
    void setSynthVst (int l, const juce::PluginDescription& d)
    {
        auto c = synthLayer (l);
        dropHost (l);
        hostFailed[(size_t) l] = {}; hostError[(size_t) l] = {};
        if (auto x = d.createXml()) c.setProperty ("vstDesc", x->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader()), nullptr);
        c.removeProperty ("vstState", nullptr);
        c.setProperty ("vstName", d.name, nullptr);
        c.setProperty ("level", 0.0, nullptr); c.setProperty ("sidechain", 0.0, nullptr);
        c.setProperty ("src", (int) synth::srcVst, nullptr);
        syncHosts();
    }
    void setSynthSource (int l, int src) { auto c = synthLayer (l); c.setProperty ("src", src, nullptr); syncHosts(); }
    // VST holati: 0 = yo'q, 1 = yuklanmoqda, 2 = tayyor, 3 = xato
    int hostStatus (int l)
    {
        if (synthSource (l) != synth::srcVst) return 0;
        { const juce::ScopedLock sl (hostLock); if (hosts[(size_t) l] && hosts[(size_t) l]->inst) return 2; }
        if (hostFailed[(size_t) l].isNotEmpty()) return 3;
        return 1;
    }
    juce::String hostErrorText (int l) const { return hostError[(size_t) l]; }
    void showHostWindow (int l)
    {
        std::shared_ptr<SynthHost> h; { const juce::ScopedLock sl (hostLock); h = hosts[(size_t) l]; }
        if (h == nullptr || h->inst == nullptr) return;
        auto& w = hostWins[(size_t) l];
        if (w == nullptr)
        {
            w = std::make_unique<HostWindow> (juce::String::fromUTF8 ("AZ BEAT \xc2\xb7 ") + synthTrackName (l) + juce::String::fromUTF8 (" \xc2\xb7 ") + h->name);
            juce::AudioProcessorEditor* ed = h->inst->hasEditor() ? h->inst->createEditorIfNeeded() : nullptr;
            if (ed == nullptr) ed = new juce::GenericAudioProcessorEditor (*h->inst);
            w->setContentOwned (ed, true);
            w->setResizable (ed->isResizable(), false);
            w->setAlwaysOnTop (true);
            w->centreWithSize (w->getWidth(), w->getHeight());
        }
        w->setVisible (true); w->toFront (true);
    }
    bool hostWindowVisible (int l) const { return hostWins[(size_t) l] != nullptr && hostWins[(size_t) l]->isVisible(); }
    // DAW loyihasini saqlashda: har VST'ning ichki holati (preset, sozlamalar) treega yoziladi
    void writeHostStates (juce::ValueTree st)
    {
        auto sy = st.getChildWithName (SYNTH); if (! sy.isValid()) return;
        for (int l = 0; l < synth::maxLayers; ++l)
        {
            std::shared_ptr<SynthHost> h; { const juce::ScopedLock sl (hostLock); h = hosts[(size_t) l]; }
            if (h == nullptr || h->inst == nullptr) continue;
            juce::MemoryBlock mb; h->inst->getStateInformation (mb);
            for (auto c : sy) if (c.hasType (SLAYER) && (int) c["idx"] == l) c.setProperty ("vstState", mb.toBase64Encoding(), nullptr);
        }
        for (int l = 0; l < synth::maxLayers; ++l)
            for (int s = 0; s < numIns; ++s)
            {
                std::shared_ptr<SynthHost> h; { const juce::ScopedLock sl (hostLock); h = insHosts[(size_t) l][(size_t) s]; }
                if (h == nullptr || h->inst == nullptr) continue;
                juce::MemoryBlock mb; h->inst->getStateInformation (mb);
                for (auto c : sy) if (c.hasType (SLAYER) && (int) c["idx"] == l) c.setProperty (insKey (s, "State"), mb.toBase64Encoding(), nullptr);
            }
    }

private:
    struct HostWindow : public juce::DocumentWindow
    {
        explicit HostWindow (const juce::String& t) : juce::DocumentWindow (t, juce::Colour (0xff15151a), juce::DocumentWindow::closeButton) { setUsingNativeTitleBar (true); }
        void closeButtonPressed() override { setVisible (false); }
    };
    std::unique_ptr<juce::AudioPluginFormatManager> fmtMgr;
    std::vector<VstEntry> vstList;
    std::array<std::shared_ptr<SynthHost>, synth::maxLayers> hosts, hostCur;   // hosts — xabar oqimi (hostLock), hostCur — audio oqimi nusxasi
    std::array<std::unique_ptr<HostWindow>, synth::maxLayers> hostWins;
    std::array<juce::String, synth::maxLayers> hostPending, hostFailed, hostError;
    std::array<std::atomic<float>, synth::maxLayers> hostPeak {};
    std::vector<std::shared_ptr<SynthHost>> graveyard;   // audio oqimi qo'yib yuborgach xabar oqimida o'chiriladi
    juce::CriticalSection hostLock;
    std::array<std::array<std::shared_ptr<SynthHost>, 2>, synth::maxLayers> insHosts, insCur;
    std::array<std::array<juce::String, 2>, synth::maxLayers> insPending, insFailed;
    std::array<std::array<std::unique_ptr<HostWindow>, 2>, synth::maxLayers> insWins;
    std::array<std::array<std::atomic<bool>, 2>, synth::maxLayers> insByp {};
    juce::var kindCache; bool kindCacheLoaded = false; std::atomic<bool> kindScanRunning { false };
    std::shared_ptr<int> aliveToken = std::make_shared<int> (1);
    int hostBlock = 2048;
    std::shared_ptr<const synth::Snap> rtSnap;
    struct HostPlayHead : public juce::AudioPlayHead
    {
        double bpm = 120, ppq = 0; bool playing = false; int bpb = 4;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); p.setTimeSignature (TimeSignature { bpb, 4 });
            p.setTimeInSeconds (ppq * 60.0 / juce::jmax (1.0, bpm)); p.setPpqPositionOfLastBarStart (std::floor (ppq / bpb) * bpb);
            return p;
        }
    } hostPlayHead;

    void dropHost (int l)
    {
        hostWins[(size_t) l].reset();
        hostPending[(size_t) l] = {};
        std::shared_ptr<SynthHost> old;
        { const juce::ScopedLock sl (hostLock); old = std::move (hosts[(size_t) l]); }
        if (old) graveyard.push_back (std::move (old));
    }
    void syncHosts()
    {
        const int cnt = synthTrackCount();
        for (int l = 0; l < synth::maxLayers; ++l)
        {
            juce::String want;
            if (l < cnt) { auto c = synthLayer (l); if ((int) c["src"] == synth::srcVst) want = c["vstDesc"].toString(); }
            std::shared_ptr<SynthHost> cur; { const juce::ScopedLock sl (hostLock); cur = hosts[(size_t) l]; }
            const juce::String have = cur ? cur->key : hostPending[(size_t) l];
            if (want == have) continue;
            if (want.isEmpty()) { dropHost (l); continue; }
            if (want == hostFailed[(size_t) l]) continue;
            createHost (l, want);
        }
        syncInserts();
    }
    void createHost (int l, const juce::String& descXml)
    {
        juce::PluginDescription d;
        auto x = juce::parseXML (descXml);
        if (x == nullptr || ! d.loadFromXml (*x)) { hostFailed[(size_t) l] = descXml; hostError[(size_t) l] = "Tavsif buzilgan"; return; }
        dropHost (l);
        hostPending[(size_t) l] = descXml;
        const double sr = outRate; const int bs = hostBlock;
        pluginFormats().createPluginInstanceAsync (d, sr, bs, [this, l, descXml, sr, bs, w = std::weak_ptr<int> (aliveToken)] (std::unique_ptr<juce::AudioPluginInstance> inst, const juce::String& err)
        {
            if (w.expired()) return;
            if (hostPending[(size_t) l] != descXml) return;          // boshqa instrument tanlandi yoki trek o'chdi
            hostPending[(size_t) l] = {};
            if (inst == nullptr) { hostFailed[(size_t) l] = descXml; hostError[(size_t) l] = err.isNotEmpty() ? err : juce::String::fromUTF8 ("Plagin ochilmadi"); return; }
            auto h = std::make_shared<SynthHost>();
            h->key = descXml; h->name = inst->getName();
            inst->enableAllBuses();
            inst->setRateAndBufferSizeDetails (sr, bs);
            const auto st = synthLayer (l)["vstState"].toString();
            if (st.isNotEmpty()) { juce::MemoryBlock mb; if (mb.fromBase64Encoding (st)) inst->setStateInformation (mb.getData(), (int) mb.getSize()); }
            inst->prepareToPlay (sr, bs);
            inst->setPlayHead (&hostPlayHead);
            h->buf.setSize (juce::jmax (2, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()), bs);
            h->midi.ensureSize (8192);
            h->inst = std::move (inst);
            std::shared_ptr<SynthHost> old;
            { const juce::ScopedLock sl (hostLock); old = std::move (hosts[(size_t) l]); hosts[(size_t) l] = h; }
            if (old) graveyard.push_back (std::move (old));
            hostError[(size_t) l] = {};
        });
    }
    // audio oqimi: VST treklariga MIDI
    void hostNoteOn (int l, int pitch, int vel, int off, double dur)
    {
        auto* h = hostCur[(size_t) l].get(); if (h == nullptr || h->inst == nullptr) return;
        h->midi.addEvent (juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, pitch), (juce::uint8) juce::jlimit (1, 127, vel)), off);
        if (h->numOffs < (int) h->offs.size()) h->offs[(size_t) h->numOffs++] = { pitch, off + juce::jmax (8.0, dur) };
    }
    void processHosts (int n, int kAt)
    {
        auto ss = rtSnap;
        auto* OL = busBuf.getWritePointer (0); auto* OR = busBuf.getWritePointer (1);
        for (int l = 0; l < synth::maxLayers; ++l)
        {
            auto* h = hostCur[(size_t) l].get(); if (h == nullptr || h->inst == nullptr) continue;
            if (h->allOff)
            {
                h->allOff = false;
                for (int i = 0; i < h->numOffs; ++i) h->midi.addEvent (juce::MidiMessage::noteOff (1, h->offs[(size_t) i].pitch), 0);
                h->numOffs = 0; h->midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            }
            for (int i = 0; i < h->numOffs;)
            {
                auto& o = h->offs[(size_t) i];
                if (o.at < n) { h->midi.addEvent (juce::MidiMessage::noteOff (1, o.pitch), juce::jlimit (0, n - 1, (int) o.at)); o = h->offs[(size_t) --h->numOffs]; }
                else { o.at -= n; ++i; }
            }
            if (n > h->buf.getNumSamples()) { h->midi.clear(); continue; }
            juce::AudioBuffer<float> view (h->buf.getArrayOfWritePointers(), h->buf.getNumChannels(), n);
            view.clear();
            h->inst->processBlock (view, h->midi);
            h->midi.clear();
            const synth::LayerRT* L = ss != nullptr && l < ss->count ? &ss->layers[l] : nullptr;
            const bool audible = L != nullptr && ss->enabled && L->on && ! L->mute && ! (ss->anySolo && ! L->solo) && azgate::synthLayerAllowed (l);
            if (! audible) { hostPeak[(size_t) l] = hostPeak[(size_t) l].load() * 0.9f; continue; }
            const float* a = view.getReadPointer (0); const float* b = view.getReadPointer (view.getNumChannels() > 1 ? 1 : 0);
            const float g = L->level, dk = synthEng.duckCoeff();
            float* TL = synthEng.trackL (l); float* TR = synthEng.trackR (l);   // trek effektlari bo'lsa — alohida bufer
            float duck = h->duck, pk = 0;
            for (int i = 0; i < n; ++i)
            {
                if (i == kAt) duck = 1.0f;
                const float sc = 1.0f - L->sidechain * duck * 0.9f; duck *= dk;
                const float xl = a[i] * g * sc, xr = b[i] * g * sc;
                if (! std::isfinite (xl) || ! std::isfinite (xr)) continue;
                if (TL != nullptr) { TL[i] += xl; TR[i] += xr; } else { OL[i] += xl; OR[i] += xr; }
                pk = juce::jmax (pk, std::abs (xl));
            }
            h->duck = duck;
            hostPeak[(size_t) l] = juce::jmax (pk, hostPeak[(size_t) l].load() * 0.9f);
        }
    }

    struct Cached { std::shared_ptr<const juce::AudioBuffer<float>> buf, synced; double sr = 48000, syncedBpm = 0; };
    std::map<juce::String, Cached> cache;

    void valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id) override
    {
        te::Plugin::valueTreePropertyChanged (v, id);
        if (v == state || v.hasType (beat::PAD) || v.hasType (SYNTH) || v.hasType (SLAYER) || v.hasType ("FX")) dirty = true;
    }
    void valueTreeChildAdded (juce::ValueTree& a, juce::ValueTree& b) override { te::Plugin::valueTreeChildAdded (a, b); dirty = true; }
    void valueTreeChildRemoved (juce::ValueTree& a, juce::ValueTree& b, int i) override { te::Plugin::valueTreeChildRemoved (a, b, i); dirty = true; }
    void timerCallback() override
    {
        drainRecNotes();   // SYNTH: MIDI klaviaturadan yozilgan notalar
        // yozilgan zarblar (● REC) -> pattern
        {
            int a1, m1, a2, m2; recFifo.prepareToRead (recFifo.getNumReady(), a1, m1, a2, m2);
            auto put = [this] (int code) { const int st = code / 100000, p = (code / 1000) % 100, vel = code % 1000; if (p < beat::numPads && st < beat::maxSteps) setStep (p, st, vel, um()); };
            for (int i = 0; i < m1; ++i) put (recQueue[(size_t) (a1 + i)]);
            for (int i = 0; i < m2; ++i) put (recQueue[(size_t) (a2 + i)]);
            recFifo.finishedRead (m1 + m2);
        }
        // kutilayotgan pattern almashuvi: SYNC = Darhol / Zarb / Takt
        if (const int ps = pendingSlot.load(); ps >= 0)
        {
            const int sync = (int) state.getProperty ("patSync", 2), stp = playStep.load();
            const auto& me = beat::meters[juce::jlimit (0, beat::numMeters - 1, (int) state.getProperty ("meter", 0))];
            const bool now = sync == 0 || stp < 0 || (sync == 2 && stp % me.steps == 0) || (sync == 1 && beat::stepLevel ((int) state.getProperty ("meter", 0), stp) >= 2);
            if (now) { pendingSlot = -1; selectSlot (ps); }
        }
        const double b = edit.tempoSequence.getTempo (0)->getBpm();
        if (std::abs (b - bpmCache.load()) > 1e-6) { bpmCache = b; dirty = true; }
        if (dirty) rebuildAll();
        // audio oqimi qo'yib yuborgan VST'lar shu yerda (xabar oqimida) yopiladi
        graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(), [] (const std::shared_ptr<SynthHost>& h) { return h.use_count() <= 1; }), graveyard.end());
    }
    void rebuildAll()
    {
        dirty = false;
        bpmCache = edit.tempoSequence.getTempo (0)->getBpm();
        auto s = std::make_shared<beat::Snapshot>();
        s->seqOn = state["seqOn"]; s->length = length(); s->rate = juce::jlimit (0, beat::numRates - 1, (int) state["rate"]);
        s->meter = juce::jlimit (0, beat::numMeters - 1, (int) state.getProperty ("meter", 0));
        s->grooveType = juce::jlimit (0, beat::numGrooves - 1, (int) state.getProperty ("grooveType", 0));
        s->groove = (float) juce::jlimit (0.0, 1.0, (double) state.getProperty ("groove", 0.0));
        s->simplify = (float) juce::jlimit (0.0, 1.0, (double) state.getProperty ("simplify", 0.0));
        { const int sp = juce::jlimit (0, 2, (int) state.getProperty ("speed", 1)); s->speed = sp == 0 ? 0.5f : sp == 2 ? 2.0f : 1.0f; }
        s->trigMode = (bool) state.getProperty ("trigMode", false); s->latch = (bool) state.getProperty ("latch", true);
        s->swing = juce::jlimit (0.0f, 0.75f, (float) (double) state["swing"]);
        s->master = juce::Decibels::decibelsToGain ((float) (double) state["master"]);
        s->width = (float) juce::jlimit (0.0, 2.0, (double) state.getProperty ("mWidth", 1.0));
        s->bassMono = (bool) state.getProperty ("mBassMono", false);
        for (int b = 0; b < beat::numBuses; ++b) s->busGain[b] = juce::Decibels::decibelsToGain ((float) (double) state.getProperty ("bus" + juce::String (b + 1), 0.0), -80.0f);
        s->fxReturn = juce::Decibels::decibelsToGain ((float) (double) state.getProperty ("fxReturn", -6.0), -80.0f);
        for (int i = 0; i < beat::numPads; ++i)
        {
            auto v = pad (i); auto& p = s->pads[i];
            const juce::String file = v["file"];
            if (file.isNotEmpty())
            {
                auto& c = cache[file];
                if (c.buf == nullptr)
                {
                    auto b = std::make_shared<juce::AudioBuffer<float>>();
                    std::unique_ptr<juce::AudioFormatReader> r (edit.engine.getAudioFileFormatManager().readFormatManager.createReaderFor (juce::File (file)));
                    if (r) { b->setSize (2, (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 60))); r->read (b.get(), 0, b->getNumSamples(), 0, true, true); c.sr = r->sampleRate; }
                    c.buf = b;
                }
                p.sample = c.buf; p.sampleRate = c.sr;
                if ((bool) v["sync"] && c.buf && c.buf->getNumSamples() > 0)
                {
                    // loopni loyiha tempiga cho'zish (Nerve "sync")
                    const double fileBpm = [&] { double bb = sync::bpmFromName (juce::File (file).getFileNameWithoutExtension());
                                                 return bb > 0 ? bb : sync::guessBpmFromLength (c.buf->getNumSamples() / c.sr, bpmCache.load()); }();
                    if (fileBpm > 0)
                    {
                        if (c.synced == nullptr || std::abs (c.syncedBpm - bpmCache.load()) > 1e-3)
                        { c.synced = std::make_shared<juce::AudioBuffer<float>> (sync::stretch (*c.buf, c.sr, fileBpm / bpmCache.load(), 0)); c.syncedBpm = bpmCache.load(); }
                        p.sample = c.synced;
                    }
                }
            }
            p.gain = juce::Decibels::decibelsToGain ((float) (double) v["gain"]); p.pan = (float) (double) v["pan"];
            p.delayMs = (float) juce::jlimit (-250.0, 250.0, (double) v["delay"]);
            if ((bool) v["norm"] && p.sample && p.sample->getNumSamples() > 0)
            {   // Normalize: tanlangan bo'lak cho'qqisi -1 dBFS
                const int N = p.sample->getNumSamples();
                const int a = juce::jlimit (0, N - 1, (int) ((double) v["start"] * N)), b = juce::jlimit (a + 1, N, (int) ((double) v["end"] * N));
                float pk = 0; for (int c = 0; c < p.sample->getNumChannels(); ++c) pk = juce::jmax (pk, p.sample->getMagnitude (c, a, b - a));
                if (pk > 1e-5f) p.gain *= juce::jmin (63.0f, 0.891f / pk);
            }
            p.tune = (float) ((double) v["tune"] + (double) v["fine"] / 100.0);
            p.start = (float) (double) v["start"]; p.end = (float) (double) v["end"];
            p.attackMs = (float) (double) v["attack"]; p.decayMs = (float) (double) v["decay"];
            p.holdMs = (float) (double) v.getProperty ("hold", 0.0); p.envDecMs = (float) (double) v.getProperty ("env_dec", 0.0);
            p.sustain = (float) juce::jlimit (0.0, 1.0, (double) v.getProperty ("sustain", 1.0));
            p.reverse = v["reverse"]; p.mute = v["mute"]; p.solo = v["solo"]; p.choke = v["choke"];
            s->anySolo |= p.solo;
            auto st = intList (v["steps"], 0), ra = intList (v["ratchet"], 1);
            for (int k = 0; k < beat::maxSteps; ++k) { p.steps[k] = (juce::uint8) juce::jlimit (0, 127, st[k]); p.ratchet[k] = (juce::uint8) juce::jlimit (1, 4, ra[k]); }
            for (int l = 0; l < beat::numLanes; ++l)
            {
                auto lv = v[beat::laneIds[l]];
                auto arr = intList (lv.isVoid() ? juce::String() : lv.toString(), beat::laneDef[l]);
                for (int k = 0; k < beat::maxSteps; ++k) p.lane[l][k] = (juce::uint8) juce::jlimit (0, 127, arr[k]);
            }
            auto num = [&] (const char* id, double def) { auto x = v[id]; return x.isVoid() ? def : (double) x; };
            p.peAmt = (float) num ("pe_amt", 0); p.peD1 = (float) num ("pe_d1", 60); p.peBrk = (float) num ("pe_brk", 0.3); p.peD2 = (float) num ("pe_d2", 300);
            p.fType = (int) num ("f_type", 0); p.fSlope = (int) num ("f_slope", 1); p.fCut = (float) num ("f_cut", 20000); p.fRes = (float) num ("f_res", 0.1); p.fGain = (float) num ("f_gain", 0);
            p.bus = juce::jlimit (0, beat::numBuses, (int) num ("bus", 0));
            p.apDepth = (bool) v.getProperty ("ap_on", false) ? (float) juce::jlimit (0.0, 1.0, num ("ap_depth", 70) / 100.0) : 0.0f;
            p.apRate = beat::apRateBeats[juce::jlimit (0, beat::numApRates - 1, (int) num ("ap_rate", 4))];
            p.apShape = (int) num ("ap_shape", 0);
            p.kick = isKickPad (i);
        }
        rebuildSynth (*s);
        const juce::SpinLock::ScopedLockType l (snapLock);
        snap = s;
    }

    bool isKickPad (int p)
    {
        auto n = (pad (p)["name"].toString() + " " + juce::File (pad (p)["file"].toString()).getFileNameWithoutExtension()).toLowerCase();
        return n.contains ("kick") || n.contains ("bd ") || n.contains ("bass drum");
    }
    void rebuildSynth (const beat::Snapshot& bs)
    {
        auto ss = std::make_shared<synth::Snap>();
        auto t = synthTree();
        ss->enabled = (bool) t.getProperty ("enabled", true);
        ss->songMode = (bool) t.getProperty ("songMode", false);
        ss->preview = juce::jlimit (0, synth::numSections - 1, (int) t.getProperty ("preview", 1));
        ss->bpb = juce::jmax (2, (int) t.getProperty ("bpb", 4)); ss->swing = bs.swing;
        ss->count = synthTrackCount();
        ss->bars = synthBars();
        for (int l = 0; l < ss->count; ++l)
        {
            auto c = synthLayer (l); auto& L = ss->layers[l];
            L.role = synthRole (l); L.src = synthSource (l);
            const auto& P = synth::presets[juce::jlimit (0, synth::numPresets - 1, (int) c["preset"])];
            L.wave = P.wave; L.unison = P.unison; L.detune = P.detune; L.sub = P.sub; L.noise = P.noise; L.envAmt = P.envAmt; L.fDecay = P.fDecay;
            L.d = P.d; L.s = P.s; L.octave = P.octave; L.fx = P.fx;
            auto num = [&] (const char* id, double def) { auto x = c[id]; return x.isVoid() ? def : (double) x; };
            L.cutoff = (float) num ("cutoff", P.cutoff); L.reso = (float) num ("reso", P.reso);
            L.a = (float) (num ("attack", P.a * 1000) / 1000.0); L.r = (float) (num ("release", P.r * 1000) / 1000.0);
            L.glide = (float) (num ("glide", P.glide * 1000) / 1000.0); L.drive = (float) num ("drive", P.drive); L.width = (float) num ("width", P.width);
            L.level = juce::Decibels::decibelsToGain ((float) num ("level", 0.0), -60.0f);
            L.sidechain = (float) num ("sidechain", 0.3); L.mute = (bool) c["mute"]; L.solo = (bool) c["solo"]; L.on = (bool) c.getProperty ("on", true);
            L.lock = (bool) c.getProperty ("lock", true); L.groove = (bool) c.getProperty ("groove", true); L.human = (bool) c.getProperty ("human", false);
            L.mono = L.role == synth::lBass || L.role == synth::lLead;
            if (L.src == synth::srcSample)
            {
                double sr = 48000;
                if (auto b = synthSampleBuffer (c["smp"].toString(), sr))
                {
                    L.smp = b; L.smpRate = sr; L.root = juce::jlimit (0, 127, (int) c.getProperty ("root", 60)); L.oneShot = (bool) c["oneShot"];
                    L.smpStart = juce::jlimit (0.0f, 0.98f, (float) (double) c.getProperty ("smpStart", 0.0));
                    L.smpEnd = juce::jlimit (L.smpStart + 0.01f, 1.0f, (float) (double) c.getProperty ("smpEnd", 1.0));
                    L.fadeIn = juce::jmax (0.0005f, (float) (double) c.getProperty ("fadeIn", 2.0) / 1000.0f);
                    L.fadeOut = juce::jmax (0.0005f, (float) (double) c.getProperty ("fadeOut", 10.0) / 1000.0f);
                    L.unison = 1; L.sub = 0; L.noise = 0; L.envAmt = 0; L.d = 1; L.s = 1; L.octave = 0; L.fx = 0.1f; L.mono = L.role == synth::lBass && L.glide > 0.0005f;
                }
            }
            L.fxp = synth::fxFromTree (c.getChildWithName ("FX"));
            ss->anySolo |= L.solo;
            {
                const int nsrc = synthNoteSrc (l);   // MIDI manba (boshqa trek notalari)
                for (int part = 0; part < synth::numParts; ++part) ss->notes[part][l] = synth::notesFromString (t[noteKey (part, nsrc)].toString());
            }
        }
        syncHosts();
        const juce::SpinLock::ScopedLockType lk (snapLock);
        synthSnap = ss;
    }
    // audio oqimi: synth notalarini rejalash (DAW o'ynayotganda) va UI tinglash
    // jonli MIDI: tanlangan trekda chalinadi; transport yurayotganda notalar takt/bo'limdagi o'rniga yoziladi
    void runLive (const te::PluginRenderContext& fc, const std::shared_ptr<const synth::Snap>& ss, int n)
    {
        const int l = synthArm.load();
        if (numLive == 0) return;
        const int cnt = numLive; numLive = 0;
        if (ss == nullptr || l < 0 || l >= ss->count) return;
        const auto& L = ss->layers[l];
        const double bpm = bpmCache.load();
        const double b0 = fc.editTime.getStart().inSeconds() * bpm / 60.0;
        const double barB = ss->bpb, loopB = ss->bars * barB, songB = synth::songBars() * barB;
        // mutlaq zarb -> (bo'lim qismi, halqa ichidagi zarb)
        auto where = [&] (double at, int& part) -> double
        {
            if (! ss->songMode) { part = synth::sections[juce::jlimit (0, synth::numSections - 1, ss->preview)].part; return std::fmod (at, loopB); }
            double x = std::fmod (at, songB), sA = 0;
            for (int si = 0; si < synth::numSections; ++si)
            {
                const double sE = sA + synth::sections[si].bars * barB;
                if (x < sE) { part = synth::sections[si].part; return std::fmod (x - sA, loopB); }
                sA = sE;
            }
            part = 0; return 0;
        };
        for (int i = 0; i < cnt; ++i)
        {
            const auto e = liveEv[(size_t) i];
            const int p = juce::jlimit (0, 127, e.pitch);
            const double at = b0 + e.off / outRate * bpm / 60.0;
            if (e.vel > 0)
            {
                if (L.src == synth::srcVst) hostNoteOn (l, p, e.vel, e.off, 60.0 * outRate);
                else synthEng.noteOn (l, L, p, e.vel, e.off, 60.0 * outRate);
                held[(size_t) p] = fc.isPlaying; heldVel[(size_t) p] = e.vel; heldAt[(size_t) p] = at;
            }
            else
            {
                if (L.src == synth::srcVst) hostNoteOff (l, p, e.off);
                else synthEng.noteOff (l, p, e.off);
                if (held[(size_t) p] && fc.isPlaying)
                {
                    int part = 0; const double st = where (heldAt[(size_t) p], part);
                    pushRecNote ({ part, l, p, heldVel[(size_t) p], st, juce::jmin (at - heldAt[(size_t) p], loopB) });
                }
                held[(size_t) p] = false;
            }
        }
    }
    void hostNoteOff (int l, int pitch, int off)
    {
        auto* h = hostCur[(size_t) l].get(); if (h == nullptr || h->inst == nullptr) return;
        for (int i = 0; i < h->numOffs; ++i)
            if (h->offs[(size_t) i].pitch == pitch) { h->offs[(size_t) i] = h->offs[(size_t) --h->numOffs]; break; }
        h->midi.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, pitch)), off);
    }
    void runSynth (const te::PluginRenderContext& fc, int n)
    {
        std::shared_ptr<const synth::Snap> ss;
        { const juce::SpinLock::ScopedTryLockType l (snapLock); if (l.isLocked()) ss = synthSnap; }
        if (ss == nullptr) ss = rtSnap;
        rtSnap = ss;
        { const juce::ScopedTryLock sl (hostLock); if (sl.isLocked()) { hostCur = hosts; insCur = insHosts; } }
        for (int l = 0; l < synth::maxLayers; ++l)
            synthEng.insOn[l] = (insCur[(size_t) l][0] != nullptr && ! insByp[(size_t) l][0].load()) || (insCur[(size_t) l][1] != nullptr && ! insByp[(size_t) l][1].load());
        hostPlayHead.bpm = bpmCache.load(); hostPlayHead.playing = fc.isPlaying; hostPlayHead.bpb = ss != nullptr ? ss->bpb : 4;
        hostPlayHead.ppq = fc.editTime.getStart().inSeconds() * hostPlayHead.bpm / 60.0;
        runLive (fc, ss, n);
        {
            int a1, m1, a2, m2; synthFifo.prepareToRead (synthFifo.getNumReady(), a1, m1, a2, m2);
            auto play = [&] (int code)
            {
                if (ss == nullptr) return;
                const int l = code / 1000000, p = (code / 1000) % 1000, v = code % 1000;
                if (l >= 0 && l < ss->count)
                {
                    if (ss->layers[l].src == synth::srcVst) hostNoteOn (l, p, v, 0, 0.35 * outRate);
                    else synthEng.noteOn (l, ss->layers[l], p, v, 0, 0.35 * outRate);
                }
            };
            for (int i = 0; i < m1; ++i) play (synthQueue[(size_t) (a1 + i)]);
            for (int i = 0; i < m2; ++i) play (synthQueue[(size_t) (a2 + i)]);
            synthFifo.finishedRead (m1 + m2);
        }
        if (! fc.isPlaying) { if (synthWasPlaying) { synthEng.allOff(); for (auto& h : hostCur) if (h) h->allOff = true; synthWasPlaying = false; } synthBeat = -1.0; return; }
        synthWasPlaying = true;
        if (ss == nullptr || ! ss->enabled) return;
        const double bpm = bpmCache.load();
        const double b0 = fc.editTime.getStart().inSeconds() * bpm / 60.0, b1 = fc.editTime.getEnd().inSeconds() * bpm / 60.0;
        if (b1 <= b0) return;
        const double barB = ss->bpb, loopB = ss->bars * barB, songB = synth::songBars() * barB;
        auto playSection = [&] (int si, double sA, double sE)
        {
            const double w0 = juce::jmax (b0, sA), w1 = juce::jmin (b1, sE);
            if (w1 <= w0) return;
            const auto& S = synth::sections[si];
            for (int l = 0; l < ss->count; ++l)
            {
                const auto& L = ss->layers[l];
                const int only = soloRender.load();
                if (only >= 0) { if (l != only || (L.role >= 0 && ! (S.mask >> L.role & 1)) || ! azgate::synthLayerAllowed (l)) continue; }
                else if ((L.role >= 0 && ! (S.mask >> L.role & 1)) || ! L.on || L.mute || (ss->anySolo && ! L.solo) || ! azgate::synthLayerAllowed (l)) continue;
                for (auto& nt : ss->notes[S.part][l])
                {
                    double shift = 0;
                    const double q16 = nt.start * 4.0;
                    if (L.groove && std::abs (q16 - std::round (q16)) < 1e-3 && ((long) std::llround (q16)) % 2 == 1) shift += ss->swing * 0.125;
                    if (L.human) { const auto h = (unsigned) (nt.pitch * 2654435761u + (unsigned) (nt.start * 1000)); shift += ((h % 1000) / 1000.0 - 0.5) * 0.02; }
                    const long m0 = (long) std::floor ((w0 - sA - nt.start - shift) / loopB), m1 = (long) std::floor ((w1 - sA - nt.start - shift) / loopB);
                    for (long m = juce::jmax (0L, m0); m <= m1; ++m)
                    {
                        const double at = sA + m * loopB + nt.start + shift;
                        if (at < w0 || at >= w1 || at >= sE) continue;
                        const int off = juce::jlimit (0, n - 1, (int) ((at - b0) * 60.0 / bpm * outRate));
                        int vel = nt.vel;
                        if (L.human) vel = juce::jlimit (1, 127, vel + (int) ((nt.pitch * 31 + m * 7) % 17) - 8);
                        if (L.src == synth::srcVst) hostNoteOn (l, nt.pitch, vel, off, nt.len * 60.0 / bpm * outRate);
                        else synthEng.noteOn (l, L, nt.pitch, vel, off, nt.len * 60.0 / bpm * outRate);
                    }
                }
            }
        };
        if (ss->songMode)
        {
            for (long k = (long) std::floor (b0 / songB); k <= (long) std::floor (b1 / songB); ++k)
            {
                double sA = k * songB;
                for (int si = 0; si < synth::numSections; ++si) { const double sE = sA + synth::sections[si].bars * barB; playSection (si, sA, sE); sA = sE; }
            }
            synthBeat = std::fmod (b0, songB);
        }
        else { playSection (ss->preview, 0, 1e12); synthBeat = std::fmod (b0, loopB); }
    }
    struct SVF   // TPT state-variable filter (Cytomic)
    {
        float ic1[2] {}, ic2[2] {}, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
        void set (double fc, double q, double sr)
        {
            g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (10.0, sr * 0.49, fc) / sr); k = (float) (1.0 / q);
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        float process (float x, int ch, int type)
        {
            const float v3 = x - ic2[ch], v1 = a1 * ic1[ch] + a2 * v3, v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
            ic1[ch] = 2 * v1 - ic1[ch]; ic2[ch] = 2 * v2 - ic2[ch];
            return type == 1 ? v2 : type == 2 ? x - k * v1 - v2 : v1;   // LP / HP / BP
        }
        void reset() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0; }
    };
    struct OnePole { float z[2] {}; float a = 0; void set (double fc, double sr) { a = (float) std::exp (-juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.49, fc) / sr); }
                     float lp (float x, int ch) { z[ch] = x * (1 - a) + z[ch] * a; return z[ch]; } };
    struct Voice
    {
        bool active = false, releasing = false;
        int pad = 0, delay = 0; double pos = 0, inc = 1, a = 0, b = 0; float gl = 1, gr = 1, env = 0, atkInc = 1, relInc = 0.01f;
        float g0 = 1, basePan = 0, apDepth = 0; double apRate = 1; int apShape = 0;   // AUTO-PAN
        int decayLen = 0; bool reverse = false;
        double ahdA = 0, ahdH = 0, ahdD = 0; float sus = 1;   // amp envelope (namunalar, chiqish tezligida)
        // pitch envelope
        float peAmt = 0, peLevel = 1, peK1 = 0, peK2 = 0, peBrk = 0.3f; bool peStage2 = false;
        // filtr
        int fType = 0, fStages = 1; bool onePole = false; SVF svf[2]; OnePole op; float fGain = 1;
        // gate, fx, shina
        double gateLen = 1e18, played = 0; float fxSend = 0; int bus = 0;
        juce::uint32 startedAt = 0;
        std::shared_ptr<const juce::AudioBuffer<float>> buf;
    };
    // stepIdx >= 0 — sekvenserdan (lane qiymatlari qo'llanadi), stepSec — step davomiyligi
    void trigger (const beat::Snapshot& s, int p, int vel, int offset, int stepIdx = -1, double stepSec = 0.125)
    {
        if (p < 0 || p >= beat::numPads || ! azgate::padAllowed (p)) return;
        const auto& pd = s.pads[p];
        if (pd.sample == nullptr || pd.sample->getNumSamples() < 2 || pd.mute || (s.anySolo && ! pd.solo)) return;
        if (pd.choke > 0) for (auto& v : voices) if (v.active && s.pads[v.pad].choke == pd.choke) { v.releasing = true; v.relInc = 1.0f / (0.004f * (float) outRate); }
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr) { v = &voices[(size_t) (nextSteal++ % voices.size())]; }
        auto lane = [&] (int l) { return stepIdx >= 0 ? (int) pd.lane[l][stepIdx] : beat::laneDef[l]; };
        const int N = pd.sample->getNumSamples();
        v->a = juce::jlimit (0.0, (double) N - 2, (double) pd.start * N);
        v->b = juce::jlimit (v->a + 1, (double) N - 1, (double) pd.end * N);
        v->reverse = pd.reverse; v->pos = v->reverse ? v->b : v->a;
        const float lanePitch = (lane (beat::lanePitch) - 64) / 64.0f * 12.0f;
        v->inc = pd.sampleRate / outRate * std::pow (2.0, (pd.tune + lanePitch) / 12.0);
        const float g = pd.gain * std::pow (juce::jlimit (1, 127, vel) / 127.0f, 1.2f);
        const float pan = juce::jlimit (-1.0f, 1.0f, pd.pan + (lane (beat::lanePan) - 64) / 64.0f);
        v->gl = g * std::cos ((pan + 1) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
        v->gr = g * std::sin ((pan + 1) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
        v->g0 = g; v->basePan = pan; v->apDepth = pd.apDepth; v->apRate = juce::jmax (0.05, pd.apRate); v->apShape = pd.apShape;
        v->atkInc = pd.attackMs > 0.1f ? 1.0f / (pd.attackMs * 0.001f * (float) outRate) : 1.0f;
        v->env = pd.attackMs > 0.1f ? 0.0f : 1.0f;
        v->decayLen = (int) (pd.decayMs * 0.001 * outRate * v->inc);
        v->ahdA = pd.attackMs * 0.001 * outRate; v->ahdH = pd.holdMs * 0.001 * outRate; v->ahdD = pd.envDecMs * 0.001 * outRate; v->sus = pd.sustain;
        // pitch envelope (Battery): amount -> break darajasigacha decay1, keyin decay2 bilan 0 ga
        v->peAmt = pd.peAmt; v->peLevel = 1.0f; v->peStage2 = false; v->peBrk = juce::jlimit (0.0f, 1.0f, pd.peBrk);
        v->peK1 = std::exp (-1.0f / juce::jmax (1.0f, pd.peD1 * 0.001f * (float) outRate));
        v->peK2 = std::exp (-1.0f / juce::jmax (1.0f, pd.peD2 * 0.001f * (float) outRate));
        // filtr: pad sozlamasi + step lane'lari (cutoff, resonance)
        const int lc = lane (beat::laneCut), lr = lane (beat::laneRes);
        v->fType = pd.fType == 0 && lc < 127 ? 1 : pd.fType;
        double fc = (pd.fType == 0 ? 20000.0 : pd.fCut) * std::pow (2.0, (lc - 127) / 127.0 * 8.0);
        const double res = juce::jlimit (0.0, 1.0, (double) pd.fRes + lr / 127.0);
        const double q = 0.5 + res * res * 11.5;
        v->fStages = pd.fSlope == 2 ? 2 : 1; v->onePole = pd.fSlope == 0;
        for (auto& f : v->svf) { f.set (fc, pd.fSlope == 0 ? 0.707 : q, outRate); f.reset(); }
        v->op.set (fc, outRate); v->op.z[0] = v->op.z[1] = 0;
        v->fGain = juce::Decibels::decibelsToGain (pd.fGain);
        // gate (step uzunligiga nisbatan emas — sample bo'lagi uzunligiga nisbatan), fx send, shina
        const int gl = lane (beat::laneGate);
        v->gateLen = gl >= 127 ? 1e18 : juce::jmax (0.01, gl / 127.0) * (v->b - v->a) / juce::jmax (1e-9, v->inc);
        v->played = 0;
        v->fxSend = lane (beat::laneFx) / 127.0f;
        v->bus = pd.bus;
        v->releasing = false; v->relInc = 0.0f; v->pad = p; v->delay = offset; v->buf = pd.sample; v->active = true;
        v->startedAt = juce::Time::getMillisecondCounter();
        padHit[p] = juce::Time::getMillisecondCounter();
        if (pd.kick) synthEng.kick (offset);
        juce::ignoreUnused (stepSec);
    }
    void render (const beat::Snapshot& sn, juce::AudioBuffer<float>& out, int s0, int n)
    {
        if (busBuf.getNumSamples() < n) return;
        busBuf.clear (0, n);
        if (rtSnap != nullptr) synthEng.beginBlock (rtSnap->layers, rtSnap->count, bpmCache.load(), n);
        else synthEng.beginBlock (nullptr, 0, 120.0, n);
        processHosts (n, synthEng.pendingKick());
        synthEng.render (busBuf.getWritePointer (0), busBuf.getWritePointer (1), busBuf.getWritePointer (10), busBuf.getWritePointer (11), n);
        if (! gateSynth.load()) for (int ch : { 0, 1, 10, 11 }) juce::FloatVectorOperations::clear (busBuf.getWritePointer (ch), n);   // SYNTH bo'limi o'chiq
        const float beatGate = gateBeat.load() ? 1.0f : 0.0f;
        float lastPos[beat::numPads]; for (auto& x : lastPos) x = -1;
        float padPk[beat::numPads] {};
        juce::uint32 newest[beat::numPads] {};
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const auto& b = *v.buf;
            const float* c0 = b.getReadPointer (0); const float* c1 = b.getReadPointer (juce::jmin (1, b.getNumChannels() - 1));
            const int bi = juce::jlimit (0, beat::numBuses, v.bus);
            auto* L = busBuf.getWritePointer (bi * 2), *R = busBuf.getWritePointer (bi * 2 + 1);
            auto* FL = busBuf.getWritePointer (10), *FR = busBuf.getWritePointer (11);
            float vpk = 0;
            for (int i = juce::jmax (0, v.delay); i < n; ++i)
            {
                const int ip = (int) v.pos; const float fr = (float) (v.pos - ip);
                if (ip < 0 || ip + 1 >= b.getNumSamples()) { v.active = false; break; }
                float xl = c0[ip] + (c0[ip + 1] - c0[ip]) * fr, xr = c1[ip] + (c1[ip + 1] - c1[ip]) * fr;
                if (v.fType > 0)
                {
                    if (v.onePole && v.fType != 3)
                    {   // 1P: 6 dB/okt
                        const float ll = v.op.lp (xl, 0), lr = v.op.lp (xr, 1);
                        xl = v.fType == 1 ? ll : xl - ll; xr = v.fType == 1 ? lr : xr - lr;
                    }
                    else for (int st = 0; st < v.fStages; ++st) { xl = v.svf[st].process (xl, 0, v.fType); xr = v.svf[st].process (xr, 1, v.fType); }
                    xl *= v.fGain; xr *= v.fGain;
                }
                const double remain = v.reverse ? v.pos - v.a : v.b - v.pos;
                float fade = 1.0f;
                if (v.decayLen > 0 && remain < v.decayLen) fade = (float) (remain / v.decayLen);
                if (v.played > v.gateLen && ! v.releasing) { v.releasing = true; v.relInc = 1.0f / (0.006f * (float) outRate); }
                if (v.env < 1.0f && ! v.releasing) v.env = juce::jmin (1.0f, v.env + v.atkInc);
                if (v.releasing) { v.env -= v.relInc > 0 ? v.relInc : 0.01f; if (v.env <= 0) { v.active = false; break; } }
                float ahd = 1.0f;
                if (v.sus < 0.999f)
                {
                    const double t = v.played - v.ahdA - v.ahdH;
                    if (t > 0) ahd = v.ahdD > 1 && t < v.ahdD ? 1.0f - (1.0f - v.sus) * (float) (t / v.ahdD) : v.sus;
                }
                const float g = v.env * fade * ahd * beatGate;
                if (v.apDepth > 0.001f && ((i - juce::jmax (0, v.delay)) & 31) == 0)
                {   // AUTO-PAN: tempo bilan sinxron (takt boshiga bog'langan) chap-o'ng tebranish
                    const double ph = std::fmod (apBeat0 + i * apInc, v.apRate) / v.apRate;
                    const float lfo = v.apShape == 1 ? (float) (1.0 - 4.0 * std::abs (ph - 0.5))                  // uchburchak
                                    : v.apShape == 2 ? (ph < 0.5 ? 1.0f : -1.0f)                                    // kvadrat (ping-pong)
                                                     : (float) std::sin (ph * juce::MathConstants<double>::twoPi);  // sinus
                    const float pp = juce::jlimit (-1.0f, 1.0f, v.basePan + v.apDepth * lfo);
                    v.gl = v.g0 * std::cos ((pp + 1) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
                    v.gr = v.g0 * std::sin ((pp + 1) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
                }
                const float ol = xl * v.gl * g, orr = xr * v.gr * g;
                L[i] += ol; R[i] += orr;
                vpk = juce::jmax (vpk, std::abs (ol), std::abs (orr));
                if (v.fxSend > 0) { FL[i] += ol * v.fxSend; FR[i] += orr * v.fxSend; }
                // pitch envelope
                double inc = v.inc;
                if (std::abs (v.peAmt) > 0.01f)
                {
                    if (! v.peStage2) { v.peLevel *= v.peK1; if (v.peLevel <= v.peBrk) v.peStage2 = true; } else v.peLevel *= v.peK2;
                    inc *= std::pow (2.0, v.peAmt * v.peLevel / 12.0);
                }
                v.pos += v.reverse ? -inc : inc; v.played += 1;
                if (v.reverse ? v.pos <= v.a : v.pos >= v.b) { v.active = false; break; }
            }
            padPk[v.pad] = juce::jmax (padPk[v.pad], vpk);
            v.delay = juce::jmax (0, v.delay - n);
            if (v.active && v.delay == 0 && v.startedAt >= newest[v.pad])
            { newest[v.pad] = v.startedAt; lastPos[v.pad] = (float) (v.pos / juce::jmax (1, b.getNumSamples())); }
        }
        for (int p = 0; p < beat::numPads; ++p) { padPos[p] = lastPos[p]; padPeak[p] = juce::jmax (padPk[p], padPeak[p].load() * 0.92f); }
        // FX (reverb) qaytishi
        reverb.processStereo (busBuf.getWritePointer (10), busBuf.getWritePointer (11), n);
        // shinalar -> master
        auto* L = out.getWritePointer (0, s0);
        auto* R = out.getNumChannels() > 1 ? out.getWritePointer (1, s0) : nullptr;
        for (int bi = 0; bi <= beat::numBuses + 1; ++bi)
        {
            const float gb = bi == 0 ? 1.0f : bi <= beat::numBuses ? sn.busGain[bi - 1] : sn.fxReturn;
            const int ch = bi <= beat::numBuses ? bi * 2 : 10;
            const float* a = busBuf.getReadPointer (ch), *b2 = busBuf.getReadPointer (ch + 1);
            float pk = 0;
            for (int i = 0; i < n; ++i)
            {
                const float l = a[i] * gb * sn.master, r = b2[i] * gb * sn.master;
                L[i] += l; if (R) R[i] += r;
                pk = juce::jmax (pk, std::abs (l), std::abs (r));
            }
            busPeak[bi] = juce::jmax (pk, busPeak[bi].load() * 0.92f);
        }
        // ---- Master imager: stereo kenglik (M/S), BASS MONO (120 Hz dan past — mono), tahlil (goniometr, korrelyatsiya)
        if (R != nullptr)
        {
            const float w = sn.width; const bool bm = sn.bassMono;
            double sLR = 0, sLL = 0, sRR = 0, sM = 0, sS = 0;
            int wp = scopeW.load (std::memory_order_relaxed);
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (L[i] + R[i]); float sd = 0.5f * (L[i] - R[i]);
                if (bm) { sideLp += bassA * (sd - sideLp); sd -= sideLp; }
                sd *= w;
                const float l = m + sd, r = m - sd;
                L[i] = l; R[i] = r;
                sLR += (double) l * r; sLL += (double) l * l; sRR += (double) r * r; sM += (double) m * m; sS += (double) sd * sd;
                if ((++scopeDecim & 1) == 0)
                {
                    scopeL[(size_t) (wp & (scopeN - 1))].store (l, std::memory_order_relaxed);
                    scopeR[(size_t) (wp & (scopeN - 1))].store (r, std::memory_order_relaxed);
                    ++wp;
                }
            }
            scopeW.store (wp, std::memory_order_release);
            if (const double den = std::sqrt (sLL * sRR); den > 1e-9)
                imgCorr = imgCorr.load() * 0.85f + 0.15f * (float) (sLR / den);
            if (sM + sS > 1e-9) imgSide = imgSide.load() * 0.85f + 0.15f * (float) (sS / (sM + sS));
            if (! juce::approximatelyEqual (sideLp, sideLp)) sideLp = 0;   // NaN himoyasi
        }
    }
public:
    // master imager tahlili (UI o'qiydi)
    static constexpr int scopeN = 1024;
    std::array<std::atomic<float>, scopeN> scopeL {}, scopeR {};
    std::atomic<int> scopeW { 0 };
    std::atomic<float> imgCorr { 1.0f }, imgSide { 0.0f };
private:
    float bassA = 0.015f, sideLp = 0; unsigned scopeDecim = 0;
public:
    std::atomic<float> padPeak[beat::numPads] {};         // har pad chiqishi (mikser metrlari)
    std::atomic<float> padPos[beat::numPads] {};          // pad'ning hozir chalinayotgan joyi (0..1), -1 = jim
    std::atomic<float> busPeak[beat::numBuses + 2] {};    // 0 = master (to'g'ridan), 1..4 = Bus, 5 = FX
private:
    juce::AudioBuffer<float> busBuf { 12, 8192 };
    juce::Reverb reverb;
    std::array<Voice, 48> voices; unsigned nextSteal = 0;
    std::shared_ptr<const beat::Snapshot> snap; juce::SpinLock snapLock;
    std::atomic<double> bpmCache { 120.0 };
    double outRate = 48000; bool dirty = false;
    double apBeat0 = 0, apInc = 0, apFree = 0;      // AUTO-PAN fazasi (audio oqimi)
public:
    std::atomic<bool> gateBeat { true }, gateSynth { true };   // bo'lim MUTE / SOLO (plagin: BEAT / SYNTH)
private:
    juce::AbstractFifo uiFifo { 64 }; std::array<int, 64> uiQueue {};
    synth::Engine synthEng; std::shared_ptr<const synth::Snap> synthSnap; bool synthWasPlaying = false;
    juce::AbstractFifo synthFifo { 64 }; std::array<int, 64> synthQueue {};
    std::atomic<double> synthBeat { -1.0 };
    std::vector<float> kickCache; juce::uint32 kickCacheAt = 0;
public:
    juce::AbstractFifo recFifo { 256 }; std::array<int, 256> recQueue {};
private:
};

// =============================================================================  AZ BEAT muharriri
class BeatEditor : public te::Plugin::EditorComponent, private juce::Timer, public juce::FileDragAndDropTarget, public juce::DragAndDropTarget, public FrameHeaderProvider
{
public:
    // MASTER kanal insert (AZ BEAT plaginida: AZ-4000 mastering limiter)
    std::function<void()> onMasterInsert;
    std::function<bool()> masterInsertOn;
    std::function<float()> finalPeak;      // plagin chiqishi (SYNTH, DJ, LOOPS bilan) — me'yordan oshish ogohlantirishi
    // AZ SYNTH oynasi ostida ko'rsatiladigan mikser bo'limi (tuval koordinatalari)
    juce::Rectangle<int> mixerBounds() const { return secs.size() > (int) secMix ? secs[secMix]->getBounds() : juce::Rectangle<int>(); }
    explicit BeatEditor (AzBeatPlugin& p) : plugin (p)
    {
        for (auto* b : { &loadKitB, &saveKitB, &defaultB, &sliceB, &toMidiB, &seqB, &clearB, &humanB, &loadSmpB, &revB, &syncB, &muteB, &soloB, &normB, &prevB, &nextB })
        { addAndMakeVisible (b); b->getProperties().set ("radius", 5.0f); }
        loadKitB.setButtonText ("Kit..."); saveKitB.setButtonText (U ("Saqlash")); defaultB.setButtonText (U ("AZ kit"));
        sliceB.setButtonText (U ("Slice loop...")); toMidiB.setButtonText (U ("Pattern \xe2\x86\x92 MIDI")); seqB.setButtonText ("SEQ");
        clearB.setButtonText (U ("Tozalash")); humanB.setButtonText ("Humanize"); loadSmpB.setButtonText (U ("Sample..."));
        revB.setButtonText ("REVERSE"); syncB.setButtonText ("SYNC"); muteB.setButtonText ("M"); soloB.setButtonText ("S");
        normB.setButtonText ("NORMALIZE"); normB.setTooltip (U ("Past signalli sample'ni -1 dBFS cho'qqiga ko'tarish"));
        prevB.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x80")); nextB.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xb6"));
        prevB.setTooltip (U ("Papkadagi oldingi sample (\xe2\x86\x90). Shift: oldingi MOS sample"));
        nextB.setTooltip (U ("Papkadagi keyingi sample (\xe2\x86\x92). Shift: keyingi MOS sample (tonallik/BPM)"));
        prevB.onClick = [this] { azgate::track ("sample_browse"); browse (-1, juce::ModifierKeys::currentModifiers.isShiftDown()); };
        nextB.onClick = [this] { azgate::track ("sample_browse"); browse (+1, juce::ModifierKeys::currentModifiers.isShiftDown()); };
        normB.onClick = [this] { azgate::track ("normalize"); plugin.pad (sel).setProperty ("norm", normB.getToggleState(), plugin.um()); plugin.previewPad (sel); };
        setWantsKeyboardFocus (true);
        sliceB.setTooltip (U ("Loopni transientlar bo'yicha 20 padga bo'lish va patternni avtomatik yozish (Nerve)"));
        #if AZ_BEAT_PLUGIN
        toMidiB.setTooltip (U ("Patternni .mid fayl qilib saqlash (yoki tepadagi MIDI belgisini DAW trekiga sudrang)"));
#else
        toMidiB.setTooltip (U ("Patternni trekka MIDI klip qilib qo'yish (keyin tahrirlash uchun)"));
#endif
        syncB.setTooltip (U ("Loopni loyiha tempiga moslash"));
        for (auto* b : { &seqB, &revB, &syncB, &muteB, &soloB, &normB }) b->setClickingTogglesState (true);
        normB.setColour (juce::TextButton::buttonOnColourId, green.withAlpha (0.4f));
        seqB.setColour (juce::TextButton::buttonOnColourId, green.withAlpha (0.4f));
        addAndMakeVisible (lenBox); for (int b = 1; b <= 4; ++b) lenBox.addItem (juce::String (b) + " takt", b);
        lenBox.setTooltip (U ("Pattern uzunligi (taktlar) \xe2\x80\x94 kataklar soni metrga qarab"));
        addAndMakeVisible (rateBox); for (int i = 0; i < beat::numRates; ++i) rateBox.addItem (beat::rateNames[i], i + 1);
        addAndMakeVisible (chokeBox); chokeBox.addItem ("Choke: -", 1); for (int i = 1; i <= 4; ++i) chokeBox.addItem ("Choke " + juce::String (i), i + 1);
        auto knob = [this] (juce::Slider& s, double lo, double hi, double step, const juce::String& suf, double mid = 0)
        {
            addAndMakeVisible (s); s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 62, 15); s.setRange (lo, hi, step); s.setTextValueSuffix (suf);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            if (mid != 0) s.setSkewFactorFromMidPoint (mid);
        };
        knob (gainK, -36, 12, 0.1, " dB"); knob (panK, -1, 1, 0.01, ""); knob (tuneK, -24, 24, 1, " st"); knob (fineK, -100, 100, 1, " ct");
        knob (atkK, 0, 200, 0.5, " ms", 20); knob (decK, 0, 2000, 1, " ms", 200); knob (dlyK, -250, 250, 0.1, " ms");
        dlyK.getProperties().set ("bipolar", true); dlyK.setDoubleClickReturnValue (true, 0);
        dlyK.setTooltip (U ("Delay: sample'ni kechiktirish (+) yoki ertaroq chalish (\xe2\x88\x92), millisekundda")); knob (swingK, 0, 75, 1, "%");
        panK.getProperties().set ("bipolar", true); tuneK.getProperties().set ("bipolar", true); fineK.getProperties().set ("bipolar", true);
        gainK.setDoubleClickReturnValue (true, 0); panK.setDoubleClickReturnValue (true, 0); tuneK.setDoubleClickReturnValue (true, 0); fineK.setDoubleClickReturnValue (true, 0);

        auto bindPad = [this] (juce::Slider& s, const char* id) { s.onValueChange = [this, &s, id] { azgate::trackT ("knob"); plugin.pad (sel).setProperty (id, s.getValue(), plugin.um()); repaint(); }; };
        bindPad (gainK, "gain"); bindPad (panK, "pan");
        gainK.onValueChange = [this] { azgate::trackT ("knob"); plugin.pad (sel).setProperty ("gain", gainK.getValue(), plugin.um()); padF[sel].setValue (gainK.getValue(), juce::dontSendNotification); repaint(); };
        atkK.textFromValueFunction = decK.textFromValueFunction = [] (double v) { return v >= 1000 ? juce::String (v / 1000.0, 2) + " s" : juce::String (v, v < 10 ? 1 : 0) + " ms"; }; bindPad (tuneK, "tune"); bindPad (fineK, "fine"); bindPad (atkK, "attack"); bindPad (decK, "decay"); bindPad (dlyK, "delay");
        swingK.onValueChange = [this] { plugin.state.setProperty ("swing", swingK.getValue() / 100.0, plugin.um()); };
        revB.onClick  = [this] { azgate::track ("reverse"); plugin.pad (sel).setProperty ("reverse", revB.getToggleState(), plugin.um()); repaint(); };
        syncB.onClick = [this] { azgate::track ("sync"); plugin.pad (sel).setProperty ("sync", syncB.getToggleState(), plugin.um()); };
        muteB.onClick = [this] { azgate::track ("mute_solo"); plugin.pad (sel).setProperty ("mute", muteB.getToggleState(), plugin.um()); repaint(); };
        soloB.onClick = [this] { azgate::track ("mute_solo"); plugin.pad (sel).setProperty ("solo", soloB.getToggleState(), plugin.um()); repaint(); };
        chokeBox.onChange = [this] { plugin.pad (sel).setProperty ("choke", chokeBox.getSelectedId() - 1, plugin.um()); };
        // AUTO-PAN: tanlangan pad tempo bilan sinxron chap-o'ng yuradi
        addAndMakeVisible (autoPanB); autoPanB.setButtonText ("AUTO-PAN"); autoPanB.setClickingTogglesState (true);
        autoPanB.getProperties().set ("radius", 5.0f); autoPanB.setWantsKeyboardFocus (false);
        autoPanB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4ad6ff)); autoPanB.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff101012));
        autoPanB.setTooltip (U ("AUTO-PAN: pad ovozi tempo bilan sinxron chap-o'ng yuradi (tezlik, shakl va chuqurlik yonida)"));
        autoPanB.onClick = [this] { azgate::track ("autopan"); plugin.pad (sel).setProperty ("ap_on", autoPanB.getToggleState(), plugin.um()); repaint(); };
        addAndMakeVisible (apRateBox);
        for (int i = 0; i < beat::numApRates; ++i) apRateBox.addItem (U (beat::apRateNames[i]), i + 1);
        apRateBox.addSeparator();
        apRateBox.addItem (U ("Shakl: sinus"), 101); apRateBox.addItem (U ("Shakl: uchburchak"), 102); apRateBox.addItem (U ("Shakl: ping-pong"), 103);
        apRateBox.setTooltip (U ("AUTO-PAN tezligi (zarb / takt bo'yicha) va shakli"));
        apRateBox.onChange = [this]
        {
            const int id = apRateBox.getSelectedId(); auto v = plugin.pad (sel);
            if (id > 100) v.setProperty ("ap_shape", id - 101, plugin.um()); else if (id > 0) v.setProperty ("ap_rate", id - 1, plugin.um());
            refresh();
        };
        addAndMakeVisible (apDepthS); apDepthS.setSliderStyle (juce::Slider::LinearBar); apDepthS.setRange (0, 100, 1);
        apDepthS.setTextValueSuffix (U ("% chuqurlik")); apDepthS.setDoubleClickReturnValue (true, 70);
        apDepthS.setColour (juce::Slider::trackColourId, juce::Colour (0xff4ad6ff).withAlpha (0.35f));
        apDepthS.setTooltip (U ("AUTO-PAN chuqurligi: 100% = to'liq chapdan to'liq o'ngga"));
        apDepthS.onValueChange = [this] { plugin.pad (sel).setProperty ("ap_depth", apDepthS.getValue(), plugin.um()); };
        seqB.onClick = [this] { plugin.state.setProperty ("seqOn", seqB.getToggleState(), plugin.um()); };
        lenBox.onChange = [this] { plugin.setMeter ((int) plugin.state.getProperty ("meter", 0), lenBox.getSelectedId(), plugin.um()); refresh(); };
        rateBox.onChange = [this] { plugin.state.setProperty ("rate", rateBox.getSelectedId() - 1, plugin.um()); };
        clearB.onClick = [this]
        {
            azgate::track ("clear");
            juce::PopupMenu m; m.addItem (1, U ("Tanlangan pad qatorini tozalash")); m.addItem (2, U ("Butun patternni tozalash"));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&clearB), [this] (int r)
            {
                for (int p = 0; p < beat::numPads; ++p) if (r == 2 || (r == 1 && p == sel)) plugin.pad (p).setProperty ("steps", juce::String::repeatedString ("0,", beat::maxSteps), plugin.um());
                repaint();
            });
        };
        humanB.onClick = [this]
        {
            AZ_GATE ("humanize");
            juce::Random r;
            for (int p = 0; p < beat::numPads; ++p) for (int s = 0; s < plugin.length(); ++s)
                if (const int v = plugin.stepVel (p, s); v > 0) plugin.setStep (p, s, juce::jlimit (30, 127, v + r.nextInt ({ -14, 15 })), plugin.um());
            repaint();
        };
        loadSmpB.onClick = [this] { AZ_GATE ("sample_load"); chooseFile (U ("Sample tanlang"), "*.wav;*.aif;*.aiff;*.flac;*.mp3", false, [this] (juce::File f) { plugin.loadSample (sel, f); refresh(); }); };
        loadKitB.onClick = [this] { AZ_GATE ("kit_load"); chooseFile (U ("AZ BEAT kit"), "*.azkit", false, [this] (juce::File f) { plugin.loadKit (f); refresh(); }); };
        saveKitB.onClick = [this] { AZ_GATE ("kit_save"); chooseFile (U ("Kitni saqlash"), "*.azkit", true, [this] (juce::File f) { plugin.saveKit (f.withFileExtension ("azkit")); }); };
        defaultB.onClick = [this] { azgate::track ("kit_default"); plugin.loadDefaultKit (false); refresh(); };
        sliceB.onClick = [this] { AZ_GATE ("slice"); chooseFile (U ("Loop tanlang (Slice)"), "*.wav;*.aif;*.aiff;*.flac;*.mp3", false, [this] (juce::File f) { doSlice (f); }); };
        toMidiB.onClick = [this] { patternToMidi(); };

        // ---- Nerve lane tablari: velocity + 7 lane
        for (int i = 0; i < 8; ++i)
        {
            auto* b = laneTabs.add (new juce::TextButton (i == 0 ? juce::String ("velocity") : juce::String (beat::laneNames[i - 1])));
            addAndMakeVisible (b); b->setClickingTogglesState (true); b->setRadioGroupId (771);
            b->getProperties().set ("radius", 4.0f);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4ad6ff).withAlpha (0.35f));
            b->onClick = [this, i] { if (laneTabs[i]->getToggleState()) { lane = i - 1; repaint(); } };
        }
        laneTabs[0]->setToggleState (true, juce::dontSendNotification);
        laneTabs[0]->setTooltip (U ("Step velocity (Nerve)"));

        // ---- Buses (Battery): Bus 1-4, FX qaytishi, Master — vertikal faderlar, g'ildirak bilan ham
        auto fader = [this] (juce::Slider& f, const juce::String& prop, double def)
        {
            addAndMakeVisible (f); f.setSliderStyle (juce::Slider::LinearVertical);
            f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); f.setRange (-60.0, 6.0, 0.1); f.setSkewFactorFromMidPoint (-12.0);
            f.setTextValueSuffix (" dB"); f.setDoubleClickReturnValue (true, def); f.setScrollWheelEnabled (true);
            f.setMouseDragSensitivity (180);
            f.onValueChange = [this, &f, prop] { plugin.state.setProperty (prop, f.getValue(), plugin.um()); };
        };
        for (int b = 0; b < beat::numBuses; ++b) fader (busF[b], "bus" + juce::String (b + 1), 0.0);
        fader (fxF, "fxReturn", -6.0);
        fader (masterK, "master", 0.0);
        masterK.onValueChange = [this] { plugin.state.setProperty ("master", masterK.getValue(), plugin.um()); };
        // ---- Pad mikseri: har sample'ning o'z faderi (pad gain), metri, M/S, chiqish shinasi
        for (int p = 0; p < beat::numPads; ++p)
        {
            auto& f = padF[p];
            addAndMakeVisible (f); f.setSliderStyle (juce::Slider::LinearVertical); f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            f.setRange (-60.0, 12.0, 0.1); f.setSkewFactorFromMidPoint (-12.0); f.setDoubleClickReturnValue (true, 0.0); f.setScrollWheelEnabled (true);
            f.setMouseDragSensitivity (180); f.setPopupDisplayEnabled (true, true, this); f.setTextValueSuffix (" dB");
            f.setColour (juce::Slider::trackColourId, beatColour (p));
            f.onValueChange = [this, p]
            {
                plugin.pad (p).setProperty ("gain", padF[p].getValue(), plugin.um());
                if (p == sel) gainK.setValue (padF[p].getValue(), juce::dontSendNotification);
                repaintNat (mixPanel());
            };
            f.onDragStart = [this, p] { azgate::trackT ("mixer"); if (sel != p) { sel = p; refresh(); } };
        }
        addChildComponent (nameEd);
        nameEd.setFont (font (12, 600)); nameEd.setJustification (juce::Justification::centredLeft); nameEd.setIndents (6, 2);
        nameEd.setColour (juce::TextEditor::backgroundColourId, bg1); nameEd.setColour (juce::TextEditor::outlineColourId, red);
        nameEd.setColour (juce::TextEditor::focusedOutlineColourId, red);
        nameEd.onReturnKey = [this] { commitRename(); };
        nameEd.onEscapeKey = [this] { nameEd.setVisible (false); };
        nameEd.onFocusLost = [this] { commitRename(); };
        addAndMakeVisible (busBox);
        busBox.addItem ("Out: Master", 1); for (int b = 1; b <= beat::numBuses; ++b) busBox.addItem ("Out: Bus " + juce::String (b), b + 1);
        busBox.setTooltip (U ("Tanlangan pad qaysi shinaga chiqadi (Battery Buses)"));
        busBox.onChange = [this] { plugin.pad (sel).setProperty ("bus", busBox.getSelectedId() - 1, plugin.um()); repaint(); };

        // ---- Pitch Envelope (Battery)
        knob (peAmtK, -48, 48, 0.1, " st"); peAmtK.getProperties().set ("bipolar", true); peAmtK.setDoubleClickReturnValue (true, 0);
        knob (peD1K, 1, 2000, 1, " ms", 80); knob (peBrkK, 0, 1, 0.01, ""); knob (peD2K, 1, 5000, 1, " ms", 400);
        bindPad (peAmtK, "pe_amt"); bindPad (peD1K, "pe_d1"); bindPad (peBrkK, "pe_brk"); bindPad (peD2K, "pe_d2");
        // ---- Amp envelope (Battery): Attack, Hold, Decay, Sustain, Release
        knob (holdK, 0, 5000, 1, " ms", 300); knob (envDecK, 0, 5000, 1, " ms", 300); knob (susK, 0, 1, 0.01, "");
        susK.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
        susK.setDoubleClickReturnValue (true, 1.0); holdK.setDoubleClickReturnValue (true, 0); envDecK.setDoubleClickReturnValue (true, 0);
        bindPad (holdK, "hold"); bindPad (envDecK, "env_dec"); bindPad (susK, "sustain");
        peBrkK.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };

        // ---- Filter / EQ (Battery)
        const char* ft[] = { "OFF", "LOWPASS", "HIPASS", "BANDPASS" };
        for (int i = 0; i < 4; ++i)
        {
            auto* b = fTypeB.add (new juce::TextButton (ft[i])); addAndMakeVisible (b);
            b->setClickingTogglesState (true); b->setRadioGroupId (772); b->getProperties().set ("radius", 4.0f);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc04a).withAlpha (0.35f));
            b->onClick = [this, i] { if (fTypeB[i]->getToggleState()) { azgate::track ("filter"); plugin.pad (sel).setProperty ("f_type", i, plugin.um()); repaint(); } };
        }
        const char* fs[] = { "1P", "2P", "4P" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = fSlopeB.add (new juce::TextButton (fs[i])); addAndMakeVisible (b);
            b->setClickingTogglesState (true); b->setRadioGroupId (773); b->getProperties().set ("radius", 4.0f);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc04a).withAlpha (0.35f));
            b->setTooltip (i == 0 ? "6 dB/okt" : i == 1 ? "12 dB/okt" : "24 dB/okt");
            b->onClick = [this, i] { if (fSlopeB[i]->getToggleState()) { plugin.pad (sel).setProperty ("f_slope", i, plugin.um()); repaint(); } };
        }
        knob (fCutK, 20, 20000, 1, "", 1000); knob (fResK, 0, 1, 0.01, ""); knob (fGainK, -24, 24, 0.1, " dB");
        fGainK.getProperties().set ("bipolar", true); fGainK.setDoubleClickReturnValue (true, 0); fCutK.setDoubleClickReturnValue (true, 20000);
        fResK.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
        fCutK.textFromValueFunction = [] (double v) { return v >= 1000 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
        bindPad (fCutK, "f_cut"); bindPad (fResK, "f_res"); bindPad (fGainK, "f_gain");
        for (auto* k : { &gainK, &panK, &tuneK, &fineK, &atkK, &decK, &dlyK, &swingK, &peAmtK, &peD1K, &peBrkK, &peD2K, &fCutK, &fResK, &fGainK, &holdK, &envDecK, &susK })
            k->setScrollWheelEnabled (true);
        refresh();
        holdK.textFromValueFunction = envDecK.textFromValueFunction = atkK.textFromValueFunction;
        for (auto* k : { &atkK, &decK, &holdK, &envDecK }) k->setTextValueSuffix ({});
        initDrumSeq();
        // ---- Master imager (kenglik + BASS MONO) va "Lupa"
        knob (widthK, 0, 200, 1, "%"); widthK.setDoubleClickReturnValue (true, 100);
        widthK.setTooltip (U ("Master stereo kengligi: 0% = mono, 100% = asl holat, 200% = keng. Ikki marta bosish: 100%"));
        widthK.onValueChange = [this] { plugin.state.setProperty ("mWidth", widthK.getValue() / 100.0, plugin.um()); };
        addAndMakeVisible (bassMonoB); bassMonoB.setButtonText ("BASS MONO"); bassMonoB.setClickingTogglesState (true);
        bassMonoB.getProperties().set ("radius", 4.0f); bassMonoB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4ad6ff).withAlpha (0.4f));
        bassMonoB.setTooltip (U ("120 Hz dan past chastotalarni mono qilish (kick va bas markazda, klubda ham barqaror)"));
        bassMonoB.onClick = [this] { azgate::track ("imager_bassmono"); plugin.state.setProperty ("mBassMono", bassMonoB.getToggleState(), plugin.um()); };
        addAndMakeVisible (lupaB); lupaB.setClickingTogglesState (true); lupaB.getProperties().set ("radius", 5.0f);
        lupaB.setButtonText (U ("Lupa")); lupaB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4ad6ff).withAlpha (0.35f));
        lupaB.setTooltip (U ("Lupa: sichqoncha bo'lim ustiga borganda bo'lim yaqinlashadi (kattalashadi), ketganda joyiga qaytadi"));
        lupaB.setToggleState ((bool) plugin.state.getProperty ("uiLupa", true), juce::dontSendNotification);
        lupaB.onClick = [this] { plugin.state.setProperty ("uiLupa", lupaB.getToggleState(), nullptr); };
        {
            const char* titles[numSecs] = { "PAD \xc2\xb7 SAMPLE", "PAD SOZLAMALARI \xc2\xb7 MASTER IMAGER", "PITCH ENVELOPE", "FILTER / EQ", "AMP ENVELOPE", "DRUM-SEQ", "MIKSER" };
            const int mask = (int) plugin.state.getProperty ("uiCollapsed", 0);
            for (int i = 0; i < numSecs; ++i)
            {
                auto* sc = secs.add (new Section (*this, i, U (titles[i])));
                sc->collapsed = (mask >> i) & 1;
                addAndMakeVisible (sc);
            }
        }
        refresh();
        setSize (defaultW, sectionsHeight());
        lupaTimer.startTimerHz (60);
        startTimerHz (30);
    }
    ~BeatEditor() override
    {
        stopTimer(); lupaTimer.stopTimer();
        for (auto* c : { (juce::Component*) &nameEd }) if (auto* pp = c->getParentComponent()) pp->removeChildComponent (c);
        for (auto& m : managed) if (auto* pp = m.first->getParentComponent()) pp->removeChildComponent (m.first);
        if (auto* pp = header.getParentComponent()) pp->removeChildComponent (&header);   // oyna paneli bizdan keyin o'chadi
    }
    juce::Component* frameHeader() override { return &header; }
    bool allowWindowResizing() override { return false; }
    juce::ComponentBoundsConstrainer* getBoundsConstrainer() override { return nullptr; }

    void refresh()
    {
        auto v = plugin.pad (sel);
        for (auto [s, id] : std::initializer_list<std::pair<juce::Slider*, const char*>> { { &gainK, "gain" }, { &panK, "pan" }, { &tuneK, "tune" }, { &fineK, "fine" }, { &atkK, "attack" }, { &decK, "decay" }, { &dlyK, "delay" } })
            s->setValue ((double) v[id], juce::dontSendNotification);
        normB.setToggleState (v["norm"], juce::dontSendNotification);
        updateMatch();
        revB.setToggleState (v["reverse"], juce::dontSendNotification); syncB.setToggleState (v["sync"], juce::dontSendNotification);
        muteB.setToggleState (v["mute"], juce::dontSendNotification); soloB.setToggleState (v["solo"], juce::dontSendNotification);
        chokeBox.setSelectedId ((int) v["choke"] + 1, juce::dontSendNotification);
        autoPanB.setToggleState ((bool) v.getProperty ("ap_on", false), juce::dontSendNotification);
        apRateBox.setSelectedId ((int) v.getProperty ("ap_rate", 4) + 1, juce::dontSendNotification);
        {
            static const char* sh[] = { "sinus", "uchburchak", "ping-pong" };
            apRateBox.setText (U (beat::apRateNames[juce::jlimit (0, beat::numApRates - 1, (int) v.getProperty ("ap_rate", 4))]) + juce::String::fromUTF8 (" \xc2\xb7 ")
                               + U (sh[juce::jlimit (0, 2, (int) v.getProperty ("ap_shape", 0))]), juce::dontSendNotification);
        }
        apDepthS.setValue ((double) v.getProperty ("ap_depth", 70), juce::dontSendNotification);
        seqB.setToggleState (plugin.state["seqOn"], juce::dontSendNotification);
        lenBox.setSelectedId (juce::jlimit (1, 4, plugin.bars()), juce::dontSendNotification);
        refreshDrumSeq();
        rateBox.setSelectedId ((int) plugin.state["rate"] + 1, juce::dontSendNotification);
        swingK.setValue ((double) plugin.state["swing"] * 100.0, juce::dontSendNotification);
        masterK.setValue ((double) plugin.state["master"], juce::dontSendNotification);
        widthK.setValue ((double) plugin.state.getProperty ("mWidth", 1.0) * 100.0, juce::dontSendNotification);
        bassMonoB.setToggleState ((bool) plugin.state.getProperty ("mBassMono", false), juce::dontSendNotification);
        for (int b = 0; b < beat::numBuses; ++b) busF[b].setValue ((double) plugin.state.getProperty ("bus" + juce::String (b + 1), 0.0), juce::dontSendNotification);
        fxF.setValue ((double) plugin.state.getProperty ("fxReturn", -6.0), juce::dontSendNotification);
        for (int p = 0; p < beat::numPads; ++p) padF[p].setValue ((double) plugin.pad (p)["gain"], juce::dontSendNotification);
        holdK.setValue ((double) v.getProperty ("hold", 0.0), juce::dontSendNotification);
        envDecK.setValue ((double) v.getProperty ("env_dec", 0.0), juce::dontSendNotification);
        susK.setValue ((double) v.getProperty ("sustain", 1.0), juce::dontSendNotification);
        busBox.setSelectedId ((int) v.getProperty ("bus", 0) + 1, juce::dontSendNotification);
        for (auto [s, id, d] : std::initializer_list<std::tuple<juce::Slider*, const char*, double>> { { &peAmtK, "pe_amt", 0.0 }, { &peD1K, "pe_d1", 60.0 }, { &peBrkK, "pe_brk", 0.3 }, { &peD2K, "pe_d2", 300.0 },
                                                                                                      { &fCutK, "f_cut", 20000.0 }, { &fResK, "f_res", 0.1 }, { &fGainK, "f_gain", 0.0 } })
            s->setValue ((double) v.getProperty (id, d), juce::dontSendNotification);
        fTypeB[juce::jlimit (0, 3, (int) v.getProperty ("f_type", 0))]->setToggleState (true, juce::dontSendNotification);
        fSlopeB[juce::jlimit (0, 2, (int) v.getProperty ("f_slope", 1))]->setToggleState (true, juce::dontSendNotification);
        repaint();
    }

    // ---------------------------------------------------------------- joylashuv
    static constexpr float rowH = 16.5f;
    juce::Rectangle<float> padRect (int i) const
    {
        const int row = 4 - i / 4, col = i % 4;              // Battery: 1-pad pastki chapda (MPC kabi), 20 pad = 4 x 5
        const float sz = 70, g = 7;
        return { 16 + col * (sz + g), 64 + row * (sz + g), sz, sz };
    }
    juce::Rectangle<float> gridArea() const { return { 340, 100, (float) getWidth() - 356, beat::numPads * rowH }; }
    // pad ichidagi M / S tugmalari (o'ng yuqori burchak ostida)
    juce::Rectangle<float> padMS (int i, int which) const { auto r = padRect (i); return { r.getRight() - 31 + which * 15.0f, r.getY() + 21, 13, 12 }; }
    // sekvenser qatori nomi yonidagi M / S
    juce::Rectangle<float> rowMS (int p, int which) const { auto ga = gridArea(); return { ga.getX() + 106 - 29 + which * 14.0f, ga.getY() + p * rowH + 2, 12, rowH - 6 }; }
    juce::Rectangle<float> laneArea() const { return gridArea().withTrimmedLeft (110); }
    juce::Rectangle<float> cell (int p, int s) const
    {
        auto g = gridArea().withTrimmedLeft (110);
        const float w = g.getWidth() / plugin.length();
        return { g.getX() + s * w, g.getY() + p * rowH, w, rowH };
    }
public:
    static constexpr int defaultW = 1240, defaultH = 1136;
private:
    juce::Rectangle<float> waveArea() const { return { 16, 478, 580, 158 }; }
    juce::Rectangle<float> pePanel() const  { return { 16, 650, 290, 224 }; }
    juce::Rectangle<float> fltPanel() const { return { 314, 650, 290, 224 }; }
    juce::Rectangle<float> ampPanel() const { return { 612, 650, 312, 224 }; }
    juce::Rectangle<float> dsPanel() const  { return { 932, 650, (float) getWidth() - 948, 224 }; }
    juce::Rectangle<float> mixPanel() const { return { 16, 884, (float) getWidth() - 32, 226 }; }
    // mikser: 0..19 — padlar, 20..23 — Bus 1-4, 24 — FX, 25 — Master
    static constexpr int numStrips = beat::numPads + 6;
    juce::Rectangle<float> stripRect (int k) const
    {
        auto mp = mixPanel(); const float x0 = mp.getX() + 8, w = mp.getWidth() - 16, bw = 48;
        const float pw = (w - 6 * bw - 10) / beat::numPads;
        if (k < beat::numPads) return { x0 + k * pw, mp.getY() + 24, pw, mp.getHeight() - 28 };
        return { x0 + beat::numPads * pw + 10 + (k - beat::numPads) * bw, mp.getY() + 24, bw, mp.getHeight() - 28 };
    }
    juce::Rectangle<float> stripName (int k) const  { auto r = stripRect (k); return { r.getX() + 1, r.getY(), r.getWidth() - 2, 17 }; }
    juce::Rectangle<float> stripFader (int k) const { auto r = stripRect (k); return { r.getX() + 2, r.getY() + 20, juce::jmin (26.0f, r.getWidth() - 14), 124 }; }
    juce::Rectangle<float> stripMeter (int k) const { auto f = stripFader (k); return { f.getRight() + 2, f.getY() + 6, 5, f.getHeight() - 12 }; }
    juce::Rectangle<float> stripDb (int k) const    { auto r = stripRect (k); return { r.getX(), r.getY() + 146, r.getWidth(), 12 }; }
    juce::Rectangle<float> stripM (int k) const     { auto r = stripRect (k); return { r.getX() + 2, r.getY() + 161, (r.getWidth() - 6) * 0.5f, 15 }; }
    juce::Rectangle<float> stripS (int k) const     { auto m = stripM (k); return m.translated (m.getWidth() + 2, 0); }
    juce::Rectangle<float> stripOut (int k) const   { auto r = stripRect (k); return { r.getX() + 2, r.getY() + 179, r.getWidth() - 4, 15 }; }
    juce::String busName (int b) const   // b: 1..4
    { return plugin.state.getProperty ("busName" + juce::String (b), "BUS " + juce::String (b)).toString(); }
    juce::String padName (int p) const
    { const auto n = plugin.pad (p)["name"].toString(); return n.isNotEmpty() ? n : "Pad " + juce::String (p + 1); }

    void resized() override
    {
        auto top = juce::Rectangle<int> (200, 14, getWidth() - 214, 30);
        loadKitB.setBounds (top.removeFromLeft (64)); top.removeFromLeft (4); saveKitB.setBounds (top.removeFromLeft (70)); top.removeFromLeft (4);
        defaultB.setBounds (top.removeFromLeft (66)); top.removeFromLeft (16);
        sliceB.setBounds (top.removeFromLeft (110)); top.removeFromLeft (4); toMidiB.setBounds (top.removeFromLeft (120)); top.removeFromLeft (16);
        seqB.setBounds (top.removeFromLeft (52)); top.removeFromLeft (4); lenBox.setBounds (top.removeFromLeft (88)); top.removeFromLeft (4);
        rateBox.setBounds (top.removeFromLeft (70)); top.removeFromLeft (4); clearB.setBounds (top.removeFromLeft (76)); top.removeFromLeft (4);
        humanB.setBounds (top.removeFromLeft (86));
        lupaB.setBounds (top.removeFromRight (70));
        // Nerve lane tablari
        {
            int x = 340; const int w = (int) ((getWidth() - 356 - 7 * 4) / 8);
            for (auto* b : laneTabs) { b->setBounds (x, 60, w, 22); x += w + 4; }
        }
        // pad paneli
        const int y = 470;
        int x = 620;
        for (auto* k : { &gainK, &panK, &tuneK, &fineK, &dlyK }) { k->setBounds (x, y + 6, 58, 78); x += 64; }
        swingK.setBounds (getWidth() - 82, y + 6, 64, 78);
        { auto ir = imagerRect(); widthK.setBounds ((int) ir.getX() + 112, (int) ir.getY() + 14, 76, 64); bassMonoB.setBounds ((int) ir.getX() + 106, (int) ir.getY() + 96, 88, 14); }
        x = 620;
        loadSmpB.setBounds (x, 568, 90, 26); revB.setBounds (x + 96, 568, 80, 26); syncB.setBounds (x + 182, 568, 62, 26);
        chokeBox.setBounds (x + 250, 568, 96, 26); muteB.setBounds (x + 352, 568, 30, 26); soloB.setBounds (x + 386, 568, 30, 26);
        autoPanB.setBounds (x + 422, 568, 86, 26); apRateBox.setBounds (x + 512, 568, getWidth() - (x + 512) - 16, 26);
        normB.setBounds (x, 600, 120, 24); busBox.setBounds (x + 126, 600, 120, 24);
        apDepthS.setBounds (x + 422, 600, getWidth() - (x + 422) - 16, 24);
        prevB.setBounds (16, 456, 26, 18); nextB.setBounds (46, 456, 26, 18);
        // Mikser: pad faderlari + Bus 1-4, FX, Master
        for (int p = 0; p < beat::numPads; ++p) padF[p].setBounds (stripFader (p).toNearestInt());
        juce::Slider* fs[] = { &busF[0], &busF[1], &busF[2], &busF[3], &fxF, &masterK };
        for (int i = 0; i < 6; ++i) fs[i]->setBounds (stripFader (beat::numPads + i).toNearestInt());
        // Amp envelope
        {
            auto ap = ampPanel().toNearestInt(); const int kw = (ap.getWidth() - 16) / 5;
            int ax = ap.getX() + 8;
            for (auto* k : { &atkK, &holdK, &envDecK, &susK, &decK }) { const int w = juce::jmin (62, kw); k->setBounds (ax + (kw - w) / 2, ap.getY() + 136, w, 80); ax += kw; }
        }
        layoutDrumSeq();
        {
        }
        // Pitch envelope
        auto pe = pePanel().toNearestInt();
        x = pe.getX() + 8;
        for (auto* k : { &peAmtK, &peD1K, &peBrkK, &peD2K }) { k->setBounds (x, pe.getY() + 136, 66, 80); x += 70; }
        // Filter / EQ
        auto fp = fltPanel().toNearestInt();
        {
            int fx = fp.getX() + 8; const int bw = (fp.getWidth() - 16 - 3 * 3) / 4;
            for (auto* b : fTypeB) { b->setBounds (fx, fp.getY() + 24, bw, 20); fx += bw + 3; }
            fx = fp.getX() + 8;
            for (auto* b : fSlopeB) { b->setBounds (fx, fp.getY() + 48, 36, 20); fx += 39; }
            fx = fp.getX() + 8; const int kw = (fp.getWidth() - 16) / 3;
            for (auto* k : { &fCutK, &fResK, &fGainK }) { k->setBounds (fx + (kw - 66) / 2, fp.getY() + 136, 66, 80); fx += kw; }
        }
        layoutSections();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        g.fillAll (bg0);
        // sarlavha
        g.setColour (red); g.fillRoundedRectangle (16, 14, 30, 30, 8);
        label (g, "AZ", { 16, 14, 30, 30 }, 12, Colours::white, Justification::centred, 800);
        label (g, "AZ BEAT", { 54, 12, 140, 18 }, 15, text, Justification::centredLeft, 800);
        label (g, plugin.state["kit"].toString().isEmpty() ? String ("Kit") : plugin.state["kit"].toString(), { 54, 30, 140, 14 }, 9.5f, dim, Justification::centredLeft, 500);
        // padlar (Battery)
        const auto now = Time::getMillisecondCounter();
        for (int i = 0; i < beat::numPads; ++i)
        {
            auto r = padRect (i); auto v = plugin.pad (i);
            const bool has = v["file"].toString().isNotEmpty();
            const float hit = jlimit (0.0f, 1.0f, 1.0f - (float) (now - plugin.padHit[i].load()) / 220.0f);
            const auto col = beatColour (i);
            g.setColour (col.withAlpha (has ? 0.16f + hit * 0.5f : 0.04f)); g.fillRoundedRectangle (r, 10);
            g.setColour (i == sel ? Colours::white.withAlpha (0.85f) : col.withAlpha (has ? 0.55f : 0.15f)); g.drawRoundedRectangle (r.reduced (0.5f), 10, i == sel ? 2.0f : 1.0f);
            // glyans
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getCentreY(), false));
            g.fillRoundedRectangle (r.reduced (2).withHeight (r.getHeight() * 0.45f), 8);
            label (g, String (i + 1), r.reduced (8, 6).withHeight (12), 9, dim, Justification::topLeft, 700);
            label (g, MidiMessage::getMidiNoteName (beat::firstNote + i, true, true, 3), r.reduced (8, 6).withHeight (12), 8.5f, dim2, Justification::topRight, 500);
            label (g, has ? v["name"].toString() : U ("bo'sh"), r.reduced (6, 0).withTrimmedTop (r.getHeight() - 26).withHeight (18), 9.5f, has ? text : dim2, Justification::centredLeft, 600);
            {   // M / S — padning o'zida bosib o'chirish / yakkalash
                const bool mu = v["mute"], so = v["solo"];
                auto mr = padMS (i, 0), sr = padMS (i, 1);
                g.setColour (mu ? yellow.withAlpha (0.85f) : Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (mr, 3);
                g.setColour (so ? green.withAlpha (0.85f) : Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (sr, 3);
                label (g, "M", mr, 8, mu ? Colours::black : dim, Justification::centred, 800);
                label (g, "S", sr, 8, so ? Colours::black : dim, Justification::centred, 800);
                if (mu) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.reduced (1).withTrimmedTop (38), 9); }
            }
            if ((int) v["choke"] > 0) label (g, "CH" + String ((int) v["choke"]), r.reduced (8, 6).withTrimmedTop (r.getHeight() - 40).withHeight (12), 8.5f, blue, Justification::centredRight, 700);
            if (! azgate::padAllowed (i))
            {   // DEMO: pad 9-20 yopiq
                g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 10);
                auto t = r.withSizeKeepingCentre (38, 16);
                g.setColour (yellow.withAlpha (0.9f)); g.fillRoundedRectangle (t, 4);
                label (g, "PRO", t, 9, Colour (0xff111111), Justification::centred, 800);
            }
        }
        caps (g, U ("PADLAR \xc2\xb7 SAMPLE'NI SUDRAB TASHLANG"), { 16, 48, 380, 12 }, 8.5f);
        // step grid (Nerve)
        const int L = plugin.length(); const int ps = plugin.playStep.load();
        auto ga = gridArea();
        const String dot = String::fromUTF8 ("  \xc2\xb7  ");
        caps (g, "SEQUENCER" + dot + String (beat::meters[jlimit (0, beat::numMeters - 1, (int) plugin.state.getProperty ("meter", 0))].name) + dot + String (L) + " step" + dot + String (beat::rateNames[jlimit (0, beat::numRates - 1, (int) plugin.state["rate"])]), { ga.getX(), 44, 500, 12 }, 8.5f);
        for (int p = 0; p < beat::numPads; ++p)
        {
            auto v = plugin.pad (p);
            auto row = Rectangle<float> (ga.getX(), ga.getY() + p * rowH, 106, rowH - 2);
            g.setColour (p == sel ? beatColour (p).withAlpha (0.25f) : Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (row, 4);
            label (g, String (p + 1) + "  " + (v["name"].toString().isEmpty() ? String::fromUTF8 ("\xe2\x80\x94") : v["name"].toString()), row.reduced (6, 0).withTrimmedRight (30), 8.5f, (bool) v["mute"] ? dim2 : text, Justification::centredLeft, 500);
            if (const int bus = (int) v.getProperty ("bus", 0); bus > 0) label (g, "B" + String (bus), row.reduced (4, 0).withTrimmedRight (28), 7.5f, Colour (0xff4ad6ff), Justification::centredRight, 700);
            {
                const bool mu = v["mute"], so = v["solo"];
                auto mr = rowMS (p, 0), sr = rowMS (p, 1);
                g.setColour (mu ? yellow.withAlpha (0.85f) : Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (mr, 2);
                g.setColour (so ? green.withAlpha (0.85f) : Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (sr, 2);
                label (g, "M", mr, 7, mu ? Colours::black : dim2, Justification::centred, 800);
                label (g, "S", sr, 7, so ? Colours::black : dim2, Justification::centred, 800);
            }
            if (! azgate::padAllowed (p)) label (g, "PRO", row.reduced (4, 0).withTrimmedRight (28), 7.5f, yellow, Justification::centredRight, 800);
            if (lane >= 0) continue;
            auto st = AzBeatPlugin::intList (v["steps"], 0), ra = AzBeatPlugin::intList (v["ratchet"], 1);
            for (int s = 0; s < L; ++s)
            {
                auto c = cell (p, s).reduced (1.0f, 1.5f);
                const bool beatStart = beat::stepLevel ((int) plugin.state.getProperty ("meter", 0), s) >= 2;
                g.setColour (Colours::white.withAlpha (s == ps ? 0.13f : beatStart ? 0.06f : 0.035f)); g.fillRoundedRectangle (c, 2.5f);
                if (const int vel = st[s]; vel > 0)
                {
                    const float h = c.getHeight() * (0.35f + 0.65f * vel / 127.0f);
                    g.setColour (beatColour (p).withAlpha (0.55f + 0.45f * vel / 127.0f)); g.fillRoundedRectangle (c.withTop (c.getBottom() - h), 2.5f);
                    if (ra[s] > 1) label (g, "x" + String (ra[s]), c, 7.5f, Colours::white, Justification::centred, 700);
                }
            }
        }
        if (lane >= 0) paintLane (g);
        // sanoq qatori (metr bo'yicha) va guruh chegaralari
        {
            const int met = (int) plugin.state.getProperty ("meter", 0);
            for (int st = 0; st < L; ++st)
            {
                auto c0 = cell (0, st);
                const int lv = beat::stepLevel (met, st);
                const auto lab = beat::countLabel (met, st);
                label (g, lab, { c0.getX(), ga.getY() - 13, c0.getWidth(), 12 }, lv >= 2 ? 9.0f : 7.5f,
                       st == ps ? Colours::white : lv == 3 ? red : lv == 2 ? text : dim2, Justification::centred, lv >= 2 ? 800 : 500);
                if (lv >= 2 && st > 0)
                {
                    g.setColour (lv == 3 ? Colours::white.withAlpha (0.35f) : Colours::white.withAlpha (0.14f));
                    g.fillRect (c0.getX() - 0.5f, ga.getY() - 2, lv == 3 ? 1.5f : 1.0f, ga.getHeight() + 2);
                }
            }
        }
        if (ps >= 0 && ps < L) { auto c = cell (0, ps); g.setColour (Colours::white.withAlpha (0.5f)); g.fillRect (c.getX(), ga.getY() - 4, c.getWidth(), 3.0f); }
        label (g, lane < 0 ? U ("Bosish: qo'yish/olish \xc2\xb7 vertikal sudrash yoki g'ildirak: velocity \xc2\xb7 Shift+bosish: ratchet \xc2\xb7 o'ng tugma: qatorni to'ldirish")
                           : U ("Lane: Pad ") + String (sel + 1) + U (" \xc2\xb7 chizib sudrang \xc2\xb7 g'ildirak: qiymat \xc2\xb1 \xc2\xb7 ikki marta bosish: standart qiymat \xc2\xb7 Alt+bosish: butun lane'ni tiklash"),
               { ga.getX(), ga.getBottom() + 4, ga.getWidth(), 14 }, 9, dim2, Justification::centredLeft, 400);
        if (dropHint >= 0) { g.setColour (Colours::white.withAlpha (0.8f)); g.drawRoundedRectangle (padRect (dropHint), 10, 2.5f); }
        if (info.isNotEmpty()) label (g, info, { 16, (float) getHeight() - 24, (float) getWidth() - 32, 18 }, 10, silver, Justification::centredLeft, 500);
        label (g, U ("MIDI: C1 (36) = Pad 1 \xe2\x80\xa6 G2 (55) = Pad 20"), { 16, (float) getHeight() - 24, (float) getWidth() - 32, 18 }, 9, dim2, Justification::centredRight, 400);
    }

    // ---------------------------------------------------------------- bo'limlar chizmasi (tabiiy koordinatalarda)
    void paintSection (int id, juce::Graphics& g)
    {
        switch (id)
        {
            case secWave:   paintWaveSec (g); break;
            case secKnobs:  paintKnobsSec (g); break;
            case secPitch:  paintPitchEnv (g); break;
            case secFilter: paintFilter (g); break;
            case secAmp:    paintAmpEnv (g); break;
            case secDs:     paintDrumSeq (g); break;
            case secMix:    paintMixer (g); break;
            default: break;
        }
    }
    void paintWaveSec (juce::Graphics& g)
    {
        using namespace juce;
        // tanlangan pad: to'lqin + start/end + playhead
        auto wa = waveArea();
        caps (g, "PAD " + String (sel + 1) + String::fromUTF8 ("  \xc2\xb7  ") + plugin.pad (sel)["name"].toString(), { wa.getX() + 64, wa.getY() - 18, 240, 12 }, 8.5f, beatColour (sel));
        if (matchText.isNotEmpty())
        {
            const Colour mc = matchScore == 2 ? green : matchScore == 1 ? yellow : red;
            auto br = Rectangle<float> (wa.getRight() - 300, wa.getY() - 21, 300, 16);
            g.setColour (mc.withAlpha (0.14f)); g.fillRoundedRectangle (br, 4);
            label (g, matchText, br.reduced (6, 0), 9, mc, Justification::centredRight, 600);
        }
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (wa, 8);
        double sr = 48000; auto buf = plugin.sampleOf (sel, sr);
        if (buf && buf->getNumSamples() > 1)
        {
            const int W = (int) wa.getWidth(); const int N = buf->getNumSamples();
            for (int x = 0; x < W; ++x)
            {
                const int a = (int) ((double) N * x / W), b = jmax (a + 1, (int) ((double) N * (x + 1) / W));
                const float m = buf->getMagnitude (0, a, jmin (b, N) - a);
                g.setColour (beatColour (sel).withAlpha (0.65f));
                g.fillRect (wa.getX() + x, wa.getCentreY() - m * wa.getHeight() * 0.45f, 1.0f, jmax (1.0f, m * wa.getHeight() * 0.9f));
            }
            const float sx = wa.getX() + wa.getWidth() * (float) (double) plugin.pad (sel)["start"], ex = wa.getX() + wa.getWidth() * (float) (double) plugin.pad (sel)["end"];
            g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (wa.withRight (sx)); g.fillRect (wa.withLeft (ex));
            g.setColour (green); g.fillRect (sx - 1, wa.getY(), 2.0f, wa.getHeight());
            g.setColour (red); g.fillRect (ex - 1, wa.getY(), 2.0f, wa.getHeight());
            label (g, "S", { sx + 3, wa.getY() + 2, 12, 12 }, 9, green, Justification::centredLeft, 800);
            label (g, "E", { ex - 13, wa.getY() + 2, 12, 12 }, 9, red, Justification::centredLeft, 800);
            paintWaveEnv (g, wa, sx, ex, N, sr);
            // ovoz qayerda ketayotgani (playhead)
            if (const float pp = plugin.padPos[sel].load(); pp >= 0.0f)
            {
                const float px = wa.getX() + wa.getWidth() * jlimit (0.0f, 1.0f, pp);
                g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (jmin (sx, px), wa.getY(), std::abs (px - sx), wa.getHeight());
                g.setColour (Colours::white); g.fillRect (px - 1.0f, wa.getY(), 2.0f, wa.getHeight());
                Path tri; tri.addTriangle (px - 5, wa.getY(), px + 5, wa.getY(), px, wa.getY() + 7); g.fillPath (tri);
            }
        }
        else label (g, U ("Sample yo'q \xe2\x80\x94 media brauzerdan sudrab tashlang yoki \"Sample...\""), wa, 10.5f, dim, Justification::centred, 500);
    }
    void paintKnobsSec (juce::Graphics& g)
    {
        using namespace juce;
        const char* kn[] = { "GAIN", "PAN", "TUNE", "FINE", "DELAY" };
        int x = 620; for (auto* n : kn) { caps (g, n, { (float) x, 458, 58, 10 }, 8, n[1] == 'E' && n[2] == 'L' ? Colour (0xff4ad6ff) : dim, Justification::centred); x += 64; }
        caps (g, "SWING", { (float) getWidth() - 82, 458, 64, 10 }, 8, dim, Justification::centred);
        g.setColour (Colours::white.withAlpha (0.06f)); g.drawVerticalLine (getWidth() - 92, 456, 560);
        paintImager (g);
    }
    juce::Rectangle<float> imagerRect() const { return { 942, 452, 200, 112 }; }
    void paintImager (juce::Graphics& g)
    {
        using namespace juce;
        auto ir = imagerRect();
        g.setColour (Colours::white.withAlpha (0.025f)); g.fillRoundedRectangle (ir, 7);
        g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (ir.reduced (0.5f), 7, 1.0f);
        caps (g, "MASTER IMAGER", { ir.getX() + 8, ir.getY() + 4, 110, 10 }, 7.5f, Colour (0xff4ad6ff));
        // ---- tovush maydoni (Ozone Imager uslubida): POLAR SAMPLE · POLAR LEVEL · LISSAJOUS — o'lchovli shkala (dBFS)
        auto sc = imagerScope();
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (sc, 6);
        constexpr int N = 1024; const int w = plugin.scopeW.load (std::memory_order_acquire);
        float pk = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const auto k = (size_t) ((w - 1 - i) & (AzBeatPlugin::scopeN - 1));
            pk = jmax (pk, std::abs (plugin.scopeL[k].load (std::memory_order_relaxed)), std::abs (plugin.scopeR[k].load (std::memory_order_relaxed)));
        }
        // me'yordan oshish: faqat haqiqiy 0 dBFS dan yuqori (namuna > 1.0) — oshgan miqdori dB da ko'rsatiladi
        {
            float mp = pk; if (finalPeak) mp = jmax (mp, finalPeak());
            if (mp > 1.0f) { clipUntil = Time::getMillisecondCounter() + 1500; clipOver = jmax (mp > 1.0f ? Decibels::gainToDecibels (mp) : 0.0f, Time::getMillisecondCounter() < clipUntil - 1400 ? clipOver : 0.0f); }
        }
        const bool clipping = Time::getMillisecondCounter() < clipUntil;
        if (! clipping) clipOver = 0.0f;
        peakHold = jmax (pk, peakHold * 0.97f);
        const auto col = Colour (0xff4ad6ff);
        auto dbR = [] (float amp) { return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (amp, -60.0f) + 48.0f) / 48.0f); };   // radius: -48 .. 0 dBFS
        const int mode = imgMode;
        if (mode < 2)
        {   // yarim aylana: chap 45° = faqat L, tepaga = mono, o'ng 45° = faqat R, gorizont = teskari faza
            const Point<float> o (sc.getCentreX(), sc.getBottom() - 13);
            const float rad = jmin (sc.getWidth() * 0.47f, sc.getHeight() - 20.0f);
            g.setColour (Colours::white.withAlpha (0.08f));
            for (float db : { 0.0f, -6.0f, -12.0f, -24.0f })
            {
                const float rr = rad * (db + 48.0f) / 48.0f;
                Path a; a.addCentredArc (o.x, o.y, rr, rr, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
                g.strokePath (a, PathStrokeType (db == 0.0f ? 1.2f : 0.7f));
            }
            g.drawLine (o.x - rad, o.y, o.x + rad, o.y, 0.8f);
            g.drawLine (o.x, o.y, o.x, o.y - rad, 0.7f);
            g.drawLine (o.x, o.y, o.x - rad * 0.7071f, o.y - rad * 0.7071f, 0.7f);
            g.drawLine (o.x, o.y, o.x + rad * 0.7071f, o.y - rad * 0.7071f, 0.7f);
            label (g, "L", { o.x - rad * 0.7071f - 9, o.y - rad * 0.7071f - 9, 9, 9 }, 7, dim2, Justification::centred, 700);
            label (g, "R", { o.x + rad * 0.7071f, o.y - rad * 0.7071f - 9, 9, 9 }, 7, dim2, Justification::centred, 700);
            label (g, "0", { o.x + 2, o.y - rad - 1, 10, 8 }, 6, dim2, Justification::centredLeft, 600);
            label (g, "-12", { o.x + 2, o.y - rad * 0.75f - 1, 16, 8 }, 6, dim2, Justification::centredLeft, 600);
            if (mode == 0)
            {   // POLAR SAMPLE: har bir namuna — nuqta
                for (int i = 0; i < N; ++i)
                {
                    const auto k = (size_t) ((w - 1 - i) & (AzBeatPlugin::scopeN - 1));
                    const float l = plugin.scopeL[k].load (std::memory_order_relaxed), r = plugin.scopeR[k].load (std::memory_order_relaxed);
                    float x = (r - l) * 0.7071f, y = (l + r) * 0.7071f;
                    if (y < 0) { x = -x; y = -y; }
                    const float amp = std::sqrt (x * x + y * y);
                    if (amp < 1e-5f) continue;
                    const float rr = rad * dbR (amp) / amp;
                    const bool over = std::abs (l) > 1.0f || std::abs (r) > 1.0f;
                    g.setColour ((over ? red : col).withAlpha (0.65f * (1.0f - (float) i / N) + 0.1f));
                    g.fillRect (o.x + x * rr - 0.6f, o.y - y * rr - 0.6f, 1.3f, 1.3f);
                }
            }
            else
            {   // POLAR LEVEL: yo'nalish bo'yicha o'rtacha daraja (nurlar)
                constexpr int B = 37; float acc[B] {}; int cnt[B] {};
                for (int i = 0; i < N; ++i)
                {
                    const auto k = (size_t) ((w - 1 - i) & (AzBeatPlugin::scopeN - 1));
                    const float l = plugin.scopeL[k].load (std::memory_order_relaxed), r = plugin.scopeR[k].load (std::memory_order_relaxed);
                    float x = (r - l) * 0.7071f, y = (l + r) * 0.7071f;
                    if (y < 0) { x = -x; y = -y; }
                    const float e = x * x + y * y; if (e < 1e-10f) continue;
                    const int b = jlimit (0, B - 1, (int) ((std::atan2 (y, x) / MathConstants<float>::pi) * (B - 1) + 0.5f));
                    acc[b] += e; ++cnt[b];
                }
                for (int b = 0; b < B; ++b)
                {
                    if (cnt[b] == 0) continue;
                    const float a = MathConstants<float>::pi * b / (B - 1), lv = std::sqrt (acc[b] / cnt[b]) * std::sqrt ((float) cnt[b] / N * B);
                    const float rr = rad * dbR (lv);
                    g.setColour (col.withAlpha (0.85f));
                    g.drawLine (o.x, o.y, o.x + std::cos (a) * rr, o.y - std::sin (a) * rr, 2.2f);
                }
            }
        }
        else
        {   // LISSAJOUS: 45° burilgan goniometr, qat'iy shkala (chekka = 0 dBFS)
            const auto c = sc.withTrimmedBottom (10).getCentre(); const float rad = jmin (sc.getWidth(), sc.getHeight() - 10) * 0.46f;
            g.setColour (Colours::white.withAlpha (0.08f));
            Path d; d.addQuadrilateral (c.x, c.y - rad, c.x + rad, c.y, c.x, c.y + rad, c.x - rad, c.y); g.strokePath (d, PathStrokeType (1.0f));
            g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 0.7f); g.drawLine (c.x - rad, c.y, c.x + rad, c.y, 0.7f);
            label (g, "L", { c.x - rad * 0.5f - 10, c.y - rad * 0.5f - 10, 9, 9 }, 7, dim2, Justification::centred, 700);
            label (g, "R", { c.x + rad * 0.5f + 1, c.y - rad * 0.5f - 10, 9, 9 }, 7, dim2, Justification::centred, 700);
            for (int i = 0; i < N; ++i)
            {
                const auto k = (size_t) ((w - 1 - i) & (AzBeatPlugin::scopeN - 1));
                const float l = plugin.scopeL[k].load (std::memory_order_relaxed), r = plugin.scopeR[k].load (std::memory_order_relaxed);
                const float x = c.x + (r - l) * 0.7071f * rad, y = c.y - (l + r) * 0.7071f * rad;
                const bool over = std::abs (l) > 1.0f || std::abs (r) > 1.0f;
                g.setColour ((over ? red : col).withAlpha (0.65f * (1.0f - (float) i / N) + 0.1f));
                g.fillRect (x - 0.6f, y - 0.6f, 1.3f, 1.3f);
            }
        }
        // rejim (bosib almashtiriladi) va cho'qqi
        static const char* modeN[] = { "POLAR SAMPLE", "POLAR LEVEL", "LISSAJOUS" };
        label (g, String (modeN[mode]) + String::fromUTF8 (" \xe2\x96\xb8"), { sc.getX() + 3, sc.getBottom() - 10, sc.getWidth() - 6, 9 }, 6.5f, Colour (0xff3ddc97), Justification::centredLeft, 800);
        label (g, "PK " + (peakHold > 1e-6f ? String (Decibels::gainToDecibels (peakHold), 1) : String ("-inf")), { sc.getX() + 3, sc.getBottom() - 10, sc.getWidth() - 6, 9 },
               6.5f, peakHold > 1.0f ? red : peakHold > 0.89f ? yellow : dim, Justification::centredRight, 700);
        if (clipping)
        {
            g.setColour (red); g.drawRoundedRectangle (sc.reduced (0.5f), 6, 1.4f);
            g.setColour (red.withAlpha (0.9f)); g.fillRoundedRectangle (sc.getX() + 4, sc.getY() + 3, sc.getWidth() - 8, 11, 3);
            label (g, String ("CLIP +") + String (clipOver, 1) + " dB", { sc.getX() + 4, sc.getY() + 3, sc.getWidth() - 8, 11 }, 7, Colours::white, Justification::centred, 800);
        }
        // korrelyatsiya: -1 (faza muammosi) .. 0 .. +1 (mono)
        const float corr = jlimit (-1.0f, 1.0f, plugin.imgCorr.load());
        auto cb = Rectangle<float> (ir.getX() + 106, ir.getY() + 82, 88, 6);
        g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (cb, 3);
        const float cx = cb.getCentreX(), vx = cb.getX() + (corr + 1.0f) * 0.5f * cb.getWidth();
        g.setColour (corr < 0 ? red : corr < 0.3f ? yellow : green);
        g.fillRoundedRectangle (Rectangle<float> (jmin (cx, vx), cb.getY(), jmax (2.0f, std::abs (vx - cx)), cb.getHeight()), 3);
        g.setColour (Colours::white.withAlpha (0.5f)); g.fillRect (cx - 0.5f, cb.getY() - 1, 1.0f, cb.getHeight() + 2);
        label (g, "-1", { cb.getX(), cb.getBottom() + 1, 20, 8 }, 6.5f, dim2, Justification::centredLeft, 600);
        label (g, "KORR " + String (corr, 2), { cb.getX() + 18, cb.getBottom() + 1, cb.getWidth() - 36, 8 }, 6.5f, dim, Justification::centred, 600);
        label (g, "+1", { cb.getRight() - 20, cb.getBottom() + 1, 20, 8 }, 6.5f, dim2, Justification::centredRight, 600);
        caps (g, "WIDTH", { ir.getX() + 112, ir.getY() + 4, 76, 10 }, 7.5f, dim, Justification::centred);
        label (g, "S " + String (roundToInt (plugin.imgSide.load() * 100)) + "%", { ir.getRight() - 40, ir.getY() + 4, 34, 10 }, 7, dim2, Justification::centredRight, 600);
    }
    // ---------------------------------------------------------------- Nerve lane (katta ustunlar)
    static bool laneBipolar (int l) { return l == beat::lanePitch || l == beat::lanePan; }
    void paintLane (juce::Graphics& g)
    {
        using namespace juce;
        auto la = laneArea(); const int L = plugin.length(); const int ps = plugin.playStep.load();
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (la, 6);
        const Colour col = beatColour (sel);
        const float w = la.getWidth() / L;
        const float midY = la.getBottom() - la.getHeight() * 64.0f / 127.0f;
        for (int s = 0; s < L; ++s)
        {
            auto c = Rectangle<float> (la.getX() + s * w, la.getY(), w, la.getHeight()).reduced (1.5f, 3.0f);
            g.setColour (Colours::white.withAlpha (s == ps ? 0.10f : beat::stepLevel ((int) plugin.state.getProperty ("meter", 0), s) >= 2 ? 0.05f : 0.025f)); g.fillRoundedRectangle (c, 2);
            const int val = plugin.laneVal (sel, lane, s);
            const bool on = plugin.stepVel (sel, s) > 0;
            const float vy = c.getBottom() - c.getHeight() * val / 127.0f;
            g.setColour (col.withAlpha (on ? 0.85f : 0.28f));
            if (laneBipolar (lane)) g.fillRect (Rectangle<float> (c.getX(), jmin (vy, midY), c.getWidth(), std::abs (vy - midY) + 1.5f));
            else g.fillRoundedRectangle (c.withTop (vy), 2);
            g.setColour (Colours::white.withAlpha (on ? 0.9f : 0.35f)); g.fillRect (c.getX(), vy - 1, c.getWidth(), 2.0f);
        }
        if (laneBipolar (lane)) { g.setColour (Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) midY, la.getX(), la.getRight()); }
        label (g, String (beat::laneNames[lane]).toUpperCase() + String::fromUTF8 ("  \xc2\xb7  ") + laneValueText (lane, hoverStep >= 0 ? plugin.laneVal (sel, lane, hoverStep) : beat::laneDef[lane]),
               la.reduced (8, 4).withHeight (14), 9, Colour (0xff4ad6ff), Justification::topRight, 700);
    }
    static juce::String laneValueText (int l, int v)
    {
        switch (l)
        {
            case beat::laneCut:   return juce::String (juce::roundToInt (v / 1.27)) + "%";
            case beat::laneRes:   return juce::String (juce::roundToInt (v / 1.27)) + "%";
            case beat::lanePitch: return juce::String ((v - 64) / 64.0 * 12.0, 1) + " st";
            case beat::lanePan:   return v == 64 ? juce::String ("C") : (v < 64 ? "L" : "R") + juce::String (std::abs (v - 64) * 100 / 64);
            case beat::laneGate:  return juce::String (juce::roundToInt (v / 1.27)) + "%";
            case beat::laneLate:  return juce::String (juce::roundToInt (v / 1.27 * 0.5)) + "% step";
            default:              return juce::String (juce::roundToInt (v / 1.27)) + "%";
        }
    }
    int laneStepAt (juce::Point<float> pt) const
    {
        auto la = laneArea();
        if (pt.x < la.getX() || pt.x >= la.getRight()) return -1;
        return juce::jlimit (0, plugin.length() - 1, (int) ((pt.x - la.getX()) / (la.getWidth() / plugin.length())));
    }
    int laneValueAt (float y) const { auto la = laneArea().reduced (0, 3); return juce::jlimit (0, 127, juce::roundToInt ((la.getBottom() - y) / la.getHeight() * 127.0f)); }

    // ---------------------------------------------------------------- Battery panellari
    void panelBg (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f)); g.fillRoundedRectangle (r, 8);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.0f);
        caps (g, title, r.reduced (10, 8).withHeight (12), 8.5f);
    }
    // ---------------------------------------------------------------- Mikser (har sample + shinalar)
    void paintMixer (juce::Graphics& g)
    {
        using namespace juce;
        auto mp = mixPanel(); panelBg (g, mp, U ("MIKSER \xc2\xb7 PADLAR VA SHINALAR"));
        label (g, U ("fader / g'ildirak \xc2\xb7 ikki marta bosish: 0 dB \xc2\xb7 nomni ikki marta bosib o'zgartiring \xc2\xb7 OUT: shina"), mp.reduced (10, 8).withHeight (12), 8.5f, dim2, Justification::centredRight, 400);
        float mpk = 0; for (auto& b : plugin.busPeak) mpk = jmax (mpk, b.load());
        for (int k = 0; k < numStrips; ++k)
        {
            auto r = stripRect (k);
            const bool isPad = k < beat::numPads;
            const int p = k;
            if (isPad && p == sel) { g.setColour (beatColour (p).withAlpha (0.12f)); g.fillRoundedRectangle (r, 4); }
            if (k == beat::numPads) { g.setColour (Colours::white.withAlpha (0.10f)); g.drawVerticalLine ((int) r.getX() - 6, r.getY(), r.getBottom()); }
            // nom
            auto nr = stripName (k);
            const Colour col = isPad ? beatColour (p) : k == numStrips - 1 ? red : k == numStrips - 2 ? Colour (0xffb98aff) : Colour (0xff4ad6ff);
            g.setColour (col.withAlpha (isPad ? 0.85f : 0.6f)); g.fillRect (nr.getX(), nr.getY(), nr.getWidth(), 2.0f);
            const String nm = isPad ? padName (p) : k < beat::numPads + 4 ? busName (k - beat::numPads + 1) : k == numStrips - 2 ? String ("FX") : String ("MASTER");
            label (g, isPad ? String (p + 1) : String(), nr.withTrimmedTop (3), 7, dim2, Justification::topLeft, 700);
            label (g, nm, nr.withTrimmedTop (3).withTrimmedLeft (isPad ? 9.0f : 0.0f), isPad ? 8.0f : 8.5f, isPad && (bool) plugin.pad (p)["mute"] ? dim2 : text, isPad ? Justification::centredLeft : Justification::centred, 600);
            // metr
            const float pk = isPad ? plugin.padPeak[p].load() : k < beat::numPads + 4 ? plugin.busPeak[k - beat::numPads + 1].load() : k == numStrips - 2 ? plugin.busPeak[5].load() : mpk;
            auto m = stripMeter (k);
            g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (m, 2);
            const float db = Decibels::gainToDecibels (pk, -60.0f);
            const float h = m.getHeight() * jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
            g.setGradientFill (ColourGradient (green, 0, m.getBottom(), red, 0, m.getY(), false));
            g.fillRoundedRectangle (m.withTop (m.getBottom() - h), 2);
            // dB qiymati
            const double val = isPad ? padF[p].getValue() : k < beat::numPads + 4 ? busF[k - beat::numPads].getValue() : k == numStrips - 2 ? fxF.getValue() : masterK.getValue();
            label (g, val <= -59.9 ? String::fromUTF8 ("-\xe2\x88\x9e") : String (val, 1), stripDb (k), 8, silver, Justification::centred, 600);
            if (isPad)
            {
                auto v = plugin.pad (p);
                auto mm = stripM (k), ss = stripS (k);
                const bool mu = v["mute"], so = v["solo"];
                g.setColour (mu ? yellow.withAlpha (0.8f) : Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (mm, 3);
                g.setColour (so ? green.withAlpha (0.8f) : Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (ss, 3);
                label (g, "M", mm, 8, mu ? Colours::black : dim, Justification::centred, 800);
                label (g, "S", ss, 8, so ? Colours::black : dim, Justification::centred, 800);
                const int bus = (int) v.getProperty ("bus", 0);
                auto o = stripOut (k);
                g.setColour (bus > 0 ? Colour (0xff4ad6ff).withAlpha (0.22f) : Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (o, 3);
                label (g, bus > 0 ? "B" + String (bus) : String ("MST"), o, 7.5f, bus > 0 ? Colour (0xff4ad6ff) : dim, Justification::centred, 700);
            }
            else if (k == numStrips - 1 && onMasterInsert)
            {   // MASTER insert: AZ-4000
                const bool on = masterInsertOn && masterInsertOn();
                auto ir = stripM (k).withWidth (r.getWidth() - 4).withHeight (33.0f);
                g.setColour (on ? Colour (0xff4ad6ff).withAlpha (0.28f) : Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (ir, 3);
                g.setColour (Colour (0xff4ad6ff).withAlpha (on ? 0.9f : 0.35f)); g.drawRoundedRectangle (ir.reduced (0.5f), 3, 1.0f);
                label (g, "AZ-4000", ir.withHeight (17), 7.5f, on ? Colours::white : dim, Justification::centred, 800);
                label (g, on ? "ON" : "OFF", ir.withTrimmedTop (16), 7, on ? green : dim2, Justification::centred, 800);
            }
            else if (k < beat::numPads + 4)
            {
                int cnt = 0; for (int q = 0; q < beat::numPads; ++q) if ((int) plugin.pad (q).getProperty ("bus", 0) == k - beat::numPads + 1) ++cnt;
                label (g, String (cnt) + " pad", stripM (k).withWidth (r.getWidth() - 4), 8, dim2, Justification::centred, 500);
            }
        }
    }
    // ---------------------------------------------------------------- Amp envelope paneli
    void paintAmpEnv (juce::Graphics& g)
    {
        using namespace juce;
        auto ap = ampPanel(); panelBg (g, ap, "AMP ENVELOPE");
        auto v = plugin.pad (sel);
        const float a = (float) (double) v["attack"], h = (float) (double) v.getProperty ("hold", 0.0), d = (float) (double) v.getProperty ("env_dec", 0.0),
                    su = (float) (double) v.getProperty ("sustain", 1.0), rl = (float) (double) v["decay"];
        auto r = Rectangle<float> (ap.getX() + 10, ap.getY() + 26, ap.getWidth() - 20, 92);
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (r, 6);
        const float total = jmax (1.0f, a + h + d + rl) * 1.25f + 1;
        const float body = total * 0.2f;   // sustain bo'lagi
        auto X = [&] (float t) { return r.getX() + 6 + (r.getWidth() - 12) * t / (total + body); };
        const float top = r.getY() + 8, bot = r.getBottom() - 6, ys = bot - (bot - top) * su;
        Path p; p.startNewSubPath (X (0), bot); p.lineTo (X (a), top); p.lineTo (X (a + h), top); p.lineTo (X (a + h + d), ys);
        p.lineTo (X (a + h + d + body), ys); p.lineTo (X (a + h + d + body + rl), bot);
        Path f (p); f.lineTo (X (0), bot); f.closeSubPath();
        g.setColour (Colour (0xff4aa8ff).withAlpha (0.22f)); g.fillPath (f);
        g.setColour (Colour (0xff6cc0ff)); g.strokePath (p, PathStrokeType (1.8f));
        label (g, "A " + String (roundToInt (a)) + "  H " + String (roundToInt (h)) + "  D " + String (roundToInt (d)) + "  S " + String (roundToInt (su * 100)) + "%  R " + String (roundToInt (rl)),
               r.reduced (6, 3), 8.5f, Colour (0xff6cc0ff), Justification::topRight, 700);
        const char* kn[] = { "ATTACK", "HOLD", "DECAY", "SUSTAIN", "RELEASE" };
        const float kw = (ap.getWidth() - 16) / 5.0f;
        for (int i = 0; i < 5; ++i) caps (g, kn[i], { ap.getX() + 8 + i * kw, ap.getY() + 124, kw, 10 }, 8, dim, Justification::centred);
    }
    // ---------------------------------------------------------------- to'lqin ustidagi envelope (Battery kabi)
    struct WaveGeo { juce::Rectangle<float> wa; float sx = 0, ex = 0, top = 0, bot = 0; double regionMs = 1; };
    WaveGeo waveGeo() const
    {
        WaveGeo w; w.wa = waveArea();
        double sr = 48000; auto buf = plugin.sampleOf (sel, sr);
        auto v = plugin.pad (sel);
        w.sx = w.wa.getX() + w.wa.getWidth() * (float) (double) v["start"]; w.ex = w.wa.getX() + w.wa.getWidth() * (float) (double) v["end"];
        w.top = w.wa.getY() + 14; w.bot = w.wa.getBottom() - 20;
        const int N = buf ? buf->getNumSamples() : 0;
        w.regionMs = juce::jmax (1.0, (double) N / juce::jmax (1.0, sr) * ((double) v["end"] - (double) v["start"]) * 1000.0);
        return w;
    }
    float xAtMs (const WaveGeo& w, double ms) const { return w.sx + (float) (juce::jlimit (0.0, w.regionMs, ms) / w.regionMs) * (w.ex - w.sx); }
    double msAtX (const WaveGeo& w, float x) const { return juce::jlimit (0.0, w.regionMs, (double) (x - w.sx) / juce::jmax (1.0f, w.ex - w.sx) * w.regionMs); }
    std::array<juce::Point<float>, 6> ampNodes (const WaveGeo& w) const
    {
        auto v = plugin.pad (sel);
        const double a = v["attack"], h = v.getProperty ("hold", 0.0), d = v.getProperty ("env_dec", 0.0), rl = v["decay"];
        const float su = (float) (double) v.getProperty ("sustain", 1.0), ys = w.bot - (w.bot - w.top) * su;
        const float x3 = xAtMs (w, a + h + d), x4 = juce::jmax (x3, xAtMs (w, w.regionMs - rl));
        return { juce::Point<float> (w.sx, w.bot), { xAtMs (w, a), w.top }, { xAtMs (w, a + h), w.top }, { x3, ys }, { x4, ys }, { w.ex, w.bot } };
    }
    std::array<juce::Point<float>, 3> pitchNodes (const WaveGeo& w) const
    {
        auto v = plugin.pad (sel);
        const double amt = v.getProperty ("pe_amt", 0.0), d1 = v.getProperty ("pe_d1", 60.0), d2 = v.getProperty ("pe_d2", 300.0);
        const double brk = juce::jlimit (0.01, 0.999, (double) v.getProperty ("pe_brk", 0.3));
        const float mid = (w.top + w.bot) * 0.5f, half = (w.bot - w.top) * 0.5f;
        auto Y = [&] (double st) { return mid - (float) (st / 48.0) * half; };
        const double t1 = -d1 * std::log (brk), t2 = t1 + 3.0 * d2;
        return { juce::Point<float> (w.sx, Y (amt)), { xAtMs (w, t1), Y (amt * brk) }, { xAtMs (w, t2), Y (amt * 0.05) } };
    }
    juce::Rectangle<float> envTabRect (int i) const { auto wa = waveArea(); return { wa.getRight() - 156 + i * 76.0f, wa.getBottom() - 18, 72, 14 }; }
    void paintWaveEnv (juce::Graphics& g, juce::Rectangle<float> wa, float sx, float ex, int N, double sr)
    {
        using namespace juce;
        const auto w = waveGeo();
        if (envTab == 0)
        {
            const auto n = ampNodes (w);
            Path p; p.startNewSubPath (n[0]); for (int i = 1; i < 6; ++i) p.lineTo (n[(size_t) i]);
            Path f (p); f.closeSubPath();
            g.setGradientFill (ColourGradient (Colour (0xff4aa8ff).withAlpha (0.45f), 0, w.top, Colour (0xff4aa8ff).withAlpha (0.08f), 0, w.bot, false));
            g.fillPath (f);
            g.setColour (Colour (0xff8fd0ff)); g.strokePath (p, PathStrokeType (1.6f));
            for (int i = 1; i <= 4; ++i)
            {
                const auto pt = n[(size_t) i]; const bool hv = hoverNode == i;
                g.setColour (Colours::white); g.fillEllipse (pt.x - (hv ? 5.0f : 3.5f), pt.y - (hv ? 5.0f : 3.5f), hv ? 10.0f : 7.0f, hv ? 10.0f : 7.0f);
            }
        }
        else
        {
            const auto n = pitchNodes (w);
            const float mid = (w.top + w.bot) * 0.5f;
            g.setColour (Colours::white.withAlpha (0.18f)); g.drawHorizontalLine ((int) mid, sx, ex);
            auto v = plugin.pad (sel);
            const double amt = v.getProperty ("pe_amt", 0.0), d1 = v.getProperty ("pe_d1", 60.0), d2 = v.getProperty ("pe_d2", 300.0);
            const double brk = jlimit (0.01, 0.999, (double) v.getProperty ("pe_brk", 0.3));
            Path p; bool first = true;
            for (float x = sx; x <= ex; x += 1.5f)
            {
                const double t = msAtX (w, x), t1 = -d1 * std::log (brk);
                const double lvl = t < t1 ? std::exp (-t / jmax (1.0, d1)) : brk * std::exp (-(t - t1) / jmax (1.0, d2));
                const float y = mid - (float) (amt * lvl / 48.0) * (w.bot - w.top) * 0.5f;
                if (first) { p.startNewSubPath (x, y); first = false; } else p.lineTo (x, y);
            }
            g.setColour (Colour (0xffb98aff)); g.strokePath (p, PathStrokeType (1.8f));
            for (int i = 0; i < 3; ++i)
            {
                const auto pt = n[(size_t) i]; const bool hv = hoverNode == i;
                g.setColour (Colours::white); g.fillEllipse (pt.x - (hv ? 5.0f : 3.5f), pt.y - (hv ? 5.0f : 3.5f), hv ? 10.0f : 7.0f, hv ? 10.0f : 7.0f);
            }
            label (g, String (amt >= 0 ? "+" : "") + String (amt, 1) + " st", { sx + 8, w.top - 12, 80, 12 }, 8.5f, Colour (0xffb98aff), Justification::centredLeft, 700);
        }
        // pastki ma'lumot qatori (Battery kabi)
        auto v = plugin.pad (sel);
        const String fileName = File (v["file"].toString()).getFileName();
        const double regionSec = w.regionMs / 1000.0;
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (wa.withTop (wa.getBottom() - 20).reduced (1, 0));
        label (g, "pad " + String (sel + 1) + ": " + (fileName.isNotEmpty() ? fileName : padName (sel)) + String::fromUTF8 ("   \xc2\xb7   oneshot length (seconds): ") + String (regionSec, 4),
               { wa.getX() + 8, wa.getBottom() - 19, wa.getWidth() - 330, 18 }, 8.5f, silver, Justification::centredLeft, 500);
        label (g, "START: " + String ((int) ((double) v["start"] * N)) + "   " + String (N / jmax (1.0, sr), 2) + " s",
               { wa.getRight() - 330, wa.getBottom() - 19, 168, 18 }, 8.5f, silver, Justification::centredRight, 600);
        const char* tabs[] = { "AMP ENV", "PITCH ENV" };
        for (int i = 0; i < 2; ++i)
        {
            auto t = envTabRect (i); const bool on = envTab == i;
            g.setColour (on ? (i == 0 ? Colour (0xff4aa8ff) : Colour (0xffb98aff)).withAlpha (0.35f) : Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (t, 3);
            g.setColour (Colours::white.withAlpha (on ? 0.5f : 0.15f)); g.drawRoundedRectangle (t, 3, 1);
            label (g, tabs[i], t, 8, on ? Colours::white : dim, Justification::centred, 700);
        }
    }
    int envNodeAt (juce::Point<float> pt) const
    {
        const auto w = waveGeo();
        if (envTab == 0) { const auto n = ampNodes (w); for (int i = 4; i >= 1; --i) if (n[(size_t) i].getDistanceFrom (pt) < 8) return i; }
        else { const auto n = pitchNodes (w); for (int i = 2; i >= 0; --i) if (n[(size_t) i].getDistanceFrom (pt) < 8) return i; }
        return -1;
    }
    void dragEnvNode (int node, juce::Point<float> pt)
    {
        const auto w = waveGeo(); auto v = plugin.pad (sel); auto* um = plugin.um();
        const double t = msAtX (w, pt.x);
        if (envTab == 0)
        {
            const double a = v["attack"], h = v.getProperty ("hold", 0.0);
            if (node == 1) v.setProperty ("attack", juce::jlimit (0.0, 200.0, t), um);
            if (node == 2) v.setProperty ("hold", juce::jlimit (0.0, 5000.0, t - a), um);
            if (node == 3)
            {
                v.setProperty ("env_dec", juce::jlimit (0.0, 5000.0, t - a - h), um);
                v.setProperty ("sustain", juce::jlimit (0.0, 1.0, (double) ((w.bot - pt.y) / (w.bot - w.top))), um);
            }
            if (node == 4) v.setProperty ("decay", juce::jlimit (0.0, 2000.0, w.regionMs - t), um);
            info = "A " + juce::String ((double) v["attack"], 1) + " ms  H " + juce::String ((double) v["hold"], 0) + " ms  D " + juce::String ((double) v["env_dec"], 0)
                 + " ms  S " + juce::String (juce::roundToInt ((double) v["sustain"] * 100)) + "%  R " + juce::String ((double) v["decay"], 0) + " ms";
        }
        else
        {
            const float mid = (w.top + w.bot) * 0.5f, half = (w.bot - w.top) * 0.5f;
            const double st = juce::jlimit (-48.0, 48.0, (double) ((mid - pt.y) / half * 48.0f));
            const double amt = v.getProperty ("pe_amt", 0.0);
            const double brk = juce::jlimit (0.01, 0.999, (double) v.getProperty ("pe_brk", 0.3)), d1 = v.getProperty ("pe_d1", 60.0);
            if (node == 0) v.setProperty ("pe_amt", std::round (st * 10.0) / 10.0, um);
            if (node == 1)
            {
                double nb = brk;
                if (std::abs (amt) > 0.05) nb = juce::jlimit (0.02, 0.98, st / amt);
                v.setProperty ("pe_brk", nb, um);
                v.setProperty ("pe_d1", juce::jlimit (1.0, 2000.0, juce::jmax (1.0, t) / -std::log (nb)), um);
            }
            if (node == 2) v.setProperty ("pe_d2", juce::jlimit (1.0, 5000.0, (t - (-d1 * std::log (brk))) / 3.0), um);
            info = "Pitch env: " + juce::String ((double) v["pe_amt"], 1) + " st  D1 " + juce::String ((double) v["pe_d1"], 0) + " ms  Break "
                 + juce::String (juce::roundToInt ((double) v["pe_brk"] * 100)) + "%  D2 " + juce::String ((double) v["pe_d2"], 0) + " ms";
        }
        refresh();
    }
    // ---------------------------------------------------------------- nom o'zgartirish (pad / shina)
    void startRename (int kind, int index, juce::Rectangle<float> r)
    {
        renameKind = kind; renameIdx = index;
        nameEd.setText (kind == 0 ? plugin.pad (index)["name"].toString() : busName (index), juce::dontSendNotification);
        auto nb = r.toNearestInt().withWidth (juce::jmax (140, juce::roundToInt (r.getWidth()))).withHeight (24);
        if (auto* sc = secAt (r))
        {   // bo'lim ichida (mikser): bo'lim bilan birga suriladi / kattalashadi
            if (nameEd.getParentComponent() != &sc->body) sc->body.addChildComponent (nameEd);
            nameEd.setBounds ((nb - sc->nat.getPosition()).constrainedWithin (sc->body.getLocalBounds()));
        }
        else
        {
            if (nameEd.getParentComponent() != this) addChildComponent (nameEd);
            nameEd.setBounds (nb.constrainedWithin (getLocalBounds()));
        }
        nameEd.setVisible (true); nameEd.toFront (true); nameEd.grabKeyboardFocus(); nameEd.selectAll();
    }
public:
    void renamePad (int p, const juce::String& n) { plugin.pad (p).setProperty ("name", n.trim().substring (0, 40), plugin.um()); repaint(); }
    void renameBus (int b, const juce::String& n) { plugin.state.setProperty ("busName" + juce::String (b), n.trim().isEmpty() ? "BUS " + juce::String (b) : n.trim().substring (0, 16), plugin.um()); repaint(); }
    juce::String getBusName (int b) const { return busName (b); }
    void setPadFaderForTest (int p, double db) { padF[p].setValue (db, juce::sendNotificationSync); }
    void commitRename()
    {
        if (! nameEd.isVisible()) return;
        azgate::track ("rename");
        nameEd.setVisible (false);
        if (renameKind == 0) renamePad (renameIdx, nameEd.getText()); else renameBus (renameIdx, nameEd.getText());
        grabKeyboardFocus();
    }

    void paintPitchEnv (juce::Graphics& g)
    {
        using namespace juce;
        auto pe = pePanel(); panelBg (g, pe, "PITCH ENVELOPE");
        auto v = plugin.pad (sel);
        const float amt = (float) (double) v.getProperty ("pe_amt", 0.0), d1 = (float) (double) v.getProperty ("pe_d1", 60.0),
                    brk = (float) (double) v.getProperty ("pe_brk", 0.3), d2 = (float) (double) v.getProperty ("pe_d2", 300.0);
        auto r = Rectangle<float> (pe.getX() + 10, pe.getY() + 26, pe.getWidth() - 20, 92);
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (r, 6);
        const float midY = r.getCentreY();
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawHorizontalLine ((int) midY, r.getX(), r.getRight());
        // egri chiziq: decay1 -> break -> decay2
        const float total = jmax (50.0f, d1 * 2.5f + d2 * 2.0f);
        Path path; const float k1 = std::exp (-1.0f / jmax (0.001f, d1)), k2 = std::exp (-1.0f / jmax (0.001f, d2));
        float lvl = 1.0f; bool st2 = false; float brkX = -1;
        for (int i = 0; i <= (int) r.getWidth(); ++i)
        {
            const float tms = total * i / r.getWidth();
            if (i > 0) { const float dt = total / r.getWidth(); for (int q = 0; q < 4; ++q) { if (! st2) { lvl *= std::pow (k1, dt / 4); if (lvl <= brk) { st2 = true; brkX = r.getX() + i; } } else lvl *= std::pow (k2, dt / 4); } }
            const float y = midY - jlimit (-1.0f, 1.0f, amt / 48.0f) * lvl * (r.getHeight() * 0.45f);
            if (i == 0) path.startNewSubPath (r.getX(), y); else path.lineTo (r.getX() + i, y);
            ignoreUnused (tms);
        }
        const Colour c = std::abs (amt) > 0.01f ? Colour (0xffb98aff) : dim2;
        g.setColour (c); g.strokePath (path, PathStrokeType (1.8f));
        if (brkX > 0) { g.setColour (c.withAlpha (0.5f)); g.drawVerticalLine ((int) brkX, r.getY() + 4, r.getBottom() - 4); label (g, "break", { brkX + 3, r.getY() + 2, 40, 10 }, 7.5f, c, Justification::centredLeft, 600); }
        label (g, String (amt >= 0 ? "+" : "") + String (amt, 1) + " st", r.reduced (6, 3), 8.5f, c, Justification::topRight, 700);
        const char* kn[] = { "AMOUNT", "DECAY 1", "BREAK", "DECAY 2" };
        for (int i = 0; i < 4; ++i) caps (g, kn[i], { pe.getX() + 8 + i * 70.0f, pe.getY() + 124, 66, 10 }, 8, dim, Justification::centred);
    }
    // filtrning taxminiy amplituda xarakteristikasi (dB)
    static float filterResponseDb (int type, int slope, float fc, float res, float gainDb, float f)
    {
        if (type == 0) return 0.0f;
        const double w = f / juce::jmax (10.0f, fc);
        const double q = slope == 0 ? 0.707 : 0.5 + res * res * 11.5;
        std::complex<double> s (0.0, w);
        std::complex<double> h;
        if (slope == 0) { const auto lp = 1.0 / (s + 1.0); h = type == 1 ? lp : type == 2 ? s / (s + 1.0) : s / (s * s + s / 0.707 + 1.0); }
        else
        {
            const auto den = s * s + s / q + 1.0;
            h = type == 1 ? 1.0 / den : type == 2 ? s * s / den : (s / q) / den;
            if (slope == 2) h = h * h;
        }
        return (float) (20.0 * std::log10 (juce::jmax (1e-6, std::abs (h)))) + gainDb;
    }
    void paintFilter (juce::Graphics& g)
    {
        using namespace juce;
        auto fp = fltPanel(); panelBg (g, fp, "FILTER / EQ");
        auto v = plugin.pad (sel);
        const int type = (int) v.getProperty ("f_type", 0), slope = (int) v.getProperty ("f_slope", 1);
        const float fc = (float) (double) v.getProperty ("f_cut", 20000.0), res = (float) (double) v.getProperty ("f_res", 0.1), gdb = (float) (double) v.getProperty ("f_gain", 0.0);
        auto r = Rectangle<float> (fp.getX() + 10, fp.getY() + 72, fp.getWidth() - 20, 50);
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (r, 6);
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = r.getX() + r.getWidth() * (std::log10 (f) - std::log10 (20.0f)) / 3.0f;
            g.setColour (Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        }
        const float zeroY = r.getY() + r.getHeight() * 0.35f;
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawHorizontalLine ((int) zeroY, r.getX(), r.getRight());
        Path path;
        for (int i = 0; i <= (int) r.getWidth(); ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / r.getWidth());
            const float db = jlimit (-48.0f, 24.0f, filterResponseDb (type, slope, fc, res, gdb, f));
            const float y = jlimit (r.getY() + 1, r.getBottom() - 1, db > 0 ? zeroY - db / 24.0f * (zeroY - r.getY()) : zeroY - db / 48.0f * (r.getBottom() - zeroY));
            if (i == 0) path.startNewSubPath (r.getX(), y); else path.lineTo (r.getX() + i, y);
        }
        const Colour c = type > 0 ? Colour (0xffffc04a) : dim2;
        g.setColour (c); g.strokePath (path, PathStrokeType (1.8f));
        const char* kn[] = { "CUTOFF", "RESO", "GAIN" };
        const float kw = (fp.getWidth() - 16) / 3.0f;
        for (int i = 0; i < 3; ++i) caps (g, kn[i], { fp.getX() + 8 + i * kw, fp.getY() + 124, kw, 10 }, 8, dim, Justification::centred);
        label (g, slope == 0 ? "6 dB/okt" : slope == 1 ? "12 dB/okt" : "24 dB/okt", { fp.getRight() - 90, fp.getY() + 50, 80, 16 }, 8.5f, dim, Justification::centredRight, 600);
    }

    static juce::Colour beatColour (int i)
    {
        static const juce::Colour cs[] = { juce::Colour (0xffff3347), juce::Colour (0xffff9a4a), juce::Colour (0xffffc04a), juce::Colour (0xff3ddc97),
                                           juce::Colour (0xff4ad6ff), juce::Colour (0xff8ab4ff), juce::Colour (0xffb98aff), juce::Colour (0xffff8ad8) };
        return cs[(i / 2) % 8];
    }

    // ---------------------------------------------------------------- sichqoncha
    int padAt (juce::Point<float> p) const { for (int i = 0; i < beat::numPads; ++i) if (padRect (i).contains (p)) return i; return -1; }
    bool cellAt (juce::Point<float> pt, int& p, int& s) const
    {
        auto g = gridArea().withTrimmedLeft (110);
        if (! g.contains (pt)) return false;
        p = (int) ((pt.y - g.getY()) / rowH); s = (int) ((pt.x - g.getX()) / (g.getWidth() / plugin.length()));
        return p >= 0 && p < beat::numPads && s >= 0 && s < plugin.length();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragMode = 0;
        if (imagerScope().contains (e.position)) { imgMode = (imgMode + 1) % 3; azgate::track ("imager_mode"); repaint (imagerRect().toNearestInt()); return; }
        for (int p = 0; p < beat::numPads; ++p)
            for (int w = 0; w < 2; ++w)
                if (padMS (p, w).expanded (2).contains (e.position) || rowMS (p, w).contains (e.position))
                {
                    azgate::track ("mute_solo");
                    auto v = plugin.pad (p); const char* k = w == 0 ? "mute" : "solo";
                    v.setProperty (k, ! (bool) v[k], plugin.um());
                    sel = p; refresh(); return;
                }
        if (const int p = padAt (e.position); p >= 0)
        {
            sel = p; refresh();
            if (! azgate::padAllowed (p)) { azgate::allow ("pads_9_20"); return; }
            azgate::trackT ("pad_play");
            const int pv = juce::jlimit (40, 127, (int) (127 - (e.position.y - padRect (p).getY()) * 0.6f));
            if (e.mods.isPopupMenu()) padMenu (p);
            else
            {
                plugin.previewPad (p, pv);
                if (plugin.recArm.load() && plugin.playStep.load() >= 0) { plugin.setStep (p, plugin.playStep.load(), pv, plugin.um()); marioBase = {}; }   // ● yozish (sichqoncha bilan)
            }
            return;
        }
        if (lane >= 0 && laneArea().contains (e.position))
        {
            plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT lane");
            if (e.mods.isAltDown()) { for (int st = 0; st < plugin.length(); ++st) plugin.setLane (sel, lane, st, beat::laneDef[lane], plugin.um()); repaint(); return; }
            azgate::trackT ("lane_edit");
            dragMode = 4; lastLaneStep = -1; mouseDrag (e); return;
        }
        int p, s;
        if (cellAt (e.position, p, s))
        {
            sel = p; refresh();
            if (e.mods.isPopupMenu()) { rowMenu (p); return; }
            if (e.mods.isShiftDown()) { plugin.setRatchet (p, s, plugin.stepRatchet (p, s) % 4 + 1); if (plugin.stepVel (p, s) == 0) plugin.setStep (p, s, 100); repaint(); return; }
            const int v = plugin.stepVel (p, s);
            azgate::trackT ("seq_edit");
            paintOn = v == 0; dragP = p; dragS = s; dragVel = v > 0 ? v : 100; dragMode = 1;
            plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT step");
            plugin.setStep (p, s, paintOn ? 100 : 0, plugin.um());
            if (paintOn) plugin.previewPad (p, 100);
            repaint(); return;
        }
        if (auto r = gridArea().withWidth (106); r.contains (e.position))
        {
            const int row = (int) ((e.position.y - r.getY()) / rowH);
            if (row >= 0 && row < beat::numPads) { sel = row; refresh(); if (e.mods.isPopupMenu()) rowMenu (row); else plugin.previewPad (row); }
            return;
        }
        // mikser: kanalni tanlash, M / S, chiqish shinasi
        for (int k = 0; k < numStrips; ++k)
        {
            if (! stripRect (k).contains (e.position)) continue;
            if (k == numStrips - 1 && onMasterInsert && stripM (k).withWidth (stripRect (k).getWidth() - 4).withHeight (33.0f).contains (e.position)) { azgate::track ("az4000_open"); onMasterInsert(); return; }
            if (k >= beat::numPads) return;
            auto v = plugin.pad (k);
            if (sel != k) { sel = k; refresh(); }
            if (stripM (k).contains (e.position)) { v.setProperty ("mute", ! (bool) v["mute"], plugin.um()); refresh(); return; }
            if (stripS (k).contains (e.position)) { v.setProperty ("solo", ! (bool) v["solo"], plugin.um()); refresh(); return; }
            if (stripOut (k).contains (e.position))
            {
                juce::PopupMenu m; m.addSectionHeader (padName (k) + U (" \xe2\x86\x92 chiqish"));
                m.addItem (1, "Master", true, (int) v.getProperty ("bus", 0) == 0);
                for (int b = 1; b <= beat::numBuses; ++b) m.addItem (b + 1, busName (b), true, (int) v.getProperty ("bus", 0) == b);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (natToGlobal (stripOut (k).toNearestInt())), [this, k] (int r)
                { if (r > 0) { plugin.pad (k).setProperty ("bus", r - 1, plugin.um()); refresh(); } });
                return;
            }
            if (stripName (k).contains (e.position) && e.mods.isPopupMenu()) { startRename (0, k, stripName (k)); return; }
            if (stripName (k).contains (e.position)) plugin.previewPad (k);
            return;
        }
        auto wa = waveArea();
        if (wa.contains (e.position))
        {
            for (int i = 0; i < 2; ++i) if (envTabRect (i).contains (e.position)) { envTab = i; hoverNode = -1; repaint(); return; }
            if (const int n = envNodeAt (e.position); n >= 0)
            {
                plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT envelope");
                azgate::trackT ("env_edit");
                dragMode = 5; dragNode = n; return;
            }
        }
        if (wa.contains (e.position))
        {
            const float sx = wa.getX() + wa.getWidth() * (float) (double) plugin.pad (sel)["start"], ex = wa.getX() + wa.getWidth() * (float) (double) plugin.pad (sel)["end"];
            dragMode = std::abs (e.position.x - sx) < std::abs (e.position.x - ex) ? 2 : 3;
            mouseDrag (e);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragMode == 5) { dragEnvNode (dragNode, e.position); hoverNode = dragNode; repaint(); return; }
        if (dragMode == 4)
        {   // lane chizish (oraliq steplarni ham to'ldiradi)
            const int st = laneStepAt (e.position); if (st < 0) return;
            const int val = laneValueAt (e.position.y);
            if (lastLaneStep >= 0 && lastLaneStep != st)
            {
                const int a = juce::jmin (lastLaneStep, st), b = juce::jmax (lastLaneStep, st);
                for (int k = a; k <= b; ++k)
                {
                    const float t = b == a ? 1.0f : (float) (k - lastLaneStep) / (float) (st - lastLaneStep);
                    plugin.setLane (sel, lane, k, juce::roundToInt (lastLaneVal + (val - lastLaneVal) * t), plugin.um());
                }
            }
            else plugin.setLane (sel, lane, st, val, plugin.um());
            lastLaneStep = st; lastLaneVal = val; hoverStep = st;
            info = juce::String (beat::laneNames[lane]) + "  step " + juce::String (st + 1) + ": " + laneValueText (lane, val);
            repaint(); return;
        }
        if (dragMode == 1)
        {
            int p, s;
            if (std::abs (e.getDistanceFromDragStartY()) > 4 && std::abs (e.getDistanceFromDragStartX()) < 6 && plugin.stepVel (dragP, dragS) > 0)
            {   // velocity (vertikal)
                plugin.setStep (dragP, dragS, juce::jlimit (1, 127, dragVel - e.getDistanceFromDragStartY() * 2));
                info = "Velocity: " + juce::String (plugin.stepVel (dragP, dragS));
            }
            else if (cellAt (e.position, p, s) && p == dragP && s != dragS)
            {   // gorizontal sudrash = bo'yash
                plugin.setStep (p, s, paintOn ? 100 : 0, plugin.um()); dragS = s;
            }
            repaint(); return;
        }
        if (dragMode == 2 || dragMode == 3)
        {
            auto wa = waveArea();
            const double x = juce::jlimit (0.0, 1.0, (double) (e.position.x - wa.getX()) / wa.getWidth());
            auto v = plugin.pad (sel);
            if (dragMode == 2) v.setProperty ("start", juce::jmin (x, (double) v["end"] - 0.002), nullptr);
            else v.setProperty ("end", juce::jmax (x, (double) v["start"] + 0.002), nullptr);
            repaint();
        }
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragMode == 2 || dragMode == 3 || dragMode == 5) plugin.previewPad (sel); dragMode = 0; }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = lane >= 0 && laneArea().contains (e.position) ? laneStepAt (e.position) : -1;
        if (h != hoverStep) { hoverStep = h; repaint(); }
        const int hn = waveArea().contains (e.position) ? envNodeAt (e.position) : -1;
        if (hn != hoverNode) { hoverNode = hn; repaintNat (waveArea().expanded (4)); }
        setMouseCursor (hn >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (lane >= 0 && laneArea().contains (e.position))
            if (const int st = laneStepAt (e.position); st >= 0) { plugin.setLane (sel, lane, st, beat::laneDef[lane], plugin.um()); repaint(); return; }
        // nomlarni o'zgartirish: pad, sekvenser qatori, mikser kanali, shina
        if (const int p = padAt (e.position); p >= 0)
        { auto r = padRect (p); startRename (0, p, r.withTrimmedTop (r.getHeight() - 26).withHeight (24)); return; }
        if (auto r = gridArea().withWidth (106); r.contains (e.position))
        {
            const int row = (int) ((e.position.y - r.getY()) / rowH);
            if (row >= 0 && row < beat::numPads) startRename (0, row, r.withY (r.getY() + row * rowH).withHeight (rowH));
            return;
        }
        for (int k = 0; k < numStrips - 2; ++k)
            if (stripName (k).contains (e.position))
            {
                if (k < beat::numPads) startRename (0, k, stripName (k)); else startRename (1, k - beat::numPads + 1, stripName (k));
                return;
            }
        // envelope nuqtasini standart holatga qaytarish
        if (const int n = envNodeAt (e.position); n >= 0)
        {
            auto v = plugin.pad (sel); auto* um = plugin.um();
            if (envTab == 0) { if (n == 1) v.setProperty ("attack", 0.0, um); if (n == 2) v.setProperty ("hold", 0.0, um); if (n == 3) { v.setProperty ("env_dec", 0.0, um); v.setProperty ("sustain", 1.0, um); } if (n == 4) v.setProperty ("decay", 30.0, um); }
            else { if (n == 0) v.setProperty ("pe_amt", 0.0, um); if (n == 1) { v.setProperty ("pe_d1", 60.0, um); v.setProperty ("pe_brk", 0.3, um); } if (n == 2) v.setProperty ("pe_d2", 300.0, um); }
            refresh();
        }
    }
    // sichqoncha g'ildiragi: step velocity / lane qiymati / pad gain
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isCommandDown()) return;          // Ctrl+g'ildirak = oyna zoomi (PluginFrame)
        const float dy = (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        if (dy == 0) return;
        const int stepAmt = e.mods.isShiftDown() ? 1 : 4;
        const int d = dy > 0 ? stepAmt : -stepAmt;
        if (lane >= 0 && laneArea().contains (e.position))
        {
            if (const int st = laneStepAt (e.position); st >= 0)
            {
                const int nv = juce::jlimit (0, 127, plugin.laneVal (sel, lane, st) + d);
                plugin.setLane (sel, lane, st, nv, plugin.um()); hoverStep = st;
                info = juce::String (beat::laneNames[lane]) + "  step " + juce::String (st + 1) + ": " + laneValueText (lane, nv); repaint();
            }
            return;
        }
        int p, s;
        if (lane < 0 && cellAt (e.position, p, s))
        {
            if (const int v = plugin.stepVel (p, s); v > 0)
            {
                plugin.setStep (p, s, juce::jlimit (1, 127, v + d), plugin.um());
                info = "Velocity: " + juce::String (plugin.stepVel (p, s)); repaint();
            }
            return;
        }
        if (const int pp = padAt (e.position); pp >= 0)
        {
            auto v = plugin.pad (pp);
            const double ng = juce::jlimit (-36.0, 12.0, (double) v["gain"] + (dy > 0 ? 0.5 : -0.5) * (e.mods.isShiftDown() ? 0.2 : 1.0));
            v.setProperty ("gain", ng, plugin.um());
            if (pp == sel) gainK.setValue (ng, juce::dontSendNotification);
            padF[pp].setValue (ng, juce::dontSendNotification);
            info = "Pad " + juce::String (pp + 1) + " gain: " + juce::String (ng, 1) + " dB"; repaint();
            return;
        }
        Component::mouseWheelMove (e, w);
    }

    void padMenu (int p)
    {
        juce::PopupMenu m; m.addSectionHeader ("Pad " + juce::String (p + 1));
        m.addItem (1, U ("Sample yuklash...")); m.addItem (2, U ("Padni tozalash")); m.addSeparator();
        m.addItem (3, U ("Nusxa olish")); m.addItem (4, U ("Qo'yish"), copied.isValid());
        m.addSeparator(); m.addItem (5, U ("Nomini o'zgartirish..."));
        m.showMenuAsync ({}, [this, p] (int r)
        {
            if (r == 5) { auto rr = padRect (p); startRename (0, p, rr.withTrimmedTop (rr.getHeight() - 26).withHeight (24)); return; }
            if (r == 1) loadSmpB.triggerClick();
            if (r == 2) plugin.clearPad (p);
            if (r == 3) copied = plugin.pad (p).createCopy();
            if (r == 4 && copied.isValid()) { auto v = plugin.pad (p); const auto steps = v["steps"]; v.copyPropertiesFrom (copied, plugin.um()); v.setProperty ("idx", p, nullptr); v.setProperty ("steps", steps, nullptr); }
            refresh();
        });
    }
    void rowMenu (int p)
    {
        juce::PopupMenu m; m.addSectionHeader (U ("Qatorni to'ldirish: Pad ") + juce::String (p + 1));
        m.addItem (1, U ("Har 1/4 (4 stepda)")); m.addItem (2, U ("Har 1/8 (2 stepda)")); m.addItem (3, U ("Har step"));
        m.addItem (4, U ("Off-beat (3, 7, 11 ...)")); m.addItem (5, U ("Tasodifiy (Nerve random)")); m.addSeparator(); m.addItem (6, U ("Qatorni tozalash"));
        m.showMenuAsync ({}, [this, p] (int r)
        {
            if (r == 0) return;
            juce::Random rnd;
            plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT fill");
            for (int s = 0; s < plugin.length(); ++s)
            {
                int v = 0;
                if (r == 1) v = s % 4 == 0 ? 110 : 0;
                if (r == 2) v = s % 2 == 0 ? (s % 4 == 0 ? 110 : 80) : 0;
                if (r == 3) v = s % 4 == 0 ? 110 : s % 2 == 0 ? 85 : 65;
                if (r == 4) v = s % 4 == 2 ? 100 : 0;
                if (r == 5) v = rnd.nextFloat() < (s % 4 == 0 ? 0.6f : 0.25f) ? 60 + rnd.nextInt (60) : 0;
                plugin.setStep (p, s, v, plugin.um());
            }
            repaint();
        });
    }

    // ---------------------------------------------------------------- fayllarni sudrab tashlash
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { dropHint = padAt ({ (float) x, (float) y }); repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHint = -1; repaint(); }
    void filesDropped (const juce::StringArray& files, int x, int y) override { dropHint = -1; dropFiles (files, x, y); }
    bool isInterestedInDragSource (const SourceDetails& d) override { return dragFile (d) != juce::File(); }
    void itemDragMove (const SourceDetails& d) override { dropHint = padAt (d.localPosition.toFloat()); repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHint = -1; repaint(); }
    void itemDropped (const SourceDetails& d) override { dropHint = -1; dropFiles ({ dragFile (d).getFullPathName() }, d.localPosition.x, d.localPosition.y); }
    static juce::File dragFile (const SourceDetails& d)
    {
        const auto s = d.description.toString();
        if (s.startsWith ("file:")) return juce::File (s.fromFirstOccurrenceOf ("file:", false, false));
        if (auto* ft = dynamic_cast<juce::FileTreeComponent*> (d.sourceComponent.get())) return ft->getSelectedFile();
        return {};
    }
    void dropFiles (const juce::StringArray& files, int x, int y)
    {
        int p = padAt ({ (float) x, (float) y });
        if (p < 0) { int pp, s; if (cellAt ({ (float) x, (float) y }, pp, s)) p = pp; }
        if (p < 0 && waveArea().contains ((float) x, (float) y)) p = sel;
        if (p < 0 && files.size() == 1) { AZ_GATE ("slice"); doSlice (juce::File (files[0])); return; }   // bo'sh joyga: loopni bo'lish
        AZ_GATE ("sample_load");
        azgate::track ("sample_drop");
        if (p < 0) p = sel;
        for (auto& f : files) { if (p >= beat::numPads) break; plugin.loadSample (p++, juce::File (f)); }
        sel = juce::jlimit (0, beat::numPads - 1, p - 1); refresh();
        info = U ("Sample yuklandi: ") + juce::File (files[0]).getFileName();
    }
    // ---- papkadagi sample'larni ketma-ket ko'rish (+ moslik bo'yicha)
    static juce::Array<juce::File> folderSamples (const juce::File& f)
    {
        auto fs = f.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        struct Cmp { int compareElements (const juce::File& a, const juce::File& b) const { return a.getFileName().compareNatural (b.getFileName()); } } cmp;
        fs.sort (cmp);
        return fs;
    }
    void selectPadForTest (int p) { sel = p; refresh(); }
    void browse (int dir, bool onlyMatching)
    {
        juce::File cur (plugin.pad (sel)["file"].toString());
        if (! cur.existsAsFile()) { loadSmpB.triggerClick(); return; }
        auto fs = folderSamples (cur);
        int i = fs.indexOf (cur);
        if (fs.isEmpty()) return;
        for (int tries = 0; tries < fs.size(); ++tries)
        {
            i = (i + dir + fs.size()) % fs.size();
            if (! onlyMatching || matchFor (fs[i]).score == 2) break;
        }
        plugin.loadSample (sel, fs[i]);
        refresh(); plugin.previewPad (sel);
        info = juce::String (i + 1) + " / " + juce::String (fs.size()) + juce::String::fromUTF8 ("  \xc2\xb7  ") + fs[i].getFileName();
    }
    sync::Match matchFor (const juce::File& f)
    {
        const auto key = f.getFullPathName() + "|" + juce::String (projBpm(), 2) + "|" + projKeyString();
        if (auto it = matchCache.find (key); it != matchCache.end()) return it->second;
        auto m = sync::matchToProject (plugin.edit.engine, f, projBpm(), sync::keyFromString (projKeyString()));
        matchCache[key] = m; return m;
    }
    double projBpm() const { return plugin.edit.tempoSequence.getTempo (0)->getBpm(); }
    juce::String projKeyString() const { return plugin.edit.state.getProperty ("azKey", "A minor").toString(); }
    void updateMatch()
    {
        juce::File f (plugin.pad (sel)["file"].toString());
        if (! f.existsAsFile()) { matchText = {}; return; }
        auto m = matchFor (f);
        matchText = juce::String::fromUTF8 ("Loyiha (") + juce::String (projBpm(), 0) + " BPM, " + projKeyString() + "):  " + m.text; matchScore = m.score;
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getKeyCode() == juce::KeyPress::leftKey)  { browse (-1, k.getModifiers().isShiftDown()); return true; }
        if (k.getKeyCode() == juce::KeyPress::rightKey) { browse (+1, k.getModifiers().isShiftDown()); return true; }
        return false;
    }
    void doSlice (const juce::File& f) { info = U ("Slice: ") + plugin.sliceLoop (f, plugin.edit.tempoSequence.getTempo (0)->getBpm()); sel = 0; refresh(); }

#if AZ_BEAT_PLUGIN
    // VST3/AU: pattern .mid faylga yoziladi — DAW trekiga sudrab tashlash yoki saqlash uchun
    juce::File writePatternMidi()
    {
        const double rb = beat::rateBeats ((int) plugin.state["rate"]), bpm = projBpm();
        const double swing = (double) plugin.state["swing"];
        constexpr int tpq = 960;
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60000000.0 / juce::jmax (20.0, bpm))), 0);
        for (int p = 0; p < beat::numPads; ++p)
            for (int s = 0; s < plugin.length(); ++s)
                if (const int v = plugin.stepVel (p, s); v > 0)
                {
                    const int rat = plugin.stepRatchet (p, s);
                    for (int r = 0; r < rat; ++r)
                    {
                        const double at = juce::jmax (0.0, s * rb + (s % 2 ? swing * rb * 0.5 : 0) + r * rb / rat + (double) plugin.pad (p)["delay"] * 0.001 * bpm / 60.0);
                        const double t0 = at * tpq, t1 = (at + rb / rat * 0.9) * tpq;
                        seq.addEvent (juce::MidiMessage::noteOn (1, beat::firstNote + p, (juce::uint8) juce::jlimit (1, 127, v - r * 12)), t0);
                        seq.addEvent (juce::MidiMessage::noteOff (1, beat::firstNote + p), t1);
                    }
                }
        seq.updateMatchedPairs(); seq.sort();
        juce::MidiFile mf; mf.setTicksPerQuarterNote (tpq); mf.addTrack (seq);
        auto name = plugin.state.getProperty ("styleName", "").toString().fromLastOccurrenceOf (" / ", false, false).trim();
        if (name.isEmpty()) name = "pattern";
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AZ BEAT").getChildFile ("AZ BEAT " + juce::File::createLegalFileName (name) + ".mid");
        f.getParentDirectory().createDirectory(); f.deleteFile();
        juce::FileOutputStream os (f);
        if (os.openedOk()) mf.writeTo (os);
        return f;
    }
    void patternToMidi()
    {
        AZ_GATE ("pattern_midi");
        const auto src = writePatternMidi();
        chooseFile (U ("Patternni MIDI fayl qilib saqlash"), "*.mid", true, [this, src] (juce::File f)
        {
            if (src.copyFileTo (f.withFileExtension ("mid"))) { info = U ("MIDI saqlandi: ") + f.withFileExtension ("mid").getFileName(); repaint(); }
        });
        info = U ("Maslahat: tepadagi \"MIDI \xe2\x87\xa9\" belgisini DAW trekiga sudrab tashlang");
    }
#else
    void patternToMidi()
    {
        te::AudioTrack* t = nullptr;
        for (auto* at : te::getAudioTracks (plugin.edit)) if (at->pluginList.indexOf (&plugin) >= 0) t = at;
        if (t == nullptr) return;
        auto& ts = plugin.edit.tempoSequence;
        const double rb = beat::rateBeats ((int) plugin.state["rate"]);
        const auto start = plugin.edit.getTransport().getPosition();
        const auto sb = ts.toBeats (start);
        const auto end = ts.toTime (sb + te::BeatDuration::fromBeats (plugin.length() * rb));
        plugin.edit.getUndoManager().beginNewTransaction ("Pattern -> MIDI");
        auto mc = t->insertMIDIClip (U ("AZ BEAT pattern"), { start, end }, nullptr);
        if (mc == nullptr) return;
        const double swing = (double) plugin.state["swing"];
        for (int p = 0; p < beat::numPads; ++p)
            for (int s = 0; s < plugin.length(); ++s)
                if (const int v = plugin.stepVel (p, s); v > 0)
                {
                    const int rat = plugin.stepRatchet (p, s);
                    for (int r = 0; r < rat; ++r)
                        mc->getSequence().addNote (beat::firstNote + p, te::BeatPosition::fromBeats (juce::jmax (0.0, s * rb + (s % 2 ? swing * rb * 0.5 : 0) + r * rb / rat
                                                                                           + (double) plugin.pad (p)["delay"] * 0.001 * ts.getTempo (0)->getBpm() / 60.0)),
                                                   te::BeatDuration::fromBeats (rb / rat * 0.9), juce::jmax (1, v - r * 12), 0, &plugin.edit.getUndoManager());
                }
        plugin.state.setProperty ("seqOn", false, plugin.um()); refresh();
        info = U ("Pattern MIDI klipga ko'chirildi (ichki SEQ o'chirildi \xe2\x80\x94 ikki marta chalmasligi uchun)");
    }

#endif

private:
    void timerCallback() override { if (ticks % 4 == 0) updateSlotButtons();
        if (++ticks % 8 == 0 || plugin.padPos[sel].load() >= 0.0f || ticks % 3 == 0 || plugin.playStep.load() != lastStep || juce::Time::getMillisecondCounter() - lastHitPaint < 300) { lastStep = plugin.playStep.load(); repaint(); }
                                    for (auto& h : plugin.padHit) if (juce::Time::getMillisecondCounter() - h.load() < 250) lastHitPaint = juce::Time::getMillisecondCounter(); }
    void chooseFile (const juce::String& title, const juce::String& pattern, bool save, std::function<void (juce::File)> cb)
    {
        chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (juce::File::userMusicDirectory), pattern);
        const int fl = (save ? juce::FileBrowserComponent::saveMode : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles;
        chooser->launchAsync (fl, [cb, save] (const juce::FileChooser& fc)
        {
            if (save) { az::chooserSave (fc, cb); return; }
            auto files = az::chooserFiles (fc);
            if (! files.isEmpty()) cb (files[0]);
        });
    }
    AzBeatPlugin& plugin; int sel = 0, dragMode = 0, dragP = 0, dragS = 0, dragVel = 100, lastStep = -2, dropHint = -1; bool paintOn = true;
    juce::uint32 lastHitPaint = 0; int ticks = 0;
    juce::TextButton loadKitB, saveKitB, defaultB, sliceB, toMidiB, seqB, clearB, humanB, loadSmpB, revB, syncB, muteB, soloB, autoPanB;
    juce::ComboBox lenBox, rateBox, chokeBox, apRateBox;
    juce::Slider apDepthS;
    // Ctrl+g'ildirak — oyna zoomi uchun: knob/fader qiymatini o'zgartirmaydi
    struct WSlider : juce::Slider
    {
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (! e.mods.isCommandDown()) juce::Slider::mouseWheelMove (e, w); }
    };
    WSlider gainK, panK, tuneK, fineK, atkK, decK, dlyK, swingK, masterK;
    WSlider busF[beat::numBuses], fxF, peAmtK, peD1K, peBrkK, peD2K, fCutK, fResK, fGainK, holdK, envDecK, susK;
    WSlider padF[beat::numPads];
    WSlider widthK; juce::TextButton bassMonoB, lupaB;
    float scopeGain = 1.0f, peakHold = 0.0f, clipOver = 0.0f;
    juce::uint32 clipUntil = 0;
    int imgMode = 0;      // 0 POLAR SAMPLE, 1 POLAR LEVEL, 2 LISSAJOUS
    juce::Rectangle<float> imagerScope() const { auto ir = imagerRect(); return { ir.getX() + 6, ir.getY() + 15, 96, ir.getHeight() - 19 }; }

    // ================================================================ bo'limlar: yig'ish / ochish va "Lupa" (sichqoncha bilan yaqinlashtirish)
    // Bo'lim — tuvalning bir qismi: ichidagi boshqaruvlar va chizma tabiiy (to'liq ochiq) koordinatalarda qoladi,
    // bo'lim esa yig'ilganda pastga suriladi/qisqaradi, sichqoncha kelganda transform bilan silliq kattalashadi.
    enum SecId { secWave, secKnobs, secPitch, secFilter, secAmp, secDs, secMix, numSecs };
    static constexpr int secHeaderH = 22;
    struct Section : public juce::Component
    {
        Section (BeatEditor& e, int i, const juce::String& t) : ed (e), id (i), title (t)
        {
            addAndMakeVisible (body); body.setInterceptsMouseClicks (false, true);
            setOpaque (false);
        }
        BeatEditor& ed; const int id; juce::String title;
        juce::Component body;                 // boshqaruvlar shu yerda (yig'ilganda yashiriladi)
        juce::Rectangle<int> nat;              // tabiiy joy (tuval koordinatalari)
        bool collapsed = false; float zoom = 1.0f, zoomTarget = 1.0f;
        juce::Rectangle<int> handleR() const { return collapsed ? getLocalBounds() : juce::Rectangle<int> (getWidth() / 2 - 22, 0, 44, 11); }
        void resized() override { body.setBounds (0, 0, nat.getWidth(), nat.getHeight()); body.setVisible (! collapsed); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            if (collapsed)
            {
                auto r = getLocalBounds().toFloat().reduced (1.0f);
                g.setColour (bg1); g.fillRoundedRectangle (r, 6);
                g.setColour (Colours::white.withAlpha (isMouseOver (true) ? 0.16f : 0.08f)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1.0f);
                label (g, String::fromUTF8 ("\xe2\x96\xb8"), r.withWidth (22), 11, silver, Justification::centred, 700);
                caps (g, title, r.withTrimmedLeft (22).withTrimmedRight (60), 8.5f, silver);
                label (g, U ("ochish"), r.withTrimmedRight (10), 8.5f, dim2, Justification::centredRight, 500);
                return;
            }
            g.setColour (bg0);
            if (zoom > 1.003f) g.fillRoundedRectangle (getLocalBounds().toFloat(), 8); else g.fillRect (getLocalBounds());
            g.saveState();
            g.addTransform (AffineTransform::translation ((float) -nat.getX(), (float) -nat.getY()));
            ed.paintSection (id, g);
            g.restoreState();
        }
        void paintOverChildren (juce::Graphics& g) override
        {
            using namespace juce;
            if (collapsed) return;
            const bool over = isMouseOver (true);
            auto h = handleR().toFloat().reduced (0.5f);
            g.setColour ((over ? Colours::white.withAlpha (0.20f) : Colours::white.withAlpha (0.07f)));
            g.fillRoundedRectangle (h, 4);
            label (g, String::fromUTF8 ("\xe2\x96\xbe"), h, 9, over ? Colours::white : dim, Justification::centred, 700);
            if (zoom > 1.003f)
            {   // lupa ramkasi
                const float a = jlimit (0.0f, 1.0f, (zoom - 1.0f) * 3.0f);
                g.setColour (Colour (0xff4ad6ff).withAlpha (0.55f * a)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 8, 1.5f);
            }
        }
        juce::MouseEvent fwd (const juce::MouseEvent& e) const
        {
            const auto o = nat.getPosition().toFloat();
            return juce::MouseEvent (e.source, e.position + o, e.mods, e.pressure, e.orientation, e.rotation, e.tiltX, e.tiltY,
                                     &ed, &ed, e.eventTime, e.mouseDownPosition + o, e.mouseDownTime, e.getNumberOfClicks(), e.mouseWasDraggedSinceMouseDown());
        }
        bool onHandle (const juce::MouseEvent& e) const { return handleR().contains (e.getPosition()); }
        void mouseDown (const juce::MouseEvent& e) override { if (onHandle (e)) { ed.toggleSection (id); return; } ed.mouseDown (fwd (e)); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! collapsed) ed.mouseDrag (fwd (e)); }
        void mouseUp (const juce::MouseEvent& e) override { if (! collapsed) ed.mouseUp (fwd (e)); }
        void mouseMove (const juce::MouseEvent& e) override
        {
            if (collapsed || onHandle (e)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); repaint(); return; }
            ed.mouseMove (fwd (e)); setMouseCursor (ed.getMouseCursor());
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (! collapsed && ! onHandle (e)) ed.mouseDoubleClick (fwd (e)); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (! collapsed) ed.mouseWheelMove (fwd (e), w); else juce::Component::mouseWheelMove (e, w); }
    };
    juce::OwnedArray<Section> secs;
    struct Managed { Section* sec; juce::Rectangle<int> natural, local; };
    std::map<juce::Component*, Managed> managed;
    struct LupaTimer : juce::Timer { BeatEditor& e; explicit LupaTimer (BeatEditor& ed) : e (ed) {} void timerCallback() override { e.updateLupa(); } };
    LupaTimer lupaTimer { *this };
    int lupaCur = -1, lupaPending = -1; juce::uint32 lupaPendingSince = 0;

    juce::Rectangle<int> secNatural (int id) const
    {
        const int W = getWidth();
        switch (id)
        {
            case secWave:   return { 10, 448, 596, 196 };
            case secKnobs:  return { 608, 448, W - 618, 196 };
            case secPitch:  return pePanel().expanded (2).toNearestInt();
            case secFilter: return fltPanel().expanded (2).toNearestInt();
            case secAmp:    return ampPanel().expanded (2).toNearestInt();
            case secDs:     return dsPanel().expanded (2).toNearestInt();
            case secMix:    return { 14, 882, W - 28, 230 };
            default:        return {};
        }
    }
    int secH (int id) const { return secs[id]->collapsed ? secHeaderH : secNatural (id).getHeight(); }
    int sectionsHeight() const
    {
        if (secs.isEmpty()) return defaultH;
        const int hA = juce::jmax (secH (secWave), secH (secKnobs));
        const int hB = juce::jmax (juce::jmax (secH (secPitch), secH (secFilter)), juce::jmax (secH (secAmp), secH (secDs)));
        return 448 + hA + 4 + hB + 6 + secH (secMix) + 24;
    }
    void layoutSections()
    {
        if (secs.size() != numSecs) return;
        for (int i = 0; i < numSecs; ++i) secs[i]->nat = secNatural (i);
        // 1) boshqaruvlarni o'z bo'limiga ko'chirish (bir marta) va tabiiy -> lokal koordinatalar
        for (auto* c : getChildren())
        {
            if (c == &nameEd || dynamic_cast<Section*> (c) != nullptr || managed.count (c) > 0) continue;
            const auto ctr = c->getBounds().getCentre();
            for (auto* sc : secs)
                if (sc->nat.contains (ctr)) { managed[c] = { sc, c->getBounds(), {} }; break; }
        }
        for (auto& [c, m] : managed)
        {
            if (c->getParentComponent() != &m.sec->body) m.sec->body.addChildComponent (c);
            else if (c->getBounds() != m.local) m.natural = c->getBounds();      // resized() yangi tabiiy joy berdi
            m.local = m.natural - m.sec->nat.getPosition();
            c->setBounds (m.local);
        }
        // 2) qatorlar: yuqori (to'lqin + sozlamalar), o'rta (pitch, filter, amp, drum-seq), pastki (mikser)
        const int yA = 448, hA = juce::jmax (secH (secWave), secH (secKnobs));
        const int yB = yA + hA + 4, hB = juce::jmax (juce::jmax (secH (secPitch), secH (secFilter)), juce::jmax (secH (secAmp), secH (secDs)));
        const int yC = yB + hB + 6;
        auto place = [this] (int id, int y) { auto* sc = secs[id]; sc->setBounds (sc->nat.getX(), y, sc->nat.getWidth(), secH (id)); sc->resized(); };
        place (secWave, yA); place (secKnobs, yA);
        for (int id : { (int) secPitch, (int) secFilter, (int) secAmp, (int) secDs }) place (id, yB);
        place (secMix, yC);
        for (auto* sc : secs) applyZoom (sc);
    }
    void toggleSection (int id)
    {
        auto* sc = secs[id];
        sc->collapsed = ! sc->collapsed; sc->zoom = sc->zoomTarget = 1.0f; sc->setTransform ({});
        if (lupaCur == id) lupaCur = -1;
        int mask = 0; for (int i = 0; i < numSecs; ++i) if (secs[i]->collapsed) mask |= 1 << i;
        plugin.state.setProperty ("uiCollapsed", mask, nullptr);
        azgate::track (sc->collapsed ? "section_collapse" : "section_expand");
        const int h = sectionsHeight();
        if (h != getHeight()) setSize (getWidth(), h); else layoutSections();
        repaint();
    }
    float lupaScale (int id) const
    {
        if (secs[id]->collapsed || id == secMix) return 1.0f;
        const auto b = secs[id]->getBounds();
        const float want = (id == secWave || id == secKnobs) ? 1.42f : 1.6f;
        return juce::jmax (1.0f, juce::jmin (want, (getWidth() - 8.0f) / b.getWidth(), (getHeight() - 8.0f) / b.getHeight()));
    }
    void applyZoom (Section* sc)
    {
        if (sc->zoom <= 1.0005f) { if (! sc->getTransform().isIdentity()) sc->setTransform ({}); return; }
        const auto b = sc->getBounds().toFloat(); const float s = lupaScale (sc->id);
        const auto c = b.getCentre();
        const float hw = b.getWidth() * s * 0.5f, hh = b.getHeight() * s * 0.5f;
        auto clampC = [] (float v, float lo, float hi) { return lo > hi ? (lo + hi) * 0.5f : juce::jlimit (lo, hi, v); };
        const juce::Point<float> nc (clampC (c.x, 4 + hw, getWidth() - 4 - hw), clampC (c.y, 4 + hh, getHeight() - 4 - hh));
        const float t = s > 1.0001f ? (sc->zoom - 1.0f) / (s - 1.0f) : 1.0f;
        const auto pc = c + (nc - c) * t;
        sc->setTransform (juce::AffineTransform::translation (-c.x, -c.y).scaled (sc->zoom).translated (pc.x, pc.y));
    }
    void updateLupa()
    {
        if (secs.size() != numSecs) return;
        const bool on = lupaB.getToggleState();
        const bool frozen = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()
                         || nameEd.isVisible() || juce::Component::getNumCurrentlyModalComponents() > 0;   // menyu / oyna ochiq
        if (! on) lupaCur = -1;
        else if (! frozen)
        {
            const auto mp = getMouseXYRelative().toFloat();
            auto* under = juce::Desktop::getInstance().findComponentAt (juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt());
            const bool inside = under != nullptr && (under == this || isParentOf (under)) && getLocalBounds().toFloat().contains (mp);
            int hov = -1;
            if (inside && lupaCur >= 0)
            {
                auto* sc = secs[lupaCur];
                if (sc->getBoundsInParent().toFloat().contains (mp) || sc->getBounds().toFloat().contains (mp)) hov = lupaCur;
            }
            if (hov < 0 && inside)
                for (auto* sc : secs) if (sc->getBounds().toFloat().contains (mp) && lupaScale (sc->id) > 1.01f) { hov = sc->id; break; }
            if (hov == lupaCur) lupaPending = -1;
            else if (hov < 0) { lupaCur = -1; lupaPending = -1; }
            else
            {
                const auto now = juce::Time::getMillisecondCounter();
                if (lupaPending != hov) { lupaPending = hov; lupaPendingSince = now; }
                else if (now - lupaPendingSince > 140) { lupaCur = hov; lupaPending = -1; secs[hov]->toFront (false); }
            }
        }
        for (auto* sc : secs)
        {
            const float target = (sc->id == lupaCur) ? lupaScale (sc->id) : 1.0f;
            const float z = sc->zoom + (target - sc->zoom) * 0.22f;
            const float nz = std::abs (target - z) < 0.002f ? target : z;
            if (nz != sc->zoom) { sc->zoom = nz; applyZoom (sc); sc->repaint(); }
        }
    }
    // tabiiy (tuval) koordinatalaridagi joyni qayta chizish / ekranga o'tkazish
    Section* secAt (juce::Rectangle<float> r) const
    {
        for (auto* sc : secs) if (sc->nat.toFloat().contains (r.getCentre())) return sc;
        return nullptr;
    }
    void repaintNat (juce::Rectangle<float> r)
    {
        if (auto* sc = secAt (r)) sc->repaint ((r - sc->nat.getPosition().toFloat()).toNearestInt().expanded (2));
        else repaint (r.toNearestInt());
    }
    juce::Rectangle<int> natToGlobal (juce::Rectangle<int> r) const
    {
        if (auto* sc = secAt (r.toFloat())) return sc->body.localAreaToGlobal (r - sc->nat.getPosition());
        return localAreaToGlobal (r);
    }
    // ---------------------------------------------------------------- DRUM-SEQ (Transfuser) va oyna paneli
    struct HeaderBar : public juce::Component
    {
        juce::ComboBox meterBox; juce::TextButton styleB, countB; juce::String styleName;
        HeaderBar()
        {
            addAndMakeVisible (meterBox); addAndMakeVisible (styleB);
            for (int i = 0; i < beat::numMeters; ++i) meterBox.addItem (juce::String (U ("Metr: ")) + beat::meters[i].name, i + 1);
            meterBox.setTooltip (U ("O'lchov: 4/4, 3/4, 6/8, 5/4, 7/8, 9/8, 12/8, 7/4, triollar \xe2\x80\x94 kataklar va sanoq shunga moslashadi"));
            styleB.setButtonText (U ("Ritm kutubxonasi \xe2\x96\xbe")); styleB.getProperties().set ("radius", 5.0f);
            styleB.setTooltip (U ("Latino, Africano, Tresillo, Fors/Sharq, O'zbek, notoq metrlar va zamonaviy uslublar"));
            styleB.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffffc04a).withAlpha (0.18f));
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 1);
            meterBox.setBounds (r.removeFromLeft (juce::jmin (170, r.getWidth() / 3))); r.removeFromLeft (6);
            styleB.setBounds (r.removeFromLeft (juce::jmin (170, r.getWidth() / 2)));
        }
        void paint (juce::Graphics& g) override
        {
            if (styleName.isNotEmpty()) label (g, styleName, getLocalBounds().toFloat().withTrimmedLeft ((float) styleB.getRight() + 10), 11, juce::Colour (0xffffc04a), juce::Justification::centredLeft, 600);
        }
    } header;
    juce::ComboBox dsPreset, dsNoteRange, dsSpeed, dsSync, dsGrooveType, marioTarget;
    juce::TextButton dsPower, dsPlay, dsLatch, dsStop, dsRec, marioPrev, marioNext, marioApply, patCopy, patPaste, patClear;
    juce::OwnedArray<juce::TextButton> slotB;
    WSlider grooveK, simplifyK, marioDepth;
    juce::ValueTree marioBase, patClipboard; int marioSeed = 0;
    void showStyleMenu (juce::Component* target)
    {
        juce::PopupMenu m; std::map<juce::String, juce::PopupMenu> cats; juce::StringArray order;
        for (int i = 0; i < beat::numStyles; ++i)
        {
            const juce::String c (U (beat::styles[i].cat));
            if (! order.contains (c)) order.add (c);
            cats[c].addItem (i + 1, juce::String (beat::styles[i].name) + (azgate::styleAllowed (i) ? "" : "  [PRO]") + "   (" + beat::meters[beat::styles[i].meter].name + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (beat::styles[i].bpm) + " BPM)");
        }
        for (auto& c : order) m.addSubMenu (c, cats[c]);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this] (int r) { if (r > 0) applyStyleUI (r - 1); });
    }
public:
    void applyStyleUI (int i)
    {
        if (! azgate::styleAllowed (i)) { azgate::allow ("style"); refresh(); return; }
        azgate::track ("style");
        plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT ritm");
        plugin.applyStyle (i, plugin.um()); marioBase = {}; marioSeed = 0;
        info = U ("Ritm: ") + beat::styles[i].name + U (" \xc2\xb7 tavsiya tempi ") + juce::String (beat::styles[i].bpm) + " BPM";
        refresh();
    }
    // M.A.R.I.O.: asos patterndan variant yasash (DEPTH, TARGET); seed 0 = asl
    void marioGenerate (int seed)
    {
        if (! marioBase.isValid()) marioBase = plugin.capturePattern();
        plugin.applyPattern (marioBase, nullptr);
        marioSeed = juce::jmax (0, seed);
        if (marioSeed == 0) { plugin.rebuildForTest(); repaint(); return; }
        juce::Random r (marioSeed * 7919 + 13);
        const float d = (float) marioDepth.getValue() / 100.0f;
        const int tgt = marioTarget.getSelectedId();   // 1 hammasi, 2 steplar, 3 velocity, 4 ratchet, 5 lane'lar, 6 tanlangan pad
        const int L = plugin.length(), met = (int) plugin.state.getProperty ("meter", 0);
        for (int p = 0; p < beat::numPads; ++p)
        {
            if (tgt == 6 && p != sel) continue;
            auto st = AzBeatPlugin::intList (plugin.pad (p)["steps"], 0);
            bool any = false; for (int k = 0; k < L; ++k) any |= st[k] > 0;
            if (! any) continue;
            const bool doSteps = tgt == 1 || tgt == 2 || tgt == 6, doVel = tgt == 1 || tgt == 3 || tgt == 6, doRat = tgt == 1 || tgt == 4 || tgt == 6, doLane = tgt == 5 || (tgt == 1 && d > 0.5f) || tgt == 6;
            for (int k = 0; k < L; ++k)
            {
                const int lv = beat::stepLevel (met, k);
                int v = st[k];
                if (doSteps)
                {
                    if (v > 0 && lv < 3 && r.nextFloat() < d * 0.22f)
                    {
                        const int nb = (k + (r.nextBool() ? 1 : -1) + L) % L;
                        if (st[nb] == 0 && lv < 2) { st.set (nb, v); st.set (k, 0); v = 0; }
                        else if (lv == 0) { st.set (k, 0); v = 0; }
                    }
                    else if (v == 0 && lv <= 1 && r.nextFloat() < d * 0.14f) { v = 40 + r.nextInt (35); st.set (k, v); }   // sharpa zarb
                }
                if (doVel && v > 0) st.set (k, juce::jlimit (lv >= 2 ? 80 : 25, 127, v + juce::roundToInt ((r.nextFloat() * 2 - 1) * d * 40)));
                if (doRat && st[k] > 0 && lv <= 1 && r.nextFloat() < d * 0.12f) plugin.setRatchet (p, k, 2 + r.nextInt (2));
                if (doLane && st[k] > 0)
                {
                    if (r.nextFloat() < d * 0.3f) plugin.setLane (p, beat::lanePitch, k, juce::jlimit (0, 127, 64 + juce::roundToInt ((r.nextFloat() * 2 - 1) * d * 24)));
                    if (r.nextFloat() < d * 0.3f) plugin.setLane (p, beat::lanePan, k, juce::jlimit (0, 127, 64 + juce::roundToInt ((r.nextFloat() * 2 - 1) * d * 50)));
                    if (r.nextFloat() < d * 0.25f) plugin.setLane (p, beat::laneCut, k, juce::jlimit (30, 127, 127 - juce::roundToInt (r.nextFloat() * d * 80)));
                }
            }
            plugin.pad (p).setProperty ("steps", AzBeatPlugin::listString (st), nullptr);
        }
        plugin.rebuildForTest();
        info = "M.A.R.I.O. variant " + juce::String (marioSeed) + U (" \xc2\xb7 DEPTH ") + juce::String (juce::roundToInt (marioDepth.getValue())) + U ("% \xc2\xb7 APPLY = qabul qilish");
        repaint();
    }
    void marioApplyCurrent() { if (marioSeed == 0 && ! marioBase.isValid()) marioGenerate (1); marioBase = {}; marioSeed = 0; info = U ("M.A.R.I.O.: variant qabul qilindi"); refresh(); }
    void clickSlot (int i)
    {
        if (! azgate::slotAllowed (i)) { azgate::allow ("slots"); updateSlotButtons(); return; }
        azgate::track ("slot");
        const int sync = (int) plugin.state.getProperty ("patSync", 2);
        if (plugin.playStep.load() >= 0 && sync != 0) { plugin.pendingSlot = i; info = U ("Pattern ") + juce::String (i + 1) + (sync == 2 ? U (" \xe2\x80\x94 keyingi takt boshida") : U (" \xe2\x80\x94 keyingi zarbda")); }
        else { plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT pattern"); plugin.selectSlot (i, plugin.um()); }
        marioBase = {}; marioSeed = 0;
        refresh();
    }
private:
    void initDrumSeq()
    {
        header.meterBox.onChange = [this] { azgate::track ("meter"); plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT metr"); plugin.setMeter (header.meterBox.getSelectedId() - 1, plugin.bars(), plugin.um()); marioBase = {}; refresh(); };
        header.styleB.onClick = [this] { showStyleMenu (&header.styleB); };
        addAndMakeVisible (dsPreset);
        dsPreset.setTextWhenNothingSelected (U ("Ritm tanlang..."));
        {
            juce::String lastCat;
            for (int i = 0; i < beat::numStyles; ++i)
            {
                if (lastCat != beat::styles[i].cat) { lastCat = beat::styles[i].cat; dsPreset.addSectionHeading (U (beat::styles[i].cat)); }
                dsPreset.addItem (beat::styles[i].name, i + 1);
            }
        }
        dsPreset.onChange = [this] { if (dsPreset.getSelectedId() > 0) applyStyleUI (dsPreset.getSelectedId() - 1); };
        auto btn = [this] (juce::TextButton& b, const juce::String& t, const juce::String& tip, bool toggle)
        {
            addAndMakeVisible (b); b.setButtonText (t); b.setTooltip (tip); b.getProperties().set ("radius", 4.0f); b.setClickingTogglesState (toggle);
        };
        btn (dsPower, juce::String::fromUTF8 ("\xe2\x8f\xbb"), U ("Sekvenser yoqish / o'chirish"), true);
        dsPower.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc04a));
        dsPower.onClick = [this] { plugin.state.setProperty ("seqOn", dsPower.getToggleState(), plugin.um()); seqB.setToggleState (dsPower.getToggleState(), juce::dontSendNotification); };
        btn (dsPlay, "#play", U ("Ijro"), false); btn (dsStop, "#stop", U ("To'xtatish"), false);
        btn (dsLatch, "LATCH", U ("LATCH: trigger notasi qo'yib yuborilsa ham pattern davom etadi"), true);
        btn (dsRec, "#rec", U ("Yozish: ijro paytida urilgan padlar patternga yoziladi"), true);
        dsPlay.getProperties().set ("accent", (juce::int64) 0xff3ddc97); dsRec.getProperties().set ("accent", (juce::int64) 0xffff3347);
        dsPlay.onClick = [this] { azgate::track ("internal_play"); plugin.edit.getTransport().play (false); };
        dsStop.onClick = [this] { plugin.edit.getTransport().stop (false, false); };
        dsLatch.onClick = [this] { azgate::track ("latch"); plugin.state.setProperty ("latch", dsLatch.getToggleState(), plugin.um()); };
        dsRec.onClick = [this] { azgate::track ("rec"); plugin.recArm = dsRec.getToggleState(); };
        addAndMakeVisible (dsNoteRange); dsNoteRange.addItem (U ("Trigger pattern (C0\xe2\x80\x93" "B0)"), 2); dsNoteRange.addItem (U ("Trigger o'chiq"), 1);
        dsNoteRange.setTooltip (U ("NOTE RANGE: MIDI klaviaturada C0..B0 notalari 1..12 patternlarni tanlaydi"));
        dsNoteRange.onChange = [this] { plugin.state.setProperty ("trigMode", dsNoteRange.getSelectedId() == 2, plugin.um()); };
        addAndMakeVisible (dsSpeed); dsSpeed.addItem ("1/2x", 1); dsSpeed.addItem ("1x", 2); dsSpeed.addItem ("2x", 3);
        dsSpeed.setTooltip (U ("SPEED: pattern tezligi (yarim / oddiy / ikki barobar)"));
        dsSpeed.onChange = [this] { plugin.state.setProperty ("speed", dsSpeed.getSelectedId() - 1, plugin.um()); };
        addAndMakeVisible (dsSync); dsSync.addItem (U ("Darhol"), 1); dsSync.addItem (U ("Zarb"), 2); dsSync.addItem (U ("Takt"), 3);
        dsSync.setTooltip (U ("SYNC: pattern almashinuvi qachon bo'ladi (darhol / keyingi zarb / keyingi takt)"));
        dsSync.onChange = [this] { plugin.state.setProperty ("patSync", dsSync.getSelectedId() - 1, plugin.um()); };
        addAndMakeVisible (dsGrooveType); for (int i = 0; i < beat::numGrooves; ++i) dsGrooveType.addItem (beat::grooves[i].name, i + 1);
        dsGrooveType.setTooltip (U ("Groove shabloni (GROOVE knobi kuchini belgilaydi)"));
        dsGrooveType.onChange = [this] { plugin.state.setProperty ("grooveType", dsGrooveType.getSelectedId() - 1, plugin.um()); };
        auto knb = [this] (WSlider& k, double def)
        {
            addAndMakeVisible (k); k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            k.setRange (0, 100, 1); k.setDoubleClickReturnValue (true, def); k.setScrollWheelEnabled (true); k.setPopupDisplayEnabled (true, true, this); k.setTextValueSuffix ("%");
            k.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffffc04a));
        };
        knb (grooveK, 0); knb (simplifyK, 0); knb (marioDepth, 40);
        grooveK.setTooltip (U ("GROOVE: tanlangan groove shabloni kuchi")); simplifyK.setTooltip (U ("SIMPLIFY: mayda zarblarni olib tashlab soddalashtirish (pattern o'zgarmaydi)"));
        marioDepth.setTooltip (U ("M.A.R.I.O. DEPTH: variatsiya chuqurligi")); marioDepth.setValue (40, juce::dontSendNotification);
        grooveK.onValueChange = [this] { plugin.state.setProperty ("groove", grooveK.getValue() / 100.0, plugin.um()); repaintNat (dsPanel()); };
        simplifyK.onValueChange = [this] { plugin.state.setProperty ("simplify", simplifyK.getValue() / 100.0, plugin.um()); repaint(); };
        btn (marioPrev, juce::String::fromUTF8 ("\xe2\x97\x80"), U ("Oldingi variant"), false); btn (marioNext, juce::String::fromUTF8 ("\xe2\x96\xb6"), U ("Keyingi variant"), false);
        btn (marioApply, "APPLY", U ("Variantni qabul qilish (yangi asos)"), false);
        marioApply.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4ad6ff).withAlpha (0.3f));
        marioPrev.onClick = [this] { AZ_GATE ("mario"); marioGenerate (marioSeed - 1); };
        marioNext.onClick = [this] { AZ_GATE ("mario"); marioGenerate (marioSeed + 1); };
        marioApply.onClick = [this] { AZ_GATE ("mario"); marioApplyCurrent(); };
        addAndMakeVisible (marioTarget);
        const char* tg[] = { "Hammasi", "Steplar", "Velocity", "Ratchet", "Lane'lar", "Tanlangan pad" };
        for (int i = 0; i < 6; ++i) marioTarget.addItem (U (tg[i]), i + 1);
        marioTarget.setSelectedId (1, juce::dontSendNotification); marioTarget.setTooltip (U ("TARGET: variatsiya nimaga ta'sir qiladi"));
        for (int i = 0; i < AzBeatPlugin::numSlots; ++i)
        {
            auto* b = slotB.add (new juce::TextButton (juce::String (i + 1))); addAndMakeVisible (b);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc04a));
            b->getProperties().set ("radius", 3.0f); b->setTooltip (U ("Pattern ") + juce::String (i + 1) + U (" (MIDI: ") + juce::MidiMessage::getMidiNoteName (AzBeatPlugin::trigLo + i, true, true, 3) + ")");
            b->onClick = [this, i] { clickSlot (i); };
        }
        btn (patCopy, "COPY", U ("Patternni nusxalash"), false); btn (patPaste, "PASTE", U ("Nusxani joriy slotga qo'yish"), false); btn (patClear, "CLEAR", U ("Joriy patternni tozalash"), false);
        patCopy.onClick = [this] { azgate::track ("pattern_copy"); patClipboard = plugin.capturePattern(); info = U ("Pattern nusxalandi"); repaint(); };
        patPaste.onClick = [this] { azgate::track ("pattern_paste"); if (patClipboard.isValid()) { plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT paste"); plugin.applyPattern (patClipboard, plugin.um()); marioBase = {}; refresh(); } };
        patClear.onClick = [this]
        {
            plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT clear");
            juce::ValueTree e ("PAT"); e.setProperty ("length", plugin.length(), nullptr); e.setProperty ("meter", plugin.state.getProperty ("meter", 0), nullptr); e.setProperty ("rate", plugin.state["rate"], nullptr);
            plugin.applyPattern (e, plugin.um()); marioBase = {}; refresh();
        };
    }
    void layoutDrumSeq()
    {
        auto dp = dsPanel().toNearestInt();
        const int x = dp.getX(), y = dp.getY(), w = dp.getWidth();
        dsPreset.setBounds (x + 74, y + 5, w - 108, 20); dsPower.setBounds (x + w - 28, y + 5, 22, 20);
        int bx = x + 8;
        for (auto* b : { &dsPlay, &dsLatch, &dsStop, &dsRec }) { const int bw = b == &dsLatch ? 42 : 26; b->setBounds (bx, y + 32, bw, 20); bx += bw + 3; }
        dsNoteRange.setBounds (x + 8, y + 58, 134, 18);
        grooveK.setBounds (x + w - 126, y + 40, 50, 40); simplifyK.setBounds (x + w - 64, y + 40, 50, 40);
        dsSpeed.setBounds (x + 8, y + 94, 62, 18); dsSync.setBounds (x + 74, y + 94, 70, 18); dsGrooveType.setBounds (x + 148, y + 94, w - 156, 18);
        // M.A.R.I.O.
        marioDepth.setBounds (x + 38, y + 132, 50, 44);
        marioPrev.setBounds (x + 10, y + 144, 22, 18); marioNext.setBounds (x + 94, y + 144, 22, 18);
        marioApply.setBounds (x + 22, y + 180, 82, 18); marioTarget.setBounds (x + 10, y + 201, 106, 18);
        // PATTERN
        const int px = x + 132, pw = w - 140, sw = (pw - 5 * 2) / 6;
        for (int i = 0; i < AzBeatPlugin::numSlots; ++i) slotB[i]->setBounds (px + (i % 6) * (sw + 2), y + 134 + (i / 6) * 24, sw, 21);
        const int cw = (pw - 6) / 3;
        patCopy.setBounds (px, y + 186, cw, 18); patPaste.setBounds (px + cw + 3, y + 186, cw, 18); patClear.setBounds (px + 2 * (cw + 3), y + 186, cw, 18);
    }
    void refreshDrumSeq()
    {
        auto& st = plugin.state;
        header.meterBox.setSelectedId ((int) st.getProperty ("meter", 0) + 1, juce::dontSendNotification);
        header.styleName = st.getProperty ("styleName", "").toString(); header.repaint();
        {
            int sid = 0; for (int i = 0; i < beat::numStyles; ++i) if (header.styleName.endsWith (juce::String (" / ") + beat::styles[i].name)) sid = i + 1;
            dsPreset.setSelectedId (sid, juce::dontSendNotification);
        }
        dsPower.setToggleState ((bool) st["seqOn"], juce::dontSendNotification);
        dsLatch.setToggleState ((bool) st.getProperty ("latch", true), juce::dontSendNotification);
        dsRec.setToggleState (plugin.recArm.load(), juce::dontSendNotification);
        dsNoteRange.setSelectedId ((bool) st.getProperty ("trigMode", false) ? 2 : 1, juce::dontSendNotification);
        dsSpeed.setSelectedId ((int) st.getProperty ("speed", 1) + 1, juce::dontSendNotification);
        dsSync.setSelectedId ((int) st.getProperty ("patSync", 2) + 1, juce::dontSendNotification);
        dsGrooveType.setSelectedId ((int) st.getProperty ("grooveType", 0) + 1, juce::dontSendNotification);
        grooveK.setValue ((double) st.getProperty ("groove", 0.0) * 100.0, juce::dontSendNotification);
        simplifyK.setValue ((double) st.getProperty ("simplify", 0.0) * 100.0, juce::dontSendNotification);
        updateSlotButtons();
    }
    void updateSlotButtons()
    {
        if (slotB.size() < AzBeatPlugin::numSlots) return;
        const int cur = plugin.currentSlot(), pend = plugin.pendingSlot.load();
        const bool blink = (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
        for (int i = 0; i < AzBeatPlugin::numSlots; ++i)
        {
            auto* b = slotB[i];
            const bool has = plugin.slotHasNotes (i);
            // joriy slot — sariq (yoqilgan), kutilayotgani miltillaydi; ichida nota bor slot — "•" belgisi
            b->setToggleState (i == cur || (i == pend && blink), juce::dontSendNotification);
            const auto t = juce::String (i + 1) + (has ? juce::String::fromUTF8 ("\xe2\x80\xa2") : juce::String());
            if (b->getButtonText() != t) b->setButtonText (t);
        }
    }
    void paintDrumSeq (juce::Graphics& g)
    {
        using namespace juce;
        auto dp = dsPanel(); panelBg (g, dp, "");
        label (g, "DRUM-SEQ", { dp.getX() + 10, dp.getY() + 5, 64, 20 }, 11, Colour (0xffffc04a), Justification::centredLeft, 800);
        caps (g, "GROOVE " + String (roundToInt (grooveK.getValue())) + "%", { dp.getRight() - 136, dp.getY() + 28, 70, 10 }, 7.5f, dim, Justification::centred);
        caps (g, "SIMPLIFY " + String (roundToInt (simplifyK.getValue())) + "%", { dp.getRight() - 74, dp.getY() + 28, 70, 10 }, 7.5f, dim, Justification::centred);

        caps (g, "SPEED", { dp.getX() + 8, dp.getY() + 83, 62, 10 }, 7.5f, dim);
        caps (g, "SYNC", { dp.getX() + 74, dp.getY() + 83, 62, 10 }, 7.5f, dim);
        caps (g, "GROOVE SHABLON", { dp.getX() + 148, dp.getY() + 83, 120, 10 }, 7.5f, dim);
        auto mb = Rectangle<float> (dp.getX() + 6, dp.getY() + 116, 116, 104), pb = Rectangle<float> (dp.getX() + 128, dp.getY() + 116, dp.getWidth() - 134, 104);
        for (auto r : { mb, pb }) { g.setColour (Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (r, 6); g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (r, 6, 1); }
        caps (g, "M.A.R.I.O.", { mb.getX() + 6, mb.getY() + 3, 80, 10 }, 7.5f, Colour (0xff4ad6ff));
        label (g, marioSeed == 0 ? String ("asl") : "#" + String (marioSeed), { mb.getRight() - 40, mb.getY() + 2, 34, 11 }, 8, silver, Justification::centredRight, 700);
        caps (g, "DEPTH " + String (roundToInt (marioDepth.getValue())) + "%", { mb.getX(), mb.getY() + 60, mb.getWidth(), 10 }, 7.5f, dim, Justification::centred);
        caps (g, "PATTERN", { pb.getX() + 6, pb.getY() + 3, 80, 10 }, 7.5f, Colour (0xffffc04a));
        label (g, "Slot " + String (plugin.currentSlot() + 1), { pb.getRight() - 60, pb.getY() + 2, 54, 11 }, 8, silver, Justification::centredRight, 700);
    }
    juce::TextEditor nameEd; int renameKind = 0, renameIdx = 0;
    int envTab = 0, hoverNode = -1, dragNode = -1;
    juce::OwnedArray<juce::TextButton> laneTabs, fTypeB, fSlopeB; juce::ComboBox busBox;
    int lane = -1, hoverStep = -1, lastLaneStep = -1, lastLaneVal = 64;
public:
    void demoLanes()   // skrinshot uchun: cutoff lane egri, filtr va pitch env namunasi
    {
        sel = 0;
        for (int st = 0; st < plugin.length(); ++st) plugin.setLane (0, beat::laneCut, st, 40 + (int) (80 * (0.5 + 0.5 * std::sin (st * 0.45))));
        auto v = plugin.pad (0); v.setProperty ("f_type", 1, nullptr); v.setProperty ("f_slope", 2, nullptr); v.setProperty ("f_cut", 1800.0, nullptr); v.setProperty ("f_res", 0.45, nullptr);
        v.setProperty ("pe_amt", 18.0, nullptr); v.setProperty ("pe_d1", 40.0, nullptr); v.setProperty ("pe_brk", 0.35, nullptr); v.setProperty ("pe_d2", 260.0, nullptr); v.setProperty ("bus", 1, nullptr);
        plugin.pad (2).setProperty ("bus", 2, nullptr); plugin.pad (3).setProperty ("bus", 3, nullptr);
        v.setProperty ("hold", 25.0, nullptr); v.setProperty ("env_dec", 90.0, nullptr); v.setProperty ("sustain", 0.45, nullptr); v.setProperty ("decay", 60.0, nullptr);
        renameBus (1, "Barabanlar"); renameBus (2, "Perkussiya");
        refresh();
    }
    void setLaneForTest (int l) { laneTabs[l + 1]->setToggleState (true, juce::sendNotification); lane = l; repaint(); }
private:
    juce::TextButton normB, prevB, nextB;
    std::map<juce::String, sync::Match> matchCache; juce::String matchText; int matchScore = 2;
    juce::ValueTree copied; juce::String info;
    std::unique_ptr<juce::FileChooser> chooser;
};

inline std::unique_ptr<te::Plugin::EditorComponent> AzBeatPlugin::createEditor() { return std::make_unique<BeatEditor> (*this); }

#include "BeatSynthUI.h"
}
