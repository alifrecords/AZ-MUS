// =============================================================================
//  AZ BEAT — obuna xizmati (bitta jarayonda bitta: juce::SharedResourcePointer<AzService>)
//
//  Litsenziya kaliti (admin brauzerida RSA bilan imzolanadi, plagin faqat ochiq kalit bilan tekshiradi):
//     AZB1.<base64url(payload)>.<hex imzo>
//     payload: {"u":ism,"t":"pro","e":"YYYY-MM-DD","i":"YYYY-MM-DD","k":"BT-ALIJON-2612-7F3A",
//               "d":"ABCDE-FGH23[,...]","p":"azbeat|bundle"}
//  · kalit faqat o'z qurilmasida ishlaydi (Qurilma ID — AZ BEATS bilan bir xil)
//  · to'lov tasdiqlangach plagin serverdan kalitni o'zi oladi (/v1/claim) — kiritish shart emas
//  · PRO 14 kunda bir marta onlayn tekshiriladi (bekor qilingan kalitlar, server sanasi)
//  · kompyuter soatini orqaga surish obunani uzaytirmaydi
//  · foydalanish statistikasi (qaysi funksiya necha marta, DAW, versiya) — Akkauntda o'chirsa bo'ladi
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include "AzGate.h"
#include "AzKeyData.h"

namespace azsvc
{
inline constexpr const char* product      = "azbeat";
inline constexpr const char* serverCfgUrl = "https://raw.githubusercontent.com/alifrecords/AZ-Beats/main/config/server.json";
inline constexpr const char* revokedUrl   = "https://raw.githubusercontent.com/alifrecords/AZ-Beats/main/config/revoked.txt";
inline constexpr const char* payPageUrl   = "https://alifrecords.github.io/AZ-Beats/pay/";
inline constexpr int onlineCheckDays = 14;

// ---------------------------------------------------------------- qurilma ID va muhr
inline juce::String pepper()
{
    static const juce::uint8 a[] = { 0x41, 0x7a, 0x42, 0x74, 0x2d, 0x37, 0x33, 0x63, 0x51, 0x39, 0x70, 0x4b };
    static const juce::uint8 b[] = { 0x19, 0x2e, 0x0b, 0x61, 0x47, 0x5d, 0x22, 0x13, 0x7a, 0x04, 0x31, 0x6e };
    juce::String s;
    for (size_t i = 0; i < sizeof (a); ++i) s << juce::String::toHexString ((int) (a[i] ^ b[i]));
    return s + "|azbt|" + juce::String (sizeof (a) * 6151);
}
// AZ BEATS bilan bir xil algoritm — bitta kompyuter = bitta ID
inline juce::String deviceCode()
{
    static const juce::String code = []
    {
        auto raw = juce::SystemStats::getUniqueDeviceID();
        if (raw.isEmpty())
            raw = juce::SystemStats::getComputerName() + juce::SystemStats::getLogonName() + juce::SystemStats::getCpuModel();
        auto h = juce::SHA256 (("azb-device|" + raw).toUTF8()).toHexString().toUpperCase();
        const char* alpha = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        juce::String out;
        for (int i = 0; i < 10; ++i)
        {
            auto v = h.substring (i * 2, i * 2 + 2).getHexValue32();
            out << juce::String::charToString ((juce::juce_wchar) alpha[v % 32]);
            if (i == 4) out << "-";
        }
        return out;
    }();
    return code;
}
inline juce::String seal (const juce::String& data)
{
    auto p = pepper();
    auto inner = juce::SHA256 ((p + "|" + deviceCode() + "|" + data).toUTF8()).toHexString();
    return juce::SHA256 ((inner + "|" + p).toUTF8()).toHexString().substring (0, 32);
}
inline bool isYmd (const juce::String& s) { return s.length() == 10 && s[4] == '-' && s[7] == '-' && s.substring (0, 4).getIntValue() > 2000; }
inline juce::String todayYmd() { return juce::Time::getCurrentTime().formatted ("%Y-%m-%d"); }
inline int daysBetween (const juce::String& a, const juce::String& b)
{
    auto t = [] (const juce::String& s) { return juce::Time (s.substring (0, 4).getIntValue(), s.substring (5, 7).getIntValue() - 1, s.substring (8, 10).getIntValue(), 12, 0); };
    return (int) std::floor ((t (b) - t (a)).inDays() + 0.5);
}
inline juce::String dateFromHttp (const juce::String& h)
{
    juce::StringArray t; t.addTokens (h.replace (",", " "), " ", ""); t.removeEmptyStrings();
    if (t.size() < 4) return {};
    static const char* mo[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    int m = -1; for (int i = 0; i < 12; ++i) if (t[2].equalsIgnoreCase (mo[i])) m = i + 1;
    const int d = t[1].getIntValue(), y = t[3].getIntValue();
    if (m < 0 || d < 1 || d > 31 || y < 2024) return {};
    return juce::String (y) + "-" + juce::String (m).paddedLeft ('0', 2) + "-" + juce::String (d).paddedLeft ('0', 2);
}
inline juce::String hostName()
{
    juce::PluginHostType h;
    auto s = juce::String (h.getHostDescription());
    if (s.isEmpty() || s == "Unknown") s = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileNameWithoutExtension();
    return s.substring (0, 40);
}
} // namespace azsvc

// =============================================================================
class AzService : private juce::Timer
{
public:
    struct Info
    {
        bool valid = false;
        juce::String tier { "free" }, user, expires, keyId, error;
        bool isPro() const { return valid && (tier == "pro" || tier == "start"); }
    };
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void serviceChanged() {}
        virtual void showPaywall (const juce::String& feature) = 0;
        virtual bool ownsComponent (juce::Component* c) = 0;
        virtual void toast (const juce::String&) {}
    };

    AzService()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "AZ BEAT"; o.filenameSuffix = ".settings"; o.folderName = "Azimxodjayev Music/AZ BEAT";
        o.osxLibrarySubFolder = "Application Support"; o.storageFormat = juce::PropertiesFile::storeAsXML; o.millisecondsBeforeSaving = 300;
        props = std::make_unique<juce::PropertiesFile> (o);
        auto md = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AzmxShared");
        md.createDirectory();
        mirror = std::make_unique<juce::PropertiesFile> (md.getChildFile ("azbt.dat"), o);

        auto pk = juce::String::fromUTF8 (AZBEATKey::license_public_key_txt, AZBEATKey::license_public_key_txtSize).trim();
        if (pk.containsChar (','))
        {
            pubE.parseString (pk.upToFirstOccurrenceOf (",", false, false).trim(), 16);
            pubN.parseString (pk.fromFirstOccurrenceOf (",", false, false).trim(), 16);
        }
        loadRevokedLocal();
        loadPending();

        juce::WeakReference<AzService> init (this);   // ko'rsatkich ustasini xabar oqimida yaratish
        azgate::trackFn = [this] (const char* f, int n) { track (f, n); };
        azgate::paywallFn = [this] (const char* f) { paywall (f); };
        azgate::pro = current().isPro();
        startTimer (2000);
        nextOnline = juce::Time::currentTimeMillis() + 8000;   // DAW yuklanishiga xalaqit bermaslik uchun biroz kutib
    }
    ~AzService() override
    {
        stopTimer();
        azgate::trackFn = nullptr; azgate::paywallFn = nullptr;
        pool.removeAllJobs (true, 4000);
        savePending();
        props->saveIfNeeded(); mirror->saveIfNeeded();
    }

    // ------------------------------------------------------------ litsenziya
    bool hasPublicKey() const { return ! pubN.isZero(); }
    Info verify (const juce::String& keyIn) const
    {
        Info info;
        auto key = keyIn.removeCharacters (" \t\r\n");
        if (key.isEmpty())             { info.error = U8 ("Kalit kiritilmagan"); return info; }
        if (! key.startsWith ("AZB1.")) { info.error = U8 ("Kalit formati noto'g'ri"); return info; }
        if (! hasPublicKey())          { info.error = U8 ("Plaginda ochiq kalit yo'q (admin hali sozlamagan)"); return info; }
        juce::MemoryBlock payload;
        if (! checkSignature (key, "AZB1", payload)) { info.error = U8 ("Imzo tasdiqlanmadi \xe2\x80\x94 kalit haqiqiy emas"); return info; }
        auto j = juce::JSON::parse (payload.toString());
        if (! j.isObject()) { info.error = U8 ("Kalit ma'lumoti o'qilmadi"); return info; }
        info.user = j["u"].toString(); info.expires = j["e"].toString(); info.keyId = j["k"].toString();
        const auto p = j["p"].toString().toLowerCase();
        if (p != azsvc::product && p != "bundle") { info.error = U8 ("Bu kalit boshqa mahsulot uchun (") + (p.isEmpty() ? juce::String ("AZ BEATS") : p.toUpperCase()) + ")"; return info; }
        juce::StringArray devs; devs.addTokens (j["d"].toString().toUpperCase(), ",", ""); devs.trim(); devs.removeEmptyStrings();
        if (! devs.contains (azsvc::deviceCode())) { info.error = U8 ("Bu kalit boshqa kompyuter uchun (sizning ID: ") + azsvc::deviceCode() + ")"; return info; }
        {
            const juce::ScopedLock sl (lock);
            if (revoked.contains (info.keyId)) { info.error = U8 ("Kalit bekor qilingan. Admin bilan bog'laning."); return info; }
        }
        if (! azsvc::isYmd (info.expires) || info.expires < effectiveToday()) { info.error = U8 ("Obuna muddati tugagan (") + info.expires + ")"; return info; }
        info.tier = j["t"].toString().toLowerCase();
        if (info.tier != "pro" && info.tier != "start") info.tier = "pro";
        info.valid = true;
        return info;
    }
    Info activate (const juce::String& key, bool refresh = true)
    {
        auto info = verify (key);
        if (info.valid)
        {
            props->setValue ("licenseKey", key.removeCharacters (" \t\r\n")); props->saveIfNeeded();
            if (readSealedDate ("act_" + info.keyId).isEmpty()) writeSealed ("act_" + info.keyId, effectiveToday());
            ++epoch; azgate::pro = current().isPro(); notify();
            track ("activated");
            if (refresh) refreshOnline (true);
        }
        return info;
    }
    void deactivate() { props->removeValue ("licenseKey"); props->saveIfNeeded(); ++epoch; azgate::pro = false; notify(); }

    Info current() const
    {
        auto key = props->getValue ("licenseKey");
        if (key.isEmpty()) return {};
        const juce::ScopedLock sl (lock);
        const auto day = effectiveToday();
        if (key != cKey || day != cDay || cEpoch != epoch.load())
        {
            cInfo = verify (key); cKey = key; cDay = day; cEpoch = epoch.load();
            if (cInfo.valid)
            {
                auto ref = juce::jmax (readSealedDate ("lastOnline"), readSealedDate ("act_" + cInfo.keyId));
                if (ref.isEmpty() || azsvc::daysBetween (ref, day) > azsvc::onlineCheckDays)
                {
                    cInfo.valid = false;
                    cInfo.error = U8 ("Obunani tekshirish uchun internetga ulaning va \"Yangilash\"ni bosing (14 kunda bir marta)");
                }
            }
        }
        return cInfo;
    }
    juce::String onlineStatus() const { const juce::ScopedLock sl (lock); return status; }
    juce::String lastOnline() const   { return readSealedDate ("lastOnline"); }

    // ------------------------------------------------------------ to'lov
    void openPayPage (const juce::String& plan = {})
    {
        track ("buy_click");
        props->setValue ("waitUntil", juce::Time::currentTimeMillis() + 3 * 86400000LL); props->saveIfNeeded();
        juce::URL u (azsvc::payPageUrl);
        u = u.withParameter ("p", azsvc::product).withParameter ("d", azsvc::deviceCode());
        if (plan.isNotEmpty()) u = u.withParameter ("plan", plan);
        u.launchInDefaultBrowser();
        nextClaim = juce::Time::currentTimeMillis() + 20000;
    }
    bool waitingForPayment() const { return (juce::int64) props->getValue ("waitUntil", "0").getLargeIntValue() > juce::Time::currentTimeMillis() && ! current().isPro(); }
    bool requestPending() const { return pendingRequest.load(); }
    juce::var plans() const { const juce::ScopedLock sl (lock); return plansCache; }

    // ------------------------------------------------------------ statistika
    bool telemetryEnabled() const { return props->getBoolValue ("telemetry", true); }
    void setTelemetry (bool on) { props->setValue ("telemetry", on); props->saveIfNeeded(); if (! on) { const juce::ScopedLock sl (lock); pending.clear(); } }
    void track (const juce::String& f, int n = 1)
    {
        if (n <= 0 || f.isEmpty()) return;
        const juce::ScopedLock sl (lock);
        if (! props->getBoolValue ("telemetry", true) && ! f.startsWith ("lock:") && f != "buy_click") return;
        pending.set (f, (int) pending[f] + n);
    }
    void editorOpened()  { track ("session"); openedAt = juce::Time::getMillisecondCounterHiRes(); ++openEditors; nextOnline = juce::jmin (nextOnline, juce::Time::currentTimeMillis() + 3000); }
    void editorClosed()
    {
        if (openEditors > 0 && --openEditors == 0 && openedAt > 0)
        {
            track ("time", (int) ((juce::Time::getMillisecondCounterHiRes() - openedAt) / 1000.0));
            openedAt = 0; savePending();
        }
    }
    void sendFeedback (int rating, const juce::String& text, std::function<void (bool)> done)
    {
        track ("feedback");
        auto info = current();
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("p", azsvc::product); o->setProperty ("d", azsvc::deviceCode()); o->setProperty ("r", rating);
        o->setProperty ("text", text.substring (0, 1000)); o->setProperty ("v", JucePlugin_VersionString); o->setProperty ("h", azsvc::hostName());
        o->setProperty ("k", info.keyId); o->setProperty ("t", info.isPro() ? info.tier : juce::String ("free"));
        const auto body = juce::JSON::toString (juce::var (o.get()), true);
        pool.addJob ([this, body, done]
        {
            auto url = serverUrl (false);
            bool ok = url.isNotEmpty() && post (url + "/v1/feedback", body).isObject();
            juce::MessageManager::callAsync ([done, ok] { if (done) done (ok); });
        });
    }

    // ------------------------------------------------------------ onlayn
    void refreshOnline (bool force)
    {
        if (busy.exchange (true)) return;
        if (force) props->setValue ("srvCheckedAt", "0");
        pool.addJob ([this] { doOnline(); busy = false; juce::MessageManager::callAsync ([w = juce::WeakReference<AzService> (this)] { if (auto* s = w.get()) s->afterOnline(); }); });
    }

    // ---- AZ-LOOPS: DEMO rejimida ishlatilgan looplar (AZ BEATS "Bepul" tarifi qoidasi: N tagacha, "Bepul" looplar cheksiz)
    juce::StringArray loopsUsed() const
    {
        juce::StringArray best;
        for (auto* p : { props.get(), mirror.get() })
        {
            auto v = p->getValue ("loopsUsed"), s = p->getValue ("loopsUsed_s");
            if (v.isEmpty() && s.isEmpty()) continue;
            if (azsvc::seal ("loopsUsed=" + v) != s) { loopsLocked = true; continue; }   // qo'lda tahrirlangan
            juce::StringArray a; a.addTokens (v, ",", ""); a.removeEmptyStrings();
            if (a.size() > best.size()) best = a;
        }
        return best;
    }
    bool loopsCounterLocked() const { loopsUsed(); return loopsLocked; }
    bool registerLoopUse (const juce::String& id, int limit)
    {
        auto a = loopsUsed();
        if (a.contains (id)) return true;
        if (loopsLocked || a.size() >= limit) return false;
        a.add (id); writeSealed ("loopsUsed", a.joinIntoString (","));
        return true;
    }

    void addListener (Listener* l)    { listeners.addIfNotAlreadyThere (l); }
    void removeListener (Listener* l) { listeners.removeFirstMatchingValue (l); }

private:
    static juce::String U8 (const char* s) { return juce::String::fromUTF8 (s); }

    // ---- muhrlangan sanalar (sozlamalar fayli + ko'zgu fayl)
    void writeSealed (const juce::String& k, const juce::String& v)
    {
        const auto s = azsvc::seal (k + "=" + v);
        for (auto* p : { props.get(), mirror.get() }) { p->setValue (k, v); p->setValue (k + "_s", s); p->saveIfNeeded(); }
    }
    juce::String readSealedDate (const juce::String& k) const
    {
        juce::String best;
        for (auto* p : { props.get(), mirror.get() })
        {
            auto v = p->getValue (k), s = p->getValue (k + "_s");
            if (azsvc::isYmd (v) && azsvc::seal (k + "=" + v) == s && v > best) best = v;
        }
        return best;
    }
    juce::String effectiveToday() const
    {
        auto seen = readSealedDate ("maxSeen"), now = azsvc::todayYmd();
        if (now > seen) { const_cast<AzService*> (this)->writeSealed ("maxSeen", now); return now; }
        return seen;
    }

    bool checkSignature (const juce::String& text, const juce::String& prefix, juce::MemoryBlock& payload) const
    {
        if (! hasPublicKey() || ! text.startsWith (prefix + ".")) return false;
        auto rest = text.substring (prefix.length() + 1);
        auto b64 = rest.upToFirstOccurrenceOf (".", false, false).replaceCharacter ('-', '+').replaceCharacter ('_', '/');
        auto sigHex = rest.fromFirstOccurrenceOf (".", false, false);
        while (b64.length() % 4) b64 << "=";
        payload.reset();
        { juce::MemoryOutputStream mo (payload, false); if (b64.isEmpty() || sigHex.isEmpty() || ! juce::Base64::convertFromBase64 (mo, b64)) return false; }
        juce::SHA256 sha (payload.getData(), payload.getSize());
        juce::BigInteger expected; expected.loadFromMemoryBlock (sha.getRawData());
        juce::BigInteger sig; sig.parseString (sigHex, 16);
        if (sig.isZero() || sig >= pubN) return false;
        sig.exponentModulo (pubE, pubN);
        return sig == expected;
    }

    void loadRevokedLocal()
    {
        juce::StringArray ids;
        ids.addTokens (props->getValue ("revokedIds"), "|", ""); ids.removeEmptyStrings();
        const juce::ScopedLock sl (lock); revoked = ids;
    }
    void setRevoked (const juce::StringArray& ids)
    {
        props->setValue ("revokedIds", ids.joinIntoString ("|")); props->saveIfNeeded();
        { const juce::ScopedLock sl (lock); revoked = ids; }
        ++epoch;
    }

    // ---- statistika navbati (diskda ham saqlanadi: internet bo'lmasa keyin yuboriladi)
    void loadPending()
    {
        auto v = juce::JSON::parse (props->getValue ("tmPending"));
        if (auto* o = v.getDynamicObject()) for (auto& p : o->getProperties()) pending.set (p.name.toString(), (int) p.value);
    }
    void savePending()
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        { const juce::ScopedLock sl (lock); for (auto& p : pending) o->setProperty (p.name, (int) p.value); }
        props->setValue ("tmPending", juce::JSON::toString (juce::var (o.get()), true)); props->saveIfNeeded();
    }

    // ---- HTTP
    juce::var post (const juce::String& url, const juce::String& body, juce::StringPairArray* headers = nullptr) const
    {
        int code = 0;
        auto u = juce::URL (url).withPOSTData (body);
        auto opt = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData).withExtraHeaders ("Content-Type: application/json")
                       .withConnectionTimeoutMs (12000).withStatusCode (&code).withResponseHeaders (headers);
        if (auto s = u.createInputStream (opt)) { auto t = s->readEntireStreamAsString(); if (code == 200) return juce::JSON::parse (t); }
        return {};
    }
    juce::String get (const juce::String& url, int* codeOut = nullptr, juce::StringPairArray* headers = nullptr) const
    {
        int code = 0;
        auto opt = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (12000).withStatusCode (&code).withResponseHeaders (headers);
        juce::String t;
        if (auto s = juce::URL (url).createInputStream (opt)) t = s->readEntireStreamAsString();
        if (codeOut) *codeOut = code;
        return code == 200 ? t : juce::String();
    }
    juce::String serverUrl (bool refresh)
    {
        auto cached = props->getValue ("serverUrl");
        const auto checked = props->getValue ("srvCheckedAt", "0").getLargeIntValue();
        if (refresh || cached.isEmpty() || juce::Time::currentTimeMillis() - checked > 86400000LL)
        {
            auto t = get (juce::String (azsvc::serverCfgUrl) + "?t=" + juce::String (juce::Time::currentTimeMillis() / 600000));
            auto u = juce::JSON::parse (t)["url"].toString().trim();
            if (u.startsWith ("https://")) { cached = u.trimCharactersAtEnd ("/"); props->setValue ("serverUrl", cached); }
            props->setValue ("srvCheckedAt", juce::String (juce::Time::currentTimeMillis()));
        }
        return cached;
    }

    void markOnline (const juce::String& serverDay)
    {
        auto day = azsvc::isYmd (serverDay) ? serverDay : azsvc::todayYmd();
        if (day > readSealedDate ("maxSeen")) writeSealed ("maxSeen", day);
        writeSealed ("lastOnline", day);
        ++epoch;
    }

    // ishchi oqim
    void doOnline()
    {
        auto info = current();
        const auto keyNow = props->getValue ("licenseKey");
        juce::String st;
        auto url = serverUrl (props->getValue ("srvCheckedAt") == "0");
        bool ok = false;
        if (url.isNotEmpty())
        {
            // 1) holat + bekor qilinganlar + server sanasi
            Info raw = keyNow.isNotEmpty() ? verify (keyNow) : Info();
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("p", azsvc::product); o->setProperty ("d", azsvc::deviceCode()); o->setProperty ("k", raw.keyId);
            o->setProperty ("v", JucePlugin_VersionString); o->setProperty ("h", azsvc::hostName());
            o->setProperty ("os", juce::SystemStats::getOperatingSystemName()); o->setProperty ("t", info.isPro() ? info.tier : juce::String ("free"));
            auto r = post (url + "/v1/check", juce::JSON::toString (juce::var (o.get()), true));
            if (r.isObject() && (bool) r["ok"])
            {
                ok = true;
                juce::StringArray ids; if (auto* a = r["revoked"].getArray()) for (auto& v : *a) ids.add (v.toString());
                setRevoked (ids);
                markOnline (r["date"].toString());
                st = U8 ("Onlayn tekshirildi: ") + r["date"].toString();
            }
            // 2) admin tasdiqlagan kalit (yangi yoki uzaytirilgan)
            auto cur = current();
            const bool needKey = ! cur.isPro() || (azsvc::isYmd (cur.expires) && azsvc::daysBetween (effectiveToday(), cur.expires) <= 5);
            if (ok && needKey)
            {
                auto c = juce::JSON::parse (get (url + "/v1/claim?p=" + juce::String (azsvc::product) + "&d=" + azsvc::deviceCode()));
                pendingRequest = (bool) c["pending"];
                auto key = c["key"].toString();
                if (key.startsWith ("AZB1.") && key != keyNow)
                {
                    auto ni = verify (key);
                    if (ni.valid && (! cur.isPro() || ni.expires > cur.expires))
                    {
                        juce::MessageManager::callAsync ([w = juce::WeakReference<AzService> (this), key]
                        {
                            auto* s = w.get(); if (s == nullptr) return;
                            auto a = s->activate (key, false);
                            if (a.valid) { s->props->setValue ("waitUntil", "0"); s->toastAll (U8 ("PRO faollashtirildi! ") + a.expires + U8 (" gacha. Rahmat!")); }
                        });
                    }
                }
            }
            // 3) tariflar (narxlar admin panelda o'zgaradi)
            auto pl = juce::JSON::parse (get (url + "/v1/plans?p=" + juce::String (azsvc::product)));
            if (pl.isObject() && (bool) pl["ok"]) { const juce::ScopedLock sl (lock); plansCache = pl; }
            // 4) statistika
            uploadPending (url);
        }
        if (! ok)
        {
            // zaxira: GitHub'dagi imzolangan bekor qilinganlar ro'yxati
            int code = 0; juce::StringPairArray h;
            auto text = get (juce::String (azsvc::revokedUrl) + "?t=" + juce::String (juce::Time::currentTimeMillis() / 60000), &code, &h).trim();
            juce::MemoryBlock payload;
            if (code == 200 && checkSignature (text, "AZR1", payload))
            {
                juce::StringArray ids; if (auto* a = juce::JSON::parse (payload.toString())["r"].getArray()) for (auto& v : *a) ids.add (v.toString());
                setRevoked (ids);
                markOnline (azsvc::dateFromHttp (h.getValue ("Date", h.getValue ("date", {}))));
                st = U8 ("Onlayn tekshirildi (zaxira): ") + readSealedDate ("lastOnline");
            }
            else st = code == 0 ? U8 ("Internet yo'q \xe2\x80\x94 keyinroq qayta uriniladi") : U8 ("Server javob bermadi (") + juce::String (code) + ")";
        }
        const juce::ScopedLock sl (lock); status = st;
    }
    void uploadPending (const juce::String& url)
    {
        juce::NamedValueSet snap;
        { const juce::ScopedLock sl (lock); snap = pending; pending.clear(); }
        if (snap.isEmpty()) return;
        auto info = current();
        juce::DynamicObject::Ptr ev = new juce::DynamicObject();
        for (auto& p : snap) ev->setProperty (p.name, p.value);
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("p", azsvc::product); o->setProperty ("d", azsvc::deviceCode()); o->setProperty ("k", info.keyId);
        o->setProperty ("t", info.isPro() ? info.tier : juce::String ("free")); o->setProperty ("v", JucePlugin_VersionString);
        o->setProperty ("h", azsvc::hostName()); o->setProperty ("os", juce::SystemStats::getOperatingSystemName());
        o->setProperty ("ev", juce::var (ev.get()));
        auto r = post (url + "/v1/events", juce::JSON::toString (juce::var (o.get()), true));
        if (! (r.isObject() && (bool) r["ok"]))
        {   // qaytarib qo'yamiz
            const juce::ScopedLock sl (lock);
            for (auto& p : snap) pending.set (p.name, (int) pending[p.name] + (int) p.value);
        }
        lastUpload = juce::Time::currentTimeMillis();
        savePending();
    }
    void afterOnline() { azgate::pro = current().isPro(); notify(); }

    void timerCallback() override
    {
        const bool p = current().isPro();
        if (azgate::pro.load() != p) { azgate::pro = p; notify(); }
        const auto now = juce::Time::currentTimeMillis();
        if (++ticks % 30 == 0) savePending();   // DAW qulasa ham statistika yo'qolmasin
        if (now >= nextOnline)
        {
            nextOnline = now + (openEditors > 0 ? 10 * 60000LL : 6 * 3600000LL);
            refreshOnline (false);
        }
        else if (waitingForPayment() && openEditors > 0 && now >= nextClaim)
        {
            nextClaim = now + 60000;          // to'lov kutilyapti: har daqiqada tekshirish
            refreshOnline (false);
        }
    }

    void paywall (const char* f)
    {
        auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
        Listener* target = nullptr;
        for (auto* l : listeners) if (under != nullptr && l->ownsComponent (under)) target = l;
        if (target == nullptr) target = listeners.getLast();
        if (target != nullptr) target->showPaywall (f);
    }
    void notify()                         { for (auto* l : listeners) l->serviceChanged(); }
    void toastAll (const juce::String& s) { for (auto* l : listeners) l->toast (s); }

    std::unique_ptr<juce::PropertiesFile> props, mirror;
    juce::BigInteger pubE, pubN;
    mutable bool loopsLocked = false;
    juce::CriticalSection lock;
    juce::StringArray revoked;
    juce::String status;
    juce::var plansCache;
    juce::NamedValueSet pending;
    mutable juce::String cKey, cDay; mutable int cEpoch = -1; mutable Info cInfo;
    std::atomic<int> epoch { 0 };
    std::atomic<bool> busy { false }, pendingRequest { false };
    juce::int64 nextOnline = 0, nextClaim = 0, lastUpload = 0;
    double openedAt = 0; int openEditors = 0, ticks = 0;
    juce::Array<Listener*> listeners;
    juce::ThreadPool pool { 1 };
    JUCE_DECLARE_WEAK_REFERENCEABLE (AzService)
};
