// =============================================================================
//  AZ BEAT — DEMO / PRO darvozasi va foydalanish hisoblagichi
//  Beat.h shu funksiyalarni chaqiradi (faqat plagin yig'ilishida; AZ MUS ichida ular bo'sh).
//  · pro           — audio oqimi ham o'qiydi (pad 9-20 ovozi)
//  · allow (f)     — UI oqimi: PRO bo'lsa true; DEMO bo'lsa "lock:f" yoziladi va to'lov oynasi ochiladi
//  · track (f)     — funksiya ishlatildi (statistika)
//  · trackT (f)    — tez takrorlanadigan amallar uchun (knob, fader): 1.5 soniyada bir marta
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <map>

namespace azgate
{
constexpr int freePads = 8, freeSlots = 2, freeStyles = 8;

inline std::atomic<bool> pro { false };

// AzService o'rnatadi (xabar oqimi)
inline std::function<void (const char* feature, int n)> trackFn;
inline std::function<void (const char* feature)> paywallFn;

inline void track (const char* f, int n = 1) { if (trackFn) trackFn (f, n); }
inline void trackT (const char* f)
{
    static std::map<std::string, juce::uint32> last;
    const auto now = juce::Time::getMillisecondCounter();
    auto& t = last[f];
    if (t != 0 && now - t < 1500) return;
    t = now;
    track (f);
}
inline bool allow (const char* f)
{
    if (pro.load (std::memory_order_relaxed)) { track (f); return true; }
    track ((std::string ("lock:") + f).c_str());
    if (paywallFn) paywallFn (f);
    return false;
}
inline bool padAllowed (int p)    { return p < freePads || pro.load (std::memory_order_relaxed); }
inline bool slotAllowed (int i)   { return i < freeSlots || pro.load (std::memory_order_relaxed); }
inline bool styleAllowed (int i)  { return i < freeStyles || pro.load (std::memory_order_relaxed); }
// AZ SYNTH: DEMO'da Bass va Akkord Pad, 3 ta variant
constexpr int freeSynthLayers = 2, freeVariants = 3;
inline bool synthLayerAllowed (int l) { return l < freeSynthLayers || pro.load (std::memory_order_relaxed); }

// to'lov oynasida ko'rsatiladigan nom
inline juce::String featureTitle (const juce::String& f)
{
    static const std::map<juce::String, const char*> m {
        { "pads_9_20", "Pad 9\xe2\x80\x93" "20" }, { "slice", "Slice loop" }, { "pattern_midi", "Pattern \xe2\x86\x92 MIDI" },
        { "midi_drag", "MIDI'ni DAW'ga sudrash" }, { "humanize", "Humanize" }, { "kit_load", "Kit ochish" }, { "kit_save", "Kitni saqlash" },
        { "sample_load", "O'z sample'laringizni yuklash" }, { "mario", "M.A.R.I.O. generator" }, { "style", "Barcha ritm uslublari" },
        { "slots", "Pattern slotlari 3\xe2\x80\x93" "12" }, { "synth_layers", "AZ SYNTH: Lead, Pluck, Arp, Keys" },
        { "synth_variants", "AZ SYNTH: cheksiz variantlar" }, { "synth_midi", "AZ SYNTH: MIDI \xe2\x86\x92 DAW" },
        { "synth_tracks", "AZ SYNTH: yangi treklar (16 tagacha)" }, { "synth_sample", "AZ SYNTH: o'z audio sample'laringiz" },
        { "synth_vst", "AZ SYNTH: VST instrumentlar (Nexus, Spire, Serum...)" }, { "synth_fx", "AZ SYNTH: Effect (Reverb, Delay, Chorus, Doubler...)" },
        { "loops_all", "AZ-LOOPS: butun loop kutubxonasi cheksiz" }, { "loops_early", "AZ-LOOPS: yangi looplar (birinchi 3 kun)" },
        { "loops_user", "AZ-LOOPS: o'z loop va sample papkalaringiz" } };
    if (auto it = m.find (f); it != m.end()) return juce::String::fromUTF8 (it->second);
    return f;
}
} // namespace azgate
