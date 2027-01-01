// =============================================================================
//  AZ SYNTH — AZ BEAT ichidagi synth bo'limi
//  · Terilgan beat tahlil qilinadi: BPM, o'lchov, kick / snare / hat joylari, swing, kick tembri (tonallik)
//  · Janr (14 ta) → lad, akkord ketma-ketligi, bass uslubi (kick'ka qulflangan, 808, offbeat, log drum,
//    dembow, walking, tumbao), keys/pluck/arp ritmi, presetlar
//  · Qatlamlar: Bass, Akkord Pad, Lead, Pluck, Arp, Keys — har biri beat'ga bog'lanadi yoki erkin chaladi
//  · Qo'shiq tuzilmasi: Intro / Kuplet A / Naqorat A / Kuplet B / Naqorat B / Bridge / Outro (64 takt)
//  · Ovoz dvigateli: supersaw/saw/square/sine/tri/FM-qo'ng'iroq/organ, sub, shovqin, SVF filtr + envelope,
//    ADSR, glide (mono bass/lead), drive, stereo kenglik, kick sidechain, reverb'ga yuborish
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include "BeatFx.h"

namespace az
{
namespace synth
{
constexpr int numLayers = 6;            // rollar (generator qatlamlari): Bass, Pad, Lead, Pluck, Arp, Keys
constexpr int maxLayers = 16;           // treklar: 6 asosiy + foydalanuvchi qo'shgan
enum Layer { lBass = 0, lPad, lLead, lPluck, lArp, lKeys };
inline const char* layerNames[] = { "Bass", "Akkord Pad", "Lead", "Pluck", "Arp", "Keys" };
inline const juce::uint32 layerColours[] = { 0xfff2a33a, 0xff7c6cf0, 0xffe5484d, 0xff3bc9b0, 0xff4ad6ff, 0xffc38bff };
inline const juce::uint32 extraColours[] = { 0xffff7eb6, 0xff8bd450, 0xffffd166, 0xff6c9cff, 0xffff8a5c, 0xff9be7e0, 0xffd29bff, 0xffb8b8c4, 0xfff28fb0, 0xff7ee0a0 };
inline juce::Colour trackColour (int l) { return juce::Colour (l < numLayers ? layerColours[l] : extraColours[(l - numLayers) % 10]); }
enum Source { srcSynth = 0, srcSample, srcVst };
inline const char* noteNames[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
inline juce::String noteName (int midi) { return juce::String (noteNames[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1); }

// ---------------------------------------------------------------- ladlar
struct Mode { const char* name; int iv[7]; };
inline const Mode modes[] = {
    { "Minor (Eol)",            { 0, 2, 3, 5, 7, 8, 10 } },
    { "Major (Ion)",            { 0, 2, 4, 5, 7, 9, 11 } },
    { "Dorian",                 { 0, 2, 3, 5, 7, 9, 10 } },
    { "Garmonik minor",         { 0, 2, 3, 5, 7, 8, 11 } },
    { "Hijoz (frigiy dominant)", { 0, 1, 4, 5, 7, 8, 10 } },
    { "Frigiy",                 { 0, 1, 3, 5, 7, 8, 10 } },
    { "Miksolid",               { 0, 2, 4, 5, 7, 9, 10 } },
    { "Bhairav (ikki garmonik)", { 0, 1, 4, 5, 7, 8, 11 } },
};
constexpr int numModes = (int) std::size (modes);
inline const char* moodNames[] = { "Romantik", "Kuchli", "Qorong'i", "Quvnoq" };
constexpr int numMoods = 4;

// ---------------------------------------------------------------- presetlar
enum Wave { wSaw = 0, wSquare, wSine, wTri, wSuper, wBell, wOrgan, wString };   // wString: tor modeli (ipak tor, dutor)
struct Preset
{
    const char* name; int layer, wave, unison; float detune, sub, noise;
    float cutoff, reso, envAmt, fDecay;           // Hz, 0..1, oktava, s
    float a, d, s, r, glide, drive, width; int octave; float fx;
};
inline const Preset presets[] = {
    // Bass
    { "808 Glide",        lBass, wSine,   1, 0.00f, 0.0f, 0.00f,  600, 0.10f, 0.5f, 0.20f, 0.002f, 0.90f, 0.75f, 0.25f, 0.060f, 0.35f, 0.0f, 0, 0.00f },
    { "Sub Sine",         lBass, wSine,   1, 0.00f, 0.0f, 0.00f,  300, 0.05f, 0.0f, 0.10f, 0.004f, 0.30f, 1.00f, 0.10f, 0.000f, 0.10f, 0.0f, 0, 0.00f },
    { "Reese",            lBass, wSuper,  3, 0.18f, 0.6f, 0.00f,  700, 0.25f, 1.5f, 0.30f, 0.005f, 0.40f, 0.80f, 0.12f, 0.030f, 0.30f, 0.3f, 0, 0.00f },
    { "Afro Log Bass",    lBass, wTri,    1, 0.00f, 1.0f, 0.00f,  900, 0.30f, 2.0f, 0.12f, 0.001f, 0.35f, 0.45f, 0.12f, 0.020f, 0.25f, 0.0f, 0, 0.00f },
    { "House Pluck Bass", lBass, wSaw,    1, 0.00f, 1.1f, 0.00f,  450, 0.45f, 2.5f, 0.10f, 0.001f, 0.25f, 0.45f, 0.08f, 0.000f, 0.20f, 0.0f, 0, 0.00f },
    // Pad
    { "Warm Strings",     lPad,  wSuper,  5, 0.12f, 0.0f, 0.02f, 2400, 0.10f, 0.6f, 1.20f, 0.350f, 1.20f, 0.80f, 0.90f, 0.000f, 0.00f, 0.9f, 0, 0.30f },
    { "Air Pad",          lPad,  wSuper,  7, 0.20f, 0.0f, 0.06f, 4200, 0.05f, 0.3f, 2.00f, 0.600f, 1.50f, 0.70f, 1.40f, 0.000f, 0.00f, 1.0f, 0, 0.40f },
    { "Dark Pad",         lPad,  wSaw,    3, 0.08f, 0.3f, 0.00f,  900, 0.30f, 0.8f, 1.50f, 0.450f, 1.00f, 0.85f, 1.00f, 0.000f, 0.05f, 0.7f, 0, 0.30f },
    // Lead
    { "Saw Lead",         lLead, wSuper,  3, 0.08f, 0.0f, 0.00f, 3000, 0.25f, 1.2f, 0.30f, 0.005f, 0.40f, 0.70f, 0.20f, 0.040f, 0.15f, 0.4f, 0, 0.25f },
    { "Square Lead",      lLead, wSquare, 1, 0.00f, 0.0f, 0.00f, 2200, 0.20f, 1.0f, 0.25f, 0.004f, 0.30f, 0.65f, 0.15f, 0.050f, 0.10f, 0.2f, 0, 0.20f },
    { "Ney / Flute",      lLead, wSine,   1, 0.00f, 0.0f, 0.04f, 3500, 0.05f, 0.2f, 0.20f, 0.040f, 0.30f, 0.85f, 0.20f, 0.070f, 0.05f, 0.1f, 0, 0.35f },
    // Pluck
    { "Marimba",          lPluck, wBell,  1, 0.00f, 0.0f, 0.00f, 5000, 0.05f, 0.0f, 0.10f, 0.001f, 0.35f, 0.00f, 0.30f, 0.000f, 0.00f, 0.3f, 0, 0.20f },
    { "Kalimba",          lPluck, wBell,  1, 0.00f, 0.0f, 0.00f, 6000, 0.05f, 0.0f, 0.10f, 0.001f, 0.55f, 0.00f, 0.40f, 0.000f, 0.00f, 0.4f, 1, 0.30f },
    { "Glass Pluck",      lPluck, wSaw,   2, 0.06f, 0.0f, 0.00f, 1200, 0.35f, 3.0f, 0.12f, 0.001f, 0.25f, 0.00f, 0.25f, 0.000f, 0.00f, 0.6f, 0, 0.30f },
    // Arp
    { "Saw Arp",          lArp,  wSaw,    2, 0.05f, 0.0f, 0.00f, 1500, 0.30f, 2.0f, 0.12f, 0.001f, 0.20f, 0.10f, 0.12f, 0.000f, 0.05f, 0.7f, 0, 0.30f },
    { "Bell Arp",         lArp,  wBell,   1, 0.00f, 0.0f, 0.00f, 6000, 0.05f, 0.0f, 0.10f, 0.001f, 0.30f, 0.00f, 0.25f, 0.000f, 0.00f, 0.6f, 0, 0.35f },
    // Keys
    { "E-Piano (Rhodes)", lKeys, wBell,   1, 0.00f, 0.0f, 0.00f, 3500, 0.05f, 0.3f, 0.40f, 0.002f, 1.20f, 0.30f, 0.40f, 0.000f, 0.05f, 0.4f, 0, 0.25f },
    { "Organ",            lKeys, wOrgan,  1, 0.00f, 0.0f, 0.00f, 4500, 0.05f, 0.0f, 0.10f, 0.004f, 0.20f, 0.90f, 0.10f, 0.000f, 0.10f, 0.3f, 0, 0.20f },
    { "Stab Chord",       lKeys, wSuper,  3, 0.07f, 0.0f, 0.00f, 1800, 0.30f, 2.0f, 0.15f, 0.001f, 0.20f, 0.00f, 0.15f, 0.000f, 0.10f, 0.5f, 0, 0.25f },
    // Tor modeli (ipak torli dutor: yumshoq chertish, tut yog'ochi korpus rezonansi, kvartadagi ikkinchi tor jarangi)
    { "Dutor (ipak tor)", lPluck, wString, 1, 0.00f, 0.0f, 0.00f, 4200, 0.12f, 0.2f, 0.20f, 0.001f, 3.00f, 0.90f, 0.35f, 0.000f, 0.05f, 0.3f, 0, 0.25f },
    { "Dutor Lead",       lLead, wString, 1, 0.00f, 0.0f, 0.00f, 4800, 0.12f, 0.2f, 0.20f, 0.001f, 3.00f, 0.90f, 0.40f, 0.000f, 0.08f, 0.2f, 0, 0.30f },
};
constexpr int numPresets = (int) std::size (presets);
inline int firstPresetOf (int layer) { for (int i = 0; i < numPresets; ++i) if (presets[i].layer == layer) return i; return 0; }

// ---------------------------------------------------------------- janrlar
enum BassStyle { bsLock = 0, bs808, bsOffbeat, bsLog, bsDembow, bsWalk, bsTumbao, bsOctave, bs808Slide, bsRolling, bsAfro, bsJersey, bsUkg, bsDrill, bsTriplet, bsReese, bsFunk };
enum KeysStyle { ksOffbeat = 0, ksLofi, ksBlock, ksMontuno, ksTriol };
struct Genre
{
    const char* id; const char* name; int bpmLo, bpmHi, mode;
    int prog[numMoods][4];          // har kayfiyat uchun 4 taktlik daraja (0 = I/i ...)
    int bass, keys; float arpRate;  // arp: 0.25 = 1/16, 0.5 = 1/8
    int preset[numLayers];          // presets[] indekslari
    bool sevenths;
};
inline const Genre genres[] = {
    { "afro",      "Afro House",       112, 124, 0, { { 0, 5, 2, 6 }, { 0, 3, 6, 4 }, { 0, 6, 5, 4 }, { 2, 5, 0, 6 } }, bsLock,    ksOffbeat, 0.25f, { 3, 5, 10, 11, 15, 16 }, true  },
    { "amapiano",  "Amapiano",         108, 115, 2, { { 0, 3, 6, 2 }, { 0, 3, 4, 3 }, { 0, 5, 3, 4 }, { 3, 0, 6, 2 } }, bsLog,     ksLofi,    0.25f, { 3, 5, 10, 12, 15, 16 }, true  },
    { "trap",      "Trap",             130, 150, 0, { { 0, 5, 2, 6 }, { 0, 0, 5, 4 }, { 0, 1, 0, 6 }, { 0, 5, 3, 6 } }, bs808,     ksBlock,   0.25f, { 0, 7, 9, 15, 14, 16 }, false },
    { "drill",     "Drill",            138, 145, 3, { { 0, 5, 3, 4 }, { 0, 0, 5, 4 }, { 0, 1, 5, 4 }, { 0, 3, 5, 4 } }, bs808,     ksBlock,   0.25f, { 0, 7, 9, 13, 14, 18 }, false },
    { "reggaeton", "Reggaeton",         88, 100, 0, { { 0, 5, 2, 6 }, { 0, 6, 5, 6 }, { 0, 3, 4, 0 }, { 5, 6, 0, 0 } }, bsDembow,  ksOffbeat, 0.25f, { 1, 5, 8, 11, 14, 18 }, false },
    { "deephouse", "Deep House",       118, 126, 2, { { 0, 3, 6, 3 }, { 0, 4, 3, 6 }, { 0, 6, 5, 6 }, { 3, 4, 0, 0 } }, bsOffbeat, ksOffbeat, 0.25f, { 4, 6, 9, 13, 14, 18 }, true  },
    { "phonk",     "Phonk",            125, 145, 5, { { 0, 1, 0, 6 }, { 0, 5, 1, 0 }, { 0, 1, 2, 1 }, { 0, 6, 5, 6 } }, bs808,     ksBlock,   0.25f, { 0, 7, 9, 15, 15, 16 }, false },
    { "lofi",      "Lo-fi",             70,  90, 2, { { 1, 4, 0, 5 }, { 3, 4, 2, 5 }, { 0, 3, 6, 4 }, { 3, 2, 1, 0 } }, bsWalk,    ksLofi,    0.5f,  { 1, 5, 10, 11, 15, 16 }, true  },
    { "kpop",      "K-pop",            100, 128, 1, { { 3, 4, 2, 5 }, { 5, 3, 0, 4 }, { 5, 4, 3, 4 }, { 0, 4, 5, 3 } }, bsLock,    ksBlock,   0.25f, { 4, 6, 8, 13, 14, 16 }, true  },
    { "uzpop",     "O'zbek pop",        96, 124, 0, { { 0, 3, 6, 2 }, { 0, 5, 6, 4 }, { 0, 3, 4, 0 }, { 2, 6, 0, 0 } }, bsLock,    ksOffbeat, 0.25f, { 1, 5, 10, 11, 15, 16 }, false },
    { "lazgi",     "Lazgi (Xorazm)",   120, 140, 4, { { 0, 1, 0, 6 }, { 0, 3, 1, 0 }, { 0, 1, 6, 0 }, { 3, 0, 1, 0 } }, bsWalk,    ksMontuno, 0.25f, { 1, 5, 10, 12, 15, 17 }, false },
    { "arab",      "Arab / Maqom",      90, 110, 4, { { 0, 1, 0, 6 }, { 0, 3, 1, 0 }, { 0, 6, 5, 1 }, { 3, 1, 0, 0 } }, bsDembow,  ksMontuno, 0.25f, { 1, 7, 10, 12, 15, 17 }, false },
    { "hind",      "Hind / Bollywood",  90, 110, 7, { { 0, 1, 0, 4 }, { 0, 3, 4, 0 }, { 0, 1, 5, 4 }, { 3, 4, 1, 0 } }, bsLock,    ksBlock,   0.25f, { 1, 5, 10, 12, 15, 16 }, false },
    { "latin",     "Latin",             95, 110, 1, { { 0, 3, 4, 3 }, { 1, 4, 0, 5 }, { 5, 3, 0, 4 }, { 0, 5, 1, 4 } }, bsTumbao,  ksMontuno, 0.25f, { 1, 5, 9, 11, 15, 17 }, true  },
    // ---- zamonaviy pop (2025-2026: radio, Suno va TikTok'da eng ko'p uchraydigan uslublar)
    { "dancepop",  "Dance Pop",        112, 124, 0, { { 0, 5, 2, 6 }, { 0, 3, 5, 6 }, { 0, 6, 5, 4 }, { 5, 6, 0, 3 } }, bsOctave,  ksOffbeat, 0.25f, { 4, 6, 8, 13, 14, 18 }, false },
    { "synthwave", "Synthwave / 80s",  100, 118, 0, { { 0, 5, 3, 6 }, { 0, 6, 5, 6 }, { 0, 3, 0, 6 }, { 5, 3, 0, 6 } }, bsOctave,  ksBlock,   0.25f, { 2, 6, 8, 13, 14, 18 }, false },
    { "afrobeats", "Afrobeats",         98, 112, 1, { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 5, 3, 0, 4 }, { 0, 3, 4, 3 } }, bsLog,     ksOffbeat, 0.25f, { 3, 5, 10, 11, 15, 16 }, true  },
    { "jersey",    "Jersey Club",      136, 145, 0, { { 0, 5, 2, 6 }, { 0, 3, 6, 5 }, { 0, 0, 5, 6 }, { 5, 6, 0, 0 } }, bs808,     ksBlock,   0.25f, { 0, 6, 9, 13, 14, 18 }, false },
    { "ukg",       "UK Garage",        128, 136, 2, { { 0, 3, 6, 3 }, { 0, 4, 3, 6 }, { 0, 6, 3, 4 }, { 3, 4, 0, 6 } }, bsLock,    ksLofi,    0.25f, { 2, 6, 9, 13, 14, 16 }, true  },
    { "baile",     "Baile Funk",       125, 135, 5, { { 0, 1, 0, 6 }, { 0, 5, 1, 0 }, { 0, 1, 2, 1 }, { 0, 6, 0, 1 } }, bs808,     ksBlock,   0.25f, { 0, 7, 9, 13, 15, 18 }, false },
    { "pluggnb",   "Pluggnb",          140, 160, 1, { { 0, 5, 3, 4 }, { 3, 4, 2, 5 }, { 5, 3, 0, 4 }, { 0, 4, 5, 3 } }, bs808,     ksLofi,    0.333f,{ 0, 6, 10, 12, 15, 16 }, true  },
    { "hyperpop",  "Hyperpop",         150, 170, 1, { { 0, 4, 5, 3 }, { 5, 3, 0, 4 }, { 0, 5, 3, 4 }, { 3, 4, 5, 5 } }, bs808,     ksBlock,   0.125f,{ 2, 6, 8, 13, 14, 18 }, false },
    // ---- Sharq triol: 4/4 ichida 3 lik bo'linish (12/8 his), Hijoz, "dum . . dum-dum" kick, aylanma doira, dutor
    { "sharq",     "Sharq triol 12/8", 110, 124, 4, { { 0, 3, 0, 4 }, { 0, 5, 6, 0 }, { 0, 3, 4, 0 }, { 5, 6, 0, 4 } }, bsLock,    ksTriol,   0.333f,{ 1, 7, 20, 19, 15, 16 }, false },
};
// har janrga mos AZ BEAT ritmi (BeatStyles.h dagi nom): janr tanlanganda beat ham shu uslubga o'tadi
inline const char* genreBeatStyle[] = {
    "Afro House 122", "Amapiano 113", "Trap 140", "UK Drill 142", "Reggaeton (Dembow) 95", "Deep House 122", "Phonk 130",
    "Lo-fi 82", "K-pop 120", "O'zbek pop 118", "Lazgi 6/8", "Maqsum 4/4", "Bhangra 100", "Son clave 3-2",
    "Dance Pop 118", "Synthwave 110", "Afrobeats 105", "Jersey Club 140", "UK Garage 2-step 132", "Baile Funk 130", "Pluggnb 150", "Hyperpop 160",
    "Sharq triol 117",
};
constexpr int numGenres = (int) std::size (genres);

// ---------------------------------------------------------------- qo'shiq tuzilmasi
enum Part { pVerse = 0, pChorus, pBridge };
constexpr int numParts = 3;
inline const char* partNames[] = { "Kuplet", "Naqorat", "Bridge" };
struct Section { const char* name; int bars, part, mask; };
constexpr int mAll = 0x3f;
inline const Section sections[] = {
    { "Intro",     4, pVerse,  (1 << lPad) | (1 << lKeys) },
    { "Kuplet A", 16, pVerse,  (1 << lBass) | (1 << lPad) | (1 << lPluck) | (1 << lKeys) },
    { "Naqorat A", 8, pChorus, mAll },
    { "Kuplet B", 16, pVerse,  (1 << lBass) | (1 << lPad) | (1 << lPluck) | (1 << lArp) | (1 << lKeys) },
    { "Naqorat B", 8, pChorus, mAll },
    { "Bridge",    8, pBridge, (1 << lBass) | (1 << lPad) | (1 << lArp) },
    { "Outro",     4, pVerse,  (1 << lPad) | (1 << lKeys) },
};
constexpr int numSections = (int) std::size (sections);
inline int songBars() { int b = 0; for (auto& s : sections) b += s.bars; return b; }
constexpr int loopBars = 4;

// ---------------------------------------------------------------- notalar
struct Note { float start = 0, len = 0.25f; int pitch = 60, vel = 100; };
using NoteList = std::vector<Note>;
inline void arpBar (int st, std::vector<int> c, float t0, float bar, juce::Random& rnd, NoteList& out)
{
    if (c.empty()) return;
    std::sort (c.begin(), c.end());
    std::vector<int> pool; for (int o = 0; o < 2; ++o) for (auto p : c) pool.push_back (p + 12 * o);
    const int n = (int) pool.size();
    auto add = [&] (float s, float l, int p, int v) { if (s < bar - 1e-4f) out.push_back ({ t0 + s, juce::jmin (l, bar - s), juce::jlimit (0, 127, p), juce::jlimit (1, 127, v) }); };
    auto acc = [] (float s) { return std::abs (s - std::round (s)) < 1e-3f ? 106 : 84; };
    auto mask = [&] (const char* m, float rate, auto pick)
    {
        const int L = (int) std::strlen (m); int k = 0;
        for (int i = 0; i * rate < bar - 1e-3f; ++i) if (m[i % L] == 'x') pick (i * rate, k++);
    };
    int i = 0;
    switch (st)
    {
        case 1: for (float s = 0; s < bar - 1e-3f; s += 0.25f) add (s, 0.2f, pool[(size_t) (i++ % n)], acc (s)); break;
        case 2: for (float s = 0; s < bar - 1e-3f; s += 0.25f) add (s, 0.2f, pool[(size_t) (n - 1 - i++ % n)], acc (s)); break;
        case 3: { int dir = 1; for (float s = 0; s < bar - 1e-3f; s += 0.25f) { add (s, 0.2f, pool[(size_t) i], acc (s)); i += dir; if (i >= n - 1 || i <= 0) dir = -dir; i = juce::jlimit (0, n - 1, i); } break; }
        case 4: { std::vector<int> q; for (int a = 0, b = n - 1; a <= b; ++a, --b) { q.push_back (pool[(size_t) a]); if (a != b) q.push_back (pool[(size_t) b]); }
                  for (float s = 0; s < bar - 1e-3f; s += 0.25f) add (s, 0.2f, q[(size_t) (i++ % (int) q.size())], acc (s)); break; }
        case 5: for (float s = 0; s < bar - 1e-3f; s += 0.25f) add (s, 0.2f, pool[(size_t) rnd.nextInt (n)], acc (s) - 6 + rnd.nextInt (12)); break;
        case 6: mask ("x-xx-xx-x-xx-x-x", 0.25f, [&] (float s, int) { for (auto p : c) add (s, 0.14f, p + 12, acc (s) - 4); }); break;
        case 7: for (float g = 0; g < bar - 1e-3f; g += 2.0f) for (float o : { 0.0f, 0.75f, 1.5f }) add (g + o, 0.6f, pool[(size_t) (i++ % n)], o == 0 ? 108 : 92); break;
        case 8: for (float s = 0; s < bar - 1e-3f; s += 1.0f / 3.0f) { add (s, 0.28f, pool[(size_t) ((i * 2) % n)] + (i % 6 == 5 ? 12 : 0), acc (s)); ++i; } break;
        case 9: for (float s = 0; s < bar - 1e-3f; s += 0.5f) add (s, 0.38f, c[0] + ((i++ % 2) ? 12 : 0), (i % 2) ? 84 : 108); break;
        case 10: { const int lo = c[0], mi = c[(size_t) juce::jmin (1, (int) c.size() - 1)], hi = c[(size_t) juce::jmin (2, (int) c.size() - 1)];
                   const int seq[4] = { lo, hi, mi, hi }; for (float s = 0; s < bar - 1e-3f; s += 0.5f) add (s, 0.45f, seq[i++ % 4], (i % 4 == 1) ? 100 : 82); break; }
        case 11: for (float b = 0; b < bar - 1e-3f; b += 1.0f)
                 { const int p = pool[(size_t) ((i++ * 2) % n)] + 12; for (int k = 0; k < 4; ++k) add (b + k * 0.125f, 0.1f, p, 110 - k * 8); add (b + 0.5f, 0.2f, pool[(size_t) ((i * 2 + 1) % n)] + 12, 92); }
                 break;
        case 12: mask ("x--x--x-x-x--x--", 0.25f, [&] (float s, int) { add (s, 0.22f, pool[(size_t) rnd.nextInt (n)], acc (s) + 4); }); break;
        case 13: for (float s = 0; s < bar - 1e-3f; s += 0.5f) { const bool off = (i++ % 2) == 1; add (s, 0.3f, off ? c.back() + 12 : c[(size_t) juce::jmin (1, (int) c.size() - 1)] + 12, off ? 104 : 80); } break;
        case 14: for (float s = 0; s < bar - 1e-3f; s += 0.25f) add (s, 0.22f, pool[(size_t) (i++ % 3)] + ((int) (s / 2) % 2 ? 12 : 0), acc (s)); break;
        case 15: for (float s = 0; s < bar - 1e-3f; s += 0.5f) { const bool off = (i % 2) == 1; if (rnd.nextFloat() > 0.3f || ! off) add (s + (off ? 0.08f : 0.0f), 0.45f, pool[(size_t) (i % n)], off ? 78 : 92); ++i; } break;
        case 16: mask ("x-x-x--x-x-x--x-", 0.25f, [&] (float s, int k) { add (s, 0.18f, pool[(size_t) ((n / 2 + k) % n)], acc (s)); }); break;
        default: break;
    }
}

// bitta takt akkord o'ynash usuli (Pluck / Keys treklari uchun): v — ovoz yetaklangan akkord
inline void chordBar (int id, const std::vector<int>& v, float t0, float bar, juce::Random& rnd, NoteList& out)
{
    if (v.empty()) return;
    auto chord = [&] (float s, float l, int vel, float strum = 0.0f)
    {
        if (s >= bar - 1e-4f) return;
        for (size_t k = 0; k < v.size(); ++k)
        {
            const float ss = s + strum * (float) k;
            if (ss < bar - 1e-4f) out.push_back ({ t0 + ss, juce::jmin (l, bar - ss), v[k], juce::jlimit (1, 127, vel - (int) k * 2) });
        }
    };
    auto one = [&] (float s, float l, int p, int vel) { if (s < bar - 1e-4f) out.push_back ({ t0 + s, juce::jmin (l, bar - s), juce::jlimit (0, 127, p), juce::jlimit (1, 127, vel) }); };
    auto mask = [&] (const char* m, float rate, auto fn) { const int L = (int) std::strlen (m); for (int i = 0; i * rate < bar - 1e-3f; ++i) if (m[i % L] == 'x') fn (i * rate, i); };
    auto acc = [] (float s) { return std::abs (s - std::round (s)) < 1e-3f; };
    const int top = v.back(), lo = v.front();
    switch (id - 201)
    {
        case 0:  for (float s = 0.5f; s < bar; s += 1.0f) chord (s, 0.2f, 100); break;
        case 1:  for (float s = 0; s < bar - 1e-3f; s += 0.5f) chord (s, 0.42f, acc (s) ? 98 : 80, (int) (s * 2) % 2 ? -0.0f : 0.012f); break;
        case 2:  for (float g = 0; g < bar - 1e-3f; g += 2.0f) for (float o : { 0.0f, 0.75f, 1.5f }) chord (g + o, 0.55f, o == 0 ? 104 : 90); break;
        case 3:  { int i = 0; const int seq[] = { 0, 2, 1, 2, 3, 2, 1, 2 }; for (float s = 0; s < bar - 1e-3f; s += 0.5f) { const int k = seq[i++ % 8] % (int) v.size(); one (s, 0.9f, v[(size_t) k] + (k == 0 ? -12 : 0), acc (s) ? 92 : 76); } break; }
        case 4:  mask ("x-xx-x-xx-xx-x-x", 0.25f, [&] (float s, int i) { one (s, 0.14f, i % 3 == 0 ? top : v[(size_t) juce::jmax (0, (int) v.size() - 2)], acc (s) ? 100 : 78); }); break;
        case 5:  mask ("x--x--x-x-x--x--", 0.25f, [&] (float s, int) { chord (s, 0.2f, acc (s) ? 100 : 86); }); break;
        case 6:  for (float s = 0; s < bar - 1e-3f; s += 0.5f) chord (s, 0.3f, acc (s) ? 78 : 102); break;
        case 7:  mask ("x--x--x---x-x---", 0.25f, [&] (float s, int) { chord (s, 0.16f, 104); }); break;
        case 8:  chord (0, 2.2f, 92, 0.045f); chord (2.5f, 1.4f, 84, 0.045f); break;
        case 9:  for (float s : { 0.75f, 1.5f, 2.75f, 3.5f }) chord (s * bar / 4, 0.22f, 98); break;
        case 10: for (float s = 0; s < bar - 1e-3f; s += 0.25f) chord (s, 0.12f, acc (s) ? 100 : 74); break;
        case 11: mask ("x--x--x---x--x--", 0.25f, [&] (float s, int) { chord (s, 0.35f, 86); }); break;
        case 12: { int i = 0; for (float s = 0; s < bar - 1e-3f; s += 0.5f) { one (s, 0.3f, (i % 2) ? top : top - 12, 94); if (i % 4 == 1) one (s, 0.3f, v[1 % v.size()], 80); ++i; } break; }
        case 13: for (float b = 0; b < bar - 1e-3f; b += 1.0f) { for (int k = 0; k < 4; ++k) chord (b + k * 0.125f, 0.1f, 110 - k * 10); chord (b + 0.75f, 0.12f, 96); } break;
        case 14: chord (0, 1.4f, 80, 0.03f); chord (1.58f, 0.8f, 70, 0.03f); chord (2.83f, 1.0f, 74, 0.03f); break;
        case 15: chord (0, 1.6f, 92, 0.02f); chord (1.75f, 1.6f, 100, 0.02f); chord (3.5f, 0.5f, 86, 0.02f); one (3.0f, 0.4f, lo - 12, 70); break;
        default: break;
    }
    juce::ignoreUnused (rnd);
}
inline juce::String notesToString (const NoteList& v)
{
    juce::String s;
    for (auto& n : v) s << juce::String (n.start, 3) << "," << juce::String (n.len, 3) << "," << n.pitch << "," << n.vel << ";";
    return s;
}
inline NoteList notesFromString (const juce::String& s)
{
    NoteList v; juce::StringArray items; items.addTokens (s, ";", ""); items.removeEmptyStrings();
    for (auto& it : items)
    {
        juce::StringArray f; f.addTokens (it, ",", "");
        if (f.size() < 4) continue;
        Note n; n.start = f[0].getFloatValue(); n.len = juce::jmax (0.03f, f[1].getFloatValue());
        n.pitch = juce::jlimit (0, 127, f[2].getIntValue()); n.vel = juce::jlimit (1, 127, f[3].getIntValue());
        v.push_back (n);
    }
    return v;
}

// ---------------------------------------------------------------- beat tahlili
struct BeatInfo
{
    double bpm = 120; int bpb = 4;                   // takt uzunligi (zarb)
    std::vector<float> kicks, snares, hats;          // 1 takt ichidagi joylar (zarb), birinchi taktdan
    float swing = 0; int kickRoot = -1;              // kick tembridan tonallik (0..11), -1 = noma'lum
    bool fourFloor = false, dembow = false;
    int hatsPerBar = 0;
    juce::String describe() const;
};
inline juce::String BeatInfo::describe() const
{
    juce::String s; s << juce::String (bpm, bpm == std::floor (bpm) ? 0 : 1) << " BPM";
    if (! kicks.empty())
    {
        juce::StringArray k;
        for (auto x : kicks) { auto t = juce::String (x + 1.0f, 2); while (t.endsWithChar ('0')) t = t.dropLastCharacters (1); if (t.endsWithChar ('.')) t = t.dropLastCharacters (1); k.add (t); }
        s << juce::String::fromUTF8 (" \xc2\xb7 Kick ") << k.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
    }
    if (swing > 0.01f) s << juce::String::fromUTF8 (" \xc2\xb7 Swing ") << juce::roundToInt (swing * 100) << "%";
    if (fourFloor) s << " · 4/4 floor";
    if (dembow) s << " · dembow";
    if (kickRoot >= 0) s << " · kick: " << noteNames[kickRoot];
    return s;
}
// janrni beat'dan taxmin qilish
inline int guessGenre (const BeatInfo& b)
{
    const double t = b.bpm;
    if (b.dembow && t >= 80 && t <= 110) return 4;
    if (b.fourFloor && t >= 117) return 5;
    if (b.fourFloor && t >= 105) return 0;
    if (t >= 128 && b.hatsPerBar >= 12) return t >= 138 && t <= 146 && b.kicks.size() >= 3 ? 3 : 2;
    if (t >= 106 && t <= 116) return 1;
    if (t < 92) return 7;
    return 9;
}
// kick sample'idan asosiy ton (zero-crossing, 40..220 ms oralig'i)
inline int kickRootFromSample (const juce::AudioBuffer<float>& b, double sr)
{
    const int a = (int) (0.04 * sr), e = juce::jmin (b.getNumSamples(), (int) (0.22 * sr));
    if (e - a < (int) (0.05 * sr)) return -1;
    const float* x = b.getReadPointer (0);
    int zc = 0; float prev = x[a];
    for (int i = a + 1; i < e; ++i) { if ((prev < 0) != (x[i] < 0)) ++zc; prev = x[i]; }
    const double f = zc * 0.5 / ((e - a) / sr);
    if (f < 28 || f > 130) return -1;
    const int midi = juce::roundToInt (69 + 12 * std::log2 (f / 440.0));
    return ((midi % 12) + 12) % 12;
}

// ---------------------------------------------------------------- generator
constexpr int maxProg = 16;   // akkordlar ketma-ketligi: har takt uchun (16 taktgacha)
struct GenParams { int genre = 0, key = 9, mode = 0, mood = 0, seed = 1, arp = 0, bars = 4, progLen = 4; int prog[maxProg] { 0, 5, 2, 6, 0, 5, 2, 6, 0, 5, 2, 6, 0, 5, 2, 6 }; BeatInfo beat; };

// ---------------------------------------------------------------- ARP banki trek turiga qarab: bass (101..) va akkord o'ynash (201..)
inline const char* bassArpStyles[] = {
    "808 slide (Trap)", "Sub hit (kick bilan)", "Octave pump 1/8 (Disco, Synthwave)", "Offbeat (House)", "Rolling 1/16 (Melodic techno)",
    "Amapiano log", "Dembow (Reggaeton)", "Afrobeats bounce", "Jersey bounce", "UK Garage skip", "Drill slide", "Pluggnb triol",
    "Reese hold (DnB)", "Walking (Jazz)", "Tumbao (Latin)", "Funk slap 1/16",
};
inline const int bassArpMap[] = { bs808Slide, bsLock, bsOctave, bsOffbeat, bsRolling, bsLog, bsDembow, bsAfro, bsJersey, bsUkg, bsDrill, bsTriplet, bsReese, bsWalk, bsTumbao, bsFunk };
inline const char* chordArpStyles[] = {
    "Stab offbeat (House)", "Pop strum 1/8", "Tresillo 3-3-2 akkord", "Piano ballad (arpedjio)", "Afro gitara 1/16", "Amapiano log akkord",
    "Dance pop pulse 1/8", "K-pop chop 1/16", "R&B rolled chord", "Reggaeton skank", "Synthwave gated 1/16", "Bossa nova",
    "Montuno (Salsa)", "Hyperpop chop 1/32", "Lo-fi lazy akkord", "Neo-soul push",
};
constexpr int numBassArp = (int) std::size (bassArpStyles), numChordArp = (int) std::size (chordArpStyles);
static_assert (std::size (bassArpMap) == std::size (bassArpStyles), "bass arp");
inline bool isBassArp (int id) { return id >= 101 && id < 101 + numBassArp; }
inline bool isChordArp (int id) { return id >= 201 && id < 201 + numChordArp; }

// ---------------------------------------------------------------- ARP banki (zamonaviy arpedjio usullari)
inline const char* arpStyles[] = {
    "Janrga mos (avto)", "Up 1/16", "Down 1/16", "Up-Down 1/16", "Converge (chetdan markazga)", "Random 1/16",
    "Trance gate 1/16", "Tresillo 3-3-2", "Pluggnb triol 1/8T", "Octave pump 1/8 (Synthwave)", "Alberti 1/8 (Pop piano)",
    "Hyperpop stutter 1/32", "Amapiano log 1/16", "Dance pop pulse 1/8", "Melodic techno 3/16 roll", "Lo-fi lazy 1/8", "Afro bell 1/16",
};
constexpr int numArpStyles = (int) std::size (arpStyles);
inline juce::String arpStyleName (int id)
{
    if (id >= 201 && id < 201 + numChordArp) return juce::String::fromUTF8 (chordArpStyles[id - 201]);
    if (id >= 101 && id < 101 + numBassArp) return juce::String::fromUTF8 (bassArpStyles[id - 101]);
    return juce::String::fromUTF8 (arpStyles[juce::jlimit (0, (int) std::size (arpStyles) - 1, id)]);
}
static_assert (std::size (genreBeatStyle) == std::size (genres), "har janrga beat uslubi");
struct Song { NoteList notes[numParts][numLayers]; int prog[maxProg] {}, bridgeProg[maxProg] {}; };

inline int scaleNote (int key, int mode, int degree, int octave)
{
    const int d = ((degree % 7) + 7) % 7, oc = (degree - d) / 7;
    return 12 * (octave + 1 + oc) + key + modes[mode].iv[d];
}
inline std::vector<int> chordTones (int key, int mode, int degree, int octave, bool seventh)
{
    std::vector<int> v { scaleNote (key, mode, degree, octave), scaleNote (key, mode, degree + 2, octave), scaleNote (key, mode, degree + 4, octave) };
    if (seventh) v.push_back (scaleNote (key, mode, degree + 6, octave));
    return v;
}
inline juce::String chordName (int key, int mode, int degree, bool seventh)
{
    auto t = chordTones (key, mode, degree, 4, seventh);
    const int third = (t[1] - t[0] + 12) % 12, fifth = (t[2] - t[0] + 12) % 12;
    juce::String q = third == 3 ? (fifth == 6 ? "dim" : "m") : (fifth == 8 ? "aug" : "");
    if (seventh && t.size() > 3)
    {
        const int sev = (t[3] - t[0] + 12) % 12;
        if (q == "dim") q = sev == 10 ? "m7b5" : "dim7";
        else q += sev == 11 ? (third == 4 ? "maj7" : "(maj7)") : "7";
    }
    return juce::String (noteNames[t[0] % 12]) + q;
}
inline juce::String degreeName (int mode, int degree)
{
    static const char* up[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const char* lo[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
    const int d = ((degree % 7) + 7) % 7;
    const int third = (modes[mode].iv[(d + 2) % 7] - modes[mode].iv[d] + 12) % 12;
    return third == 3 ? lo[d] : up[d];
}
// ---- garmoniya indikatori: xromatik (lad tashqarisidagi) akkordlar — tonika (key) dan yarim ton bo'yicha
struct ChromChord { const char* deg; int semis; bool minor; bool dom; };
inline const ChromChord chromChords[] = {
    { "\xe2\x99\xad" "II", 1, false, false }, { "\xe2\x99\xad" "III", 3, false, false }, { "iv", 5, true, false },
    { "\xe2\x99\xad" "VI", 8, false, false }, { "\xe2\x99\xad" "VII", 10, false, true }, { "V/V", 2, false, true },
};
// minor ladlar uchun: major'dan olingan va ikkilamchi dominantalar
inline const ChromChord chromMinor[] = {
    { "\xe2\x99\xad" "II", 1, false, false }, { "V/V", 2, false, true }, { "I", 0, false, false },
    { "IV", 5, false, false }, { "V7", 7, false, true }, { "V/iv", 0, false, true },
};
constexpr int numChrom = (int) std::size (chromChords);
static_assert (std::size (chromMinor) == std::size (chromChords), "bir xil son");
inline bool minorMode (int mode) { return (modes[mode].iv[2] - modes[mode].iv[0] + 12) % 12 == 3; }
inline const ChromChord& chromAtMode (int mode, int c) { c = juce::jlimit (0, numChrom - 1, c); return minorMode (mode) ? chromMinor[c] : chromChords[c]; }
inline std::vector<int> chromTones (int key, int mode, int c, bool seventh)
{
    const auto& x = chromAtMode (mode, c);
    const int r = (key + x.semis) % 12;
    std::vector<int> v { r, (r + (x.minor ? 3 : 4)) % 12, (r + 7) % 12 };
    if (seventh) v.push_back ((r + (x.dom || x.minor ? 10 : 11)) % 12);
    return v;
}
inline juce::String chromName (int key, int mode, int c, bool seventh)
{
    const auto& x = chromAtMode (mode, c);
    return juce::String (noteNames[(key + x.semis) % 12]) + (x.minor ? "m" : "") + (seventh ? (x.dom || x.minor ? "7" : "maj7") : "");
}
inline bool inScale (int key, int mode, int pc)
{
    for (int d = 0; d < 7; ++d) if ((key + modes[mode].iv[d]) % 12 == ((pc % 12) + 12) % 12) return true;
    return false;
}
// notalarni yangi akkordga ergashtirish: har nota eski akkordning eng yaqin tovushiga nisbatan o'z o'rnini saqlab,
// yangi akkordning mos tovushiga ko'chadi (eng yaqin oktavada). toScale — lad tashqarisiga chiqqan o'tkinchi notalar ladga tortiladi.
inline void followChord (NoteList& notes, double b0, double b1, const std::vector<int>& oldPc, const std::vector<int>& newPc, int key, int mode, bool toScale)
{
    if (oldPc.empty() || newPc.empty()) return;
    for (auto& n : notes)
    {
        if (n.start < b0 - 1e-4 || n.start >= b1 - 1e-4) continue;
        const int pc = n.pitch % 12;
        int bestK = 0, bestD = 99;
        for (int k = 0; k < (int) oldPc.size(); ++k)
        {
            int d = ((pc - oldPc[(size_t) k]) % 12 + 12) % 12; if (d > 6) d -= 12;
            if (std::abs (d) < std::abs (bestD)) { bestD = d; bestK = k; }
        }
        int target = (newPc[(size_t) juce::jmin (bestK, (int) newPc.size() - 1)] + bestD + 24) % 12;
        if (toScale && bestD != 0 && ! inScale (key, mode, target))
            target = (target + (bestD > 0 ? 1 : 11)) % 12;
        int delta = ((target - pc) % 12 + 12) % 12; if (delta > 6) delta -= 12;
        n.pitch = juce::jlimit (0, 127, n.pitch + delta);
    }
}
// ovoz yetaklash: oldingi akkordga eng yaqin aylanma
inline std::vector<int> voiceLead (std::vector<int> c, const std::vector<int>& prev, int lo, int hi)
{
    if (prev.empty()) return c;
    std::vector<int> best = c; int bestCost = 1 << 30;
    for (int inv = 0; inv < (int) c.size(); ++inv)
        for (int sh = -12; sh <= 12; sh += 12)
        {
            std::vector<int> v = c;
            for (int i = 0; i < inv; ++i) v[(size_t) i] += 12;
            for (auto& x : v) x += sh;
            std::sort (v.begin(), v.end());
            if (v.front() < lo || v.back() > hi) continue;
            int cost = 0; for (size_t i = 0; i < v.size() && i < prev.size(); ++i) cost += std::abs (v[i] - prev[i]);
            if (cost < bestCost) { bestCost = cost; best = v; }
        }
    return best;
}

inline Song generate (const GenParams& gp)
{
    Song song;
    const auto& G = genres[juce::jlimit (0, numGenres - 1, gp.genre)];
    const int key = gp.key, mode = gp.mode, bpb = juce::jmax (2, gp.beat.bpb);
    const float bar = (float) bpb;
    for (int i = 0; i < maxProg; ++i) song.prog[i] = gp.prog[i % juce::jlimit (1, maxProg, gp.progLen)];
    { const auto& alt = G.prog[(gp.mood + 2) % numMoods]; for (int i = 0; i < maxProg; ++i) song.bridgeProg[i] = alt[i % 4]; }
    std::vector<float> kicks = gp.beat.kicks, hats = gp.beat.hats;
    if (kicks.empty()) kicks = { 0.0f, bar * 0.5f };
    if (hats.empty()) for (float t = 0; t < bar - 1e-3f; t += 0.5f) hats.push_back (t);
    std::sort (kicks.begin(), kicks.end()); std::sort (hats.begin(), hats.end());

    for (int part = 0; part < numParts; ++part)
    {
        juce::Random rnd (gp.seed * 7919 + part * 131 + gp.genre * 17);
        const int* prog = part == pBridge ? song.bridgeProg : song.prog;
        auto& N = song.notes[part];
        std::vector<int> prevPad, prevKeys;
        // lead motivi (2 takt ritm), naqoratda
        static const float leadRhythms[][8][2] = {
            { { 0, 0.75f }, { 0.75f, 0.75f }, { 1.5f, 0.5f }, { 2, 1 }, { 3.5f, 0.5f }, { 4, 1.5f }, { 6, 1 }, { -1, 0 } },
            { { 0, 0.5f }, { 0.5f, 0.5f }, { 1, 1 }, { 2.5f, 0.5f }, { 3, 1 }, { 4.5f, 0.5f }, { 5, 1.5f }, { 7, 0.5f } },
            { { 0.5f, 0.5f }, { 1, 0.5f }, { 1.5f, 1 }, { 3, 0.5f }, { 3.5f, 0.5f }, { 4, 2 }, { 6.5f, 0.5f }, { 7, 0.75f } },
            { { 0, 1.5f }, { 1.5f, 0.5f }, { 2, 0.5f }, { 2.5f, 1.5f }, { 4, 0.75f }, { 4.75f, 0.75f }, { 5.5f, 2 }, { -1, 0 } },
        };
        const int lr = rnd.nextInt (4);
        int leadPrev = scaleNote (key, mode, 0, 5);
        std::vector<int> prevChord;
        const int bassSt = isBassArp (gp.arp) ? bassArpMap[gp.arp - 101] : (int) G.bass;
        const bool bassLow = bassSt == bs808 || bassSt == bs808Slide || bassSt == bsDrill || bassSt == bsTriplet || bassSt == bsReese;
        for (int b = 0; b < juce::jlimit (1, 16, gp.bars); ++b)
        {
            const float t0 = b * bar;
            const int deg = prog[b % maxProg];
            const auto tri = chordTones (key, mode, deg, 3, false);
            const auto full = chordTones (key, mode, deg, 3, G.sevenths);
            const int root1 = scaleNote (key, mode, deg, bassLow ? 1 : 2);
            const int fifth1 = scaleNote (key, mode, deg + 4, bassLow ? 1 : 2);
            // ---- Bass
            auto& B = N[lBass];
            auto addB = [&] (float s, float l, int p, int v) { if (s < bar) B.push_back ({ t0 + s, juce::jmin (l, bar - s), p, v }); };
            switch (bassSt)
            {
                case bs808Slide:   // kick'da 808, oxirgi zarbda oktavaga sirpanib o'tadi (notalar ustma-ust — glide)
                    for (size_t i = 0; i < kicks.size(); ++i)
                    {
                        const float s = kicks[i], nx = i + 1 < kicks.size() ? kicks[i + 1] : bar;
                        const bool slide = i + 1 == kicks.size() || rnd.nextFloat() < 0.3f;
                        addB (s, (nx - s) + 0.06f, root1, i == 0 ? 114 : 100);
                        if (slide && nx - s > 0.5f) addB (s + (nx - s) * 0.6f, (nx - s) * 0.45f, root1 + (rnd.nextBool() ? 12 : 7), 96);
                    }
                    break;
                case bsRolling:
                    for (float bt = 0; bt < bar - 1e-3f; bt += 1.0f) for (float o : { 0.25f, 0.5f, 0.75f }) addB (bt + o, 0.2f, o == 0.5f && rnd.nextFloat() < 0.3f ? root1 + 12 : root1, o == 0.5f ? 104 : 90);
                    break;
                case bsAfro:
                    for (float s0 : { 0.0f, 0.75f, 1.5f, 2.5f, 3.25f }) if (s0 * bar / 4 < bar) addB (s0 * bar / 4, 0.4f, s0 == 1.5f ? fifth1 : s0 == 3.25f ? root1 + 12 : root1, s0 == 0 ? 112 : 96);
                    break;
                case bsJersey:
                    for (float s0 : { 0.0f, 1.0f, 2.0f, 2.75f, 3.0f, 3.5f }) if (s0 * bar / 4 < bar) addB (s0 * bar / 4, 0.24f, s0 == 2.75f ? root1 + 12 : root1, s0 == 0 ? 112 : 100);
                    break;
                case bsUkg:
                    for (float s0 : { 0.0f, 0.75f, 2.25f, 2.5f, 3.5f }) if (s0 * bar / 4 < bar) addB (s0 * bar / 4, 0.3f, s0 == 0.75f ? root1 + 12 : s0 == 3.5f ? fifth1 : root1, s0 == 0 ? 110 : 94);
                    break;
                case bsDrill:
                    for (size_t i = 0; i < kicks.size(); ++i)
                    {
                        const float s = kicks[i], nx = i + 1 < kicks.size() ? kicks[i + 1] : bar;
                        const int p = i == 0 ? root1 : (rnd.nextBool() ? scaleNote (key, mode, deg + 2, 1) : fifth1);
                        addB (s, (nx - s) + 0.08f, p, i == 0 ? 112 : 100);
                    }
                    break;
                case bsTriplet:
                    addB (0, 1.2f, root1, 112);
                    for (int k = 0; k < 3; ++k) addB (bar - 1.0f + k / 3.0f, 0.3f, k == 2 ? root1 + 12 : root1, 98);
                    break;
                case bsReese:
                    addB (0, bar * 0.5f + 0.05f, root1, 104); addB (bar * 0.5f, bar * 0.5f - 0.05f, rnd.nextBool() ? fifth1 : root1, 96);
                    break;
                case bsFunk:
                    for (float s0 : { 0.0f, 0.5f, 0.75f, 1.5f, 2.0f, 2.25f, 3.0f, 3.5f, 3.75f }) if (s0 * bar / 4 < bar)
                        addB (s0 * bar / 4, 0.16f, (s0 == 0.75f || s0 == 2.25f || s0 == 3.75f) ? root1 + 12 : s0 == 3.0f ? fifth1 : root1, (s0 == 0.75f || s0 == 2.25f) ? 112 : 94);
                    break;
                case bsLock: case bs808:
                    for (size_t i = 0; i < kicks.size(); ++i)
                    {
                        const float s = kicks[i], nx = i + 1 < kicks.size() ? kicks[i + 1] : bar;
                        int p = root1;
                        if (bassSt == bs808 && i > 0 && rnd.nextFloat() < 0.25f) p = root1 + 12;
                        if (bassSt == bsLock && i > 0 && rnd.nextFloat() < 0.2f) p = fifth1;
                        addB (s, juce::jmax (0.25f, (nx - s) * (bassSt == bs808 ? 1.0f : 0.85f)), p, i == 0 ? 112 : 98);
                    }
                    break;
                case bsOffbeat:
                    for (float s = 0.5f; s < bar; s += 1.0f) addB (s, 0.3f, rnd.nextFloat() < 0.2f ? root1 + 12 : root1, 104);
                    break;
                case bsLog:
                {
                    static const float pat[][6] = { { 0.75f, 1.5f, 2.25f, 3.0f, 3.5f, -1 }, { 0.5f, 1.25f, 2.0f, 2.75f, 3.5f, -1 }, { 0.75f, 1.75f, 2.5f, 3.25f, -1, -1 } };
                    const auto& pp = pat[(gp.seed + b) % 3];
                    for (float s : pp) if (s >= 0) addB (s * bar / 4, 0.22f, rnd.nextFloat() < 0.3f ? fifth1 : root1, 110);
                    break;
                }
                case bsDembow:
                    for (float s : { 0.0f, 0.75f, 1.5f, 2.0f, 2.75f, 3.5f }) if (s < bar) addB (s, 0.4f, s == 2.0f ? fifth1 : root1, s == 0 ? 112 : 96);
                    break;
                case bsWalk:
                {
                    const int nxt = scaleNote (key, mode, prog[(b + 1) % juce::jlimit (1, maxProg, gp.bars)], 2);
                    const int walk[4] = { root1, scaleNote (key, mode, deg + 2, 2), fifth1, nxt + (rnd.nextBool() ? 1 : -1) };
                    for (int i = 0; i < bpb && i < 4; ++i) addB ((float) i, 0.9f, walk[i], i == 0 ? 108 : 92);
                    break;
                }
                case bsOctave:   // disko / synthwave: 1/8 oktava
                    for (float s = 0; s < bar - 1e-3f; s += 0.5f) addB (s, 0.34f, ((int) (s * 2) % 2) ? root1 + 12 : root1, ((int) (s * 2) % 2) ? 92 : 110);
                    break;
                case bsTumbao:
                {
                    const int nxt = scaleNote (key, mode, prog[(b + 1) % juce::jlimit (1, maxProg, gp.bars)], 2);
                    addB (0, 1.4f, root1, 104); addB (1.5f, 1.4f, fifth1, 96); addB (3.0f, 1.0f, nxt, 100);
                    break;
                }
                default: break;
            }
            // ---- Pad: har takt bir akkord, ovoz yetaklash
            {
                auto v = voiceLead (full, prevPad, 52, 79); prevPad = v;
                if (part == pChorus) v.push_back (v.front() + 12);
                for (auto p : v) N[lPad].push_back ({ t0, bar - 0.05f, p, part == pChorus ? 86 : 74 });
            }
            // ---- Keys
            {
                auto v = voiceLead (chordTones (key, mode, deg, 4, G.sevenths), prevKeys, 57, 84); prevKeys = v;
                std::vector<std::pair<float, float>> hits;
                switch (G.keys)
                {
                    case ksOffbeat: for (float s = 0.5f; s < bar; s += 1.0f) hits.push_back ({ s, 0.22f }); break;
                    case ksLofi:    hits = { { 0, 1.4f }, { 1.5f, 0.9f }, { 2.5f, 1.4f } }; break;
                    case ksBlock:   hits = { { 0, bar * 0.5f - 0.1f }, { bar * 0.5f, bar * 0.5f - 0.1f } }; break;
                    case ksMontuno: for (float s = 0; s < bar; s += 0.5f) if (rnd.nextFloat() < 0.7f || s == 0) hits.push_back ({ s, 0.3f }); break;
                    case ksTriol:   for (float bt = 0; bt < bar - 1e-3f; bt += 2.0f) for (float o : { 0.0f, 1.0f, 4.0f / 3.0f }) hits.push_back ({ bt + o, o == 0 ? 0.6f : 0.28f }); break;
                    default: break;
                }
                for (auto [s, l] : hits) if (s < bar) for (auto p : v) N[lKeys].push_back ({ t0 + s, juce::jmin (l, bar - s), p, 80 + rnd.nextInt (16) });
            }
            // ---- Pluck: ARP bankidagi akkord o'ynash usuli yoki hat ritmida, akkord tovushlari aylanib
            if (isChordArp (gp.arp))
            {
                auto v = voiceLead (full, prevChord, 60, 86); prevChord = v;
                chordBar (gp.arp, v, t0, bar, rnd, N[lPluck]);
            }
            else
            {
                int k = rnd.nextInt (3);
                for (auto s : hats)
                {
                    if (rnd.nextFloat() < 0.25f) continue;
                    const int p = tri[(size_t) (k++ % 3)] + 24;
                    N[lPluck].push_back ({ t0 + s, 0.2f, p, 82 + rnd.nextInt (24) });
                }
            }
            // ---- Arp: ARP bankidan tanlangan usul yoki janrga mos (yuqoriga-pastga, 2 oktava)
            if (gp.arp > 0 && gp.arp < 100)
            {
                std::vector<int> c; for (auto p : tri) c.push_back (p + 12);
                arpBar (gp.arp, c, t0, bar, rnd, N[lArp]);
            }
            else
            {
                std::vector<int> seq;
                for (int o = 0; o < 2; ++o) for (auto p : tri) seq.push_back (p + 12 + o * 12);
                const int n = (int) seq.size();
                int idx = 0, dir = 1;
                for (float s = 0; s < bar - 1e-3f; s += G.arpRate)
                {
                    const bool beat = std::abs (s - std::round (s)) < 1e-3f;
                    N[lArp].push_back ({ t0 + s, G.arpRate * 0.8f, seq[(size_t) idx], beat ? 104 : 82 });
                    idx += dir; if (idx >= n - 1 || idx <= 0) dir = -dir; idx = juce::jlimit (0, n - 1, idx);
                }
            }
            // ---- Lead: faqat naqoratda; 2 taktlik motiv, 3-4 takt — javob (tonikada tugaydi)
            if (part == pChorus && (b % 2 == 0))
            {
                const auto& rh = leadRhythms[lr];
                for (int i = 0; i < 8; ++i)
                {
                    if (rh[i][0] < 0) break;
                    const float s = rh[i][0] * bar / 4, l = rh[i][1] * bar / 4;
                    const int barOf = (int) (s / bar);
                    const int dg = prog[(b + barOf) % juce::jlimit (1, maxProg, gp.bars)];
                    const bool strong = std::abs (s - std::round (s)) < 1e-3f;
                    int target;
                    if (b % 4 == 2 && i >= 5) target = scaleNote (key, mode, 0, 5);                       // javob — tonikaga
                    else if (strong) { const auto ct = chordTones (key, mode, dg, 5, false); target = ct[(size_t) rnd.nextInt (3)]; }
                    else target = leadPrev + (rnd.nextBool() ? 1 : -1) * (rnd.nextBool() ? 1 : 2);
                    // ladga moslash
                    int bestP = target, bestD = 99;
                    for (int dd = -14; dd <= 21; ++dd) { const int cand = scaleNote (key, mode, dd, 4); if (std::abs (cand - target) < bestD) { bestD = std::abs (cand - target); bestP = cand; } }
                    bestP = juce::jlimit (62, 88, bestP);
                    leadPrev = bestP;
                    N[lLead].push_back ({ t0 + s, l * 0.95f, bestP, strong ? 108 : 92 });
                }
            }
        }
        if (part != pChorus) { N[lLead].clear(); }
    }
    // loop uzunligidan chiqqan notalar kesiladi (1-2 taktli loop)
    {
        const float total = (float) juce::jlimit (1, 16, gp.bars) * bar;
        for (auto& part : song.notes) for (auto& L : part)
        {
            L.erase (std::remove_if (L.begin(), L.end(), [total] (const Note& n) { return n.start >= total - 1e-4f; }), L.end());
            for (auto& n : L) n.len = juce::jmin (n.len, total - n.start);
        }
    }
    return song;
}

// ---------------------------------------------------------------- ovoz dvigateli
inline const float defaultLevelDb[numLayers] = { 0.0f, -4.0f, -3.0f, -6.0f, -9.0f, -7.0f };
struct LayerRT
{
    int wave = wSaw, unison = 1, octave = 0; float detune = 0, sub = 0, noise = 0;
    float cutoff = 2000, reso = 0.1f, envAmt = 0, fDecay = 0.3f;
    float a = 0.005f, d = 0.3f, s = 0.7f, r = 0.2f, glide = 0, drive = 0, width = 0, fx = 0;
    float level = 0.7f, sidechain = 0; bool mute = false, solo = false, on = true, lock = true, groove = true, human = false, mono = false;
    int src = srcSynth, role = 0;                                  // manba; generator roli (-1 = qo'lda)
    std::shared_ptr<const juce::AudioBuffer<float>> smp;           // audio sample (src == srcSample)
    double smpRate = 48000; int root = 60; bool oneShot = false;
    float smpStart = 0, smpEnd = 1, fadeIn = 0.002f, fadeOut = 0.01f;   // tanlangan qism (0..1) va fade (soniya)
    FxParams fxp;                                                        // trek effektlari (Effect oynasi)
};

// audio sample'ning asosiy tonini aniqlash (NSDF avtokorrelyatsiya, 30..2000 Hz); -1 = aniqlanmadi
inline int detectRootNote (const juce::AudioBuffer<float>& b, double sr)
{
    const int N = b.getNumSamples(); if (N < 2048 || sr <= 0) return -1;
    const float* x = b.getReadPointer (0);
    float pk = 0; for (int i = 0; i < N; ++i) pk = juce::jmax (pk, std::abs (x[i]));
    if (pk < 1e-4f) return -1;
    int on = 0; while (on < N && std::abs (x[on]) < pk * 0.1f) ++on;
    const int W = juce::jmin (4096, (int) (sr * 0.09)), st = juce::jmin (N - W - 1, on + (int) (sr * 0.03));
    if (st < 0) return -1;
    const int minLag = juce::jmax (2, (int) (sr / 2000)), maxLag = juce::jmin (W / 2, (int) (sr / 30));
    std::vector<float> nsdf ((size_t) maxLag + 1, 0.0f);
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double ac = 0, m = 0;
        for (int i = 0; i < W - lag; ++i) { const float a = x[st + i], c = x[st + i + lag]; ac += a * c; m += a * a + c * c; }
        nsdf[(size_t) lag] = m > 1e-12 ? (float) (2 * ac / m) : 0.0f;
    }
    float best = 0; for (int lag = minLag; lag <= maxLag; ++lag) best = juce::jmax (best, nsdf[(size_t) lag]);
    if (best < 0.5f) return -1;
    for (int lag = minLag + 1; lag < maxLag; ++lag)
        if (nsdf[(size_t) lag] >= 0.88f * best && nsdf[(size_t) lag] >= nsdf[(size_t) lag - 1] && nsdf[(size_t) lag] >= nsdf[(size_t) lag + 1])
        {
            const float a = nsdf[(size_t) lag - 1], c = nsdf[(size_t) lag], d = nsdf[(size_t) lag + 1];
            const float den = a - 2 * c + d; const double fl = lag + (std::abs (den) > 1e-9f ? 0.5 * (a - d) / den : 0.0);
            const double f = sr / fl;
            return juce::jlimit (12, 120, juce::roundToInt (69 + 12 * std::log2 (f / 440.0)));
        }
    return -1;
}

class Engine
{
public:
    void prepare (double sr, int maxBlock = 4096)
    {
        rate = sr; for (auto& v : voices) v.active = false; duckState = 0; duckK = (float) std::exp (-1.0 / (0.16 * sr));
        cap = juce::jmax (512, maxBlock);
        for (int l = 0; l < maxLayers; ++l) { tfx[(size_t) l].prepare (sr, cap); tb[(size_t) l][0].assign ((size_t) cap, 0.0f); tb[(size_t) l][1].assign ((size_t) cap, 0.0f); fxOn[l] = false; }
    }
    // blok boshida: qaysi treklarda effekt bor (ularning ovozi alohida buferga yig'iladi)
    void beginBlock (const LayerRT* layers, int count, double bpmNow, int n)
    {
        bpm = bpmNow; blockN = juce::jmin (n, cap);
        for (int l = 0; l < maxLayers; ++l)
        {
            const bool on = layers != nullptr && l < count && (layers[l].fxp.any() || insOn[l]);
            if (on) { fxP[l] = layers[l].fxp; std::fill_n (tb[(size_t) l][0].data(), blockN, 0.0f); std::fill_n (tb[(size_t) l][1].data(), blockN, 0.0f); }
            if (fxOn[l] && ! on) tfx[(size_t) l].reset();
            fxOn[l] = on;
        }
    }
    // VST effekt insertlari: trek ovozi alohida buferda yig'ilib, AZ effektlaridan oldin plaginlardan o'tadi
    bool insOn[maxLayers] {};
    std::function<void (int, float*, float*, int)> runInsert;
    float* trackL (int l) { return fxOn[l] ? tb[(size_t) l][0].data() : nullptr; }
    float* trackR (int l) { return fxOn[l] ? tb[(size_t) l][1].data() : nullptr; }
    void allOff() { for (auto& v : voices) if (v.active) v.release = true; }
    void kick (int offset) { kickAt = juce::jmin (kickAt < 0 ? offset : kickAt, offset); }
    void noteOn (int layer, const LayerRT& L, int pitch, int vel, int offset, double durSamples)
    {
        Voice* v = nullptr;
        if (L.mono)
            for (auto& x : voices) if (x.active && ! x.release && x.layer == layer) { v = &x; break; }
        const bool legato = v != nullptr;
        if (v == nullptr) for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr) { v = &voices[(size_t) (steal++ % voices.size())]; }
        const double f = 440.0 * std::pow (2.0, (pitch + 12 * L.octave - 69) / 12.0);
        v->target = f;
        if (! legato || L.glide <= 0.0005f) v->freq = f;
        v->glideK = L.glide > 0.0005f ? (float) std::exp (-1.0 / (L.glide * rate)) : 0.0f;
        v->L = L; v->layer = layer; v->pitch = pitch; v->vel = vel / 127.0f; v->delay = offset; v->gate = L.smp != nullptr && L.oneShot ? -1.0 : durSamples; v->age = 0;
        v->release = false; v->active = true;
        if (! legato)
        {
            v->env = 0; v->stage = 0; v->fenv = 1; v->fmIdx = 1;
            for (int i = 0; i < 7; ++i) v->ph[i] = rndf.nextFloat();
            v->subPh = 0; v->s1[0] = v->s1[1] = v->s2[0] = v->s2[1] = 0;
            v->spos = L.smp != nullptr ? (double) L.smpStart * L.smp->getNumSamples() : 0.0;
            v->sStart = v->spos;
        }
    }
    // jonli chalish (MIDI klaviatura): tugma qo'yib yuborilganda nota tugaydi
    void noteOff (int layer, int pitch, int offset)
    {
        for (auto& v : voices)
            if (v.active && ! v.release && v.layer == layer && v.pitch == pitch && v.gate > 0)
                v.gate = juce::jmax (1.0, v.age + juce::jmax (0, offset - juce::jmax (0, v.delay)));
    }
    // L/R: quruq chiqish, FL/FR: reverb'ga yuborish
    void render (float* L, float* R, float* FL, float* FR, int n)
    {
        const int kAt = kickAt; kickAt = -1;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const auto& P = v.L;
            const float atkInc = 1.0f / juce::jmax (1.0f, P.a * (float) rate);
            const float decK = (float) std::exp (-1.0 / juce::jmax (1.0, P.d * rate * 0.3));
            const float relK = (float) std::exp (-1.0 / juce::jmax (1.0, P.r * rate * 0.3));
            const float fK = (float) std::exp (-1.0 / juce::jmax (1.0, P.fDecay * rate * 0.3));
            const float q = 1.0f / (0.5f + P.reso * P.reso * 9.0f);
            const int U = juce::jlimit (1, 7, P.unison);
            float dur = 1.0f / U;
            float panL[7], panR[7], det[7];
            for (int i = 0; i < U; ++i)
            {
                const float sp = U == 1 ? 0.0f : (i / (float) (U - 1)) * 2.0f - 1.0f;
                det[i] = std::pow (2.0f, sp * P.detune * 0.5f / 12.0f);
                const float pan = sp * P.width;
                panL[i] = std::cos ((pan + 1) * 0.7853982f); panR[i] = std::sin ((pan + 1) * 0.7853982f);
            }
            const float g = v.vel * P.level * 0.22f;
            float duck = duckState, vpk = 0;
            for (int i = juce::jmax (0, v.delay); i < n; ++i)
            {
                // glide
                if (v.glideK > 0) v.freq = v.target + (v.freq - v.target) * v.glideK; else v.freq = v.target;
                // envelope
                if (v.gate >= 0 && v.age >= v.gate && ! v.release) v.release = true;
                if (v.release) { v.env *= relK; if (v.env < 1e-4f) { v.active = false; break; } }
                else if (v.stage == 0) { v.env += atkInc; if (v.env >= 1) { v.env = 1; v.stage = 1; } }
                else v.env = P.s + (v.env - P.s) * decK;
                v.fenv *= fK; v.fmIdx *= 0.99993f;
                // osc
                float l = 0, r = 0;
                const double inc = v.freq / rate;
                if (P.smp != nullptr)
                {   // audio sample: nota balandligiga qarab tezlik
                    const auto& sb = *P.smp; const int SN = sb.getNumSamples();
                    const double endPos = juce::jlimit (v.sStart + 2.0, (double) SN - 1.0, (double) P.smpEnd * SN);
                    const int ip = (int) v.spos;
                    if (ip + 1 >= SN || v.spos >= endPos) { v.active = false; break; }
                    const float fr = (float) (v.spos - ip);
                    const float* c0 = sb.getReadPointer (0); const float* c1 = sb.getReadPointer (juce::jmin (1, sb.getNumChannels() - 1));
                    // fade in / fade out (tanlangan qism chetlarida yumshoq kirish va chiqish — chertish bo'lmaydi)
                    const double fi = juce::jmax (1.0, (double) P.fadeIn * P.smpRate), fo = juce::jmax (1.0, (double) P.fadeOut * P.smpRate);
                    const float fg = (float) juce::jmin (1.0, (v.spos - v.sStart) / fi) * (float) juce::jmin (1.0, (endPos - v.spos) / fo);
                    l = (c0[ip] + (c0[ip + 1] - c0[ip]) * fr) * 4.5f * fg; r = (c1[ip] + (c1[ip + 1] - c1[ip]) * fr) * 4.5f * fg;
                    v.spos += P.smpRate / rate * v.freq / (440.0 * std::pow (2.0, (P.root - 69) / 12.0));
                }
                else if (P.wave == wString)
                {   // Karplus-Strong tor: yumshoq barmoq chertishi, ipak torning tez so'nadigan yuqori garmonikalari
                    if (v.age == 0)
                    {
                        const double f0 = juce::jlimit (20.0, rate / 8.0, v.freq);
                        v.kDelay = (float) juce::jlimit (2.0, 4000.0, rate / f0 - 0.5);
                        const int N = (int) v.kDelay + 3;
                        const float midi = 69.0f + 12.0f * std::log2 ((float) f0 / 440.0f);
                        const float t60 = juce::jmap (juce::jlimit (45.0f, 81.0f, midi), 45.0f, 81.0f, 4.2f, 1.9f);
                        v.kG = std::pow (10.0f, -3.0f / (t60 * (float) f0));
                        v.kB = 1.0f - juce::jmap (juce::jlimit (45.0f, 81.0f, midi), 45.0f, 81.0f, 0.30f, 0.55f) * (0.8f + 0.2f * v.vel);
                        // qo'zg'atish: past chastotali shovqin + chertish nuqtasi (torning 1/7 qismi)
                        float lp = 0; const float lk = juce::jlimit (0.05f, 0.95f, (float) ((2500.0 + 3000.0 * v.vel) / rate * 6.0));
                        std::array<float, 4096>& kb = v.kb; kb.fill (0);
                        for (int j = 0; j < N; ++j) { lp += lk * ((rndf.nextFloat() * 2 - 1) - lp); kb[(size_t) j] = lp; }
                        const int d = juce::jmax (1, (int) (0.14f * (float) N));
                        for (int j = N - 1; j >= d; --j) kb[(size_t) j] -= 0.45f * kb[(size_t) (j - d)];
                        v.kw = N; v.kPrev = 0; v.kBody = 0;
                    }
                    auto& kb = v.kb;
                    const float rp = (float) v.kw - v.kDelay;
                    const int r0 = (int) std::floor (rp); const float fr = rp - (float) r0;
                    const float a0 = kb[(size_t) (r0 & 4095)], a1 = kb[(size_t) ((r0 + 1) & 4095)];
                    const float y = a0 + (a1 - a0) * fr;
                    kb[(size_t) (v.kw & 4095)] = v.kG * ((1.0f - v.kB) * y + v.kB * v.kPrev);
                    v.kPrev = y; ++v.kw;
                    v.kBody += 0.02f * (y - v.kBody);                       // korpusning past rezonansi
                    const float o = (y + 0.6f * v.kBody) * 2.2f;
                    l = o; r = o * 0.97f;
                }
                else
                {
                for (int u = 0; u < U; ++u)
                {
                    const double dt = inc * det[u];
                    double& ph = v.ph[u];
                    float s;
                    switch (P.wave)
                    {
                        case wSquare: s = (ph < 0.5 ? 1.0f : -1.0f) + blep (ph, dt) - blep (std::fmod (ph + 0.5, 1.0), dt); break;
                        case wSine:   s = std::sin ((float) ph * 6.2831853f); break;
                        case wTri:    s = (float) (4.0 * std::abs (ph - 0.5) - 1.0); break;
                        case wBell:   s = std::sin ((float) ph * 6.2831853f + v.fmIdx * 2.2f * std::sin ((float) ph * 6.2831853f * 3.5f)); break;
                        case wOrgan:  s = 0.6f * std::sin ((float) ph * 6.2831853f) + 0.3f * std::sin ((float) ph * 12.566371f) + 0.2f * std::sin ((float) ph * 18.849556f); break;
                        default:      s = (float) (2.0 * ph - 1.0) - blep (ph, dt); break;   // saw / supersaw
                    }
                    ph += dt; if (ph >= 1.0) ph -= 1.0;
                    l += s * panL[u]; r += s * panR[u];
                }
                l *= dur * 1.4f; r *= dur * 1.4f;
                }
                if (P.sub > 0) { const float sb = std::sin ((float) v.subPh * 6.2831853f) * P.sub; v.subPh += inc * 0.5; if (v.subPh >= 1) v.subPh -= 1; l += sb; r += sb; }
                if (P.noise > 0) { const float nz = (rndf.nextFloat() * 2 - 1) * P.noise; l += nz; r += nz; }
                // filtr (2-qutbli SVF LP), envelope bilan
                const float fc = juce::jlimit (30.0f, (float) rate * 0.45f, P.cutoff * std::pow (2.0f, P.envAmt * v.fenv) * (0.6f + 0.4f * v.vel));
                const float gg = std::tan (3.1415927f * fc / (float) rate);
                const float a1 = 1.0f / (1.0f + gg * (gg + q)), a2 = gg * a1, a3 = gg * a2;
                auto svf = [&] (float x, int ch)
                {
                    const float v3 = x - v.s2[ch], v1 = a1 * v.s1[ch] + a2 * v3, v2 = v.s2[ch] + a2 * v.s1[ch] + a3 * v3;
                    v.s1[ch] = 2 * v1 - v.s1[ch]; v.s2[ch] = 2 * v2 - v.s2[ch];
                    return v2;
                };
                if (P.smp == nullptr || P.cutoff < 13900.0f) { l = svf (l, 0); r = svf (r, 1); }
                if (P.drive > 0.001f) { const float dg = 1 + P.drive * 5; l = std::tanh (l * dg) / std::sqrt (dg); r = std::tanh (r * dg) / std::sqrt (dg); }
                // sidechain
                if (kAt >= 0 && i == kAt) duck = 1.0f;
                const float sc = 1.0f - P.sidechain * duck * 0.9f;
                duck *= duckK;
                const float e = v.env * g * sc;
                if (fxOn[v.layer] && i < blockN) { tb[(size_t) v.layer][0][(size_t) i] += l * e; tb[(size_t) v.layer][1][(size_t) i] += r * e; }
                else { L[i] += l * e; R[i] += r * e; }
                vpk = juce::jmax (vpk, std::abs (l * e));
                if (P.fx > 0) { FL[i] += l * e * P.fx; FR[i] += r * e * P.fx; }
                v.age += 1;
                if (! std::isfinite (v.s1[0]) || ! std::isfinite (v.s2[1])) { v.active = false; break; }
            }
            v.delay = juce::jmax (0, v.delay - n);
            peaks[v.layer] = juce::jmax (peaks[v.layer], vpk);
        }
        for (int l = 0; l < maxLayers; ++l) { layerPeak[l] = juce::jmax (peaks[l], layerPeak[l].load() * 0.9f); peaks[l] = 0; }
        // trek effektlari: zanjirdan o'tkazib asosiy chiqishga qo'shiladi (reverb/delay dumi ovoz tugagach ham chalinadi)
        const int m = juce::jmin (n, blockN);
        for (int l = 0; l < maxLayers; ++l)
            if (fxOn[l])
            {
                auto* a = tb[(size_t) l][0].data(); auto* b = tb[(size_t) l][1].data();
                if (insOn[l] && runInsert) runInsert (l, a, b, m);
                if (fxP[l].any()) tfx[(size_t) l].process (a, b, m, fxP[l], bpm);
                juce::FloatVectorOperations::add (L, a, m); juce::FloatVectorOperations::add (R, b, m);
            }
        // umumiy sidechain holati (kick bo'lmasa ham so'nadi)
        if (kAt >= 0) duckState = std::pow (duckK, (float) (n - kAt));
        else duckState *= std::pow (duckK, (float) n);
    }
    std::atomic<float> layerPeak[maxLayers] {};
    int pendingKick() const { return kickAt; }
    double sampleRate() const { return rate; }
    float duckCoeff() const { return duckK; }
private:
    static float blep (double t, double dt)
    {
        if (dt <= 0) return 0;
        if (t < dt) { const double x = t / dt; return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0;
    }
    struct Voice
    {
        bool active = false, release = false; int layer = 0, delay = 0, stage = 0, pitch = -1;
        double freq = 440, target = 440, ph[7] {}, subPh = 0, gate = -1, age = 0, spos = 0, sStart = 0; float glideK = 0;
        float env = 0, fenv = 1, fmIdx = 1, vel = 1, s1[2] {}, s2[2] {};
        std::array<float, 4096> kb {}; int kw = 0; float kPrev = 0, kG = 0.999f, kB = 0.4f, kDelay = 100, kBody = 0;   // tor modeli
        LayerRT L;
    };
    std::array<Voice, 40> voices; unsigned steal = 0;
    double rate = 48000; float duckState = 0, duckK = 0.999f, peaks[maxLayers] {}; int kickAt = -1;
    std::array<TrackFx, maxLayers> tfx; std::array<std::array<std::vector<float>, 2>, maxLayers> tb;
    FxParams fxP[maxLayers]; bool fxOn[maxLayers] {}; int cap = 4096, blockN = 0; double bpm = 120;
    juce::Random rndf;
};

// audio oqimi uchun synth holati
struct Snap
{
    LayerRT layers[maxLayers];
    NoteList notes[numParts][maxLayers];
    bool anySolo = false, songMode = false, enabled = true; int preview = 1, bpb = 4, count = numLayers, bars = loopBars; float swing = 0;
};
} // namespace synth
} // namespace az
