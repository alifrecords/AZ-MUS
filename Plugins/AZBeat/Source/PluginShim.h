// =============================================================================
//  AZ BEAT (VST3 / AU instrument) — DAW dvigateli o'rniga yengil qatlam
//  AZ MUS ichidagi AZ BEAT kodi (Source/Beat.h) o'zgarishsiz shu qatlam ustida ishlaydi:
//  tempo, transport, MIDI va holat endi host DAW'dan (Cubase, Logic, Ableton, FL, Pro Tools...) keladi.
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <vector>

namespace tracktion
{
// ---------------------------------------------------------------- vaqt
struct TimePosition { double sec = 0; double inSeconds() const { return sec; } };
struct TimeRange    { TimePosition start, end; TimePosition getStart() const { return start; } TimePosition getEnd() const { return end; } };

// ---------------------------------------------------------------- MIDI (vaqt belgisi — blok boshidan soniyalarda)
struct MidiMessageArray
{
    std::vector<juce::MidiMessage> messages;
    bool isAllNotesOff = false;
    auto begin() { return messages.begin(); }
    auto end()   { return messages.end(); }
    void clear() { messages.clear(); isAllNotesOff = false; }
};

// ---------------------------------------------------------------- dvigatel / loyiha
struct Engine
{
    struct Formats { juce::AudioFormatManager readFormatManager; Formats() { readFormatManager.registerBasicFormats(); } };
    Formats& getAudioFileFormatManager() { return formats; }
    Formats formats;
};

struct Tempo
{
    std::atomic<double> bpm { 120.0 };
    double getBpm() const { return bpm.load(); }
};
struct TempoSequence
{
    Tempo tempo;
    Tempo* getTempo (int) { return &tempo; }
};

// plagin ichidagi ▶ / ■: DAW to'xtab turganda patternni o'zi chalib beradi
struct Transport
{
    std::atomic<bool> internalPlay { false };
    void play (bool)        { internalPlay = true; }
    void stop (bool, bool)  { internalPlay = false; }
};

struct Edit
{
    Engine engine;
    TempoSequence tempoSequence;
    juce::ValueTree state { "EDIT" };
    juce::UndoManager undoManager;
    Transport transport;
    juce::UndoManager& getUndoManager() { return undoManager; }
    Transport& getTransport()           { return transport; }
};

struct PluginCreationInfo       { Edit& edit; juce::ValueTree state; };
struct PluginInitialisationInfo { double sampleRate = 48000; int blockSizeSamples = 512; };
struct PluginRenderContext
{
    juce::AudioBuffer<float>* destBuffer = nullptr;
    int bufferStartSample = 0, bufferNumSamples = 0;
    MidiMessageArray* bufferForMidiMessages = nullptr;
    double midiBufferOffset = 0;
    TimeRange editTime;
    bool isPlaying = false;
};

class Plugin : public juce::ValueTree::Listener
{
public:
    explicit Plugin (PluginCreationInfo info) : edit (info.edit), state (info.state) { state.addListener (this); }
    ~Plugin() override { state.removeListener (this); }

    struct BusLayout { static BusLayout singleStereoInOut() { return {}; } };
    struct EditorComponent : public juce::Component
    {
        virtual bool allowWindowResizing() = 0;
        virtual juce::ComponentBoundsConstrainer* getBoundsConstrainer() = 0;
    };

    virtual juce::String getName() const = 0;
    virtual juce::String getPluginType() = 0;
    virtual juce::String getSelectableDescription() = 0;
    virtual bool takesMidiInput() = 0;
    virtual bool isSynth() = 0;
    virtual bool producesAudioWhenNoAudioInput() = 0;
    virtual bool noTail() = 0;
    virtual double getTailLength() const = 0;
    virtual int getNumOutputChannelsGivenInputs (int) = 0;
    virtual BusLayout getBusses() const = 0;
    virtual std::unique_ptr<EditorComponent> createEditor() = 0;
    virtual void initialise (const PluginInitialisationInfo&) = 0;
    virtual void deinitialise() = 0;
    virtual void reset() = 0;
    virtual void applyToBuffer (const PluginRenderContext&) = 0;
    virtual void restorePluginStateFromValueTree (const juce::ValueTree&) = 0;

    juce::UndoManager* getUndoManager() { return &edit.undoManager; }
    void notifyListenersOfDeletion() {}

    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override {}
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override {}
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override {}

    Edit& edit;
    juce::ValueTree state;
};

// ---------------------------------------------------------------- loopni tempga moslash (WSOLA, faqat temp; ton o'zgarmaydi)
// speedRatio: 2 = ikki marta uzunroq (sekinroq), 0.5 = qisqaroq
inline juce::AudioBuffer<float> wsolaStretch (const juce::AudioBuffer<float>& in, double sr, double speedRatio)
{
    const int ch = juce::jmax (1, in.getNumChannels()), N = in.getNumSamples();
    if (N < 64 || std::abs (speedRatio - 1.0) < 1e-4) return in;
    const int win = juce::jmax (256, (int) (sr * 0.040)) & ~1, hop = win / 2, search = (int) (sr * 0.012);
    const int outLen = (int) std::llround (N * speedRatio);
    juce::AudioBuffer<float> out (ch, outLen + win * 2); out.clear();
    std::vector<float> norm ((size_t) out.getNumSamples(), 0.0f), w ((size_t) win);
    for (int i = 0; i < win; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) win);
    auto mono = [&] (int pos) { float v = 0; for (int c = 0; c < ch; ++c) v += in.getSample (c, juce::jlimit (0, N - 1, pos)); return v; };
    int prevIn = 0;
    for (int outPos = 0; outPos < outLen + hop; outPos += hop)
    {
        const int nominal = (int) std::llround (outPos / speedRatio);
        int best = nominal;
        if (outPos > 0)
        {   // oldingi bo'lak davomiga eng o'xshash joyni qidirish (faza uzilmasligi uchun)
            double bestC = -1e30; const int natural = prevIn + hop;
            for (int d = -search; d <= search; d += 2)
            {
                const int cand = juce::jlimit (0, juce::jmax (0, N - win), nominal + d);
                double c = 0; for (int i = 0; i < hop; i += 4) c += mono (natural + i) * mono (cand + i);
                if (c > bestC) { bestC = c; best = cand; }
            }
        }
        best = juce::jlimit (0, juce::jmax (0, N - 1), best);
        for (int i = 0; i < win && outPos + i < out.getNumSamples(); ++i)
        {
            const int src = best + i; if (src >= N) break;
            for (int c = 0; c < ch; ++c) out.addSample (c, outPos + i, in.getSample (c, src) * w[(size_t) i]);
            norm[(size_t) (outPos + i)] += w[(size_t) i];
        }
        prevIn = best;
    }
    juce::AudioBuffer<float> res (ch, juce::jmax (1, outLen));
    for (int c = 0; c < ch; ++c)
        for (int i = 0; i < res.getNumSamples(); ++i)
            res.setSample (c, i, out.getSample (c, i) / juce::jmax (0.15f, norm[(size_t) i]));
    return res;
}
} // namespace tracktion

namespace az
{
// plagin muharriri oyna tepasidagi panelga o'z boshqaruvlarini qo'yishi uchun (metr va ritm kutubxonasi)
struct FrameHeaderProvider { virtual ~FrameHeaderProvider() = default; virtual juce::Component* frameHeader() = 0; };
}

#include "Theme.h"
