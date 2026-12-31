// =============================================================================
//  DAW avtomatizatsiyasi (Cubase R / W, Ableton, FL Studio, Logic, Reaper ...)
//  · har bir boshqaruv host parametri sifatida e'lon qilinadi (barqaror ID'lar — loyihalar mos qoladi)
//  · READ: host avtomatizatsiyasi qiymatni o'zgartirsa — plagin holatiga qo'llanadi, UI ham yangilanadi
//  · WRITE / TOUCH / LATCH: plagin oynasida knob / fader burilsa — host'ga beginChangeGesture -> qiymat -> endChangeGesture
//    yuboriladi, ya'ni DAW avtomatizatsiya chizig'iga yoziladi
//  · ikki tomonlama: holatdagi qiymat va host qiymati alohida kuzatiladi, shuning uchun bir-birini aylantirmaydi
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include <vector>

namespace azauto
{
struct Def
{
    juce::String id, name;
    float lo = 0, hi = 1, def = 0;
    int kind = 0;                        // 0 — uzluksiz, 1 — yoqish / o'chirish
    std::function<float()> get;          // plagin holatidan o'qish (xabar oqimi)
    std::function<void (float)> set;     // plagin holatiga yozish (xabar oqimi)
    float centre = 0;                    // > 0: skew o'rtasi (masalan cutoff 1000 Hz)
    juce::String unit;
};

class Binder : private juce::Timer
{
public:
    std::atomic<int> hostTick { 0 };     // host avtomatizatsiyasi qiymatni o'zgartirdi — UI yangilansin

    // protsessor konstruktorida chaqiriladi (parametrlar ro'yxati keyin o'zgarmaydi)
    void build (juce::AudioProcessor& proc, std::vector<Def> defs)
    {
        for (auto& d : defs)
        {
            juce::RangedAudioParameter* p = nullptr;
            if (d.kind == 1)
                p = new juce::AudioParameterBool (juce::ParameterID { d.id, 1 }, d.name, d.def > 0.5f);
            else
            {
                juce::NormalisableRange<float> r (d.lo, d.hi);
                if (d.centre > d.lo && d.centre < d.hi) r.setSkewForCentre (d.centre);
                p = new juce::AudioParameterFloat (juce::ParameterID { d.id, 1 }, d.name, r, d.def,
                                                   juce::AudioParameterFloatAttributes().withLabel (d.unit));
            }
            proc.addParameter (p);
            ps.push_back ({ std::move (d), p });
        }
    }
    void start() { resync(); startTimerHz (50); }
    // DAW loyihasi yuklangach: host parametrlarini holatga jimgina tenglash (host'ga yozmasdan)
    void resync()
    {
        for (auto& x : ps)
        {
            const float sv = safeGet (x);
            x.p->setValue (x.p->convertTo0to1 (x.d.kind == 1 ? (sv > 0.5f ? 1.0f : 0.0f) : juce::jlimit (x.d.lo, x.d.hi, sv)));
            x.lastHost = hostValue (x); x.lastState = sv;
        }
    }
    int size() const { return (int) ps.size(); }

private:
    struct P
    {
        Def d; juce::RangedAudioParameter* p = nullptr;
        float lastHost = 0, lastState = 0; bool gesture = false; juce::uint32 gestureAt = 0;
    };
    static float safeGet (P& x) { return x.d.get ? x.d.get() : x.d.def; }
    static float hostValue (P& x) { return x.p->convertFrom0to1 (x.p->getValue()); }

    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounter();
        bool changed = false;
        for (auto& x : ps)
        {
            const float tol = x.d.kind == 1 ? 0.5f : (x.d.hi - x.d.lo) * 1.0e-4f;
            const float hv = hostValue (x);
            if (std::abs (hv - x.lastHost) > tol)
            {   // host (avtomatizatsiya yoki host'ning o'z paneli) o'zgartirdi -> plaginga
                if (x.d.set) x.d.set (x.d.kind == 1 ? (hv > 0.5f ? 1.0f : 0.0f) : hv);
                x.lastHost = hv; x.lastState = safeGet (x); changed = true;
                continue;
            }
            const float sv = safeGet (x);
            if (std::abs (sv - x.lastState) > tol)
            {   // foydalanuvchi plagin oynasida o'zgartirdi -> host'ga (WRITE / TOUCH)
                if (! x.gesture) { x.p->beginChangeGesture(); x.gesture = true; }
                const float c = x.d.kind == 1 ? (sv > 0.5f ? 1.0f : 0.0f) : juce::jlimit (x.d.lo, x.d.hi, sv);
                x.p->setValueNotifyingHost (x.p->convertTo0to1 (c));
                x.lastState = sv; x.lastHost = hostValue (x); x.gestureAt = now;
            }
            if (x.gesture && now - x.gestureAt > 350) { x.p->endChangeGesture(); x.gesture = false; }
        }
        if (changed) ++hostTick;
    }

    std::vector<P> ps;
};
} // namespace azauto
