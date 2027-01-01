// =============================================================================
//  AZ BEAT — Azimxodjayev Music
//  Beat mashinasi VST3 / AU instrument sifatida: Cubase, Logic, Ableton, FL Studio, Studio One, Reaper...
//  · 20 pad (C1 = pad 1), step-sekvenser DAW tempi va pozitsiyasiga sinxron
//  · DAW to'xtab turganda plagin ichidagi ▶ bilan patternni o'zi chaladi
//  · Holat (kit, patternlar, 12 slot) DAW loyihasi bilan birga saqlanadi
//  · DEMO / PRO oylik obuna (AzService): to'lov sahifasi, avtomatik faollashtirish, statistika, fikr
//  · AZ DJ bo'limi: 2 deka, jog, hot cue / slicer / roll / pad fx / sampler, mikser, BEAT FX (AzDJ.h)
//  · AZ-LOOPS: onlayn loop / percussion kutubxonasi, BEAT tempi, metri va uslubiga moslashadi (AzLoops.h)
//  · AZ-4000: master kanal — ko'p polosali dinamika va mastering limiter (Az4000.h)
// =============================================================================
#define AZ_BEAT_PLUGIN 1
#include "PluginShim.h"
// Telefon / planshet (Android): AZ BEAT oynasi ekran eniga moslanadi va pastga suriladi
#if JUCE_ANDROID || JUCE_IOS || AZ_MOBILE_UI
 #define AZ_MOBILE 1
#else
 #define AZ_MOBILE 0
#endif
#include "Beat.h"
#include "AzAccount.h"
#include "AzDJUI.h"
#include "AzTransport.h"
#include "AzLoopsUI.h"
#include "Az4000UI.h"
#include "AzAutomation.h"

namespace azplug
{
using namespace az;

// =============================================================================  processor
class AzBeatProcessor : public juce::AudioProcessor
{
public:
    AzBeatProcessor()
        : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
        az::loadLanguage();
        plugin = std::make_unique<AzBeatPlugin> (te::PluginCreationInfo { edit, juce::ValueTree ("PLUGIN") });
        dj.onTrackReady = [this] (int d) { if (dj.autoAdapt.load()) adaptToDeck (d); };
        loops.synthKey = [this] (int& k, bool& minor)
        {
            if (plugin == nullptr) return;
            auto st = plugin->synthTree();
            k = (int) st.getProperty ("key", -1);
            const int m = juce::jlimit (0, synth::numModes - 1, (int) st.getProperty ("mode", 0));
            minor = synth::modes[m].iv[2] == 3;
        };
        loops.canUse = [this] (const azloops::Item& it, juce::String& err)
        {
            if (azgate::pro.load()) { azgate::track ("loops_use"); return true; }
            if (it.id.startsWith ("user:")) { err = juce::String::fromUTF8 ("O'z papkangizdagi loop va samplelar \xe2\x80\x94 faqat PRO tarifda"); azgate::allow ("loops_user"); return false; }
            if (it.isEarly) { err = juce::String::fromUTF8 ("Bu yangilik birinchi 3 kun faqat PRO uchun"); azgate::allow ("loops_early"); return false; }
            if (it.isFree) { azgate::track ("loops_use_free"); return true; }
            if (service->registerLoopUse (it.id, loops.catalog->freeLimit())) { azgate::track ("loops_use"); return true; }
            err = juce::String::fromUTF8 ("DEMO: ") + juce::String (loops.catalog->freeLimit())
                + juce::String::fromUTF8 (" ta loop limiti tugadi \xe2\x80\x94 \"BEPUL\" looplar cheksiz, PRO bilan butun kutubxona");
            azgate::allow ("loops_all");
            return false;
        };
        bool any = false;
        for (int i = 0; i < beat::numPads; ++i) any |= plugin->pad (i)["file"].toString().isNotEmpty();
        if (! any) plugin->loadDefaultKit (true);
        edit.getUndoManager().clearUndoHistory();
        midi.messages.reserve (2048);
        buildAutomation();
        automation.start();
    }
    // ---- DAW avtomatizatsiyasi: BEAT, SYNTH, DJ, AZ-LOOPS, AZ-4000 boshqaruvlari host parametrlari sifatida
    void buildAutomation()
    {
        using azauto::Def;
        std::vector<Def> d;
        auto two = [] (int i) { return juce::String (i + 1).paddedLeft ('0', 2); };
        auto stF = [this] (const char* k, double def) { return [this, k, def] { return plugin ? (float) (double) plugin->state.getProperty (k, def) : (float) def; }; };
        auto stS = [this] (const char* k) { return [this, k] (float v) { if (plugin) plugin->state.setProperty (k, (double) v, nullptr); }; };
        auto stB = [this] (const char* k) { return [this, k] (float v) { if (plugin) plugin->state.setProperty (k, v > 0.5f, nullptr); }; };
        // ---------- BEAT
        d.push_back ({ "beat_master", "BEAT Master", -60, 6, 0, 0, stF ("master", 0.0), stS ("master"), 0, "dB" });
        d.push_back ({ "beat_swing", "BEAT Swing", 0, 0.75f, 0, 0, stF ("swing", 0.0), stS ("swing") });
        d.push_back ({ "beat_groove", "BEAT Groove", 0, 1, 0, 0, stF ("groove", 0.0), stS ("groove") });
        d.push_back ({ "beat_simplify", "BEAT Simplify", 0, 1, 0, 0, stF ("simplify", 0.0), stS ("simplify") });
        d.push_back ({ "beat_width", "BEAT Imager Width", 0, 2, 1, 0, stF ("mWidth", 1.0), stS ("mWidth") });
        d.push_back ({ "beat_bassmono", "BEAT Bass Mono", 0, 1, 0, 1, [this] { return plugin && (bool) plugin->state.getProperty ("mBassMono", false) ? 1.0f : 0.0f; }, stB ("mBassMono") });
        d.push_back ({ "beat_fxret", "BEAT FX Return", -60, 6, -6, 0, stF ("fxReturn", -6.0), stS ("fxReturn"), 0, "dB" });
        static const char* busK[] = { "bus1", "bus2", "bus3", "bus4" };
        for (int b = 0; b < beat::numBuses; ++b) d.push_back ({ "beat_bus" + juce::String (b + 1), "BEAT Bus " + juce::String (b + 1), -60, 6, 0, 0, stF (busK[b], 0.0), stS (busK[b]), 0, "dB" });
        for (int i = 0; i < beat::numPads; ++i)
        {
            auto pf = [this, i] (const char* k, double def) { return [this, i, k, def] { return plugin ? (float) (double) plugin->pad (i).getProperty (k, def) : (float) def; }; };
            auto ps = [this, i] (const char* k) { return [this, i, k] (float v) { if (plugin) plugin->pad (i).setProperty (k, (double) v, nullptr); }; };
            auto pb = [this, i] (const char* k) { return [this, i, k] (float v) { if (plugin) plugin->pad (i).setProperty (k, v > 0.5f, nullptr); }; };
            auto pg = [this, i] (const char* k) { return [this, i, k] { return plugin && (bool) plugin->pad (i).getProperty (k, false) ? 1.0f : 0.0f; }; };
            const auto n = "Pad " + two (i) + " ";
            d.push_back ({ "pad" + two (i) + "_gain", n + "Gain", -40, 12, 0, 0, pf ("gain", 0.0), ps ("gain"), 0, "dB" });
            d.push_back ({ "pad" + two (i) + "_pan", n + "Pan", -1, 1, 0, 0, pf ("pan", 0.0), ps ("pan") });
            d.push_back ({ "pad" + two (i) + "_tune", n + "Tune", -24, 24, 0, 0, pf ("tune", 0.0), ps ("tune"), 0, "st" });
            d.push_back ({ "pad" + two (i) + "_cut", n + "Filter Cutoff", 20, 20000, 20000, 0, pf ("f_cut", 20000.0), ps ("f_cut"), 1000, "Hz" });
            d.push_back ({ "pad" + two (i) + "_mute", n + "Mute", 0, 1, 0, 1, pg ("mute"), pb ("mute") });
            d.push_back ({ "pad" + two (i) + "_solo", n + "Solo", 0, 1, 0, 1, pg ("solo"), pb ("solo") });
            d.push_back ({ "pad" + two (i) + "_apon", n + "Auto-Pan", 0, 1, 0, 1, pg ("ap_on"), pb ("ap_on") });
            d.push_back ({ "pad" + two (i) + "_apdepth", n + "Auto-Pan Depth", 0, 100, 70, 0, pf ("ap_depth", 70.0), ps ("ap_depth"), 0, "%" });
        }
        // ---------- SYNTH (16 trek)
        for (int l = 0; l < synth::maxLayers; ++l)
        {
            // mavjud bo'lmagan trek yaratilmaydi (faqat ochilgan treklar boshqariladi)
            auto layer = [this, l]
            {
                if (plugin == nullptr || l >= plugin->synthTrackCount()) return juce::ValueTree();
                for (auto c : plugin->synthTree()) if (c.hasType (AzBeatPlugin::SLAYER) && (int) c["idx"] == l) return c;
                return juce::ValueTree();
            };
            auto lf = [layer] (const char* k, double def) { return [layer, k, def] { auto c = layer(); return c.isValid() ? (float) (double) c.getProperty (k, def) : (float) def; }; };
            auto ls = [layer] (const char* k) { return [layer, k] (float v) { auto c = layer(); if (c.isValid()) c.setProperty (k, (double) v, nullptr); }; };
            auto lb = [layer] (const char* k) { return [layer, k] (float v) { auto c = layer(); if (c.isValid()) c.setProperty (k, v > 0.5f, nullptr); }; };
            auto lg = [layer] (const char* k) { return [layer, k] { auto c = layer(); return c.isValid() && (bool) c.getProperty (k, false) ? 1.0f : 0.0f; }; };
            const auto n = "SYNTH " + two (l) + " ";
            d.push_back ({ "syn" + two (l) + "_level", n + "Level", -60, 12, 0, 0, lf ("level", 0.0), ls ("level"), 0, "dB" });
            d.push_back ({ "syn" + two (l) + "_cut", n + "Cutoff", 20, 20000, 14000, 0, lf ("cutoff", 14000.0), ls ("cutoff"), 1000, "Hz" });
            d.push_back ({ "syn" + two (l) + "_mute", n + "Mute", 0, 1, 0, 1, lg ("mute"), lb ("mute") });
            d.push_back ({ "syn" + two (l) + "_solo", n + "Solo", 0, 1, 0, 1, lg ("solo"), lb ("solo") });
        }
        // ---------- DJ
        d.push_back ({ "dj_xfader", "DJ Crossfader", -1, 1, 0, 0, [this] { return dj.xfader.load(); }, [this] (float v) { dj.xfader = v; dj.everUsed = true; } });
        d.push_back ({ "dj_master", "DJ Master", 0, 1.2f, 0.85f, 0, [this] { return dj.masterLevel.load(); }, [this] (float v) { dj.masterLevel = v; } });
        d.push_back ({ "dj_fxon", "DJ Beat FX On", 0, 1, 0, 1, [this] { return dj.fxOn.load() ? 1.0f : 0.0f; }, [this] (float v) { dj.fxOn = v > 0.5f; } });
        d.push_back ({ "dj_fxdepth", "DJ Beat FX Depth", 0, 1, 0.5f, 0, [this] { return dj.fxDepth.load(); }, [this] (float v) { dj.fxDepth = v; } });
        static const char* chN[] = { "A", "BEAT", "B" };
        for (int c = 0; c < azdj::numCh; ++c)
        {
            auto& C = dj.ch[c]; const juce::String n = juce::String ("DJ ") + chN[c % 3] + " ", id = juce::String ("dj_") + juce::String (chN[c % 3]).toLowerCase() + "_";
            d.push_back ({ id + "trim", n + "Trim", -12, 12, 0, 0, [&C] { return C.trim.load(); }, [&C] (float v) { C.trim = v; }, 0, "dB" });
            d.push_back ({ id + "hi", n + "EQ Hi", -26, 6, 0, 0, [&C] { return C.hi.load(); }, [this, &C] (float v) { C.hi = v; dj.everUsed = true; }, 0, "dB" });
            d.push_back ({ id + "mid", n + "EQ Mid", -26, 6, 0, 0, [&C] { return C.mid.load(); }, [this, &C] (float v) { C.mid = v; dj.everUsed = true; }, 0, "dB" });
            d.push_back ({ id + "lo", n + "EQ Low", -26, 6, 0, 0, [&C] { return C.lo.load(); }, [this, &C] (float v) { C.lo = v; dj.everUsed = true; }, 0, "dB" });
            d.push_back ({ id + "color", n + "Color FX", -1, 1, 0, 0, [&C] { return C.color.load(); }, [this, &C] (float v) { C.color = v; dj.everUsed = true; } });
            d.push_back ({ id + "fader", n + "Fader", 0, 1, 1, 0, [&C] { return C.fader.load(); }, [this, &C] (float v) { C.fader = v; dj.everUsed = true; } });
        }
        for (int k = 0; k < azdj::numDecks; ++k)
        {
            auto& D = dj.deck[k]; const juce::String n = k == 0 ? "DJ Deck A " : "DJ Deck B ";
            d.push_back ({ k == 0 ? "dj_deck_a_tempo" : "dj_deck_b_tempo", n + "Tempo", -1, 1, 0, 0, [&D] { return D.tempo.load(); }, [&D] (float v) { D.tempo = v; } });
        }
        // ---------- AZ-LOOPS
        d.push_back ({ "loops_master", "AZ-LOOPS Master", -30, 6, 0, 0, [this] { return loops.masterDb.load(); }, [this] (float v) { loops.masterDb = v; }, 0, "dB" });
        for (int i = 0; i < azloops::Engine::numLanes; ++i)
        {
            auto& L = loops.lanes[i]; const auto n = "AZ-LOOPS " + juce::String (i + 1) + " ", id = "loop" + juce::String (i + 1) + "_";
            d.push_back ({ id + "gain", n + "Gain", -30, 6, 0, 0, [&L] { return L.gainDb.load(); }, [&L] (float v) { L.gainDb = v; }, 0, "dB" });
            d.push_back ({ id + "mute", n + "Mute", 0, 1, 0, 1, [&L] { return L.mute.load() ? 1.0f : 0.0f; }, [&L] (float v) { L.mute = v > 0.5f; } });
            d.push_back ({ id + "solo", n + "Solo", 0, 1, 0, 1, [&L] { return L.solo.load() ? 1.0f : 0.0f; }, [&L] (float v) { L.solo = v > 0.5f; } });
            d.push_back ({ id + "mask", n + "Belgi (mask)", 0, 1, 1, 1, [&L] { return L.maskOn.load() ? 1.0f : 0.0f; }, [&L] (float v) { L.maskOn = v > 0.5f; } });
        }
        // ---------- AZ-4000
        auto mf = [this] (std::function<float (const az4000::Params&)> g) { return [this, g] { return g (mst.params()); }; };
        auto ms = [this] (std::function<void (az4000::Params&, float)> f) { return [this, f] (float v) { auto p = mst.params(); f (p, v); mst.setParams (p); }; };
        d.push_back ({ "az4000_on", "AZ-4000 On", 0, 1, 0, 1, mf ([] (const az4000::Params& p) { return p.on ? 1.0f : 0.0f; }),
                       [this] (float v) { auto p = mst.params(); p.on = v > 0.5f; mst.setParams (p); juce::MessageManager::callAsync ([this] { updateLatency(); }); } });
        d.push_back ({ "az4000_thr", "AZ-4000 Threshold", -24, 0, -6, 0, mf ([] (const az4000::Params& p) { return p.threshold; }), ms ([] (az4000::Params& p, float v) { p.threshold = v; }), 0, "dB" });
        d.push_back ({ "az4000_ceil", "AZ-4000 Ceiling", -3, 0, -0.3f, 0, mf ([] (const az4000::Params& p) { return p.ceiling; }), ms ([] (az4000::Params& p, float v) { p.ceiling = v; }), 0, "dB" });
        d.push_back ({ "az4000_knee", "AZ-4000 Knee", 0, 10, 0, 0, mf ([] (const az4000::Params& p) { return p.knee; }), ms ([] (az4000::Params& p, float v) { p.knee = v; }), 0, "dB" });
        d.push_back ({ "az4000_rel", "AZ-4000 Release", 1, 1000, 60, 0, mf ([] (const az4000::Params& p) { return p.release; }), ms ([] (az4000::Params& p, float v) { p.release = v; }), 80, "ms" });
        for (int b = 0; b < 4; ++b)
        {
            const auto n = "AZ-4000 Band " + juce::String (b + 1) + " ", id = "az4000_b" + juce::String (b + 1) + "_";
            d.push_back ({ id + "gain", n + "Gain", -12, 12, 0, 0, mf ([b] (const az4000::Params& p) { return p.band[b].gain; }), ms ([b] (az4000::Params& p, float v) { p.band[b].gain = v; }), 0, "dB" });
            d.push_back ({ id + "thr", n + "Threshold", -60, 0, -18, 0, mf ([b] (const az4000::Params& p) { return p.band[b].thr; }), ms ([b] (az4000::Params& p, float v) { p.band[b].thr = v; }), 0, "dB" });
        }
        static const char* secN[] = { "BEAT", "SYNTH", "DJ", "AZ-LOOPS" }, *secId[] = { "beat", "synth", "dj", "loops" };
        for (int k = 0; k < 4; ++k)
        {
            d.push_back ({ juce::String ("sec_") + secId[k] + "_mute", juce::String (secN[k]) + " Section Mute", 0, 1, 0, 1, [this, k] { return secMute[k].load() ? 1.0f : 0.0f; }, [this, k] (float v) { secMute[k] = v > 0.5f; } });
            d.push_back ({ juce::String ("sec_") + secId[k] + "_solo", juce::String (secN[k]) + " Section Solo", 0, 1, 0, 1, [this, k] { return secSolo[k].load() ? 1.0f : 0.0f; }, [this, k] (float v) { secSolo[k] = v > 0.5f; } });
        }
        automation.build (*this, std::move (d));
    }
    ~AzBeatProcessor() override
    {
        bounceCancel = true;
        for (int i = 0; i < 500 && bounceRunning.load(); ++i) juce::Thread::sleep (10);   // bounce tugashini kutamiz
        plugin.reset();
    }

    const juce::String getName() const override { return "AZ BEAT"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "AZ Default"; }
    void changeProgramName (int, const juce::String&) override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto o = l.getMainOutputChannelSet();
        return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
    }

    void prepareToPlay (double sr, int block) override
    {
        sampleRate = sr > 0 ? sr : 48000.0;
        plugin->initialise ({ sampleRate, juce::jmax (block, maxChunk) });
        tmp.setSize (2, maxChunk, false, false, true);
        dj.prepare (sampleRate, maxChunk);
        loops.prepare (sampleRate);
        mst.prepare (sampleRate, maxChunk);
        updateLatency();
        internalPpq = 0; wasHostPlaying = false;
    }
    void releaseResources() override { plugin->deinitialise(); }
    void reset() override { plugin->reset(); }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiIn) override
    {
        juce::ScopedNoDenormals nd;
        const int total = buffer.getNumSamples();
        // ---- host transport va tempo
        bool hostPlaying = false; double bpm = edit.tempoSequence.tempo.bpm.load(), ppq = 0; bool hasPpq = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                hostPlaying = pos->getIsPlaying();
                if (auto b = pos->getBpm(); b && *b > 1.0) bpm = *b;
                if (auto q = pos->getPpqPosition()) { ppq = *q; hasPpq = true; }
                else if (auto t = pos->getTimeInSeconds()) { ppq = *t * bpm / 60.0; hasPpq = true; }
            }
        edit.tempoSequence.tempo.bpm = bpm;
        hostIsPlaying = hostPlaying;
        if (hostPlaying) { edit.transport.internalPlay = false; }
        const bool internal = ! hostPlaying && edit.transport.internalPlay.load();
        if (internal && ! wasInternal) internalPpq = juce::jmax (0.0, resumePpq.load());   // transport: to'xtagan joydan davom
        if (seekReq.exchange (false)) { internalPpq = seekTo.load(); resumePpq = internalPpq; }
        wasInternal = internal; wasHostPlaying = hostPlaying;
        const bool playing = hostPlaying || internal;
        double blockPpq = hostPlaying ? (hasPpq ? ppq : internalPpq) : internalPpq;

        // ---- bo'laklab render (katta host bloklari uchun ham xavfsiz)
        for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, total);
        const bool cyc = internal && cycleOn.load() && cycleR.load() > cycleL.load() + 0.5;
        const double cL = cycleL.load(), cR = cycleR.load();
        if (cyc && (blockPpq >= cR || blockPpq < cL - 1e-9)) blockPpq = cL;
        for (int pos0 = 0; pos0 < total;)
        {
            int n = juce::jmin (maxChunk, total - pos0);
            if (cyc)
            {   // cycle: R lokatorga yetganda blok bo'linadi va L ga qaytadi
                const double toR = (cR - blockPpq) * 60.0 / bpm * sampleRate;
                if (toR >= 1.0 && toR < n) n = juce::jmax (1, (int) std::ceil (toR));
            }
            midi.clear();
            for (const auto meta : midiIn)
            {
                if (meta.samplePosition < pos0 || meta.samplePosition >= pos0 + n) continue;
                auto m = meta.getMessage();
                if (m.isAllNotesOff() || m.isAllSoundOff()) { midi.isAllNotesOff = true; continue; }
                if (midi.messages.size() < midi.messages.capacity())
                {
                    m.setTimeStamp ((meta.samplePosition - pos0) / sampleRate);
                    midi.messages.push_back (m);
                }
            }
            // AZ DJ: sampler padlari va sequencer AZ BEAT kit padlarini chaladi (C1 = pad 1)
            dj.collectMidi (n, [this] (int pad, int vel, int off)
            {
                if (pad < 0 || pad >= beat::numPads || midi.messages.size() >= midi.messages.capacity()) return;
                auto m = juce::MidiMessage::noteOn (1, beat::firstNote + pad, (juce::uint8) juce::jlimit (1, 127, vel));
                m.setTimeStamp (off / sampleRate);
                midi.messages.push_back (m);
            });
            plugin->gateBeat = secActive (0); plugin->gateSynth = secActive (1);
            const double t0 = blockPpq * 60.0 / bpm, t1 = t0 + n / sampleRate;
            te::PluginRenderContext rc;
            rc.destBuffer = &tmp; rc.bufferStartSample = 0; rc.bufferNumSamples = n;
            rc.bufferForMidiMessages = &midi; rc.midiBufferOffset = 0;
            rc.editTime = { { t0 }, { t1 } }; rc.isPlaying = playing;
            plugin->applyToBuffer (rc);
            if (! dj.neutral() && secActive (2)) dj.process (tmp, n, bpm, blockPpq, playing);   // AZ DJ mikseri (BEAT — uning bir kanali)
            if (secActive (3)) loops.process (tmp, n, bpm, blockPpq, playing);              // AZ-LOOPS treklari (tempo va taktga sinxron)
            mst.process (tmp, n);                                                           // MASTER: AZ-4000
            if (buffer.getNumChannels() >= 2) { buffer.copyFrom (0, pos0, tmp, 0, 0, n); buffer.copyFrom (1, pos0, tmp, 1, 0, n); }
            else if (buffer.getNumChannels() == 1) { buffer.copyFromWithRamp (0, pos0, tmp.getReadPointer (0), n, 0.5f, 0.5f); buffer.addFrom (0, pos0, tmp, 1, 0, n, 0.5f); }
            // metronom (klik): har zarbda, takt boshida baland
            if (playing && clickOn.load())
            {
                const double b0 = blockPpq, b1 = b0 + n / sampleRate * bpm / 60.0;
                for (double k = std::ceil (b0 - 1e-9); k < b1; k += 1.0)
                {
                    const int off = juce::jlimit (0, n - 1, (int) ((k - b0) * 60.0 / bpm * sampleRate));
                    const bool accent = std::fmod (k + 1e-6, juce::jmax (1.0, clickBpb.load())) < 1e-3;
                    clickPos = -off; clickInc = juce::MathConstants<double>::twoPi * (accent ? 2000.0 : 1350.0) / sampleRate; clickAmp = accent ? 0.5f : 0.32f;
                }
            }
            if (clickPos < (int) (sampleRate * 0.04))
            {
                auto* L = buffer.getWritePointer (0, pos0); auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, pos0) : nullptr;
                const double len = sampleRate * 0.04;
                for (int i = 0; i < n; ++i, ++clickPos)
                {
                    if (clickPos < 0) continue;
                    if (clickPos >= len) break;
                    const float v = clickAmp * (float) std::exp (-clickPos / (len * 0.18)) * (float) std::sin (clickInc * clickPos);
                    L[i] += v; if (R) R[i] += v;
                }
            }
            {
                float pk = 0; for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c) pk = juce::jmax (pk, buffer.getMagnitude (c, pos0, n));
                outPeak = juce::jmax (pk, outPeak.load() * 0.85f);
            }
            blockPpq += n / sampleRate * bpm / 60.0;
            if (cyc && blockPpq >= cR - 1e-9) blockPpq = cL + (blockPpq - cR);
            pos0 += n;
        }
        if (internal) internalPpq = blockPpq;
        uiPpq = blockPpq;
        // BEAT SYNC: AZ BEAT tempi va zarbi master dekaga ergashadi (DAW chalayotganda — DAW ustun)
        if (! hostPlaying)
        {
            if (const double tb = dj.beatTempoRequest.load(); tb > 30) edit.tempoSequence.tempo.bpm = tb;
            if (const double ph = dj.beatPhaseRequest.load(); ph >= 0 && internal)
            {
                double diff = ph - (internalPpq - std::floor (internalPpq));
                diff -= std::round (diff);
                if (std::abs (diff) > 0.01) internalPpq += diff * 0.5;
            }
        }
        midiIn.clear();
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto st = plugin->state.createCopy();
        plugin->writeHostStates (st);   // trekdagi VST instrumentlar holati
        st.setProperty ("uiScale", uiScale, nullptr);
        st.setProperty ("tbX", tbX, nullptr); st.setProperty ("tbY", tbY, nullptr); st.setProperty ("tbOpen", tbOpen, nullptr);
        st.setProperty ("cycOn", cycleOn.load(), nullptr); st.setProperty ("cycL", cycleL.load(), nullptr); st.setProperty ("cycR", cycleR.load(), nullptr); st.setProperty ("clickOn", clickOn.load(), nullptr);
        st.setProperty ("uiW", uiW, nullptr); st.setProperty ("uiH", uiH, nullptr); st.setProperty ("uiFit", uiFit, nullptr);
        if (loops.anyLane() || loops.preview.has) st.appendChild (loops.save(), nullptr);
        st.appendChild (az4000::toTree (mst.params()), nullptr);
        if (dj.everUsed.load() || djCrate.isValid())
        {
            st.appendChild (dj.saveState(), nullptr);
            if (djCrate.isValid()) st.appendChild (djCrate.createCopy(), nullptr);
        }
        if (auto x = st.createXml()) copyXmlToBinary (*x, dest);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto x = getXmlFromBinary (data, size))
        {
            auto v = juce::ValueTree::fromXml (*x);
            if (! v.isValid()) return;
            uiScale = juce::jlimit (0.5, 1.5, (double) v.getProperty ("uiScale", uiScale));
            v.removeProperty ("uiScale", nullptr);
            uiW = juce::jlimit (640, 4000, (int) v.getProperty ("uiW", uiW)); uiH = juce::jlimit (400, 3000, (int) v.getProperty ("uiH", uiH));
            uiFit = (bool) v.getProperty ("uiFit", uiFit);
            tbX = (float) (double) v.getProperty ("tbX", tbX); tbY = (float) (double) v.getProperty ("tbY", tbY); tbOpen = (bool) v.getProperty ("tbOpen", tbOpen);
            cycleOn = (bool) v.getProperty ("cycOn", false); cycleL = (double) v.getProperty ("cycL", 0.0); cycleR = (double) v.getProperty ("cycR", 16.0); clickOn = (bool) v.getProperty ("clickOn", false);
            for (auto k : { "tbX", "tbY", "tbOpen", "cycOn", "cycL", "cycR", "clickOn" }) v.removeProperty (k, nullptr);
            for (auto k : { "uiW", "uiH", "uiFit" }) v.removeProperty (k, nullptr);
            auto djState = v.getChildWithName ("AZDJ"); auto crate = v.getChildWithName ("CRATE");
            if (djState.isValid()) v.removeChild (djState, nullptr);
            if (crate.isValid()) v.removeChild (crate, nullptr);
            auto loopsState = v.getChildWithName ("AZLOOPS"), mstState = v.getChildWithName ("AZ4000");
            if (loopsState.isValid()) v.removeChild (loopsState, nullptr);
            if (mstState.isValid()) v.removeChild (mstState, nullptr);
            mst.setParams (az4000::fromTree (mstState));
            juce::MessageManager::callAsync ([safe = juce::WeakReference<AzBeatProcessor> (this), v, djState, crate, loopsState]
            {
                if (auto* p = safe.get())
                {
                    p->updateLatency();
                    if (loopsState.isValid()) p->loops.restore (loopsState);
                    p->plugin->restorePluginStateFromValueTree (v); p->edit.getUndoManager().clearUndoHistory();
                    if (djState.isValid()) p->dj.restoreState (djState);
                    if (crate.isValid()) p->djCrate = crate;
                    p->automation.resync();       // host parametrlari yuklangan loyihaga tenglanadi
                    p->stateVersion++;
                }
            });
        }
    }

    juce::SharedResourcePointer<AzService> service;   // obuna, statistika (birinchi bo'lib yaratiladi)
    te::Edit edit;
    std::unique_ptr<AzBeatPlugin> plugin;
    azdj::Engine dj;                 // AZ DJ dvigateli
    azloops::Engine loops;           // AZ-LOOPS
    az4000::Processor mst;           // MASTER: AZ-4000
    azauto::Binder automation;       // DAW avtomatizatsiyasi
    // ---- bo'limlar: umumiy MUTE / SOLO (0 BEAT, 1 SYNTH, 2 DJ, 3 AZ-LOOPS)
    std::atomic<bool> secMute[4] {}, secSolo[4] {};
    bool secActive (int i) const
    {
        bool any = false; for (auto& x : secSolo) any |= x.load();
        return ! secMute[i].load() && (! any || secSolo[i].load());
    }
    // ---- BOUNCE: butun miks (BEAT + SYNTH + DJ + AZ-LOOPS + AZ-4000) WAV faylga, oflayn (real vaqtdan tezroq)
    std::atomic<float> bounceProgress { -1.0f };
    std::atomic<bool> bounceCancel { false }, bounceRunning { false };
    juce::File lastBounce;
    std::function<void (juce::File)> onBounceDone;
    static juce::File bounceDir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AZ BEAT Bounce");
        d.createDirectory(); return d;
    }
    bool startBounce (int bars, bool song, int track = -1)
    {
        if (bounceRunning.load() || plugin == nullptr || sampleRate <= 0) return false;
        if (track >= plugin->synthTrackCount()) return false;
        auto st = plugin->synthTree();
        const bool prevSong = (bool) st.getProperty ("songMode", false);
        if (song) { st.setProperty ("songMode", true, nullptr); plugin->rebuildForTest(); bars = synth::songBars(); }
        const double bpm = edit.tempoSequence.tempo.bpm.load();
        const int bpb = juce::jmax (2, (int) st.getProperty ("bpb", 4));
        const double beats = bars * (double) bpb, sr = sampleRate;
        const juce::int64 total = (juce::int64) (beats * 60.0 / bpm * sr + 2.5 * sr);   // + 2.5 s dum (reverb, delay)
        const auto base = track >= 0 ? "AZ BEAT " + juce::File::createLegalFileName (plugin->synthTrackName (track)) + " " : juce::String ("AZ BEAT Mix ");
        auto f = bounceDir().getNonexistentChildFile (base + juce::String (juce::roundToInt (bpm)) + " BPM " + juce::String (bars) + " takt "
                                                      + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M"), ".wav", false);
        suspendProcessing (true);
        bounceRunning = true; bounceCancel = false; bounceProgress = 0.0f;
        azgate::track (track >= 0 ? "bounce_track" : song ? "bounce_song" : "bounce");
        plugin->soloRender = track;
        juce::Thread::launch ([this, total, beats, bpm, sr, f, song, prevSong, track]
        {
            bool ok = false;
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
            {
                juce::WavAudioFormat wav;
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
                {
                    os.release();
                    double ppq = 0; juce::int64 done = 0;
                    while (done < total && ! bounceCancel.load())
                    {
                        const int n = (int) std::min<juce::int64> ((juce::int64) maxChunk, total - done);
                        const bool play = ppq < beats;
                        midi.clear();
                        dj.collectMidi (n, [this] (int pad, int vel, int off)
                        {
                            if (pad < 0 || pad >= beat::numPads || midi.messages.size() >= midi.messages.capacity()) return;
                            auto m = juce::MidiMessage::noteOn (1, beat::firstNote + pad, (juce::uint8) juce::jlimit (1, 127, vel));
                            m.setTimeStamp (off / sampleRate); midi.messages.push_back (m);
                        });
                        if (track >= 0) { plugin->gateBeat = false; plugin->gateSynth = true; midi.clear(); }   // faqat shu SYNTH treki
                        else { plugin->gateBeat = secActive (0); plugin->gateSynth = secActive (1); }
                        te::PluginRenderContext rc;
                        rc.destBuffer = &tmp; rc.bufferStartSample = 0; rc.bufferNumSamples = n;
                        rc.bufferForMidiMessages = &midi; rc.midiBufferOffset = 0;
                        const double t0 = ppq * 60.0 / bpm; rc.editTime = { { t0 }, { t0 + n / sr } }; rc.isPlaying = play;
                        plugin->applyToBuffer (rc);
                        if (track < 0)
                        {
                            if (! dj.neutral() && secActive (2)) dj.process (tmp, n, bpm, ppq, play);
                            if (secActive (3)) loops.process (tmp, n, bpm, ppq, play);
                            mst.process (tmp, n);
                        }
                        w->writeFromAudioSampleBuffer (tmp, 0, n);
                        ppq += n / sr * bpm / 60.0; done += n;
                        bounceProgress = (float) done / (float) total;
                    }
                    ok = ! bounceCancel.load();
                }
            }
            juce::MessageManager::callAsync ([safe = juce::WeakReference<AzBeatProcessor> (this), f, ok, song, prevSong]
            {
                if (auto* p = safe.get())
                {
                    if (p->plugin) p->plugin->soloRender = -1;
                    if (song && p->plugin) { p->plugin->synthTree().setProperty ("songMode", prevSong, nullptr); p->plugin->rebuildForTest(); }
                    p->suspendProcessing (false);
                    p->bounceProgress = -1.0f;
                    if (ok) p->lastBounce = f; else f.deleteFile();
                    if (ok && p->onBounceDone) p->onBounceDone (f);
                }
            });
            bounceRunning = false;
        });
        return true;
    }
    void updateLatency() { setLatencySamples (mst.params().on ? mst.latency() : 0); }
    juce::String loopsUsage() const
    {
        if (azgate::pro.load()) return juce::String::fromUTF8 ("PRO: butun kutubxona cheksiz");
        const int lim = loops.catalog->freeLimit();
        if (service->loopsCounterLocked()) return juce::String::fromUTF8 ("DEMO: faqat \"BEPUL\" looplar \xc2\xb7 PRO bilan butun kutubxona");
        return juce::String::fromUTF8 ("DEMO: ") + juce::String (juce::jmin (lim, service->loopsUsed().size())) + " / " + juce::String (lim)
             + juce::String::fromUTF8 (" loop ishlatildi \xc2\xb7 \"BEPUL\" looplar cheksiz");
    }
    juce::String adaptText;          // oxirgi moslash: "BEAT ← A · 124.0 BPM · Am"
    // DJ dekasidagi trek (vokal) BPM va tonalligiga AZ BEAT tempi va AZ SYNTH tonalligini moslash
    void adaptToDeck (int d)
    {
        auto t = dj.lastTrack (d);
        if (t == nullptr || plugin == nullptr) return;
        const double bpm = juce::jlimit (40.0, 240.0, t->bpm * dj.adaptMul.load());
        dj.beatSync = true; dj.everUsed = true;
        edit.tempoSequence.tempo.bpm = bpm;
        juce::String ks ("--");
        if (t->key >= 0)
        {
            auto st = plugin->synthTree();
            const int k = ((t->key + dj.adaptKey.load()) % 12 + 12) % 12;
            st.setProperty ("key", k, plugin->um()); st.setProperty ("mode", t->minor ? 0 : 1, plugin->um());
            st.setProperty ("autoKey", false, nullptr);
            plugin->synthGenerate (false, true);
            ks = azdj::keyLabel (k, t->minor);
        }
        adaptText = juce::String::fromUTF8 ("BEAT + SYNTH \xe2\x86\x90 ") + (d == 0 ? "A" : "B") + juce::String::fromUTF8 (" \xc2\xb7 ")
                  + juce::String (bpm, 1) + juce::String::fromUTF8 (" BPM \xc2\xb7 ") + ks;
        azgate::track ("dj_adapt");
    }
    juce::ValueTree djCrate;         // DJ treklar ro'yxati
    double uiScale = 0.8;
    int uiW = 1035, uiH = 710;   // oyna o'lchami (Kontakt Player hajmi) — loyiha bilan saqlanadi
    bool uiFit = true;           // AZ BEAT oyna eniga moslanadi, pastga aylantiriladi
    std::atomic<bool> hostIsPlaying { false };
    std::atomic<int> stateVersion { 0 };

private:
    static constexpr int maxChunk = 2048;
public:
    // ---- transport (telefon paneli): cycle, metronom, pozitsiya
    std::atomic<bool> cycleOn { false }, clickOn { false }, seekReq { false };
    std::atomic<double> cycleL { 0.0 }, cycleR { 16.0 }, resumePpq { 0.0 }, seekTo { 0.0 }, uiPpq { 0.0 }, clickBpb { 4.0 };
    std::atomic<float> outPeak { 0.0f };
    float tbX = -1, tbY = -1; bool tbOpen = true;   // panel joyi (telefon)
private:
    int clickPos = 1 << 30; double clickInc = 0; float clickAmp = 0;
    double sampleRate = 48000, internalPpq = 0;
    bool wasHostPlaying = false, wasInternal = false;
    te::MidiMessageArray midi;
    juce::AudioBuffer<float> tmp { 2, maxChunk };
    JUCE_DECLARE_WEAK_REFERENCEABLE (AzBeatProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AzBeatProcessor)
};

// =============================================================================  MIDI sudrash belgisi (patternni DAW trekiga)
struct MidiDragChip : public juce::Component, public juce::SettableTooltipClient
{
    std::function<juce::File()> makeFile;
    bool dragging = false;
    MidiDragChip() { setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                     setTooltip (juce::String::fromUTF8 ("Patternni MIDI sifatida DAW trekiga sudrab tashlang")); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (juce::Colour (0xffffc04a).withAlpha (isMouseOver() ? 0.32f : 0.18f)); g.fillRoundedRectangle (r, 5);
        g.setColour (juce::Colour (0xffffc04a).withAlpha (0.7f)); g.drawRoundedRectangle (r, 5, 1);
        label (g, juce::String::fromUTF8 ("MIDI \xe2\x87\xa9"), r, 11, juce::Colour (0xffffd88a), juce::Justification::centred, 700);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 4 || ! makeFile) return;
        dragging = true;
        if (! azgate::allow ("midi_drag")) return;
        const auto f = makeFile();
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
};

// BOUNCE tugmasi: bosish — render menyusi; tayyor bo'lgach — tugmani DAW trekiga sudrab tashlang
struct BounceChip : public juce::Component, public juce::SettableTooltipClient
{
    std::function<void()> onMenu;
    std::function<juce::File()> file;
    std::function<float()> progress;
    bool dragging = false, dragged = false;
    BounceChip() { setTooltip (juce::String::fromUTF8 ("BOUNCE: tayyor miksni (BEAT + SYNTH + DJ + AZ-LOOPS + AZ-4000) WAV qilib render qilish. Tayyor bo'lgach shu tugmani DAW trekiga sudrang")); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        const float pr = progress ? progress() : -1.0f;
        const bool ready = pr < 0 && file && file().existsAsFile();
        const auto col = ready ? juce::Colour (0xff3ddc97) : juce::Colour (0xffff7a59);
        g.setColour (col.withAlpha (isMouseOver() ? 0.32f : 0.18f)); g.fillRoundedRectangle (r, 5);
        if (pr >= 0) { g.setColour (col.withAlpha (0.45f)); g.fillRoundedRectangle (r.withWidth (r.getWidth() * pr), 5); }
        g.setColour (col.withAlpha (0.75f)); g.drawRoundedRectangle (r, 5, 1);
        const juce::String t = pr >= 0 ? juce::String ("BOUNCE ") + juce::String (juce::roundToInt (pr * 100)) + "%"
                             : ready ? juce::String::fromUTF8 (file().getFileName().startsWith ("AZ BEAT Mix") ? "MIX \xe2\x87\xa9 \xe2\x96\xbe" : "TREK \xe2\x87\xa9 \xe2\x96\xbe") : juce::String::fromUTF8 ("BOUNCE \xe2\x96\xbe");
        label (g, t, r, 10.5f, col.brighter (0.4f), juce::Justification::centred, 800);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 5 || ! file) return;
        const auto f = file();
        if (! f.existsAsFile()) return;
        dragging = dragged = true;
        azgate::track ("bounce_drag");
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; if (! dragged && onMenu) onMenu(); }
};

// =============================================================================  muharrir: tepa panel + AZ BEAT oynasi (masshtablanadi)
class AzBeatEditorWindow : public juce::AudioProcessorEditor, private juce::Timer, private AzService::Listener
{
public:
    static constexpr int barH = 36;
    explicit AzBeatEditorWindow (AzBeatProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
    {
        setLookAndFeel (&lnf);
        if (openEditors()++ == 0) juce::LookAndFeel::setDefaultLookAndFeel (&sharedLnf());   // popup menyular ham AZ uslubida
        addAndMakeVisible (view);
        view.setViewedComponent (&stageComp, false);
        view.setScrollBarsShown (true, true);
       #if AZ_MOBILE
        view.setScrollBarThickness (22);
       #else
        view.setScrollBarThickness (11);
       #endif
        view.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);   // barmoq bilan pad / knob bosilganda oyna surilib ketmasin
        stageComp.onChildBounds = [this] (juce::Component* c) { contentResized (c); };
        mixHolder.onChildBounds = [this] (juce::Component*) { layoutStage(); };
        stageComp.addChildComponent (mixHolder);
        buildContent();
        addAndMakeVisible (midiChip);
        midiChip.makeFile = [this] { return content ? content->writePatternMidi() : juce::File(); };
        for (auto* b : { &zOut, &zIn, &zPct }) { addAndMakeVisible (b); b->getProperties().set ("radius", 5.0f); b->setWantsKeyboardFocus (false); }
        zOut.setButtonText ("-"); zIn.setButtonText ("+");
        zOut.onClick = [this] { azgate::track ("zoom"); setScale (scale - 0.1); };
        zIn.onClick  = [this] { azgate::track ("zoom"); setScale (scale + 0.1); };
        zPct.onClick = [this]
        {
            juce::PopupMenu m;
            m.addItem (1, juce::String::fromUTF8 ("Oyna eniga moslash"), true, autoFit);
           #if ! AZ_MOBILE
            m.addItem (2, juce::String::fromUTF8 ("Oyna hajmi: Kontakt (1035 \xc3\x97 710)"));
           #endif
            m.addSeparator();
            for (int pc : { 40, 50, 60, 70, 80, 90, 100, 110, 125 }) m.addItem (pc, juce::String (pc) + "%", true, ! autoFit && std::abs (scale * 100 - pc) < 1);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&zPct), [this] (int r)
            {
                if (r == 1) { autoFit = true; resized(); }
                else if (r == 2) { autoFit = true; setSize (1035, 710); }
                else if (r > 2) setScale (r / 100.0);
            });
        };
        for (auto* b : { &tabBeat, &tabSynth, &tabDJ, &tabLoops })
        {
            addAndMakeVisible (b); b->getProperties().set ("radius", 5.0f); b->setWantsKeyboardFocus (false);
            b->setRadioGroupId (77); b->setClickingTogglesState (true);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xfff2a33a)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
        }
        tabBeat.setButtonText ("BEAT"); tabSynth.setButtonText ("SYNTH"); tabDJ.setButtonText ("DJ"); tabLoops.setButtonText ("AZ-LOOPS");
        tabLoops.setTooltip (juce::String::fromUTF8 ("AZ-LOOPS: onlayn loop va percussion kutubxonasi \xe2\x80\x94 BEAT tempi, metri va uslubiga moslashadi"));
        tabBeat.setToggleState (true, juce::dontSendNotification);
        tabBeat.onClick = [this] { showTab (0); };
        tabSynth.onClick = [this] { showTab (1); };
        tabDJ.onClick = [this] { showTab (2); };
        tabLoops.onClick = [this] { showTab (3); };
        // bo'limlarni umumiy MUTE / SOLO qilish
        static const char* secN[] = { "BEAT", "SYNTH", "DJ", "AZ-LOOPS" };
        for (int k = 0; k < 4; ++k)
        {
            for (int w = 0; w < 2; ++w)
            {
                auto& b = w == 0 ? secMB[k] : secSB[k];
                addAndMakeVisible (b); b.setButtonText (w == 0 ? "M" : "S"); b.setClickingTogglesState (true); b.setWantsKeyboardFocus (false);
                b.getProperties().set ("radius", 2.0f);
                b.setColour (juce::TextButton::buttonOnColourId, w == 0 ? az::yellow : az::green); b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
                b.setTooltip (juce::String (secN[k]) + (w == 0 ? juce::String::fromUTF8 (" bo'limini o'chirish (MUTE)") : juce::String::fromUTF8 (" bo'limini yakka tinglash (SOLO)")));
                b.onClick = [this, k, w] { (w == 0 ? proc.secMute[k] : proc.secSolo[k]) = (w == 0 ? secMB[k] : secSB[k]).getToggleState(); azgate::track (w == 0 ? "section_mute" : "section_solo"); };
            }
        }
        // BOUNCE
        addAndMakeVisible (bounceChip);
        bounceChip.progress = [this] { return proc.bounceProgress.load(); };
        bounceChip.file = [this] { return proc.lastBounce; };
        bounceChip.onMenu = [this] { showBounceMenu(); };
        proc.onBounceDone = [safe = juce::Component::SafePointer<AzBeatEditorWindow> (this)] (juce::File f)
        {
            if (auto* w = safe.getComponent())
                w->toast (juce::String::fromUTF8 ("BOUNCE tayyor: ") + f.getFileName() + juce::String::fromUTF8 (" \xe2\x80\x94 yuqoridagi tugmani DAW trekiga sudrang"));
        };
        addAndMakeVisible (licB); licB.getProperties().set ("radius", 5.0f); licB.setWantsKeyboardFocus (false);
        licB.onClick = [this] { azgate::track ("account_open"); showAccount ({}); };
        updateLicButton();
        addChildComponent (toastL);
        toastL.setJustificationType (juce::Justification::centred);
        toastL.setFont (az::font (12.5f, 700));
        toastL.setColour (juce::Label::backgroundColourId, juce::Colour (0xff10241c));
        toastL.setColour (juce::Label::outlineColourId, green.withAlpha (0.7f));
        toastL.setColour (juce::Label::textColourId, green);
        proc.service->addListener (this);
        proc.service->editorOpened();
        setResizable (true, true);
       #if AZ_MOBILE
        midiChip.setVisible (false);      // telefonda DAW'ga sudrash yo'q
        setResizeLimits (200, 200, 10000, 10000);   // oyna butun ekranni egallaydi
        setSize (960, 440);                          // boshlang'ich o'lcham (telefonda darhol to'liq ekranga yoyiladi)
       #else
        setResizeLimits (640, 400, 4000, 3000);
        autoFit = proc.uiFit;
       #endif
        scale = juce::jlimit (0.25, 1.5, proc.uiScale);
       #if ! AZ_MOBILE
        setSize (proc.uiW, proc.uiH);   // Kontakt Player hajmida ochiladi; AZ BEAT ichida pastga aylantiriladi
       #endif
       #if AZ_MOBILE
        setupTransport();
       #endif
        applySize();
        ready = true;
        lastVersion = proc.stateVersion.load();
        startTimerHz (5);
    }
    ~AzBeatEditorWindow() override
    {
        stopTimer();
        proc.service->removeListener (this);
        proc.service->editorClosed();
        account.reset();
        masterPanel.reset();
        loopsView.reset();
        djView.reset();
        synthView.reset();
        content.reset();
        if (--openEditors() == 0) juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (bg0);
        auto bar = getLocalBounds().removeFromTop (barH).toFloat();
        g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) barH, false)); g.fillRect (bar);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawHorizontalLine (barH - 1, 0, (float) getWidth());
        logoMark (g, { 9, 6, 24, 24 });
        if (getWidth() >= 900)
        {
            label (g, "AZ BEAT", { 40, 4, 120, 16 }, 13.5f, juce::Colours::white, juce::Justification::centredLeft, 800);
            caps (g, "AZIMXODJAYEV MUSIC", { 40, 20, 140, 11 }, 7.5f, dim);
        }
        const bool hp = proc.hostIsPlaying.load(), ip = proc.edit.transport.internalPlay.load();
        const auto s = hp ? juce::String::fromUTF8 ("DAW \xe2\x96\xb6 ") + juce::String (proc.edit.tempoSequence.tempo.getBpm(), 1) + " BPM"
                          : ip ? juce::String::fromUTF8 ("Ichki \xe2\x96\xb6 ") + juce::String (proc.edit.tempoSequence.tempo.getBpm(), 1) + " BPM"
                               : juce::String (proc.edit.tempoSequence.tempo.getBpm(), 1) + " BPM";
        label (g, s, statusR.toFloat(), 10.5f, hp || ip ? green : silver, juce::Justification::centredRight, 600);
    }
    void resized() override
    {
        const bool wide = getWidth() >= 900;
        auto bar = getLocalBounds().removeFromTop (barH).reduced (6, 5);
        bar.removeFromLeft (wide ? 172 : 34);
        tabBeat.setBounds (bar.removeFromLeft (58)); bar.removeFromLeft (4);
        tabSynth.setBounds (bar.removeFromLeft (64)); bar.removeFromLeft (4);
        tabDJ.setBounds (bar.removeFromLeft (44)); bar.removeFromLeft (4);
        tabLoops.setBounds (bar.removeFromLeft (78)); bar.removeFromLeft (10);
        {   // M / S: har bir bo'lim tugmasining o'ng yonida (ustma-ust)
            juce::TextButton* tabs[] = { &tabBeat, &tabSynth, &tabDJ, &tabLoops };
            const int sh = 18;   // tablarni o'ngga surish
            for (int k = 0; k < 4; ++k)
            {
                auto tr = tabs[k]->getBounds().translated (k * sh, 0);
                tabs[k]->setBounds (tr);
                secMB[k].setBounds (tr.getRight() + 2, tr.getY(), 15, tr.getHeight() / 2 - 1);
                secSB[k].setBounds (tr.getRight() + 2, tr.getY() + tr.getHeight() / 2 + 1, 15, tr.getHeight() / 2 - 1);
            }
            bar.removeFromLeft (4 * sh);
        }
        zIn.setBounds (bar.removeFromRight (24)); bar.removeFromRight (2);
        zPct.setBounds (bar.removeFromRight (48)); bar.removeFromRight (2);
        zOut.setBounds (bar.removeFromRight (24)); bar.removeFromRight (10);
       #if AZ_MOBILE
        licB.setBounds (bar.removeFromRight (60)); bar.removeFromRight (6);
        statusR = bar.removeFromRight (wide ? 150 : 84); bar.removeFromRight (6);
        bounceChip.setBounds (bar.removeFromRight (86)); bar.removeFromRight (6);
        if (header != nullptr) header->setBounds (bar);
        layoutStage();
        zPct.setButtonText (autoFit ? juce::String::fromUTF8 ("Fit") : juce::String (juce::roundToInt (scale * 100)) + "%");
       #else
        midiChip.setBounds (bar.removeFromRight (70)); bar.removeFromRight (10);
        licB.setBounds (bar.removeFromRight (66)); bar.removeFromRight (8);
        statusR = bar.removeFromRight (wide ? 150 : 96); bar.removeFromRight (8);
        bounceChip.setBounds (bar.removeFromRight (92)); bar.removeFromRight (8);
        if (header != nullptr) header->setBounds (bar);
        layoutStage();
        zPct.setButtonText (autoFit ? juce::String::fromUTF8 ("Fit") : juce::String (juce::roundToInt (scale * 100)) + "%");
        if (ready) { proc.uiW = getWidth(); proc.uiH = getHeight(); proc.uiScale = scale; proc.uiFit = autoFit; }
       #endif
        if (account) account->setBounds (getLocalBounds());
        layoutMaster();
       #if AZ_MOBILE
        layoutTransport();
       #endif
    }

private:
    // oyna eniga sig'adigan masshtab: AZ BEAT bo'limlari pastga suriladi, oyna aylantiriladi (Kontakt kabi)
    void layoutStage()
    {
        auto area = getLocalBounds().withTrimmedTop (barH);
        view.setBounds (area);
        const int sb = view.getScrollBarThickness();
        const double fit = juce::jlimit (0.25, 1.5, (double) (area.getWidth() - sb) / juce::jmax (1, contentW));
        if (autoFit) scale = fit;
        const bool djOn = djView != nullptr && djView->isVisible();
        const bool loopsOn = loopsView != nullptr && loopsView->isVisible();
        const bool synthOn = synthView != nullptr && synthView->isVisible();
        // SYNTH: ostida AZ BEAT mikseri (yig'iladi / ochiladi, barcha boshqaruvlar ishlaydi)
        int mixH = 0;
        if (synthOn && content != nullptr && content->getParentComponent() == &mixHolder)
        {
            const auto mb = content->mixerBounds();
            mixH = mb.getHeight();
            mixHolder.setTransform (juce::AffineTransform::scale ((float) scale));
            mixHolder.setBounds (0, az::SynthEditor::H + mixGap, contentW, mixH);
            content->setTransform ({});
            if (content->getWidth() != contentW || content->getHeight() != contentH) content->setBounds (0, -mb.getY(), contentW, contentH);
            else content->setTopLeftPosition (0, -mb.getY());
        }
        mixHolder.setVisible (synthOn && mixH > 0);
        const int viewH = loopsOn ? azloops::LoopsView::designH : djOn ? azdj::DJView::designH : synthOn ? az::SynthEditor::H + (mixH > 0 ? mixGap + mixH + 10 : 0) : contentH;
        const int w = (int) std::round (contentW * scale), h = (int) std::round (viewH * scale);
        if (stageComp.getWidth() != w || stageComp.getHeight() != h) stageComp.setSize (w, h);
        for (juce::Component* c : { (juce::Component*) content.get(), (juce::Component*) synthView.get(), (juce::Component*) djView.get(), (juce::Component*) loopsView.get() })
            if (c != nullptr && c->getParentComponent() == &stageComp)
            {
                const int ch = c == loopsView.get() ? azloops::LoopsView::designH : c == djView.get() ? azdj::DJView::designH : c == synthView.get() ? az::SynthEditor::H : contentH;
                c->setTransform (juce::AffineTransform::scale ((float) scale));
                if (c->getWidth() != contentW || c->getHeight() != ch) c->setBounds (0, 0, contentW, ch);
            }
    }
    void contentResized (juce::Component* c)
    {
        if (content == nullptr || c != content.get() || content->getHeight() == contentH) return;
        contentH = content->getHeight();
        layoutStage();
    }
    struct Stage : public juce::Component
    {
        std::function<void (juce::Component*)> onChildBounds;
        void childBoundsChanged (juce::Component* c) override { if (onChildBounds) onChildBounds (c); }
    };
    juce::Component& stage() { return stageComp; }
    static int& openEditors() { static int n = 0; return n; }
    static az::LookAndFeel& sharedLnf() { static az::LookAndFeel l; return l; }
    void buildContent()
    {
        if (header != nullptr) removeChildComponent (header);
        const bool inMix = content != nullptr && content->getParentComponent() == &mixHolder;
        content.reset();
        auto ed = proc.plugin->createEditor();
        content.reset (dynamic_cast<BeatEditor*> (ed.release()));
        if (content == nullptr) return;
        (inMix ? (juce::Component&) mixHolder : stage()).addAndMakeVisible (*content);
        contentW = content->getWidth(); contentH = content->getHeight();
        header = content->frameHeader();
        content->onMasterInsert = [this] { showMaster(); };
        content->masterInsertOn = [this] { return proc.mst.params().on; };
        content->finalPeak = [this] { return proc.outPeak.load(); };
        if (header != nullptr) addAndMakeVisible (header);
        resized();
    }
    void showSynth (bool on) { showTab (on ? 1 : 0); }
    int currentTab() const { return tabLoops.getToggleState() ? 3 : tabDJ.getToggleState() ? 2 : tabSynth.getToggleState() ? 1 : 0; }
    void showTab (int t)   // 0 = BEAT, 1 = SYNTH, 2 = DJ, 3 = AZ-LOOPS
    {
        if (t == 3 && loopsView == nullptr && proc.plugin != nullptr)
        {
            loopsView = std::make_unique<azloops::LoopsView> (proc.loops, *proc.plugin);
            loopsView->usageText = [this] { return proc.loopsUsage(); };
            loopsView->onBeatChanged = [this] { if (content) content->refresh(); if (synthView) synthView->refreshAll(); };
            stage().addChildComponent (*loopsView);
            azgate::track ("loops_open");
        }
        if (t == 1 && synthView == nullptr && proc.plugin != nullptr)
        {
            synthView = std::make_unique<az::SynthEditor> (*proc.plugin);
            synthView->onBeatChanged = [this] { if (content) content->refresh(); };
            synthView->onOpenLoops = [this] { showTab (3); };
            synthView->onRenderTrack = [this] (int l, bool song)
            {
                if (proc.bounceRunning.load()) { toast (juce::String::fromUTF8 ("Render davom etmoqda\xe2\x80\xa6")); return; }
                const bool ok = proc.startBounce (song ? 0 : proc.plugin->synthBars(), song, l);
                toast (ok ? juce::String::fromUTF8 ("Render: ") + proc.plugin->synthTrackName (l) + juce::String::fromUTF8 (" \xe2\x80\x94 tayyor bo'lgach yuqoridagi \"TREK\" tugmasini DAW trekiga sudrang")
                          : juce::String::fromUTF8 ("Render boshlanmadi"));
            };
            stage().addChildComponent (*synthView);
            azgate::track ("synth_open");
        }
        if (t == 2 && djView == nullptr)
        {
            djView = std::make_unique<azdj::DJView> (proc.dj);
            djView->toggleBeatPlay = [this] { auto& tp = proc.edit.transport; tp.internalPlay = ! tp.internalPlay.load(); };
            djView->adaptDeck = [this] (int d) { proc.adaptToDeck (d); if (synthView) synthView->refreshAll(); };
            djView->adaptStatus = [this] { return proc.adaptText; };
            djView->beatIsPlaying = [this] { return proc.edit.transport.internalPlay.load() || proc.hostIsPlaying.load(); };
            djView->getCrate = [this] { return proc.djCrate; };
            djView->setCrate = [this] (juce::ValueTree v) { proc.djCrate = v; };
            djView->refreshAll();
            stage().addChildComponent (*djView);
            azgate::track ("dj_open");
        }
        (t == 0 ? tabBeat : t == 1 ? tabSynth : t == 2 ? tabDJ : tabLoops).setToggleState (true, juce::dontSendNotification);
        if (synthView) synthView->setVisible (t == 1);
        if (djView) djView->setVisible (t == 2);
        if (loopsView) { loopsView->setVisible (t == 3); if (t == 3) loopsView->refreshAll(); }
        if (content)
        {   // SYNTH'da AZ BEAT mikseri synth ostida qoladi
            juce::Component& want = t == 1 ? (juce::Component&) mixHolder : stage();
            if (content->getParentComponent() != &want) { want.addAndMakeVisible (*content); content->setTopLeftPosition (0, 0); }
            content->setVisible (t != 2 && t != 3);
        }
        if (header) header->setVisible (t == 0);
        midiChip.setVisible (t == 0 && ! AZ_MOBILE);
        if (t == 1 && synthView) synthView->refreshAll();
        resized();
        if (account) account->toFront (false);
        if (masterPanel) masterPanel->toFront (false);
    }
    // ---- MASTER: AZ-4000 oynasi (oyna ustida, o'lchami oynaga moslanadi)
    void showMaster()
    {
        if (! masterPanel)
        {
            masterPanel = std::make_unique<az4000::Panel> (proc.mst);
            masterPanel->onClose = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<AzBeatEditorWindow> (this)] { if (auto* w = safe.getComponent()) { w->masterPanel.reset(); if (w->content) w->content->repaint(); } }); };
            masterPanel->onPower = [this] (bool) { proc.updateLatency(); if (content) content->repaint(); };
            addAndMakeVisible (*masterPanel);
        }
        layoutMaster();
        masterPanel->toFront (true);
    }
    void layoutMaster()
    {
        if (! masterPanel) return;
        const float sc = juce::jmin (1.0f, (getWidth() - 16.0f) / az4000::Panel::W, (getHeight() - barH - 16.0f) / az4000::Panel::H);
        masterPanel->setBounds (0, 0, az4000::Panel::W, az4000::Panel::H);
        const float x = (getWidth() - az4000::Panel::W * sc) * 0.5f, y = barH + juce::jmax (4.0f, (getHeight() - barH - az4000::Panel::H * sc) * 0.5f);
        masterPanel->setTransform (juce::AffineTransform::scale (sc).translated (x, y));
    }
    // ---- obuna (AzService::Listener)
    void serviceChanged() override { updateLicButton(); if (account) account->refresh(); if (content) content->repaint(); }
    void showPaywall (const juce::String& f) override { showAccount (f); }
    bool ownsComponent (juce::Component* c) override { return c == this || isParentOf (c); }
    void toast (const juce::String& t) override
    {
        toastUntil = juce::Time::getMillisecondCounter() + 6000;
        toastL.setText (t, juce::dontSendNotification);
        toastL.setBounds (getLocalBounds().withTrimmedTop (barH + 6).removeFromTop (32).withSizeKeepingCentre (juce::jmin (540, getWidth() - 40), 32));
        toastL.setVisible (true); toastL.toFront (false);
        if (account) account->refresh();
    }
    void showAccount (const juce::String& feature)
    {
        if (! account)
        {
            account = std::make_unique<AzAccountOverlay> (*proc.service);
            account->onClose = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<AzBeatEditorWindow> (this)] { if (auto* w = safe.getComponent()) { w->account.reset(); w->repaint(); } }); };
            addAndMakeVisible (*account);
        }
        account->setFeature (feature);
        account->setBounds (getLocalBounds());
        account->resized();
        account->toFront (true);
        proc.service->refreshOnline (false);
    }
    void updateLicButton()
    {
        const bool p = proc.service->current().isPro();
        licB.setButtonText (p ? "PRO" : "DEMO");
        licB.setToggleState (true, juce::dontSendNotification);   // AZ LookAndFeel: "yoqilgan" holatda rang beriladi
        licB.setColour (juce::TextButton::buttonOnColourId, p ? green : yellow);
        licB.setColour (juce::TextButton::textColourOnId, p ? green : juce::Colour (0xffffd88a));
        licB.setTooltip (p ? juce::String::fromUTF8 ("PRO obuna \xe2\x80\x94 akkaunt") : juce::String::fromUTF8 ("DEMO rejim \xe2\x80\x94 PRO obuna olish"));
    }

    void setScale (double s) { autoFit = false; scale = juce::jlimit (0.25, 1.5, s); resized(); }
    void applySize() { resized(); }
    void timerCallback() override
    {
       #if AZ_MOBILE
        proc.clickBpb = beatsPerBar();
       #endif
        if (const int v = proc.stateVersion.load(); v != lastVersion) { lastVersion = v; buildContent(); if (djView) djView->refreshAll(); if (masterPanel) masterPanel->refresh(); showTab (currentTab()); }   // DAW loyihasi yuklandi
        if (const int at = proc.automation.hostTick.load(); at != lastAutoTick && juce::Time::getMillisecondCounter() - lastAutoRefresh > 100)
        {   // DAW avtomatizatsiyasi (READ) qiymatlarni o'zgartirdi — ko'rinib turgan bo'lim yangilanadi
            lastAutoTick = at; lastAutoRefresh = juce::Time::getMillisecondCounter();
            const int t = currentTab();
            if (content && (t == 0 || t == 1)) content->refresh();
            if (t == 1 && synthView) synthView->refreshAll();
            if (t == 2 && djView) djView->refreshAll();
            if (t == 3 && loopsView) loopsView->refreshAll();
            if (masterPanel) masterPanel->refresh();
        }
        repaint (statusR);
        if (proc.bounceProgress.load() >= 0 || bounceShown != proc.lastBounce.getFullPathName()) { bounceChip.repaint(); bounceShown = proc.lastBounce.getFullPathName(); }
        for (int k = 0; k < 4; ++k)
        {   // avtomatizatsiya o'zgartirsa ham tugmalar holati to'g'ri ko'rinadi
            secMB[k].setToggleState (proc.secMute[k].load(), juce::dontSendNotification);
            secSB[k].setToggleState (proc.secSolo[k].load(), juce::dontSendNotification);
        }
        if (toastL.isVisible() && juce::Time::getMillisecondCounter() > toastUntil) toastL.setVisible (false);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'Z')
        {
            azgate::track ("undo");
            if (k.getModifiers().isShiftDown()) proc.edit.getUndoManager().redo(); else proc.edit.getUndoManager().undo();
            if (content) content->refresh();
            return true;
        }
        return false;
    }

    AzBeatProcessor& proc;
    az::LookAndFeel lnf;
   #if AZ_MOBILE
    // ---------------------------------------------------------------- telefon: ko'chma transport paneli (BEAT / SYNTH / DJ — hammasiga)
    TransportHost tpHost;
    std::unique_ptr<TransportBar> tpBar;
    double beatsPerBar()
    {
        const auto& me = beat::meters[juce::jlimit (0, beat::numMeters - 1, (int) proc.plugin->state.getProperty ("meter", 0))];
        return me.steps * (me.rate == 4 ? 1.0 / 3.0 : me.rate == 3 ? 1.0 / 6.0 : 0.25);
    }
    bool playingNow() const { return proc.edit.transport.internalPlay.load() || proc.hostIsPlaying.load(); }
    void setupTransport()
    {
        auto& h = tpHost;
        h.isPlaying = [this] { return playingNow(); };
        h.setPlaying = [this] (bool b)
        {
            if (! b && proc.edit.transport.internalPlay.load()) proc.resumePpq = proc.uiPpq.load();   // to'xtagan joy saqlanadi
            proc.edit.transport.internalPlay = b;
        };
        h.isRecording = [this] { return proc.plugin->recArm.load(); };
        h.setRecording = [this] (bool b) { proc.plugin->recArm = b; if (content) content->refresh(); };
        h.isCycle = [this] { return proc.cycleOn.load(); };
        h.setCycle = [this] (bool b) { proc.cycleOn = b; };
        h.isClick = [this] { return proc.clickOn.load(); };
        h.setClick = [this] (bool b) { proc.clickOn = b; };
        h.isAQ = [this] { return (bool) proc.plugin->synthTree()["autoQ"]; };
        h.setAQ = [this] (bool b)
        {   // AQ: AZ SYNTH notalari (Avto-Q) va AZ DJ QUANTIZE birga
            proc.plugin->synthTree().setProperty ("autoQ", b, nullptr);
            proc.dj.quantizeOn = b;
            if (synthView) synthView->refreshAll();
            if (djView) djView->refreshAll();
        };
        h.isSync = [this] { return proc.dj.beatSync.load(); };
        h.setSync = [this] (bool b) { proc.dj.beatSync = b; proc.dj.everUsed = true; if (djView) djView->refreshAll(); };
        h.positionBeats = [this] { return playingNow() ? proc.uiPpq.load() : proc.resumePpq.load(); };
        h.leftBeats = [this] { return proc.cycleL.load(); };
        h.rightBeats = [this] { return proc.cycleR.load(); };
        h.setLeft = [this] (double v) { proc.cycleL = v; };
        h.setRight = [this] (double v) { proc.cycleR = v; };
        h.seekBeats = [this] (double v)
        {
            v = juce::jmax (0.0, v);
            proc.resumePpq = v;
            if (proc.edit.transport.internalPlay.load()) { proc.seekTo = v; proc.seekReq = true; }
            else proc.uiPpq = v;
        };
        h.bpm = [this] { return proc.edit.tempoSequence.tempo.getBpm(); };
        h.setBpm = [this] (double v) { proc.dj.beatSync = false; proc.edit.tempoSequence.tempo.bpm = juce::jlimit (30.0, 300.0, v); repaint (statusR); };
        h.beatsPerBar = [this] { return beatsPerBar(); };
        h.outPeak = [this] { return proc.outPeak.load(); };
        h.meterName = [this]
        {
            const int m = juce::jlimit (0, beat::numMeters - 1, (int) proc.plugin->state.getProperty ("meter", 0));
            return juce::String (beat::meters[m].name).upToFirstOccurrenceOf (" ", false, false);
        };
        h.meterMenu = [this] (juce::Component* target)
        {
            juce::PopupMenu m;
            const int cur = (int) proc.plugin->state.getProperty ("meter", 0);
            for (int i = 0; i < beat::numMeters; ++i) m.addItem (i + 1, beat::meters[i].name, true, i == cur);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this] (int r)
            {
                if (r <= 0) return;
                proc.plugin->setMeter (r - 1, proc.plugin->bars(), proc.plugin->um());
                azgate::track ("tp_meter");
                if (content) content->refresh();
                if (synthView) synthView->refreshAll();
            });
        };
        h.moved = [this] (juce::Point<float> p, bool open) { proc.tbX = p.x; proc.tbY = p.y; proc.tbOpen = open; };
        tpBar = std::make_unique<TransportBar> (h);
        addAndMakeVisible (*tpBar);
        tpBar->setAlwaysOnTop (true);
        if (! proc.tbOpen) tpBar->setOpen (false);
    }
    void layoutTransport()
    {
        if (tpBar == nullptr) return;
        auto& b = *tpBar;
        b.scale = (float) juce::jmin (1.0, (getWidth() - 8.0) / TransportBar::W);
        const float w = TransportBar::W * b.scale, h = TransportBar::H * b.scale;
        if (proc.tbX < 0 || proc.tbY < 0) { proc.tbX = ((float) getWidth() - w) * 0.5f; proc.tbY = (float) getHeight() - h - 30; }   // boshida: pastda, o'rtada
        b.pos = { juce::jlimit (-w * 0.6f, (float) getWidth() - 40.0f, proc.tbX), juce::jlimit ((float) barH, juce::jmax ((float) barH, (float) getHeight() - h), proc.tbY) };
        b.setBounds (0, 0, TransportBar::W, TransportBar::H);
        b.applyTransform();
        b.toFront (false);
    }
   #endif
    juce::Viewport view;
    Stage stageComp, mixHolder;   // mixHolder — SYNTH ostidagi mikser (AZ BEAT oynasining mikser qismi ko'rinadi)
    bool autoFit = true, ready = false;
    static constexpr int mixGap = 10;
    std::unique_ptr<BeatEditor> content;
    juce::Component* header = nullptr;
    MidiDragChip midiChip;
    BounceChip bounceChip;
    juce::String bounceShown;
    juce::TextButton secMB[4], secSB[4];
    void showBounceMenu()
    {
        if (proc.bounceRunning.load()) { proc.bounceCancel = true; toast (juce::String::fromUTF8 ("BOUNCE bekor qilindi")); return; }
        const int sb = proc.plugin ? proc.plugin->synthBars() : 4;
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 ("BOUNCE \xc2\xb7 tayyor miks (WAV, 24-bit) \xc2\xb7 ") + juce::String (proc.edit.tempoSequence.tempo.bpm.load(), 1) + " BPM");
        m.addItem (1, juce::String::fromUTF8 ("Joriy loop: ") + juce::String (sb) + " takt");
        for (int b : { 8, 16, 32, 64 }) m.addItem (10 + b, juce::String (b) + " takt");
        m.addItem (2, juce::String::fromUTF8 ("Butun qo'shiq (tuzilma: ") + juce::String (synth::songBars()) + " takt)");
        if (proc.lastBounce.existsAsFile())
        {
            m.addSeparator();
            m.addItem (3, juce::String::fromUTF8 ("Oxirgi bounce faylini papkada ko'rsatish"));
        }
        m.addSeparator();
        m.addItem (0, juce::String::fromUTF8 ("Bo'limlar M / S holatiga ko'ra: faqat yoqilgan bo'limlar render qilinadi"), false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&bounceChip), [this, sb] (int r)
        {
            if (r == 3) { proc.lastBounce.revealToUser(); return; }
            if (r <= 0) return;
            const bool ok = r == 2 ? proc.startBounce (0, true) : proc.startBounce (r == 1 ? sb : r - 10, false);
            if (! ok) toast (juce::String::fromUTF8 ("BOUNCE boshlanmadi (audio hali tayyor emas)"));
        });
    }
    juce::TextButton zOut, zIn, zPct, licB, tabBeat, tabSynth, tabDJ, tabLoops;
    std::unique_ptr<az::SynthEditor> synthView;
    std::unique_ptr<azdj::DJView> djView;
    std::unique_ptr<azloops::LoopsView> loopsView;
    std::unique_ptr<az4000::Panel> masterPanel;
    int lastAutoTick = 0; juce::uint32 lastAutoRefresh = 0;
    std::unique_ptr<AzAccountOverlay> account;
    juce::Label toastL; juce::uint32 toastUntil = 0;
    juce::Rectangle<int> statusR;
    int contentW = 1240, contentH = 1136, lastVersion = 0;
    double scale = 0.8;
};

juce::AudioProcessorEditor* AzBeatProcessor::createEditor() { return new AzBeatEditorWindow (*this); }
} // namespace azplug

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new azplug::AzBeatProcessor(); }
