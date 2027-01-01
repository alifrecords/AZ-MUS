// =============================================================================
//  AZ-LOOPS — AZ BEAT ichidagi onlayn loop va percussion kutubxonasi
//  · katalog: AZ BEATS bilan bir xil onlayn kutubxona (catalog.json + audio fayllar), oflayn kesh
//  · loop AZ BEAT tempiga sifatli time-stretch bilan cho'ziladi, takt boshiga sinxron chaladi
//  · avto ½ / 2×: 65 BPM loop 130 BPM beatga double-time bo'lib tushadi (cho'zish minimal)
//  · tonallik AZ SYNTH tonalligiga moslanadi (ixtiyoriy)
//  · uslubga moslik: tempo, metr (to'g'ri / triol his), janr — ro'yxat shunga qarab saralanadi
//  · 4 ta loop treki: hajm, M / S, pitch; holat DAW loyihasi bilan saqlanadi
//  · DEMO: hammasini tinglash, "Bepul" looplar cheksiz, boshqa looplardan katalogdagi limit (10) tagacha
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include "AzService.h"
#include "AzGate.h"
#include "signalsmith-stretch/signalsmith-stretch.h"
#include "BeatFx.h"        // AZ SYNTH effektlari (Saturation, Doubler, Chorus, Phaser, Delay, Reverb) — loop treklarida ham
#include <set>
#include <map>
#include <complex>

namespace azloops
{
using namespace juce;

// ----------------------------------------------------------------------------- katalog elementi
struct Item
{
    String id, name, file, category, genre, key, added, pack;
    StringArray tags;
    double bpm = 0.0;          // 0 = one-shot
    int bars = 0, order = 0;
    bool isFree = false, isDemo = false, isNew = false, isEarly = false;
    int64 size = 0;
    bool hasLoudness = false;
    float lufs = 0.0f, tp = 0.0f;
    bool isLoop() const { return bpm > 0.0; }
    // miksdagi boshlang'ich daraja: ~-16 LUFS, -1 dBTP dan oshmaydi
    float levelDb() const
    {
        if (! hasLoudness || lufs < -60.0f) return -3.0f;
        return jlimit (-15.0f, 9.0f, jmin (-16.0f - lufs, -1.0f - tp));
    }
};
struct Pack { String id, name, description, genre, cover; bool isFree = false; int count = 0; };

inline File baseDir()
{
    auto d = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Azimxodjayev Music").getChildFile ("AZ BEAT").getChildFile ("Loops");
    d.createDirectory();
    return d;
}

inline int keyIndex (const String& key, bool& minor);
inline String keyName (int idx, bool minor);
// ----------------------------------------------------------------------------- katalog (onlayn + kesh)
class Catalog : public ChangeBroadcaster
{
public:
    static constexpr const char* url = "https://raw.githubusercontent.com/alifrecords/AZ-Beats/main/library/catalog.json";

    Catalog() { loadCache(); loadFeel(); loadUserDirs(); }
    ~Catalog() override { alive.reset(); pool.removeAllJobs (true, 20000); }

    void refresh()
    {
        if (loading.exchange (true)) return;
        { const ScopedLock sl (lock); status = String::fromUTF8 ("Yuklanmoqda..."); }
        sendChangeMessage();
        pool.addJob ([this]
        {
            URL u (String (url) + "?t=" + String (Time::currentTimeMillis() / 60000));
            int code = 0; String text;
            if (auto s = u.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress).withConnectionTimeoutMs (15000).withStatusCode (&code)))
                text = s->readEntireStreamAsString();
            const bool ok = (code == 0 || code == 200) && text.isNotEmpty() && parse (text);
            if (ok)
            {
                baseDir().getChildFile ("catalog_cache.json").replaceWithText (text);
                baseDir().getChildFile ("catalog_cache.sig").replaceWithText (azsvc::seal ("loops|" + text));
            }
            {
                const ScopedLock sl (lock);
                status = ok ? String::fromUTF8 ("Onlayn: ") + String (items.size()) + String::fromUTF8 (" ta loop va sample")
                            : items.isEmpty() ? String::fromUTF8 ("Internet yo'q yoki kutubxona topilmadi")
                                              : String::fromUTF8 ("Oflayn rejim: ") + String (items.size()) + String::fromUTF8 (" ta (keshdan)");
            }
            loading = false;
            MessageManager::callAsync ([this, w = std::weak_ptr<bool> (alive)] { if (w.lock()) sendChangeMessage(); });
        });
    }
    bool isLoading() const { return loading.load(); }
    String getStatus() const { const ScopedLock sl (lock); return status; }
    Array<Item> getItems() const { const ScopedLock sl (lock); auto a = items; a.addArray (userItems); return a; }
    Array<Pack> getPacks() const { const ScopedLock sl (lock); return packs; }
    int freeLimit() const { const ScopedLock sl (lock); return limit; }
    bool find (const String& id, Item& out) const
    {
        const ScopedLock sl (lock);
        for (auto& it : items) if (it.id == id) { out = it; return true; }
        for (auto& it : userItems) if (it.id == id) { out = it; return true; }
        return false;
    }
    // ---- foydalanuvchining o'z papkalari (kompyuter / telefon): ichidagi loop va samplelar shu ro'yxatga qo'shiladi
    static constexpr const char* localPrefix = "local:";
    StringArray getUserDirs() const { const ScopedLock sl (lock); return userDirs; }
    bool isScanning() const { return scanning.load() > 0; }
    void addUserDir (const File& d)
    {
        if (! d.isDirectory()) return;
        { const ScopedLock sl (lock); if (userDirs.contains (d.getFullPathName())) return; userDirs.add (d.getFullPathName()); }
        saveUserDirs(); scanDir (d);
    }
    void removeUserDir (const String& path)
    {
        { const ScopedLock sl (lock); userDirs.removeString (path); const auto tag = "user:" + path;
          for (int i = userItems.size(); --i >= 0;) if (userItems.getReference (i).pack == tag) userItems.remove (i); }
        saveUserDirs(); sendChangeMessage();
    }
    void rescanUserDirs() { for (auto& d : getUserDirs()) scanDir (File (d)); }
    // fayl nomidan BPM va tonallik: "Dutar Loop 117bpm Cm.wav", "AZ_90_F#min_perc.wav"
    static void parseName (const String& nameIn, double& bpm, String& key)
    {
        bpm = 0; key = {};
        const auto name = nameIn.replaceCharacters ("_-.()[]", "       ");
        StringArray tk; tk.addTokens (name, " ", ""); tk.removeEmptyStrings();
        for (int i = 0; i < tk.size() && bpm <= 0; ++i)
        {
            auto t = tk[i].toLowerCase();
            if (t.endsWith ("bpm")) t = t.dropLastCharacters (3);
            else if (i + 1 < tk.size() && tk[i + 1].equalsIgnoreCase ("bpm")) {}
            else if (! t.containsOnly ("0123456789")) continue;
            if (t.containsOnly ("0123456789.") && t.isNotEmpty()) { const double v = t.getDoubleValue(); if (v >= 60 && v <= 200) bpm = v; }
        }
        for (int i = 0; i < tk.size() && key.isEmpty(); ++i)
        {
            auto t = tk[i];
            if (t.isEmpty() || t[0] < 'A' || t[0] > 'G') continue;
            String root = t.substring (0, 1); int k = 1;
            if (t.length() > 1 && (t[1] == '#' || t[1] == 'b')) { root += t.substring (1, 2); k = 2; }
            auto rest = t.substring (k).toLowerCase();
            const auto next = i + 1 < tk.size() ? tk[i + 1].toLowerCase() : String();
            bool minor = false, ok = false;
            if (rest == "m" || rest == "min" || rest == "minor") { minor = true; ok = true; }
            else if (rest == "maj" || rest == "major") ok = true;
            else if (rest.isEmpty() && (next == "minor" || next == "min")) { minor = true; ok = true; }
            else if (rest.isEmpty() && (next == "major" || next == "maj")) ok = true;
            else if (rest.isEmpty() && k == 2) ok = true;   // "F#", "Bb"
            if (ok) { bool mi = false; const int idx = keyIndex (root, mi); if (idx >= 0) key = keyName (idx, minor); }
        }
    }
    void scanDir (const File& dir)
    {
        ++scanning; sendChangeMessage();
        pool.addJob ([this, dir, w = std::weak_ptr<bool> (alive)]
        {
            AudioFormatManager fm; fm.registerBasicFormats();
            Array<Item> found;
            const auto tag = "user:" + dir.getFullPathName();
            int n = 0;
            for (const auto& e : RangedDirectoryIterator (dir, true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg", File::findFiles))
            {
                if (w.expired() || ++n > 4000) break;
                const auto f = e.getFile();
                std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
                if (r == nullptr || r->sampleRate <= 0) continue;
                const double secs = (double) r->lengthInSamples / r->sampleRate;
                Item it;
                it.id = "user:" + String::toHexString (f.getFullPathName().hashCode64());
                it.name = f.getFileNameWithoutExtension();
                it.file = String (localPrefix) + f.getFullPathName();
                it.pack = tag; it.isFree = true; it.size = f.getSize();
                it.category = f.getParentDirectory() == dir ? dir.getFileName() : f.getParentDirectory().getFileName();
                parseName (it.name, it.bpm, it.key);
                if (it.bpm <= 0 && secs >= 1.6)   // BPM nomda yo'q: uzunlikdan (2/4/8/16 takt, 4/4) eng tabiiy tempo
                {
                    const double cands[] = { 1, 2, 4, 8, 16 }; double best = 0, bestErr = 1e9;
                    for (auto b : cands) { const double bpm = b * 4 * 60.0 / secs; const double err = bpm < 70 || bpm > 180 ? 1e6 : std::abs (bpm - 110); if (err < bestErr) { bestErr = err; best = bpm; } }
                    if (best > 0) it.bpm = std::round (best * 10) / 10;
                }
                if (it.bpm > 0) { const double bars = secs * it.bpm / 240.0; if (std::abs (bars - std::round (bars)) < 0.08 && std::round (bars) >= 1) it.bars = (int) std::round (bars); }
                const auto low = (f.getFullPathName()).toLowerCase();
                it.genre = low.contains ("perc") || low.contains ("drum") || low.contains ("kick") || low.contains ("hat") || low.contains ("snare") ? "Perkussiya" : String();
                found.add (it);
            }
            MessageManager::callAsync ([this, found, tag, w]
            {
                if (w.expired()) return;
                { const ScopedLock sl (lock);
                  for (int i = userItems.size(); --i >= 0;) if (userItems.getReference (i).pack == tag) userItems.remove (i);
                  userItems.addArray (found); }
                --scanning;
                sendChangeMessage();
            });
        });
    }
    StringArray categories() const
    {
        const ScopedLock sl (lock); StringArray c;
        for (auto& it : items) if (it.category.isNotEmpty()) c.addIfNotAlreadyThere (it.category);
        return c;
    }
    StringArray genres() const
    {
        const ScopedLock sl (lock); StringArray c;
        for (auto& it : items) if (it.genre.isNotEmpty()) c.addIfNotAlreadyThere (it.genre);
        c.sort (true); return c;
    }

    File localFileFor (const Item& it) const
    {
        if (it.file.startsWith (localPrefix)) return File (it.file.substring ((int) strlen (localPrefix)));
        auto ext = it.file.fromLastOccurrenceOf (".", true, false);
        if (ext.isEmpty()) ext = ".wav";
        auto d = baseDir().getChildFile ("Files"); d.createDirectory();
        return d.getChildFile (File::createLegalFileName (it.id) + ext);
    }
    bool isCached (const Item& it) const { auto f = localFileFor (it); if (it.file.startsWith (localPrefix)) return f.existsAsFile(); return f.existsAsFile() && (it.size <= 0 || f.getSize() == it.size); }
    void ensureLocal (const Item& it, std::function<void (File)> done)
    {
        if (isCached (it)) { done (localFileFor (it)); return; }
        download (resolve (it.file), localFileFor (it), std::move (done));
    }

    // ritm hissi (0 = to'g'ri 1/16, 1 = triol / shuffle), audio tahlilidan; -1 = noma'lum
    float feel (const String& id) const { const ScopedLock sl (lock); auto i = feels.find (id); return i == feels.end() ? -1.0f : i->second; }
    void setFeel (const String& id, float f)
    {
        { const ScopedLock sl (lock); feels[id] = f; }
        saveFeel();
    }

    bool parse (const String& text)
    {
        auto json = JSON::parse (text);
        auto* arr = json["items"].getArray();
        if (arr == nullptr) return false;
        Array<Item> parsed;
        for (auto& v : *arr)
        {
            Item it;
            it.id = v["id"].toString(); it.name = v["name"].toString(); it.file = v["file"].toString();
            it.category = v["category"].toString(); it.genre = v["genre"].toString(); it.key = v["key"].toString();
            it.added = v["added"].toString(); it.pack = v["pack"].toString();
            it.bpm = (double) v["bpm"]; it.bars = (int) v["bars"]; it.order = (int) v["order"];
            it.isFree = (bool) v["free"]; it.isDemo = (bool) v["demo"]; it.size = (int64) v["size"];
            if (v.hasProperty ("lufs") && ! v["lufs"].isVoid())
            {
                it.hasLoudness = true; it.lufs = (float) (double) v["lufs"];
                it.tp = v.hasProperty ("tp") ? (float) (double) v["tp"] : -1.0f;
            }
            it.isNew = recent (it.added, 14.0);
            it.isEarly = ! it.isFree && recent (it.added, 3.0);
            if (auto* t = v["tags"].getArray()) for (auto& x : *t) it.tags.add (x.toString());
            if (it.id.isNotEmpty() && it.file.isNotEmpty()) parsed.add (it);
        }
        Array<Pack> pk;
        if (auto* parr = json["packs"].getArray())
            for (auto& v : *parr)
            {
                Pack p; p.id = v["id"].toString(); p.name = v["name"].toString(); p.description = v["description"].toString();
                p.genre = v["genre"].toString(); p.cover = v["cover"].toString(); p.isFree = (bool) v["free"]; p.count = (int) v["count"];
                if (p.id.isNotEmpty()) pk.add (p);
            }
        bool ordered = ! parsed.isEmpty();
        for (auto& it : parsed) ordered = ordered && it.order > 0;
        std::stable_sort (parsed.begin(), parsed.end(), [ordered] (const Item& a, const Item& b)
        {
            if (ordered) return a.order < b.order;
            if (a.added != b.added) return a.added > b.added;
            return a.name < b.name;
        });
        const ScopedLock sl (lock);
        items = parsed; packs = pk;
        limit = json.hasProperty ("freeLimit") ? (int) json["freeLimit"] : 10;
        return true;
    }

private:
    static bool recent (const String& ymd, double days)
    {
        if (ymd.length() < 10) return false;
        Time t (ymd.substring (0, 4).getIntValue(), ymd.substring (5, 7).getIntValue() - 1, ymd.substring (8, 10).getIntValue(), 0, 0);
        return (Time::getCurrentTime() - t).inDays() <= days;
    }
    void loadCache()
    {
        auto f = baseDir().getChildFile ("catalog_cache.json"), s = baseDir().getChildFile ("catalog_cache.sig");
        if (! f.existsAsFile() || ! s.existsAsFile()) return;
        auto text = f.loadFileAsString();
        // tahrirlangan kesh (masalan hamma loop "bepul" qilingan) inobatga olinmaydi
        if (azsvc::seal ("loops|" + text) == s.loadFileAsString().trim() && parse (text))
        { const ScopedLock sl (lock); status = String::fromUTF8 ("Oflayn kesh: ") + String (items.size()) + " ta"; }
    }
    static File userDirsFile() { return baseDir().getChildFile ("user_folders.json"); }
    void loadUserDirs()
    {
        auto v = JSON::parse (userDirsFile());
        if (auto* a = v.getArray()) for (auto& x : *a) if (File (x.toString()).isDirectory()) userDirs.add (x.toString());
        for (auto& d : userDirs) scanDir (File (d));
    }
    void saveUserDirs()
    {
        Array<var> a; for (auto& d : getUserDirs()) a.add (d);
        userDirsFile().replaceWithText (JSON::toString (var (a)));
    }
    void loadFeel()
    {
        auto v = JSON::parse (baseDir().getChildFile ("feel.json"));
        if (auto* o = v.getDynamicObject())
            for (auto& p : o->getProperties()) feels[p.name.toString()] = (float) (double) p.value;
    }
    void saveFeel()
    {
        auto* o = new DynamicObject();
        { const ScopedLock sl (lock); for (auto& [k, f] : feels) o->setProperty (k, f); }
        baseDir().getChildFile ("feel.json").replaceWithText (JSON::toString (var (o)));
    }
    URL resolve (const String& rel) const
    {
        if (rel.startsWith ("http://") || rel.startsWith ("https://")) return URL (rel);
        return URL (String (url).upToLastOccurrenceOf ("/", true, false) + URL::addEscapeChars (rel, false).replace ("%2F", "/"));
    }
    void download (const URL& u, const File& target, std::function<void (File)> done)
    {
        pool.addJob ([u, target, done]
        {
            auto tmp = target.getSiblingFile (target.getFileName() + ".part");
            bool ok = false; int code = 0;
            if (auto s = u.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress).withConnectionTimeoutMs (20000).withStatusCode (&code)))
                if (code == 0 || code == 200)
                {
                    tmp.deleteFile();
                    FileOutputStream out (tmp);
                    if (out.openedOk()) { out.writeFromInputStream (*s, -1); out.flush(); ok = out.getStatus().wasOk() && tmp.getSize() > 0; }
                }
            if (ok) ok = tmp.moveFileTo (target); else tmp.deleteFile();
            auto r = ok ? target : File();
            MessageManager::callAsync ([done, r] { done (r); });
        });
    }

    mutable CriticalSection lock;
    Array<Item> items; Array<Pack> packs;
    Array<Item> userItems; StringArray userDirs; std::atomic<int> scanning { 0 };
    String status;
    int limit = 10;
    std::map<String, float> feels;
    std::atomic<bool> loading { false };
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    ThreadPool pool { 2 };
};

// ----------------------------------------------------------------------------- audio: o'qish, cho'zish, tahlil
struct Clip { AudioBuffer<float> buf; double sr = 44100.0; };

inline bool loadClip (const File& f, Clip& out, String& err)
{
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) { err = String::fromUTF8 ("Faylni o'qib bo'lmadi: ") + f.getFileName(); return false; }
    const int len = (int) std::min<int64> (r->lengthInSamples, (int64) (r->sampleRate * 60 * 6));
    if (len <= 0) { err = String::fromUTF8 ("Fayl bo'sh"); return false; }
    AudioBuffer<float> tmp ((int) jmax (1u, r->numChannels), len);
    r->read (&tmp, 0, len, 0, true, true);
    out.buf.setSize (2, len);
    out.buf.copyFrom (0, 0, tmp, 0, 0, len);
    out.buf.copyFrom (1, 0, tmp, tmp.getNumChannels() > 1 ? 1 : 0, 0, len);
    out.sr = r->sampleRate;
    return true;
}
inline double beatsFor (double seconds, double bpm, int bars)
{
    if (bpm <= 0) return 0;
    if (bars > 0) return bars * 4.0;
    return jmax (1.0, std::round (seconds * bpm / 60.0));
}
// time-stretch + pitch; seamless — loop choksiz aylanadi (3 nusxa, o'rtasi olinadi)
inline AudioBuffer<float> stretch (const Clip& src, double srcBpm, double beats, double targetBpm, double sr, float semis, bool seamless)
{
    const int inLen = src.buf.getNumSamples();
    if (inLen == 0) return {};
    int outLen = srcBpm > 0 && targetBpm > 0 && beats > 0 ? (int) std::round (beats * 60.0 / targetBpm * sr) : (int) std::round (inLen * sr / src.sr);
    outLen = jmax (1, outLen);
    const double ratio = (double) outLen / (inLen * sr / src.sr);
    AudioBuffer<float> out (2, outLen); out.clear();
    if (std::abs (sr - src.sr) < 0.5 && std::abs (ratio - 1.0) < 1e-4 && std::abs (semis) < 0.01f)
    {
        for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, src.buf, c, 0, jmin (inLen, outLen));
        return out;
    }
    signalsmith::stretch::SignalsmithStretch<float> st;
    st.presetDefault (2, (float) sr);
    st.setTransposeFactor ((float) (std::pow (2.0, semis / 12.0) * (src.sr / sr)));
    if (seamless)
    {
        AudioBuffer<float> in3 (2, inLen * 3), out3 (2, outLen * 3);
        for (int k = 0; k < 3; ++k) for (int c = 0; c < 2; ++c) in3.copyFrom (c, k * inLen, src.buf, c, 0, inLen);
        st.exact (in3.getArrayOfReadPointers(), in3.getNumSamples(), out3.getArrayOfWritePointers(), out3.getNumSamples());
        for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, out3, c, outLen, outLen);
    }
    else st.exact (src.buf.getArrayOfReadPointers(), inLen, out.getArrayOfWritePointers(), outLen);
    return out;
}
// tonallik: "Am" -> (9, true); topilmasa -1
inline int keyIndex (const String& key, bool& minor)
{
    static const char* sh[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* fl[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    auto k = key.trim();
    minor = k.endsWithIgnoreCase ("m") && ! k.endsWithIgnoreCase ("maj");
    auto root = minor ? k.dropLastCharacters (1) : k;
    for (int i = 0; i < 12; ++i) if (root.equalsIgnoreCase (sh[i]) || root.equalsIgnoreCase (fl[i])) return i;
    return -1;
}
inline String keyName (int idx, bool minor)
{
    static const char* sh[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return idx < 0 ? String() : String (sh[((idx % 12) + 12) % 12]) + (minor ? "m" : "");
}
inline String transposeKey (const String& key, int semis)
{
    bool mi = false; const int i = keyIndex (key, mi);
    return i < 0 || semis == 0 ? key : keyName (i + semis, mi);
}
// loopning ritm hissi: onsetlar zarb ichida 3 ga (triol) yoki 2 / 4 ga (to'g'ri) bo'linadimi
inline float analyseFeel (const Clip& c, double bpm)
{
    if (bpm <= 0 || c.buf.getNumSamples() < 4096) return -1.0f;
    const int hop = 256; const int n = c.buf.getNumSamples() / hop;
    std::vector<float> e ((size_t) n, 0.0f);
    float prevHp = 0, prevX = 0;
    for (int k = 0; k < n; ++k)
    {
        double s = 0;
        for (int i = 0; i < hop; ++i)
        {
            const int j = k * hop + i;
            const float x = 0.5f * (c.buf.getSample (0, j) + c.buf.getSample (1, j));
            const float hp = 0.97f * (prevHp + x - prevX); prevHp = hp; prevX = x;   // yuqori chastota (zarblar)
            s += hp * hp;
        }
        e[(size_t) k] = (float) std::log1p (s * 100.0);
    }
    std::complex<double> z2, z3, z4; double w = 0;
    for (int k = 1; k + 1 < n; ++k)
    {
        const float d = e[(size_t) k] - e[(size_t) k - 1];
        if (d <= 0 || e[(size_t) k] < e[(size_t) k + 1]) continue;   // faqat cho'qqilar
        const double beat = (k * hop / c.sr) * bpm / 60.0;
        const double ph = MathConstants<double>::twoPi * beat;
        const double dd = d; z2 += dd * std::polar (1.0, ph * 2); z3 += dd * std::polar (1.0, ph * 3); z4 += dd * std::polar (1.0, ph * 4); w += dd;
    }
    if (w <= 0) return -1.0f;
    const double c3 = std::abs (z3) / w, cs = jmax (std::abs (z2), std::abs (z4)) / w;
    return (float) jlimit (0.0, 1.0, c3 / (c3 + cs + 1e-6));
}
inline std::vector<float> peaksOf (const AudioBuffer<float>& b, int pts)
{
    std::vector<float> p ((size_t) pts * 2, 0.0f);
    const int n = b.getNumSamples();
    if (n == 0 || pts <= 0) return p;
    for (int i = 0; i < pts; ++i)
    {
        const int a = (int) ((int64) i * n / pts), e = jmax (a + 1, (int) ((int64) (i + 1) * n / pts));
        float lo = 0, hi = 0;
        for (int c = 0; c < b.getNumChannels(); ++c) { auto r = b.findMinMax (c, a, e - a); lo = jmin (lo, r.getStart()); hi = jmax (hi, r.getEnd()); }
        p[(size_t) i * 2] = lo; p[(size_t) i * 2 + 1] = hi;
    }
    return p;
}

// ----------------------------------------------------------------------------- uslubga moslik
struct StyleCtx { double bpm = 120; bool triplet = false; String styleName; int synthKey = -1; bool synthMinor = true; };

// eng kam cho'zish uchun ½ / 1 / 2 ko'paytma (65 BPM loop 130 BPM beatda double-time)
inline double bestMul (double loopBpm, double target, bool autoHalf)
{
    if (! autoHalf || loopBpm <= 0) return 1.0;
    double best = 1.0, bd = std::abs (std::log2 (target / loopBpm)) - 0.12;   // 1× biroz afzal
    for (double m : { 0.5, 2.0 }) { const double d = std::abs (std::log2 (target / (loopBpm * m))); if (d < bd) { bd = d; best = m; } }
    return best;
}
inline bool groupSharq (const String& s)
{
    auto t = s.toLowerCase();
    for (auto* k : { "sharq", "o'zbek", "ozbek", "fors", "arab", "folk", "kulob", "raqs", "doira", "lazgi", "uyg", "turk", "afg", "hind", "bhangra" })
        if (t.contains (k)) return true;
    return false;
}
inline float itemFeel (const Item& it, float measured)
{
    if (measured >= 0) return measured;
    auto t = (it.genre + " " + it.tags.joinIntoString (" ") + " " + it.name).toLowerCase();
    if (t.contains ("triplet") || t.contains ("shuffle") || t.contains ("triol") || t.contains ("6/8") || t.contains ("12/8")) return 0.85f;
    return -1.0f;
}
// 0..1: loop shu uslubga qanchalik mos
inline float matchScore (const Item& it, float measuredFeel, const StyleCtx& s, bool autoHalf)
{
    if (! it.isLoop()) return 0.55f;   // one-shot: neytral
    const double m = bestMul (it.bpm, s.bpm, autoHalf);
    const double d = std::abs (std::log2 (s.bpm / (it.bpm * m)));
    const float tempo = (float) std::exp (-d * 5.0);                 // 0 % -> 1, ~15 % -> 0.36
    const float f = itemFeel (it, measuredFeel);
    float feel = 0.7f;
    if (f >= 0) feel = (f > 0.55f) == s.triplet ? 1.0f : 0.3f;
    float sc = tempo * 0.6f + feel * 0.4f;
    const bool loopSharq = groupSharq (it.genre + " " + it.tags.joinIntoString (" ") + " " + it.name);
    if (groupSharq (s.styleName) && loopSharq) sc *= 1.15f;
    return jlimit (0.0f, 1.0f, sc);
}
// AZ SYNTH tonalligiga keltirish uchun yarim tonlar (-6..+5)
inline int keyShiftTo (const String& loopKey, int synthKey, bool synthMinor)
{
    if (synthKey < 0) return 0;
    bool mi = false; int k = keyIndex (loopKey, mi);
    if (k < 0) return 0;
    if (mi != synthMinor) k = mi ? (k + 3) % 12 : (k + 9) % 12;   // parallel: Am <-> C
    int d = ((synthKey - k) % 12 + 12) % 12;
    if (d > 5) d -= 12;
    return d;
}

// ----------------------------------------------------------------------------- dvigatel
struct Rendered { AudioBuffer<float> buf; double beats = 0, bpm = 0; float semis = 0; };

struct Slot
{
    // xabar oqimi
    Item item; bool has = false;
    std::shared_ptr<Clip> clip;
    double beats = 0;            // asl loop uzunligi (zarb)
    int semis = 0;               // qo'lda pitch
    double renderedBpm = -1, renderedMul = 1; int renderedSemis = 1000, gen = 0; bool busy = false;
    double wantBpm = -1; uint32 wantSince = 0;
    // audio oqimi
    std::shared_ptr<Rendered> audio;     // lock ostida almashtiriladi
    std::atomic<float> gainDb { 0.0f }, peak { 0.0f }, level { -3.0f };
    std::atomic<bool> mute { false }, solo { false };
    float cur = 0.0f;           // silliq hajm
    double pos = 0;             // erkin aylanish pozitsiyasi (preview)
    // BELGILASH (maska): loop bo'laklari — belgilanganlari chaladi, qolgani jim (tempo / takt sinxroni saqlanadi)
    static constexpr int maxSeg = 256;
    std::array<std::atomic<uint8_t>, maxSeg> mask {};
    std::atomic<int> segPerBeat { 4 };          // 1 = 1/4, 2 = 1/8, 4 = 1/16
    std::atomic<bool> maskOn { true };
    // TAKRORLASH: faqat belgilangan oraliq (birinchi..oxirgi belgilangan bo'lak) aylanadi; trekka ham shu oraliq qo'shiladi
    std::atomic<bool> repeat { false };
    bool region (int& a, int& b) const
    {
        const int n = segCount(); a = -1; b = -1;
        for (int i = 0; i < n; ++i) if (mask[(size_t) i].load (std::memory_order_relaxed)) { if (a < 0) a = i; b = i; }
        return a >= 0;
    }
    bool repeating (int& a, int& b) const { return repeat.load() && maskOn.load() && region (a, b); }
    float mg = 1.0f;                            // maska uchun silliq o'tish (chertmasin)
    int segCount() const { return beats <= 0 ? 0 : juce::jlimit (1, maxSeg, (int) std::round (beats * segPerBeat.load())); }
    bool hasMask() const { const int n = segCount(); for (int i = 0; i < n; ++i) if (mask[(size_t) i].load (std::memory_order_relaxed)) return true; return false; }
    // SURISH: belgilangan bo'laklarni boshqa katakka ko'chirish — src[k] = k-katakda chaladigan asl bo'lak (-1 — o'zi)
    std::array<std::atomic<int16_t>, maxSeg> src {};
    Slot() { for (auto& x : src) x.store (-1); }
    int srcOf (int k) const { const int v = src[(size_t) k].load (std::memory_order_relaxed); return v < 0 ? k : v; }
    bool remapped() const { const int n = segCount(); for (int i = 0; i < n; ++i) if (src[(size_t) i].load (std::memory_order_relaxed) >= 0 && src[(size_t) i].load (std::memory_order_relaxed) != i) return true; return false; }
    void resetSrc() { for (auto& x : src) x.store (-1); }
    void clearMask() { for (auto& m : mask) m.store (0); resetSrc(); }
    // [a, b] oralig'idagi belgilangan bo'laklarni delta katakka surish (loop aylanasi bo'ylab); a > b — hammasi
    // baseMask / baseSrc — surishdan oldingi holat (sudrash davomida har safar shundan hisoblanadi)
    void moveMarked (const std::vector<uint8_t>& baseMask, const std::vector<int16_t>& baseSrc, int a, int b, int delta)
    {
        const int n = segCount(); if (n <= 0 || (int) baseMask.size() < n) return;
        std::vector<uint8_t> nm (baseMask.begin(), baseMask.begin() + n); std::vector<int16_t> ns (baseSrc.begin(), baseSrc.begin() + n);
        auto inSel = [&] (int i) { return baseMask[(size_t) i] && (a > b || (i >= a && i <= b)); };
        for (int i = 0; i < n; ++i) if (inSel (i)) { nm[(size_t) i] = 0; ns[(size_t) i] = -1; }
        for (int i = 0; i < n; ++i)
            if (inSel (i))
            {
                const int j = ((i + delta) % n + n) % n;
                nm[(size_t) j] = 1; ns[(size_t) j] = (int16_t) (baseSrc[(size_t) i] < 0 ? i : baseSrc[(size_t) i]);
            }
        for (int i = 0; i < n; ++i) { src[(size_t) i].store (ns[(size_t) i] == i ? (int16_t) -1 : ns[(size_t) i]); mask[(size_t) i].store (nm[(size_t) i]); }
    }
    juce::String srcString() const { juce::StringArray a; const int n = segCount(); for (int i = 0; i < n; ++i) a.add (juce::String (src[(size_t) i].load())); return a.joinIntoString (","); }
    void srcFromString (const juce::String& t)
    {
        resetSrc(); juce::StringArray a; a.addTokens (t, ",", ""); a.removeEmptyStrings();
        for (int i = 0; i < juce::jmin (maxSeg, a.size()); ++i) src[(size_t) i].store ((int16_t) juce::jlimit (-1, maxSeg - 1, a[i].getIntValue()));
    }
    void copyMaskFrom (const Slot& o)
    {
        for (int i = 0; i < maxSeg; ++i) { mask[(size_t) i].store (o.mask[(size_t) i].load()); src[(size_t) i].store (o.src[(size_t) i].load()); }
        segPerBeat = o.segPerBeat.load(); maskOn = o.maskOn.load(); repeat = o.repeat.load();
    }
    // EFFECT (AZ SYNTH bilan bir xil zanjir va tayyor sozlamalar)
    az::synth::FxParams fxp; juce::String fxPreset; mutable juce::SpinLock fxLock; az::synth::TrackFx fx; bool fxWasOn = false;
    std::vector<float> wl, wr;
    az::synth::FxParams getFx() const { const juce::SpinLock::ScopedLockType l (fxLock); return fxp; }
    void setFx (const az::synth::FxParams& p, const juce::String& preset) { { const juce::SpinLock::ScopedLockType l (fxLock); fxp = p; } fxPreset = preset; }
    juce::String maskString() const { juce::String r; const int n = segCount(); for (int i = 0; i < n; ++i) r << (mask[(size_t) i].load() ? '1' : '0'); return r; }
    void maskFromString (const juce::String& m) { for (auto& x : mask) x.store (0); for (int i = 0; i < juce::jmin (maxSeg, m.length()); ++i) mask[(size_t) i].store (m[i] == '1' ? 1 : 0); }
};

class Engine : private Timer, private ChangeListener
{
public:
    static constexpr int numLanes = 8;
    SharedResourcePointer<Catalog> catalog;
    Slot preview, lanes[numLanes];
    Slot& slot (int i) { return i < 0 ? preview : lanes[juce::jlimit (0, numLanes - 1, i)]; }
    std::atomic<bool> previewPlaying { false }, sync { true }, autoKey { false }, autoHalf { true }, matchStyle { true };
    std::atomic<float> masterDb { 0.0f }, previewDb { 0.0f };
    std::atomic<double> curBpm { 120.0 };
    std::atomic<float> previewPos { -1.0f };
    std::function<void (int&, bool&)> synthKey;          // AZ SYNTH tonalligi (xabar oqimi)
    std::function<bool (const Item&, String&)> canUse;   // DEMO qoidasi (protsessor o'rnatadi)
    std::function<void()> changed;                       // UI yangilansin
    String status;

    Engine() { catalog->addChangeListener (this); startTimerHz (10); }
    ~Engine() override { stopTimer(); alive.reset(); catalog->removeChangeListener (this); pool.removeAllJobs (true, 20000); }

    void prepare (double rate)
    {
        sr = rate > 0 ? rate : 48000.0;
        for (auto* s : all()) s->renderedBpm = -1;
        for (auto& l : lanes) { l.fx.prepare (sr, scratchN); l.wl.assign ((size_t) scratchN, 0.0f); l.wr.assign ((size_t) scratchN, 0.0f); }
    }
    static constexpr int scratchN = 8192;

    // ---- audio oqimi: buferga qo'shadi
    std::atomic<double> ppqNow { 0.0 };
    std::atomic<bool> playingNow { false };
    void process (AudioBuffer<float>& buf, int n, double bpm, double ppq, bool playing)
    {
        curBpm = bpm; ppqNow = ppq; playingNow = playing;
        const ScopedTryLock tl (lock);
        if (! tl.isLocked()) return;
        bool anySolo = false;
        for (auto& l : lanes) anySolo |= l.solo.load() && l.audio != nullptr;
        const float mg = Decibels::decibelsToGain (masterDb.load());
        for (int i = 0; i < numLanes; ++i)
        {
            auto& l = lanes[i];
            const bool on = playing && ! l.mute.load() && (! anySolo || l.solo.load());
            const float target = on ? Decibels::decibelsToGain (l.gainDb.load() + l.level.load()) * mg : 0.0f;
            az::synth::FxParams fp; bool haveFx = false;
            { const SpinLock::ScopedTryLockType fl (l.fxLock); if (fl.isLocked()) { fp = l.fxp; haveFx = true; } }
            const bool fxOn = haveFx ? fp.any() : l.fxWasOn;
            if (! fxOn || n > (int) l.wl.size()) { mixSlot (l, buf, n, bpm, ppq, playing, target, true); l.fxWasOn = false; continue; }
            // trek effekti: alohida buferda chalib, effekt orqali umumiy miksga
            if (! l.fxWasOn) l.fx.reset();
            l.fxWasOn = true;
            float* chs[2] = { l.wl.data(), l.wr.data() };
            AudioBuffer<float> lb (chs, 2, n); lb.clear();
            mixSlot (l, lb, n, bpm, ppq, playing, target, true);
            if (haveFx) l.fx.process (l.wl.data(), l.wr.data(), n, fp, bpm);
            buf.addFrom (0, 0, l.wl.data(), n);
            if (buf.getNumChannels() > 1) buf.addFrom (1, 0, l.wr.data(), n);
        }
        if (preview.audio != nullptr)
        {
            const float target = previewPlaying.load() ? Decibels::decibelsToGain (previewDb.load() + preview.level.load()) * mg : 0.0f;
            const bool synced = playing && sync.load();
            mixSlot (preview, buf, n, bpm, ppq, synced, target, synced);
        }
    }

    // ---- xabar oqimi
    void select (const Item& it, bool autoplay)
    {
        preview.item = it; preview.level = it.levelDb(); preview.has = true; preview.clip.reset(); preview.beats = 0; preview.renderedBpm = -1; ++preview.gen;
        preview.clearMask(); preview.maskOn = true;
        { const ScopedLock sl (lock); trash.push_back (std::move (preview.audio)); preview.audio.reset(); preview.pos = 0; }
        status = String::fromUTF8 ("Yuklanmoqda: ") + it.name;
        notify();
        load (preview, autoplay);
    }
    bool addSelectedToLane (int lane, String& err)
    {
        if (! preview.has) { err = String::fromUTF8 ("Avval kutubxonadan loop tanlang"); return false; }
        if (lane < 0) for (int i = 0; i < numLanes; ++i) if (! lanes[i].has) { lane = i; break; }
        if (lane < 0) { err = String::fromUTF8 ("8 ta trek band \xe2\x80\x94 birortasini \xe2\x9c\x95 bilan bo'shating"); return false; }
        if (canUse && ! canUse (preview.item, err)) return false;
        auto& l = lanes[lane];
        l.item = preview.item; l.level = preview.item.levelDb(); l.has = true; l.clip = preview.clip; l.beats = preview.beats; l.semis = preview.semis;
        l.gainDb = 0.0f; l.mute = false; l.solo = false; l.renderedBpm = -1; ++l.gen;
        l.copyMaskFrom (preview);
        { const ScopedLock sl (lock); trash.push_back (std::move (l.audio)); l.audio.reset(); }
        if (l.clip == nullptr) load (l, false);
        azgate::track (preview.hasMask() ? "loops_lane_mask" : "loops_lane");
        notify();
        return true;
    }
    // ro'yxatdan trekka sudrab tashlash
    bool addItemToLane (const Item& it, int lane, String& err)
    {
        if (lane < 0) for (int i = 0; i < numLanes; ++i) if (! lanes[i].has) { lane = i; break; }
        if (lane < 0) { err = String::fromUTF8 ("8 ta trek band \xe2\x80\x94 birortasini \xe2\x9c\x95 bilan bo'shating"); return false; }
        if (canUse && ! canUse (it, err)) return false;
        auto& l = lanes[lane];
        { const ScopedLock sl (lock); trash.push_back (std::move (l.audio)); l.audio.reset(); }
        l.item = it; l.level = it.levelDb(); l.has = true; l.semis = 0; l.gainDb = 0.0f; l.mute = false; l.solo = false;
        l.renderedBpm = -1; ++l.gen; l.clip.reset(); l.beats = 0;
        if (preview.has && preview.item.id == it.id && preview.clip != nullptr) { l.clip = preview.clip; l.beats = preview.beats; l.copyMaskFrom (preview); }
        else { l.clearMask(); l.maskOn = true; l.segPerBeat = 4; }
        if (l.clip == nullptr) load (l, false);
        azgate::track ("loops_drop");
        notify();
        return true;
    }
    void clearLane (int i)
    {
        auto& l = lanes[i];
        { const ScopedLock sl (lock); trash.push_back (std::move (l.audio)); l.audio.reset(); }
        l.has = false; l.clip.reset(); l.item = {}; ++l.gen; l.clearMask(); l.maskOn = true; l.setFx ({}, {});
        notify();
    }
    int effectiveSemis (const Slot& s) const
    {
        int k = -1; bool mi = true;
        if (autoKey.load() && synthKey) synthKey (k, mi);
        return s.semis + (autoKey.load() ? keyShiftTo (s.item.key, k, mi) : 0);
    }
    double mulFor (const Slot& s) const { return bestMul (s.item.bpm, curBpm.load(), autoHalf.load()); }
    String keyNow (const Slot& s) const { return transposeKey (s.item.key, effectiveSemis (s)); }
    std::vector<float> peaks (const Slot& s, int pts) const
    {
        std::shared_ptr<Rendered> a;
        { const ScopedLock sl (lock); a = s.audio; }
        if (a != nullptr) return peaksOf (a->buf, pts);
        if (s.clip != nullptr) return peaksOf (s.clip->buf, pts);
        return {};
    }
    // DAW'ga sudrash: tanlangan loop joriy tempo / tonallikda WAV
    File exportPreview (String& err)
    {
        if (! preview.has || preview.clip == nullptr) { err = String::fromUTF8 ("Loop hali yuklanmagan"); return {}; }
        if (canUse && ! canUse (preview.item, err)) return {};
        const double bpm = curBpm.load(), m = mulFor (preview);
        auto out = preview.item.isLoop() && sync.load()
                 ? stretch (*preview.clip, preview.item.bpm * m, preview.beats * m, bpm, sr, (float) effectiveSemis (preview), true)
                 : stretch (*preview.clip, 0, 0, 0, sr, (float) effectiveSemis (preview), false);
        if (preview.item.isLoop() && preview.maskOn.load() && preview.hasMask())
        {   // belgilanmagan joylar jim (3 ms silliq o'tish)
            const int len = out.getNumSamples(), nseg = preview.segCount(); float g = 1; const float st = 1.0f / (float) (0.003 * sr);
            if (preview.remapped())
            {   // surilgan bo'laklar o'z yangi joyiga
                AudioBuffer<float> src2 (out); const double segLen = (double) len / nseg;
                for (int i = 0; i < len; ++i)
                {
                    const int seg = jlimit (0, nseg - 1, (int) (i / segLen)), sg2 = preview.srcOf (seg);
                    const int k = jlimit (0, len - 1, (int) (sg2 * segLen + (i - seg * segLen)));
                    for (int c = 0; c < out.getNumChannels(); ++c) out.setSample (c, i, src2.getSample (c, k));
                }
            }
            for (int i = 0; i < len; ++i)
            {
                const float t = preview.mask[(size_t) jlimit (0, nseg - 1, (int) ((int64) i * nseg / len))].load() ? 1.0f : 0.0f;
                g = t > g ? jmin (t, g + st) : jmax (t, g - st);
                for (int c = 0; c < out.getNumChannels(); ++c) out.setSample (c, i, out.getSample (c, i) * g);
            }
        }
        if (int ra, rb; preview.item.isLoop() && preview.repeating (ra, rb))
        {   // TAKRORLASH: faqat belgilangan oraliq
            const int nseg = preview.segCount(), len = out.getNumSamples();
            const int s0 = (int) ((int64) ra * len / nseg), s1 = (int) ((int64) (rb + 1) * len / nseg);
            AudioBuffer<float> cut (out.getNumChannels(), jmax (1, s1 - s0));
            for (int c = 0; c < out.getNumChannels(); ++c) cut.copyFrom (c, 0, out, c, s0, cut.getNumSamples());
            out = std::move (cut);
        }
        auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("AZ-LOOPS")
                    .getChildFile (File::createLegalFileName (preview.item.name + (preview.item.isLoop() ? " " + String (roundToInt (bpm)) + " BPM" : String())
                                                              + (keyNow (preview).isNotEmpty() ? " " + keyNow (preview) : String())) + ".wav");
        f.getParentDirectory().createDirectory(); f.deleteFile();
        if (auto os = std::unique_ptr<FileOutputStream> (f.createOutputStream()))
        {
            WavAudioFormat wav;
            if (auto w = std::unique_ptr<AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples()); }
        }
        azgate::track ("loops_drag");
        return f;
    }

    ValueTree save() const
    {
        ValueTree v ("AZLOOPS");
        v.setProperty ("sync", sync.load(), nullptr); v.setProperty ("autoKey", autoKey.load(), nullptr); v.setProperty ("autoHalf", autoHalf.load(), nullptr);
        v.setProperty ("match", matchStyle.load(), nullptr); v.setProperty ("master", masterDb.load(), nullptr); v.setProperty ("prev", previewDb.load(), nullptr);
        for (auto& l : lanes)
        {
            ValueTree c ("LANE");
            if (l.has) { c.setProperty ("id", l.item.id, nullptr); c.setProperty ("gain", l.gainDb.load(), nullptr); c.setProperty ("mute", l.mute.load(), nullptr);
                         c.setProperty ("solo", l.solo.load(), nullptr); c.setProperty ("semis", l.semis, nullptr);
                         c.setProperty ("mask", l.maskString(), nullptr); if (l.remapped()) c.setProperty ("src", l.srcString(), nullptr); if (l.repeat.load()) c.setProperty ("rep", true, nullptr); c.setProperty ("spb", l.segPerBeat.load(), nullptr); c.setProperty ("maskOn", l.maskOn.load(), nullptr);
                         auto fx = l.getFx(); if (fx.any() || l.fxPreset.isNotEmpty()) { ValueTree f ("FX"); az::synth::fxToTree (fx, f); f.setProperty ("preset", l.fxPreset, nullptr); c.appendChild (f, nullptr); } }
            v.appendChild (c, nullptr);
        }
        return v;
    }
    void restore (const ValueTree& v)
    {
        sync = (bool) v.getProperty ("sync", true); autoKey = (bool) v.getProperty ("autoKey", false); autoHalf = (bool) v.getProperty ("autoHalf", true);
        matchStyle = (bool) v.getProperty ("match", true); masterDb = (float) (double) v.getProperty ("master", 0.0); previewDb = (float) (double) v.getProperty ("prev", 0.0);
        for (int i = 0; i < numLanes; ++i)
        {
            clearLane (i);
            auto c = v.getChild (i);
            if (! c.isValid() || c["id"].toString().isEmpty()) continue;
            pending[i] = c.createCopy();
        }
        resolvePending();
    }
    bool anyLane() const { for (auto& l : lanes) if (l.has) return true; return false; }

private:
    std::array<Slot*, numLanes + 1> all() { std::array<Slot*, numLanes + 1> a {}; a[0] = &preview; for (int i = 0; i < numLanes; ++i) a[(size_t) i + 1] = &lanes[i]; return a; }
    void notify() { if (changed) changed(); }

    void mixSlot (Slot& s, AudioBuffer<float>& buf, int n, double bpm, double ppq, bool synced, float target, bool loopOnly)
    {
        auto* r = s.audio.get();
        if (r == nullptr) { s.cur = 0; return; }
        const int len = r->buf.getNumSamples();
        if (len <= 0) return;
        if (target <= 0 && s.cur < 1e-5f) { s.cur = 0; if (&s == &preview) previewPos = -1.0f; s.peak = s.peak.load() * 0.8f; return; }
        auto* L = buf.getWritePointer (0); auto* R = buf.getNumChannels() > 1 ? buf.getWritePointer (1) : nullptr;
        const float* sl = r->buf.getReadPointer (0); const float* sr2 = r->buf.getReadPointer (1);
        const float step = (target - s.cur) / (float) jmax (1, n);
        float pk = 0;
        // maska: belgilangan bo'laklar chaladi, qolganlari 3 ms silliq o'tish bilan jim
        const int nseg = s.segCount();
        const bool useMask = nseg > 0 && s.maskOn.load() && s.hasMask();
        const float mStep = 1.0f / (float) (0.003 * sr);
        const bool remap = useMask && s.remapped();
        const double segLen = nseg > 0 ? (double) len / nseg : 0.0;
        // SURISH: k-namuna qaysi asl joydan o'qiladi
        auto mapK = [&] (int k) -> int
        {
            if (! remap) return k;
            const int seg = jlimit (0, nseg - 1, (int) (k / segLen));
            const int sg2 = s.srcOf (seg);
            return sg2 == seg ? k : jlimit (0, len - 1, (int) (sg2 * segLen + (k - seg * segLen)));
        };
        auto maskGain = [&] (double frac)
        {
            if (! useMask) { s.mg = jmin (1.0f, s.mg + mStep); return s.mg; }
            const int seg = jlimit (0, nseg - 1, (int) (frac * nseg));
            const float t = s.mask[(size_t) seg].load (std::memory_order_relaxed) ? 1.0f : 0.0f;
            s.mg = t > s.mg ? jmin (t, s.mg + mStep) : jmax (t, s.mg - mStep);
            return s.mg;
        };
        // TAKRORLASH: aylanish oralig'i (namunalarda)
        double rs = 0, rl = len, rBeats = r->beats;
        { int ra, rb; if (useMask && r->beats > 0 && s.repeating (ra, rb)) { rs = ra * segLen; rl = (rb - ra + 1) * segLen; rBeats = r->beats * (rb - ra + 1) / nseg; } }
        const int rEnd = jmin (len, (int) std::ceil (rs + rl));
        if (synced && r->beats > 0)
        {   // takt boshiga sinxron: pozitsiya = ppq mod uzunlik
            const double spb = len / r->beats;                       // namuna / zarb
            const double inc = bpm / 60.0 / sr * spb;
            double p = rs + std::fmod (jmax (0.0, ppq), rBeats) * spb;
            for (int i = 0; i < n; ++i)
            {
                int k = (int) p; if (k >= rEnd) { p -= rl; k = jlimit (0, len - 1, (int) p); }
                s.cur += step;
                const float mgn = s.cur * maskGain ((double) k / len);
                const int kk = mapK (k);
                const float a = sl[kk] * mgn, b = sr2[kk] * mgn;
                L[i] += a; if (R) R[i] += b;
                pk = jmax (pk, std::abs (a), std::abs (b));
                p += inc;
            }
            if (&s == &preview) previewPos = (float) jlimit (0.0, 1.0, p / len);
        }
        else if (! loopOnly)
        {   // erkin: tinglash (DAW to'xtab turganda)
            if (r->beats > 0 && rl < len && (s.pos < rs || s.pos >= rEnd)) s.pos = rs;
            for (int i = 0; i < n; ++i)
            {
                if (r->beats > 0 && s.pos >= rEnd) s.pos -= rl;
                if (s.pos >= len)
                {
                    if (r->beats > 0) s.pos -= len;
                    else { previewPlaying = false; break; }
                }
                const int k = (int) s.pos;
                s.cur += step;
                const float mgn = s.cur * (r->beats > 0 ? maskGain ((double) k / len) : 1.0f);
                const int kk = r->beats > 0 ? mapK (k) : k;
                const float a = sl[kk] * mgn, b = sr2[kk] * mgn;
                L[i] += a; if (R) R[i] += b;
                pk = jmax (pk, std::abs (a), std::abs (b));
                s.pos += 1.0;
            }
            previewPos = (float) (s.pos / len);
        }
        else s.cur = target;
        s.peak = jmax (pk, s.peak.load() * 0.85f);
    }

    void load (Slot& s, bool autoplay)
    {
        const auto it = s.item; const int g = s.gen;
        catalog->ensureLocal (it, [this, &s, it, g, autoplay, w = std::weak_ptr<bool> (alive)] (File f)
        {
            if (w.lock() == nullptr || s.gen != g) return;
            if (! f.existsAsFile()) { status = String::fromUTF8 ("Yuklab bo'lmadi: ") + it.name; notify(); return; }
            pool.addJob ([this, &s, it, g, f, autoplay, w]
            {
                auto c = std::make_shared<Clip>(); String err;
                const bool ok = loadClip (f, *c, err);
                float fe = -1;
                if (ok && it.isLoop() && catalog->feel (it.id) < 0) fe = analyseFeel (*c, it.bpm);
                MessageManager::callAsync ([this, &s, it, g, c, ok, err, fe, autoplay, w]
                {
                    if (w.lock() == nullptr || s.gen != g) return;
                    if (! ok) { status = err; notify(); return; }
                    if (fe >= 0) catalog->setFeel (it.id, fe);
                    s.clip = c; s.beats = beatsFor (c->buf.getNumSamples() / c->sr, it.bpm, it.bars);
                    s.renderedBpm = -1;
                    // shu loop treklarda ham bo'lsa — klipni ulashamiz
                    for (auto& l : lanes) if (&l != &s && l.has && l.item.id == it.id && l.clip == nullptr) { l.clip = c; l.beats = s.beats; l.renderedBpm = -1; }
                    if (&s == &preview) { status = it.name; if (autoplay) wantPlay = true; }
                    notify();
                });
            });
        });
    }

    void timerCallback() override
    {
        const double bpm = curBpm.load();
        const auto now = Time::getMillisecondCounter();
        for (auto* s : all())
        {
            if (! s->has || s->clip == nullptr || s->busy) continue;
            const bool native = s == &preview && ! sync.load();   // SYNC o'chiq: asl tempida
            const double m = native ? 1.0 : mulFor (*s);
            const double target = ! s->item.isLoop() ? 0.0 : native ? s->item.bpm : bpm;
            const int semi = effectiveSemis (*s);
            if (std::abs (target - s->renderedBpm) < 0.01 && semi == s->renderedSemis && m == s->renderedMul) continue;
            if (std::abs (target - s->wantBpm) > 0.01) { s->wantBpm = target; s->wantSince = now; }
            if (s->renderedBpm > 0 && now - s->wantSince < 250) continue;      // tempo burilayotganda kutamiz
            s->busy = true;
            auto clip = s->clip; const double src = s->item.bpm * m, beats = s->beats * m; const int g = s->gen; const double rate = sr;
            pool.addJob ([this, s, clip, src, beats, target, semi, g, rate, m, w = std::weak_ptr<bool> (alive)]
            {
                auto r = std::make_shared<Rendered>();
                r->buf = target > 0 ? stretch (*clip, src, beats, target, rate, (float) semi, true) : stretch (*clip, 0, 0, 0, rate, (float) semi, false);
                r->beats = target > 0 ? beats : 0; r->bpm = target; r->semis = (float) semi;
                MessageManager::callAsync ([this, s, r, g, target, semi, m, w]
                {
                    if (w.lock() == nullptr) return;
                    s->busy = false;
                    if (s->gen != g) return;
                    { const ScopedLock sl (lock); trash.push_back (std::move (s->audio)); s->audio = r; if (s == &preview && s->pos >= r->buf.getNumSamples()) s->pos = 0; }
                    s->renderedBpm = target; s->renderedSemis = semi; s->renderedMul = m;
                    if (s == &preview && wantPlay) { wantPlay = false; previewPlaying = true; }
                    notify();
                });
            });
        }
        // eski buferlar xabar oqimida bo'shatiladi (audio oqimida emas)
        if (! trash.empty() && ++trashTick > 10)
        {
            std::vector<std::shared_ptr<Rendered>> old;
            { const ScopedLock sl (lock); old.swap (trash); }
            trashTick = 0;   // 'old' shu yerda, lock'dan tashqarida bo'shatiladi
        }
    }
    void changeListenerCallback (ChangeBroadcaster*) override { resolvePending(); notify(); }
    void resolvePending()
    {
        for (int i = 0; i < numLanes; ++i)
        {
            auto& c = pending[i];
            if (! c.isValid()) continue;
            Item it;
            if (! catalog->find (c["id"].toString(), it)) continue;
            auto& l = lanes[i];
            l.item = it; l.level = it.levelDb(); l.has = true; l.semis = (int) c["semis"]; l.gainDb = (float) (double) c["gain"];
            l.mute = (bool) c["mute"]; l.solo = (bool) c["solo"]; l.renderedBpm = -1; ++l.gen;
            { auto f = c.getChildWithName ("FX"); l.setFx (az::synth::fxFromTree (f), f["preset"].toString()); }
            l.segPerBeat = jlimit (1, 8, (int) c.getProperty ("spb", 4)); l.repeat = (bool) c.getProperty ("rep", false); l.maskOn = (bool) c.getProperty ("maskOn", true); l.maskFromString (c["mask"].toString()); l.srcFromString (c["src"].toString());
            c = {};
            load (l, false);
        }
    }

    double sr = 48000.0;
    CriticalSection lock;
    std::vector<std::shared_ptr<Rendered>> trash;
    int trashTick = 0;
    bool wantPlay = false;
    ValueTree pending[numLanes];
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    ThreadPool pool { 1 };
};
} // namespace azloops
