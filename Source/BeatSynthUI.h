// =============================================================================
//  AZ SYNTH oynasi — AZ BEAT ichida (Beat.h oxirida qo'shiladi, az nomlar fazosida)
//  Yuqori panel (tahlil, variant, generatsiya, MIDI) \xb7 janrlar \xb7 treklar (Synth / Audio sample / VST) \xb7
//  qo'shiq tuzilmasi \xb7 akkordlar \xb7 notalar (zoom, grid, kick qatori) \xb7 ovozni sozlash
// =============================================================================
#pragma once

class SynthMidiChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::File()> makeFile;
    SynthMidiChip() { setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                      setTooltip (juce::String::fromUTF8 ("Synth treklarini MIDI sifatida DAW'ga sudrab tashlang (har trek alohida)")); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (juce::Colour (0xff2b2418)); g.fillRoundedRectangle (r, 7);
        g.setColour (juce::Colour (0xff5a4520)); g.drawRoundedRectangle (r, 7, 1);
        label (g, juce::String::fromUTF8 ("MIDI \xe2\x86\x92 DAW"), r, 12, juce::Colour (0xfff2c27a), juce::Justification::centred, 700);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 4 || ! makeFile) return;
        dragging = true;
        if (! azgate::allow ("synth_midi")) return;
        azgate::track ("synth_midi");
        const auto f = makeFile();
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    bool dragging = false;
};

inline void wrapText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, float h, juce::Colour c, int lines)
{
    g.setColour (c); g.setFont (font (h, 500));
    g.drawFittedText (t, r.toNearestInt(), juce::Justification::topLeft, lines, 1.0f);
}

// ============================================================================= Effect oynasi (trek effektlari)
class FxPanel : public juce::Component
{
public:
    std::function<synth::FxParams()> get;
    std::function<void (const synth::FxParams&, const juce::String& preset)> set;
    std::function<juce::String()> presetName, trackName;
    std::function<void()> onClose;
    // VST effekt slotlari (ixtiyoriy): ulangan bo'lsa yuqorida 2 ta slot ko'rinadi
    std::function<juce::String (int)> insName;                 // "" — bo'sh
    std::function<int (int)> insStatus;                       // 0 bo'sh, 1 yuklanmoqda, 2 tayyor, 3 xato
    std::function<bool (int)> insBypassed;
    std::function<void (int, bool)> setInsBypass;
    std::function<void (int, juce::Component*)> onInsMenu;
    std::function<void (int)> onInsOpen;
    bool hasInserts() const { return (bool) onInsMenu; }
    FxPanel()
    {
        for (int s2 = 0; s2 < 2; ++s2)
        {
            auto tbi = [this] (juce::TextButton& b, const juce::String& t) { addChildComponent (b); b.setButtonText (t); b.getProperties().set ("radius", 4.0f); b.setWantsKeyboardFocus (false); };
            tbi (insB[s2], {}); tbi (insOpenB[s2], juce::String::fromUTF8 ("\xe2\x9c\x8e")); tbi (insBypB[s2], juce::String::fromUTF8 ("\xe2\x8f\xbb"));
            insBypB[s2].setClickingTogglesState (true); insBypB[s2].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3bc9b0));
            insBypB[s2].setTooltip (juce::String::fromUTF8 ("Effektni yoqish / o'chirish (bypass)"));
            insOpenB[s2].setTooltip (juce::String::fromUTF8 ("Plagin oynasini ochish"));
            insB[s2].setTooltip (juce::String::fromUTF8 ("VST effekt tanlash (AZ effektlaridan oldin ishlaydi)"));
            insB[s2].onClick = [this, s2] { if (onInsMenu) onInsMenu (s2, &insB[s2]); };
            insOpenB[s2].onClick = [this, s2] { if (onInsOpen) onInsOpen (s2); };
            insBypB[s2].onClick = [this, s2] { if (setInsBypass) setInsBypass (s2, ! insBypB[s2].getToggleState()); };
        }
        auto tb = [this] (juce::TextButton& b, const juce::String& t) { addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", 5.0f); b.setWantsKeyboardFocus (false); };
        tb (closeB, juce::String::fromUTF8 ("\xe2\x9c\x95")); closeB.onClick = [this] { if (onClose) onClose(); };
        tb (resetB, "Reset"); resetB.onClick = [this] { if (set) set ({}, {}); refresh(); };
        tb (prevB, juce::String::fromUTF8 ("\xe2\x97\x80")); tb (nextB, juce::String::fromUTF8 ("\xe2\x96\xb6"));
        prevB.onClick = [this] { stepPreset (-1); }; nextB.onClick = [this] { stepPreset (+1); };
        resetB.setTooltip (juce::String::fromUTF8 ("Barcha effektlarni o'chirish"));
        // modullar
        static const char* modNames[] = { "SATURATION", "DOUBLER", "CHORUS", "PHASER", "DELAY", "REVERB", "OUT" };
        for (int m = 0; m < 7; ++m)
        {
            auto* b = onB.add (new juce::TextButton (modNames[m])); addAndMakeVisible (b);
            b->setClickingTogglesState (m < 6); b->getProperties().set ("radius", 4.0f); b->setWantsKeyboardFocus (false);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3bc9b0)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff101012));
            if (m < 6) b->onClick = [this, m, b] { auto p = cur(); bool& on = m == 0 ? p.sat.on : m == 1 ? p.dbl.on : m == 2 ? p.cho.on : m == 3 ? p.pha.on : m == 4 ? p.dly.on : p.rev.on; on = b->getToggleState(); push (p); };
        }
        using F = synth::FxParams;
        auto P = [this] (int mod, const char* name, double lo, double hi, double mid, std::function<float& (F&)> ref, std::function<juce::String (double)> fmt)
        { params.push_back ({ mod, name, lo, hi, mid, ref, fmt }); };
        auto pct = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
        auto ms = [] (double v) { return juce::String ((int) v) + " ms"; };
        auto hz = [] (double v) { return v >= 1000 ? juce::String (v / 1000.0, 1) + "k" : juce::String ((int) v); };
        P (0, "DRIVE", 0, 1, 0.3, [] (F& p) -> float& { return p.sat.drive; }, pct);
        P (0, "MIX",   0, 1, 0.5, [] (F& p) -> float& { return p.sat.mix; }, pct);
        P (1, "WIDTH", 0, 1, 0.5, [] (F& p) -> float& { return p.dbl.width; }, pct);
        P (1, "MIX",   0, 1, 0.5, [] (F& p) -> float& { return p.dbl.mix; }, pct);
        P (2, "RATE",  0.05, 6, 0.8, [] (F& p) -> float& { return p.cho.rate; }, [] (double v) { return juce::String (v, 2) + " Hz"; });
        P (2, "DEPTH", 0, 1, 0.5, [] (F& p) -> float& { return p.cho.depth; }, pct);
        P (2, "MIX",   0, 1, 0.5, [] (F& p) -> float& { return p.cho.mix; }, pct);
        P (3, "RATE",  0.02, 4, 0.3, [] (F& p) -> float& { return p.pha.rate; }, [] (double v) { return juce::String (v, 2) + " Hz"; });
        P (3, "DEPTH", 0, 1, 0.5, [] (F& p) -> float& { return p.pha.depth; }, pct);
        P (3, "FB",    0, 1, 0.5, [] (F& p) -> float& { return p.pha.fb; }, pct);
        P (3, "MIX",   0, 1, 0.5, [] (F& p) -> float& { return p.pha.mix; }, pct);
        P (4, "FEEDBK", 0, 0.92, 0.4, [] (F& p) -> float& { return p.dly.fb; }, pct);
        P (4, "TONE",  0, 1, 0.5, [] (F& p) -> float& { return p.dly.tone; }, pct);
        P (4, "MIX",   0, 1, 0.3, [] (F& p) -> float& { return p.dly.mix; }, pct);
        P (5, "PRE",   0, 200, 30, [] (F& p) -> float& { return p.rev.pre; }, ms);
        P (5, "SIZE",  0, 1, 0.6, [] (F& p) -> float& { return p.rev.size; }, pct);
        P (5, "DAMP",  0, 1, 0.4, [] (F& p) -> float& { return p.rev.damp; }, pct);
        P (5, "WIDTH", 0, 1, 0.5, [] (F& p) -> float& { return p.rev.width; }, pct);
        P (5, "LOW",   20, 2000, 200, [] (F& p) -> float& { return p.rev.low; }, hz);
        P (5, "HIGH",  1000, 20000, 6000, [] (F& p) -> float& { return p.rev.high; }, hz);
        P (5, "MIX",   0, 1, 0.3, [] (F& p) -> float& { return p.rev.mix; }, pct);
        P (6, "OUTPUT", -18, 6, 0, [] (F& p) -> float& { return p.out; }, [] (double v) { return juce::String (v, 1) + " dB"; });
        for (size_t i = 0; i < params.size(); ++i)
        {
            auto* sl = sliders.add (new juce::Slider (juce::Slider::LinearVertical, juce::Slider::NoTextBox));
            addAndMakeVisible (sl); sl->setRange (params[i].lo, params[i].hi, 0); sl->setSkewFactorFromMidPoint (params[i].mid);
            sl->setColour (juce::Slider::thumbColourId, juce::Colour (0xffd9d9de)); sl->setColour (juce::Slider::trackColourId, juce::Colour (0xff3bc9b0));
            sl->setColour (juce::Slider::backgroundColourId, juce::Colour (0xff15151a));
            sl->onValueChange = [this, i, sl] { auto p = cur(); params[i].ref (p) = (float) sl->getValue(); push (p); };
        }
        addAndMakeVisible (syncBox); for (int k = 0; k < synth::numDlySync; ++k) syncBox.addItem (synth::dlySyncNames[k], k + 1);
        syncBox.onChange = [this] { auto p = cur(); p.dly.sync = syncBox.getSelectedId() - 1; push (p); };
        addAndMakeVisible (pingT); pingT.setButtonText ("Ping-pong"); pingT.setWantsKeyboardFocus (false);
        pingT.onClick = [this] { auto p = cur(); p.dly.ping = pingT.getToggleState(); push (p); };
        // tayyor sozlamalar: bo'limlar ochiq/yopiq
        for (auto& pr : synth::fxPresets()) if (cats.isEmpty() || cats[cats.size() - 1] != juce::String::fromUTF8 (pr.cat)) cats.add (juce::String::fromUTF8 (pr.cat));
        open.resize ((size_t) cats.size(), false);
        open.back() = true;
    }
    void refresh()
    {
        const auto p = cur();
        const bool ons[] = { p.sat.on, p.dbl.on, p.cho.on, p.pha.on, p.dly.on, p.rev.on };
        for (int m = 0; m < 6; ++m) onB[m]->setToggleState (ons[m], juce::dontSendNotification);
        auto pc = p;
        for (size_t i = 0; i < params.size(); ++i) sliders[(int) i]->setValue (params[i].ref (pc), juce::dontSendNotification);
        syncBox.setSelectedId (p.dly.sync + 1, juce::dontSendNotification);
        pingT.setToggleState (p.dly.ping, juce::dontSendNotification);
        const auto pn = presetName ? presetName() : juce::String();
        for (int c = 0; c < cats.size(); ++c) for (auto& pr : synth::fxPresets()) if (juce::String::fromUTF8 (pr.cat) == cats[c] && juce::String::fromUTF8 (pr.name) == pn) open[(size_t) c] = true;
        refreshInserts();
        repaint();
    }
    void refreshInserts()
    {
        const bool has = hasInserts();
        for (int s2 = 0; s2 < 2; ++s2)
        {
            const auto nm = has && insName ? insName (s2) : juce::String();
            const int st = has && insStatus ? insStatus (s2) : 0;
            insB[s2].setVisible (has); insOpenB[s2].setVisible (has && nm.isNotEmpty()); insBypB[s2].setVisible (has && nm.isNotEmpty());
            insB[s2].setButtonText (nm.isEmpty() ? juce::String::fromUTF8 ("+ VST effekt ") + juce::String (s2 + 1)
                                                 : juce::String (s2 + 1) + ". " + nm + (st == 1 ? juce::String::fromUTF8 (" \xe2\x80\xa6") : st == 3 ? juce::String::fromUTF8 (" \xe2\x9a\xa0") : juce::String()));
            insBypB[s2].setToggleState (nm.isNotEmpty() && insBypassed && ! insBypassed (s2), juce::dontSendNotification);
            insOpenB[s2].setEnabled (st == 2);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        auto top = r.removeFromTop (30);
        closeB.setBounds (top.removeFromRight (30)); top.removeFromRight (6);
        resetB.setBounds (top.removeFromRight (64)); top.removeFromRight (12);
        nextB.setBounds (top.removeFromRight (28)); presetR = top.removeFromRight (220); prevB.setBounds (top.removeFromRight (28));
        r.removeFromTop (10);
        insR = {};
        if (hasInserts())
        {
            insR = r.removeFromTop (30);
            auto row = insR.withTrimmedLeft (96).reduced (0, 2);
            const int w = juce::jmin (300, (row.getWidth() - 12) / 2);
            for (int s2 = 0; s2 < 2; ++s2)
            {
                auto c = row.removeFromLeft (w); row.removeFromLeft (12);
                insOpenB[s2].setBounds (c.removeFromRight (28)); c.removeFromRight (3);
                insBypB[s2].setBounds (c.removeFromRight (28)); c.removeFromRight (3);
                insB[s2].setBounds (c);
            }
            r.removeFromTop (8);
        }
        browserR = r.removeFromRight (220); r.removeFromRight (12);
        modsR = r;
        // modullar ikki qatorda: SATURATION · DOUBLER · CHORUS · PHASER / DELAY · REVERB · OUT
        const int cols[] = { 2, 2, 3, 4, 3, 7, 1 };
        const int rowOf[] = { 0, 0, 0, 0, 1, 1, 1 };
        const int rowHgt = (r.getHeight() - 8) / 2;
        size_t pi = 0;
        for (int row = 0; row < 2; ++row)
        {
            int slots = 0, mods = 0; for (int m = 0; m < 7; ++m) if (rowOf[m] == row) { slots += cols[m]; ++mods; }
            const float colW = (float) (r.getWidth() - (mods - 1) * 6) / (float) slots;
            float x = (float) r.getX();
            const int y0 = r.getY() + row * (rowHgt + 8);
            for (int m = 0; m < 7; ++m)
            {
                if (rowOf[m] != row) continue;
                const int w = (int) (colW * cols[m]);
                modR[m] = { (int) x, y0, w, rowHgt };
                onB[m]->setBounds (modR[m].getX() + 4, y0 + 6, w - 8, 22);
                const int extra = m == 4 ? 30 : 0;
                for (int k = 0; pi < params.size() && params[pi].mod == m; ++pi, ++k)
                    sliders[(int) pi]->setBounds (modR[m].getX() + (int) (k * colW + colW * 0.5f) - 14, y0 + 36 + extra, 28, rowHgt - 36 - extra - 40);
                if (m == 4)
                {
                    syncBox.setBounds (modR[m].getX() + 4, y0 + 34, w / 2 - 6, 24);
                    pingT.setBounds (modR[m].getX() + w / 2, y0 + 34, w / 2 - 4, 24);
                }
                x += w + 6;
            }
        }
    }
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (Colour (0xff0f0f13)); g.fillRoundedRectangle (b, 10);
        g.setColour (Colour (0xff5a4520)); g.drawRoundedRectangle (b.reduced (0.5f), 10, 1.5f);
        label (g, String::fromUTF8 ("EFFECT \xc2\xb7 ") + (trackName ? trackName() : String()), { 14, 12, 300, 30 }, 15, Colour (0xfff2c27a), Justification::centredLeft, 800);
        g.setColour (Colour (0xff16161c)); g.fillRoundedRectangle (presetR.toFloat(), 5);
        const auto pn = presetName ? presetName() : String();
        label (g, pn.isNotEmpty() ? pn : String::fromUTF8 ("<sozlanmagan>"), presetR.toFloat().reduced (8, 0), 12, Colours::white, Justification::centred, 600);
        if (! insR.isEmpty()) caps (g, "VST EFFEKTLAR", { (float) insR.getX() + 2, (float) insR.getCentreY() - 5, 92, 10 }, 8, Colour (0xff8b8b96));
        const bool ons[] = { cur().sat.on, cur().dbl.on, cur().cho.on, cur().pha.on, cur().dly.on, cur().rev.on, true };
        size_t pi = 0;
        for (int m = 0; m < 7; ++m)
        {
            auto r = modR[m].toFloat();
            g.setColour (ons[m] ? Colour (0xff17171d) : Colour (0xff121216)); g.fillRoundedRectangle (r, 7);
            g.setColour (Colour (0xff26262e)); g.drawRoundedRectangle (r.reduced (0.5f), 7, 1);
            auto pc = cur();
            for (; pi < params.size() && params[pi].mod == m; ++pi)
            {
                auto sb = sliders[(int) pi]->getBounds().toFloat();
                caps (g, params[pi].name, { sb.getCentreX() - 30, sb.getBottom() + 4, 60, 10 }, 7.5f, Colour (0xff9a9aa5));
                label (g, params[pi].fmt (params[pi].ref (pc)), { sb.getCentreX() - 32, sb.getBottom() + 16, 64, 13 }, 9.5f, ons[m] ? Colour (0xfff2c27a) : Colour (0xff6b6b76), Justification::centred, 700);
            }
            if (! ons[m]) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.withTrimmedTop (32), 7); }
        }
        // tayyor sozlamalar
        g.setColour (Colour (0xff121216)); g.fillRoundedRectangle (browserR.toFloat(), 7);
        g.setColour (Colour (0xff26262e)); g.drawRoundedRectangle (browserR.toFloat().reduced (0.5f), 7, 1);
        caps (g, "TAYYOR SOZLAMALAR", { (float) browserR.getX() + 10, (float) browserR.getY() + 8, 200, 10 }, 8, Colour (0xff8b8b96));
        rows.clear();
        float y = (float) browserR.getY() + 26;
        for (int c = 0; c < cats.size(); ++c)
        {
            rows.push_back ({ c, -1, y });
            label (g, String::fromUTF8 (open[(size_t) c] ? "\xe2\x96\xbe " : "\xe2\x96\xb8 ") + cats[c], { (float) browserR.getX() + 8, y, (float) browserR.getWidth() - 16, rowH }, 11, Colour (0xffc8c8d0), Justification::centredLeft, 700);
            y += rowH;
            if (! open[(size_t) c]) continue;
            const auto& ps = synth::fxPresets();
            for (int i = 0; i < (int) ps.size(); ++i)
            {
                if (String::fromUTF8 (ps[(size_t) i].cat) != cats[c]) continue;
                const bool selP = String::fromUTF8 (ps[(size_t) i].name) == pn;
                if (selP) { g.setColour (Colour (0xff5a4520)); g.fillRoundedRectangle ((float) browserR.getX() + 18, y + 1, (float) browserR.getWidth() - 28, rowH - 2, 4); }
                label (g, String::fromUTF8 (ps[(size_t) i].name), { (float) browserR.getX() + 26, y, (float) browserR.getWidth() - 36, rowH }, 11, selP ? Colour (0xfff2c27a) : Colour (0xff9a9aa5), Justification::centredLeft, selP ? 700 : 500);
                rows.push_back ({ c, i, y });
                y += rowH;
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! browserR.contains (e.getPosition())) return;
        for (auto& r : rows)
            if (e.position.y >= r.y && e.position.y < r.y + rowH)
            {
                if (r.preset < 0) open[(size_t) r.cat] = ! open[(size_t) r.cat];
                else loadPreset (r.preset);
                repaint(); return;
            }
    }
private:
    struct Param { int mod; const char* name; double lo, hi, mid; std::function<float& (synth::FxParams&)> ref; std::function<juce::String (double)> fmt; };
    std::vector<Param> params;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::TextButton> onB;
    juce::TextButton closeB, resetB, prevB, nextB;
    juce::ComboBox syncBox; juce::ToggleButton pingT;
    juce::Rectangle<int> presetR, browserR, modsR, modR[7], insR;
    juce::TextButton insB[2], insOpenB[2], insBypB[2];
    juce::StringArray cats; std::vector<bool> open;
    struct Row { int cat, preset; float y; };
    std::vector<Row> rows; static constexpr float rowH = 19.0f;
    synth::FxParams cur() const { return get ? get() : synth::FxParams(); }
    void push (const synth::FxParams& p) { if (set) set (p, presetName ? presetName() : juce::String()); azgate::trackT ("synth_fx_edit"); repaint(); }
    void loadPreset (int i)
    {
        const auto& ps = synth::fxPresets(); if (i < 0 || i >= (int) ps.size()) return;
        if (set) set (ps[(size_t) i].p, juce::String::fromUTF8 (ps[(size_t) i].name));
        azgate::track ("synth_fx_preset");
        refresh();
    }
    void stepPreset (int d)
    {
        const auto& ps = synth::fxPresets();
        const auto pn = presetName ? presetName() : juce::String();
        int cur = -1; for (int i = 0; i < (int) ps.size(); ++i) if (juce::String::fromUTF8 (ps[(size_t) i].name) == pn) cur = i;
        loadPreset ((cur + d + (int) ps.size()) % (int) ps.size());
    }
};

class SynthEditor : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer, private juce::ScrollBar::Listener
{
public:
    static constexpr int W = 1240, H = 1136;
    explicit SynthEditor (AzBeatPlugin& p) : plugin (p)
    {
        auto btn = [this] (juce::TextButton& b, const juce::String& t, float rad = 7.0f)
        { addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", rad); b.setWantsKeyboardFocus (false); };
        btn (genB, "Generatsiya"); genB.setToggleState (true, juce::dontSendNotification); genB.setColour (juce::TextButton::buttonOnColourId, gold);
        genB.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
        btn (prevB, juce::String::fromUTF8 ("\xe2\x97\x80")); btn (nextB, juce::String::fromUTF8 ("\xe2\x96\xb6"));
        btn (songB, juce::String::fromUTF8 ("Butun qo'shiq")); songB.setClickingTogglesState (true);
        songB.setColour (juce::TextButton::buttonOnColourId, teal);
        songB.setTooltip (juce::String::fromUTF8 ("Yoqilsa: DAW'da 64 taktlik qo'shiq (Intro \xe2\x86\x92 Kuplet \xe2\x86\x92 Naqorat ...) chalinadi. O'chiq: tanlangan bo'lim aylanadi."));
        btn (onB, juce::String::fromUTF8 ("\xe2\x97\x8f Beat'ga bog'langan"), 12); onB.setClickingTogglesState (true); onB.setColour (juce::TextButton::buttonOnColourId, teal);
        addAndMakeVisible (midiChip);
        midiChip.makeFile = [this] { return plugin.writeSynthMidi ((bool) tree()["songMode"]); };
        genB.onClick = [this] { azgate::track ("synth_gen"); plugin.synthGenerate (true, true); refreshAll(); };
        prevB.onClick = [this] { stepVariant (-1); };
        nextB.onClick = [this] { stepVariant (+1); };
        songB.onClick = [this] { azgate::track ("synth_song_mode"); tree().setProperty ("songMode", songB.getToggleState(), plugin.um()); repaint(); };
        onB.onClick = [this] { tree().setProperty ("enabled", onB.getToggleState(), plugin.um()); onB.setButtonText (onB.getToggleState() ? juce::String::fromUTF8 ("\xe2\x97\x8f Beat'ga bog'langan") : juce::String::fromUTF8 ("\xe2\x97\x8b Synth o'chiq")); };
        // janrlar
        for (int g = -1; g < synth::numGenres; ++g)
        {
            auto* b = genreB.add (new juce::TextButton (g < 0 ? juce::String::fromUTF8 ("Avto") : juce::String::fromUTF8 (synth::genres[g].name)));
            addAndMakeVisible (b); b->getProperties().set ("radius", 13.0f); b->setWantsKeyboardFocus (false);
            b->setColour (juce::TextButton::buttonOnColourId, gold); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
            b->onClick = [this, g]
            {
                azgate::track ("synth_genre");
                if (g < 0) { tree().setProperty ("genre", -1, plugin.um()); plugin.synthGenerate (false); }
                else plugin.synthApplyGenre (g);
                if (onBeatChanged) onBeatChanged();
                refreshAll();
            };
        }
        // treklar: M / S / ⋯
        for (int l = 0; l < synth::maxLayers; ++l)
        {
            auto* m = muteB.add (new juce::TextButton ("M")); auto* s = soloB.add (new juce::TextButton ("S"));
            auto* d = menuB.add (new juce::TextButton (juce::String::fromUTF8 ("\xe2\x8b\xaf")));
            for (auto* b : { m, s, d }) { addChildComponent (b); b->getProperties().set ("radius", 4.0f); b->setWantsKeyboardFocus (false); }
            m->setClickingTogglesState (true); s->setClickingTogglesState (true);
            m->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe5484d)); s->setColour (juce::TextButton::buttonOnColourId, gold);
            m->onClick = [this, l, m] { plugin.synthLayer (l).setProperty ("mute", m->getToggleState(), plugin.um()); };
            s->onClick = [this, l, s] { plugin.synthLayer (l).setProperty ("solo", s->getToggleState(), plugin.um()); };
            d->setTooltip (juce::String::fromUTF8 ("Trek: manba (Synth / Audio sample / VST), nom, rol, o'chirish"));
            d->onClick = [this, l] { trackMenu (l); };
        }
        // REC: tanlangan trekka MIDI klaviaturadan jonli chalish va yozish
        addAndMakeVisible (recB); recB.setButtonText ("REC"); recB.getProperties().set ("radius", 4.0f); recB.setWantsKeyboardFocus (false);
        recB.setClickingTogglesState (true);
        recB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe5484d)); recB.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe5484d));
        recB.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        recB.setTooltip (juce::String::fromUTF8 ("REC \xe2\x80\x94 MIDI klaviatura shu trekni chaladi. Transport (Play) yurayotganda chalinganlar notalar maydoniga yoziladi "
                                                 "(ustiga qo'shib). Keyin notalarni tahrirlash, Q / Avto-Q bilan tekislash mumkin."));
        recB.onClick = [this] { plugin.synthArm = recB.getToggleState() ? sel : -1; azgate::track ("synth_rec"); repaint(); };
        btn (addTrackB, juce::String::fromUTF8 ("+  Yangi trek"), 8);
        addTrackB.setTooltip (juce::String::fromUTF8 ("Yangi trek: generator roli bilan yoki bo'sh. Audio fayllarni shu panelga sudrab tashlasangiz ham trek ochiladi."));
        addTrackB.onClick = [this] { addTrackMenu(); };
        // tonallik, lad, kayfiyat
        for (auto* c : { &keyBox, &modeBox, &moodBox, &presetBox, &rootBox, &snapBox }) addAndMakeVisible (c);
        for (int k = 0; k < 12; ++k) keyBox.addItem (synth::noteNames[k], k + 1);
        for (int m = 0; m < synth::numModes; ++m) modeBox.addItem (juce::String::fromUTF8 (synth::modes[m].name), m + 1);
        for (int m = 0; m < synth::numMoods; ++m) moodBox.addItem (juce::String::fromUTF8 (synth::moodNames[m]), m + 1);
        keyBox.onChange = [this] { tree().setProperty ("key", keyBox.getSelectedId() - 1, plugin.um()); tree().setProperty ("autoKey", false, nullptr); autoKeyB.setToggleState (false, juce::dontSendNotification); regenKeep(); };
        modeBox.onChange = [this] { tree().setProperty ("mode", modeBox.getSelectedId() - 1, plugin.um()); regenKeep(); };
        moodBox.onChange = [this] { tree().setProperty ("mood", moodBox.getSelectedId() - 1, plugin.um()); azgate::track ("synth_mood"); plugin.synthGenerate (false, false); refreshAll(); };
        btn (autoKeyB, juce::String::fromUTF8 ("Kick'ka mos"), 5); autoKeyB.setClickingTogglesState (true); autoKeyB.setColour (juce::TextButton::buttonOnColourId, teal);
        autoKeyB.setTooltip (juce::String::fromUTF8 ("Tonallik kick tembridan aniqlanadi \xe2\x80\x94 bass kick bilan bir notada"));
        autoKeyB.onClick = [this] { tree().setProperty ("autoKey", autoKeyB.getToggleState(), plugin.um()); regenKeep(); };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = altB.add (new juce::TextButton()); addAndMakeVisible (b); b->getProperties().set ("radius", 5.0f); b->setWantsKeyboardFocus (false);
            b->onClick = [this, i] { applyAlt (i); };
        }
        // ---- manba: Synth / Sample / VST
        static const char* srcNames[] = { "Synth", "Audio sample", "VST" };
        for (int i = 0; i < 3; ++i)
        {
            btn (srcB[i], juce::String::fromUTF8 (srcNames[i]), 5);
            srcB[i].setClickingTogglesState (false);
            srcB[i].setColour (juce::TextButton::buttonOnColourId, gold); srcB[i].setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
            srcB[i].onClick = [this, i] { chooseSource (sel, i); };
        }
        btn (sampleB, "", 6); sampleB.onClick = [this] { chooseSample (sel, false); };
        sampleB.setTooltip (juce::String::fromUTF8 ("Boshqa audio sample tanlash (yoki faylni trekka sudrab tashlang)"));
        btn (vstB, "", 6); vstB.onClick = [this] { vstMenu (sel); };
        btn (vstWinB, juce::String::fromUTF8 ("VST oynasini ochish"), 7);
        vstWinB.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2418));
        vstWinB.onClick = [this] { plugin.showHostWindow (sel); };
        for (int p = 24; p <= 96; ++p) rootBox.addItem (synth::noteName (p), p + 1);
        rootBox.setTooltip (juce::String::fromUTF8 ("Sample'ning asosiy notasi: shu notada sample asl balandligida chalinadi"));
        rootBox.onChange = [this] { auto c = plugin.synthLayer (sel); c.setProperty ("root", rootBox.getSelectedId() - 1, nullptr); c.setProperty ("rootAuto", false, nullptr); repaint (rightR); };
        addAndMakeVisible (oneShotT); oneShotT.setButtonText (juce::String::fromUTF8 ("Oxirigacha chalish")); oneShotT.setWantsKeyboardFocus (false);
        oneShotT.setColour (juce::ToggleButton::tickColourId, teal);
        oneShotT.setTooltip (juce::String::fromUTF8 ("Yoqilsa: nota qisqa bo'lsa ham sample oxirigacha chalinadi (one-shot)"));
        oneShotT.onClick = [this] { plugin.synthLayer (sel).setProperty ("oneShot", oneShotT.getToggleState(), nullptr); };
        // ovoz
        presetBox.onChange = [this]
        {
            if (const int pi = presetBox.getSelectedId() - 1; pi >= 0) { azgate::track ("synth_preset"); plugin.applyPresetTo (plugin.synthLayer (sel), pi, plugin.um()); refreshControls(); }
        };
        static const char* kn[] = { "CUTOFF", "RESO", "ATTACK", "RELEASE", "GLIDE", "DRIVE", "WIDTH", "SIDECHAIN" };
        for (int i = 0; i < 8; ++i)
        {
            auto& k = knobs[i];
            addAndMakeVisible (k); k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setColour (juce::Slider::rotarySliderFillColourId, gold); k.setName (kn[i]);
            k.onValueChange = [this, i] { onKnob (i); };
        }
        knobs[0].setRange (60, 14000, 1); knobs[0].setSkewFactorFromMidPoint (1200);
        knobs[1].setRange (0, 1, 0.01);
        knobs[2].setRange (0, 2000, 1); knobs[2].setSkewFactorFromMidPoint (80);
        knobs[3].setRange (10, 4000, 1); knobs[3].setSkewFactorFromMidPoint (300);
        knobs[4].setRange (0, 300, 1); knobs[5].setRange (0, 1, 0.01); knobs[6].setRange (0, 1, 0.01); knobs[7].setRange (0, 1, 0.01);
        addAndMakeVisible (levelS); levelS.setSliderStyle (juce::Slider::LinearHorizontal); levelS.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        levelS.setRange (-30, 6, 0.1); levelS.setColour (juce::Slider::thumbColourId, gold); levelS.setColour (juce::Slider::trackColourId, gold.withAlpha (0.6f));
        levelS.onValueChange = [this] { plugin.synthLayer (sel).setProperty ("level", levelS.getValue(), nullptr); repaint (rightR); };
        static const char* tn[] = { "Kick bilan qulflash", "Beat groove / swing", "Sidechain (kick)", "Humanize" };
        for (int i = 0; i < 4; ++i)
        {
            auto& t = toggles[i]; addAndMakeVisible (t); t.setButtonText (juce::String::fromUTF8 (tn[i])); t.setWantsKeyboardFocus (false);
            t.setColour (juce::ToggleButton::tickColourId, teal);
            t.onClick = [this, i] { onToggle (i); };
        }
        // ---- notalar: grid, zoom, scroll
        static const char* snapNames[] = { "1/4", "1/8", "1/16", "1/32", "1/8 T", "1/16 T", "Erkin" };
        for (int i = 0; i < 7; ++i) snapBox.addItem (snapNames[i], i + 1);
        snapBox.setTooltip (juce::String::fromUTF8 ("Grid: notalar shu kataklarga yopishadi (T \xe2\x80\x94 triol)"));
        snapBox.onChange = [this] { tree().setProperty ("snap", snapBox.getSelectedId() - 1, nullptr); azgate::track ("synth_snap"); if ((bool) tree()["autoQ"]) quantizeTrack (sel); repaint (rollR); };
        btn (hOutB, juce::String::fromUTF8 ("\xe2\x88\x92"), 5); btn (hInB, "+", 5); btn (vOutB, juce::String::fromUTF8 ("\xe2\x88\x92"), 5); btn (vInB, "+", 5);
        hOutB.setTooltip (juce::String::fromUTF8 ("Gorizontal uzoqlashtirish (Ctrl + g'ildirak)")); hInB.setTooltip (juce::String::fromUTF8 ("Gorizontal yaqinlashtirish (Ctrl + g'ildirak)"));
        vOutB.setTooltip (juce::String::fromUTF8 ("Kataklarni pastroq qilish (Alt + g'ildirak)")); vInB.setTooltip (juce::String::fromUTF8 ("Kataklarni balandroq qilish (Alt + g'ildirak)"));
        hInB.onClick = [this] { zoomH (1.5, -1); }; hOutB.onClick = [this] { zoomH (1.0 / 1.5, -1); };
        vInB.onClick = [this] { zoomV (1.25); }; vOutB.onClick = [this] { zoomV (0.8); };
        btn (bigB, juce::String::fromUTF8 ("\xe2\xa4\xa2 Katta"), 5); bigB.setClickingTogglesState (true); bigB.setColour (juce::TextButton::buttonOnColourId, teal);
        bigB.setTooltip (juce::String::fromUTF8 ("Notalar maydonini kattalashtirish (akkordlar paneli yig'iladi)"));
        bigB.onClick = [this] { tree().setProperty ("bigRoll", bigB.getToggleState(), nullptr); azgate::track ("synth_big_roll"); resized(); fitView(); repaint(); };
        btn (harmB, juce::String::fromUTF8 ("\xe2\x97\xab Garmoniya"), 5); harmB.setClickingTogglesState (true); harmB.setColour (juce::TextButton::buttonOnColourId, teal);
        harmB.setTooltip (juce::String::fromUTF8 ("Garmoniya indikatori: har takt ustida shaffof akkord kvadratlari. Bosing \xe2\x80\x94 o'sha taktdagi notalar tanlangan akkordga ergashadi "
                                                  "(Shift \xe2\x80\x94 faqat shu trek). \xe2\x99\xad / \xe2\x99\xaf \xe2\x80\x94 yarim tonga surish, \xe2\x86\xbb \xe2\x80\x94 nota aylanmasi."));
        harmB.onClick = [this] { tree().setProperty ("harmOv", harmB.getToggleState(), nullptr); azgate::track ("synth_harmony_overlay"); repaint (rollR); };
        // ARP banki va quantize
        addAndMakeVisible (arpBox);

        arpBox.setTooltip (juce::String::fromUTF8 ("ARP banki: tanlangan trek notalari shu arpedjio usulida akkordlardan qayta yoziladi"));
        arpBox.onChange = [this]
        {
            const int id = arpBox.getSelectedId();
            if (id == 999) { saveBankDialog(); return; }
            if (id == 998) { deleteBankMenu(); return; }
            if (id >= 1000)
            {
                if (plugin.applyUserBank (sel, userBanks[id - 1000])) azgate::track ("synth_bank_use");
                if ((bool) tree()["autoQ"]) quantizeTrack (sel);
                refreshAll(); return;
            }
            const int a = id - 1; if (a < 0) return;
            plugin.synthLayer (sel).removeProperty ("userBank", nullptr);
            plugin.synthLayer (sel).setProperty ("arp", a, nullptr);
            azgate::track ("synth_arp");
            plugin.synthGenerateTrack (sel);
            if ((bool) tree()["autoQ"]) quantizeTrack (sel);
            repaint();
        };
        btn (qB, "Q", 5); qB.setTooltip (juce::String::fromUTF8 ("Quantize: tanlangan trek notalarini GRID kataklariga tekislash"));
        qB.onClick = [this] { quantizeTrack (sel); azgate::track ("synth_quantize"); };
        btn (autoQB, juce::String::fromUTF8 ("Avto-Q"), 5); autoQB.setClickingTogglesState (true); autoQB.setColour (juce::TextButton::buttonOnColourId, teal);
        autoQB.setTooltip (juce::String::fromUTF8 ("Yoqilsa: chizilgan, ko'chirilgan va yaratilgan notalar o'zi GRID'ga tekislanadi"));
        autoQB.onClick = [this] { tree().setProperty ("autoQ", autoQB.getToggleState(), nullptr); if (autoQB.getToggleState()) quantizeTrack (sel); azgate::track ("synth_autoq"); };
        // Effect oynasi
        btn (fxB, "Effect", 7);
        fxB.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2418)); fxB.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff2c27a));
        fxB.setTooltip (juce::String::fromUTF8 ("Trek effektlari: Reverb, Delay, Chorus, Doubler, Phaser, Saturation \xe2\x80\x94 sozlamalar trek bilan saqlanadi"));
        fxB.onClick = [this] { showFx (! fxPanel.isVisible()); };
        addChildComponent (fxPanel);
        fxPanel.get = [this] { return plugin.synthFx (sel); };
        fxPanel.set = [this] (const synth::FxParams& p, const juce::String& pn)
        {
            if (! azgate::allow ("synth_fx")) return;
            plugin.setSynthFx (sel, p); plugin.synthLayer (sel).getChildWithName ("FX").setProperty ("preset", pn, nullptr);
            updateFxButton();
        };
        fxPanel.presetName = [this] { return plugin.synthLayer (sel).getChildWithName ("FX")["preset"].toString(); };
        fxPanel.trackName = [this] { return plugin.synthTrackName (sel); };
        fxPanel.onClose = [this] { showFx (false); };
       #if ! (JUCE_ANDROID || JUCE_IOS)
        fxPanel.insName = [this] (int s2) { return plugin.insertName (sel, s2); };
        fxPanel.insStatus = [this] (int s2) { return plugin.insertStatus (sel, s2); };
        fxPanel.insBypassed = [this] (int s2) { return plugin.insertBypassed (sel, s2); };
        fxPanel.setInsBypass = [this] (int s2, bool b) { plugin.setInsertBypass (sel, s2, b); fxPanel.refreshInserts(); };
        fxPanel.onInsOpen = [this] (int s2) { plugin.showInsertWindow (sel, s2); };
        fxPanel.onInsMenu = [this] (int s2, juce::Component* c) { insertMenu (s2, c); };
       #endif
        fxPanel.setAlwaysOnTop (true);
        // takt soni (notalar maydoni uzunligi)
        btn (barsDnB, juce::String::fromUTF8 ("\xe2\x88\x92"), 5); btn (barsUpB, "+", 5);
        btn (octDnB, juce::String::fromUTF8 ("Okt \xe2\x88\x92"), 5); btn (octUpB, "Okt +", 5);
        octDnB.setTooltip (juce::String::fromUTF8 ("Belgilangan notalarni (belgilanmagan bo'lsa \xe2\x80\x94 hammasini) bir oktava pastga. Klaviatura: Shift+\xe2\x86\x93"));
        octUpB.setTooltip (juce::String::fromUTF8 ("Belgilangan notalarni (belgilanmagan bo'lsa \xe2\x80\x94 hammasini) bir oktava yuqoriga. Klaviatura: Shift+\xe2\x86\x91"));
        octDnB.onClick = [this] { transposeSel (-12); }; octUpB.onClick = [this] { transposeSel (12); };
        setWantsKeyboardFocus (true);
        barsDnB.setTooltip (juce::String::fromUTF8 ("Taktlarni kamaytirish (ortiqcha notalar kesiladi)"));
        barsUpB.setTooltip (juce::String::fromUTF8 ("Taktlarni ko'paytirish (mavjud notalar takrorlanadi; Generatsiya \xe2\x80\x94 yangi variant)"));
        barsDnB.onClick = [this] { stepBars (-1); }; barsUpB.onClick = [this] { stepBars (+1); };
        // janr tanlanganda beat ham moslashadi
        btn (beatFollowB, juce::String::fromUTF8 ("\xe2\x99\xab Beat ham"), 11); beatFollowB.setClickingTogglesState (true); beatFollowB.setColour (juce::TextButton::buttonOnColourId, teal);
        beatFollowB.setTooltip (juce::String::fromUTF8 ("Yoqilsa: janr tanlanganda AZ BEAT ritmi ham shu uslubga o'tadi (kick, snare, hat). O'chiq: beat o'zgarmaydi."));
        beatFollowB.onClick = [this] { tree().setProperty ("beatFollow", beatFollowB.getToggleState(), nullptr); };
        // sample: oldingi / keyingi fayl va tinglash
        btn (smpPrevB, juce::String::fromUTF8 ("\xe2\x97\x80"), 5); btn (smpNextB, juce::String::fromUTF8 ("\xe2\x96\xb6"), 5); btn (smpPlayB, juce::String::fromUTF8 ("\xe2\x99\xaa"), 5);
        smpPrevB.setTooltip (juce::String::fromUTF8 ("Papkadagi oldingi sample (darhol eshitiladi)")); smpNextB.setTooltip (juce::String::fromUTF8 ("Papkadagi keyingi sample (darhol eshitiladi)"));
        smpPlayB.setTooltip (juce::String::fromUTF8 ("Tinglash: tanlangan qism asosiy notada"));
        smpPrevB.onClick = [this] { browseSample (-1); }; smpNextB.onClick = [this] { browseSample (+1); };
        smpPlayB.onClick = [this] { previewSample(); };
        for (auto* sb : { &hBar, &vBar }) { addAndMakeVisible (sb); sb->addListener (this); sb->setAutoHide (false);
                                            sb->setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff3a3a44)); }
        if (! tree().hasProperty ("n0_0")) plugin.synthGenerate (false);
        sel = juce::jlimit (0, plugin.synthTrackCount() - 1, (int) tree()["sel"]);
        setSize (W, H);
        refreshAll();
        startTimerHz (24);
    }
    ~SynthEditor() override { stopTimer(); hBar.removeListener (this); vBar.removeListener (this); }

    void refreshAll()
    {
        auto t = tree();
        count = plugin.synthTrackCount();
        sel = juce::jlimit (0, count - 1, sel);
        const int g = (int) t["genre"];
        for (int i = 0; i < genreB.size(); ++i) genreB[i]->setToggleState (i - 1 == g, juce::dontSendNotification);
        keyBox.setSelectedId ((int) t["key"] + 1, juce::dontSendNotification);
        modeBox.setSelectedId ((int) t["mode"] + 1, juce::dontSendNotification);
        moodBox.setSelectedId ((int) t["mood"] + 1, juce::dontSendNotification);
        autoKeyB.setToggleState ((bool) t.getProperty ("autoKey", true), juce::dontSendNotification);
        songB.setToggleState ((bool) t["songMode"], juce::dontSendNotification);
        onB.setToggleState ((bool) t.getProperty ("enabled", true), juce::dontSendNotification);
        snapBox.setSelectedId ((int) t.getProperty ("snap", 2) + 1, juce::dontSendNotification);
        bigB.setToggleState ((bool) t.getProperty ("bigRoll", false), juce::dontSendNotification);
        harmB.setToggleState ((bool) t.getProperty ("harmOv", false), juce::dontSendNotification);
        autoQB.setToggleState ((bool) t["autoQ"], juce::dontSendNotification);
        beatFollowB.setToggleState ((bool) t.getProperty ("beatFollow", true), juce::dontSendNotification);
        for (int l = 0; l < synth::maxLayers; ++l)
        {
            const bool vis = l < count;
            muteB[l]->setVisible (vis); soloB[l]->setVisible (vis); menuB[l]->setVisible (vis);
            if (! vis) continue;
            auto c = plugin.synthLayer (l);
            muteB[l]->setToggleState ((bool) c["mute"], juce::dontSendNotification);
            soloB[l]->setToggleState ((bool) c["solo"], juce::dontSendNotification);
        }
        addTrackB.setVisible (count < synth::maxLayers);
        // muqobil ketma-ketliklar (boshqa kayfiyatlar)
        const int gg = juce::jlimit (0, synth::numGenres - 1, g < 0 ? 0 : g), mood = (int) t["mood"], key = (int) t["key"], mode = (int) t["mode"];
        int k = 0;
        for (int m = 0; m < synth::numMoods && k < 3; ++m)
        {
            if (m == mood) continue;
            juce::StringArray names; for (int i = 0; i < 4; ++i) names.add (synth::chordName (key, mode, synth::genres[gg].prog[m][i], synth::genres[gg].sevenths));
            altB[k]->setButtonText (names.joinIntoString (juce::String::fromUTF8 (" \xe2\x80\x93 ")));
            altB[k]->getProperties().set ("mood", m);
            ++k;
        }
        resized();
        refreshControls();
        repaint();
    }

    void resized() override
    {
        if (muteB.size() < synth::maxLayers || altB.size() < 3) return;
        // yuqori panel
        auto top = juce::Rectangle<int> (12, 12, W - 24, 56).reduced (12, 12);
        midiChip.setBounds (top.removeFromRight (120)); top.removeFromRight (8);
        genB.setBounds (top.removeFromRight (118)); top.removeFromRight (8);
        nextB.setBounds (top.removeFromRight (34)); top.removeFromRight (4);
        variantR = top.removeFromRight (96); top.removeFromRight (4);
        prevB.setBounds (top.removeFromRight (34)); top.removeFromRight (12);
        songB.setBounds (top.removeFromRight (118)); top.removeFromRight (10);
        top.removeFromLeft (150);
        onB.setBounds (top.removeFromLeft (172)); top.removeFromLeft (10);
        infoR = top;
        // janrlar (ikki qator bo'lishi mumkin)
        {
            int x = 96, y = 80;
            for (auto* b : genreB)
            {
                const int w = (int) textWidth (font (12.5f, 600), b->getButtonText()) + 26;
                if (x + w > W - 12) { x = 96; y += 32; }
                b->setBounds (x, y, w, 26); x += w + 6;
            }
            bodyY = y + 40;
            beatFollowB.setBounds (10, 106, 80, 22);
        }
        leftR = { 12, bodyY, 280, H - bodyY - 12 };
        centerR = { 304, bodyY, 632, H - bodyY - 12 };
        rightR = { 948, bodyY, 280, H - bodyY - 12 };
        // treklar ro'yxati: ko'p bo'lsa qatorlar ixchamlashadi
        {
            const int avail = leftR.getHeight() - 34 - 48 - (count <= 8 ? 76 : 8);
            rowH = juce::jlimit (40, 74, avail / juce::jmax (1, count));
            for (int l = 0; l < synth::maxLayers; ++l)
            {
                auto r = rowRect (l);
                const int bh = juce::jmin (20, r.getHeight() - 12);
                menuB[l]->setBounds (r.getRight() - 80, r.getY() + 8, 22, bh);
                muteB[l]->setBounds (r.getRight() - 54, r.getY() + 8, 22, bh);
                soloB[l]->setBounds (r.getRight() - 28, r.getY() + 8, 22, bh);
                if (l == sel) recB.setBounds (r.getRight() - 118, r.getY() + 8, 34, bh);
            }
            recB.setVisible (sel < count);
            addTrackB.setBounds (leftR.getX() + 12, rowRectAt (count).getY() + 2, leftR.getWidth() - 24, 32);
        }
        const bool big = (bool) tree().getProperty ("bigRoll", false);
        structR = { centerR.getX(), bodyY, centerR.getWidth(), 112 };
        chordR = { centerR.getX(), structR.getBottom() + 12, centerR.getWidth(), big ? 0 : 190 };
        rollR = { centerR.getX(), chordR.getBottom() + (big ? 0 : 12), centerR.getWidth(), centerR.getBottom() - chordR.getBottom() - (big ? 0 : 12) };
        for (auto* c : std::initializer_list<juce::Component*> { &keyBox, &modeBox, &moodBox, &autoKeyB }) c->setVisible (! big);
        for (auto* b : altB) b->setVisible (! big);
        if (! big)
        {
            auto r = chordR.reduced (14).withTrimmedTop (2);
            auto row = r.removeFromTop (28);
            row.removeFromLeft (170);
            keyBox.setBounds (row.removeFromLeft (64)); row.removeFromLeft (6);
            modeBox.setBounds (row.removeFromLeft (168)); row.removeFromLeft (6);
            moodBox.setBounds (row.removeFromLeft (104)); row.removeFromLeft (6);
            autoKeyB.setBounds (row.removeFromLeft (92));
            auto alt = juce::Rectangle<int> (chordR.getX() + 14, chordR.getBottom() - 40, chordR.getWidth() - 28, 26);
            alt.removeFromLeft (128);
            for (auto* b : altB) { const int w = juce::jmin (alt.getWidth(), (int) textWidth (font (11.5f), b->getButtonText()) + 20); b->setBounds (alt.removeFromLeft (w)); alt.removeFromLeft (6); }
        }
        // ---- notalar maydoni
        {
            auto hdr = juce::Rectangle<int> (rollR.getX() + 14, rollR.getY() + 30, rollR.getWidth() - 28, 24);
            bigB.setBounds (hdr.removeFromRight (70)); hdr.removeFromRight (10);
            vInB.setBounds (hdr.removeFromRight (24)); hdr.removeFromRight (2); vOutB.setBounds (hdr.removeFromRight (24)); hdr.removeFromRight (2);
            vLabR = hdr.removeFromRight (18); hdr.removeFromRight (8);
            hInB.setBounds (hdr.removeFromRight (24)); hdr.removeFromRight (2); hOutB.setBounds (hdr.removeFromRight (24)); hdr.removeFromRight (2);
            hLabR = hdr.removeFromRight (18); hdr.removeFromRight (10);
            snapBox.setBounds (hdr.removeFromRight (82)); snapLabR = hdr.removeFromRight (36); hdr.removeFromRight (8);
            autoQB.setBounds (hdr.removeFromRight (56)); hdr.removeFromRight (2);
            qB.setBounds (hdr.removeFromRight (26)); hdr.removeFromRight (8);
            arpBox.setBounds (hdr.removeFromRight (juce::jmin (150, juce::jmax (90, hdr.getWidth() - 34)))); arpLabR = hdr.removeFromRight (30);
            barsUpB.setBounds (rollR.getRight() - 14 - 22, rollR.getY() + 6, 22, 20);
            barsR = { barsUpB.getX() - 46, rollR.getY() + 6, 44, 20 };
            barsDnB.setBounds (barsR.getX() - 24, rollR.getY() + 6, 22, 20);
            octUpB.setBounds (barsDnB.getX() - 60, rollR.getY() + 6, 50, 20);
            octDnB.setBounds (octUpB.getX() - 54, rollR.getY() + 6, 50, 20);
            harmB.setBounds (octDnB.getX() - 104, rollR.getY() + 6, 96, 20);
            kickR = { rollR.getX() + 60, rollR.getY() + 78, rollR.getWidth() - 60 - 26, 12 };
            rulerR = { kickR.getX(), rollR.getY() + 61, kickR.getWidth(), 13 };
            gridR = { kickR.getX(), kickR.getBottom() + 6, kickR.getWidth(), rollR.getBottom() - kickR.getBottom() - 6 - 42 };
            keysR = { rollR.getX() + 12, gridR.getY(), 46, gridR.getHeight() };
            vBar.setBounds (gridR.getRight() + 3, gridR.getY(), 9, gridR.getHeight());
            hBar.setBounds (gridR.getX(), gridR.getBottom() + 3, gridR.getWidth(), 9);
        }
        // ---- ovoz
        {
            const int src = plugin.synthSource (sel);
            auto r = rightR.reduced (14); r.removeFromTop (26);
            {
                auto row = r.removeFromTop (26);
                const int w = row.getWidth() / 3;
                for (int i = 0; i < 3; ++i) srcB[i].setBounds (row.removeFromLeft (i < 2 ? w : row.getWidth()).reduced (i == 1 ? 3 : 0, 0));
            }
            r.removeFromTop (10);
            auto main = r.removeFromTop (30);
            presetBox.setVisible (src == synth::srcSynth); sampleB.setVisible (src == synth::srcSample); vstB.setVisible (src == synth::srcVst);
            presetBox.setBounds (main); vstB.setBounds (main);
            {
                auto m2 = main;
                smpPlayB.setBounds (m2.removeFromRight (30)); m2.removeFromRight (4);
                smpNextB.setBounds (m2.removeFromRight (26)); m2.removeFromRight (2);
                smpPrevB.setBounds (m2.removeFromLeft (26)); m2.removeFromLeft (2);
                sampleB.setBounds (m2);
            }
            for (auto* b : { &smpPrevB, &smpNextB, &smpPlayB }) b->setVisible (src == synth::srcSample);
            rootBox.setVisible (src == synth::srcSample); oneShotT.setVisible (src == synth::srcSample); vstWinB.setVisible (src == synth::srcVst);
            waveR = {};
            if (src == synth::srcSample)
            {
                r.removeFromTop (8); waveR = r.removeFromTop (66); r.removeFromTop (6);
                auto row = r.removeFromTop (26);
                rootLabR = row.removeFromLeft (40); rootBox.setBounds (row.removeFromLeft (74)); row.removeFromLeft (10);
                oneShotT.setBounds (row);
            }
            else if (src == synth::srcVst)
            {
                r.removeFromTop (10); vstWinB.setBounds (r.removeFromTop (34)); r.removeFromTop (4);
                vstInfoR = r.removeFromTop (44);
            }
            r.removeFromTop (14);
            for (int i = 0; i < 8; ++i)
            {
                knobs[i].setVisible (src != synth::srcVst);
                knobs[i].setBounds (r.getX() + (i % 4) * (r.getWidth() / 4) + 4, r.getY() + (i / 4) * 92, r.getWidth() / 4 - 8, 54);
            }
            if (src != synth::srcVst) { r.removeFromTop (186); r.removeFromTop (14); }
            levelS.setBounds (r.removeFromTop (40).withTrimmedLeft (60)); r.removeFromTop (16);
            for (auto& t : toggles) { t.setBounds (r.removeFromTop (28)); r.removeFromTop (4); }
            togglesBottom = r.getY();
            fxB.setBounds (rightR.getX() + 14, togglesBottom + 14 + 96 + 12, rightR.getWidth() - 28, 34);
        }
        updateBars();
        fxPanel.setBounds (centerR.getX(), bodyY, rightR.getRight() - centerR.getX(), juce::jmin (640, H - bodyY - 12));
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        g.fillAll (Colour (0xff0d0d11));
        auto box = [&] (Rectangle<int> r) { if (r.getHeight() <= 0) return; g.setColour (Colour (0xff121217)); g.fillRoundedRectangle (r.toFloat(), 10); g.setColour (Colour (0xff23232b)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10, 1); };
        auto cap = [&] (const String& s, Rectangle<int> r) { caps (g, s, r.toFloat(), 8.5f, Colour (0xff8b8b96)); };
        auto t = tree();
        // ---- yuqori panel
        auto top = Rectangle<int> (12, 12, W - 24, 56); box (top);
        g.setColour (Colour (0xffe5484d)); g.fillRoundedRectangle ((float) top.getX() + 12, (float) top.getY() + 13, 30, 30, 8);
        label (g, "AZ", { (float) top.getX() + 12, (float) top.getY() + 13, 30, 30 }, 12, Colours::white, Justification::centred, 800);
        label (g, "AZ SYNTH", { (float) top.getX() + 50, (float) top.getY() + 12, 110, 18 }, 15, Colour (0xffe6e6ea), Justification::centredLeft, 800);
        caps (g, "AZIMXODJAYEV MUSIC", { (float) top.getX() + 50, (float) top.getY() + 31, 110, 10 }, 7.5f, Colour (0xff8b8b96));
        label (g, String::fromUTF8 ("Ritm tahlili: ") + t.getProperty ("beatInfo", "").toString(), infoR.toFloat(), 11.5f, Colour (0xffa9a9b3), Justification::centredLeft, 500);
        label (g, "Variant " + String ((int) t["seed"]), variantR.toFloat(), 12, Colour (0xfff2c27a), Justification::centred, 700);
        cap (String::fromUTF8 ("JANR / USLUB"), { 14, 86, 80, 14 });
        // ---- treklar
        box (leftR);
        cap (String::fromUTF8 ("SYNTH TREKLARI \xc2\xb7 ") + String (count) + " / " + String (synth::maxLayers), { leftR.getX() + 14, leftR.getY() + 12, 220, 12 });
        for (int l = 0; l < count; ++l) paintRow (g, l);
        if (dropHover)
        {
            g.setColour (teal.withAlpha (0.12f)); g.fillRoundedRectangle (leftR.toFloat().reduced (4), 9);
            g.setColour (teal); g.drawRoundedRectangle (leftR.toFloat().reduced (4), 9, 2);
        }
        if (count <= 8)
            wrapText (g, String::fromUTF8 ("Trekni bosing \xe2\x80\x94 o'ngda ovozi, pastda notalari. \xe2\x8b\xaf \xe2\x80\x94 manba (Synth / Audio sample / VST). Audio faylni trekka sudrab tashlang."),
                      { (float) leftR.getX() + 14, (float) leftR.getBottom() - 70, (float) leftR.getWidth() - 28, 60 }, 11, Colour (0xff8b8b96), 4);
        // ---- tuzilma
        box (structR);
        cap (String::fromUTF8 ("QO'SHIQ TUZILMASI \xc2\xb7 KUPLET / NAQORAT AJRATISH"), { structR.getX() + 14, structR.getY() + 12, 400, 12 });
        const int bpb = jmax (2, (int) t.getProperty ("bpb", 4));
        const double secs = synth::songBars() * bpb * 60.0 / jmax (20.0, plugin.edit.tempoSequence.getTempo (0)->getBpm());
        label (g, String (synth::songBars()) + String::fromUTF8 (" takt \xc2\xb7 ") + String ((int) secs / 60) + ":" + String ((int) secs % 60).paddedLeft ('0', 2),
               { (float) structR.getRight() - 140, (float) structR.getY() + 8, 126, 18 }, 11, Colour (0xffa9a9b3), Justification::centredRight, 500);
        const int prev = (int) t["preview"];
        for (int si = 0; si < synth::numSections; ++si)
        {
            auto r = sectionRect (si).toFloat();
            const auto& S = synth::sections[si];
            const bool on = si == prev;
            const Colour bgc = S.part == synth::pChorus ? Colour (0xff2b2418) : S.part == synth::pVerse && si > 0 && si < synth::numSections - 1 ? Colour (0xff13342e) : Colour (0xff18181e);
            const Colour fg = S.part == synth::pChorus ? Colour (0xfff2c27a) : S.part == synth::pVerse && si > 0 && si < synth::numSections - 1 ? Colour (0xff5fe0c6) : Colour (0xffe6e6ea);
            g.setColour (bgc); g.fillRoundedRectangle (r, 6);
            g.setColour (on ? gold : Colour (0xff2a2a33)); g.drawRoundedRectangle (r.reduced (0.5f), 6, on ? 2.0f : 1.0f);
            label (g, String::fromUTF8 (S.name), r.reduced (7, 5).withHeight (16), 11.5f, fg, Justification::centredLeft, 700);
            label (g, String (S.bars) + " takt", r.reduced (7, 5).withTrimmedTop (22).withHeight (14), 9.5f, Colour (0xff9a9aa5), Justification::centredLeft, 500);
        }
        if ((bool) t["songMode"] && plugin.synthPlayBeat() >= 0)
        {
            const auto a = sectionRect (0), b = sectionRect (synth::numSections - 1);
            const float x = (float) a.getX() + (float) (plugin.synthPlayBeat() / (synth::songBars() * bpb)) * (float) (b.getRight() - a.getX());
            g.setColour (Colours::white.withAlpha (0.8f)); g.fillRect (x - 1, (float) a.getY() - 4, 2.0f, (float) a.getHeight() + 8);
        }
        wrapText (g, String::fromUTF8 ("Bo'limni bosing \xe2\x80\x94 o'sha bo'lim aylanib chalinadi. Naqoratda Lead qo'shiladi, Pad ochiladi."),
                  { (float) structR.getX() + 14, (float) structR.getBottom() - 28, (float) structR.getWidth() - 28, 20 }, 11, Colour (0xff8b8b96), 1);
        // ---- akkordlar
        if (chordR.getHeight() > 0)
        {
            box (chordR);
            cap (String::fromUTF8 ("AKKORDLAR VA NOTALAR"), { chordR.getX() + 14, chordR.getY() + 22, 160, 12 });
            auto pr = progList(); const int mode = jlimit (0, synth::numModes - 1, (int) t["mode"]);
            const int n = progN(), pb = playingBar();
            const bool small = n > 4, tiny = n > 8;
            for (int i = 0; i < n; ++i)
            {
                auto r = chordRect (i).toFloat();
                const bool cur = pb == i, used = i < plugin.synthBars();
                const int cx = chromAt (i);
                g.setColour (cur ? Colour (0xff2b2418) : Colour (0xff16161b)); g.fillRoundedRectangle (r, tiny ? 5.0f : 8.0f);
                g.setColour (cur ? Colour (0xff5a4520) : cx >= 0 ? Colour (0xff6b3fa0) : Colour (0xff23232b)); g.drawRoundedRectangle (r.reduced (0.5f), tiny ? 5.0f : 8.0f, cx >= 0 ? 1.5f : 1.0f);
                if (small) label (g, String (i + 1), { r.getRight() - 20, r.getY() + 2, 16, 10 }, 8, Colour (0xff6b6b76), Justification::centredRight, 700);
                const auto nm = barChordName (i);
                const auto pcs = barChordPcs (i); StringArray tn; for (auto x : pcs) tn.add (synth::noteNames[x % 12]);
                const auto deg = cx >= 0 ? String::fromUTF8 (synth::chromAtMode (mode, cx).deg) : synth::degreeName (mode, pr[i]);
                const Colour tc = used ? Colour (0xffe6e6ea) : Colour (0xff6b6b76);
                if (tiny) label (g, nm, r.reduced (6, 2), 13, tc, Justification::centredLeft, 800);
                else if (small)
                {
                    label (g, nm, r.reduced (8, 6).withHeight (22), 16, tc, Justification::centredLeft, 800);
                    label (g, deg, r.reduced (8, 6).withTrimmedTop (28).withHeight (14), 10, Colour (0xff9a9aa5), Justification::centredLeft, 600);
                }
                else
                {
                    label (g, nm, r.reduced (12, 8).withHeight (28), 21, tc, Justification::centredLeft, 800);
                    label (g, deg + String::fromUTF8 (" \xc2\xb7 ") + tn.joinIntoString (" "), r.reduced (12, 8).withTrimmedTop (32).withHeight (14), 10.5f, Colour (0xff9a9aa5), Justification::centredLeft, 600);
                }
            }
            label (g, String::fromUTF8 ("Boshqa versiyalar:"), { (float) chordR.getX() + 14, (float) chordR.getBottom() - 40, 120, 26 }, 11, Colour (0xff8b8b96), Justification::centredLeft, 500);
        }
        // ---- notalar
        box (rollR);
        drawRoll (g);
        // ---- ovoz
        box (rightR);
        cap (String::fromUTF8 ("OVOZNI SOZLASH \xc2\xb7 ") + plugin.synthTrackName (sel).toUpperCase(), { rightR.getX() + 14, rightR.getY() + 12, 250, 12 });
        const int src = plugin.synthSource (sel);
        if (src == synth::srcSample) paintSample (g);
        if (src == synth::srcVst)
        {
            const int st = plugin.hostStatus (sel);
            const String s = st == 1 ? String::fromUTF8 ("Yuklanmoqda\xe2\x80\xa6")
                           : st == 3 ? String::fromUTF8 ("Ochilmadi: ") + plugin.hostErrorText (sel)
                           : String::fromUTF8 ("Tovush, preset va effektlar VST oynasida sozlanadi. Bu yerda: daraja, sidechain, groove.");
            wrapText (g, s, vstInfoR.toFloat().reduced (2, 4), 11, st == 3 ? Colour (0xffe5484d) : Colour (0xff9a9aa5), 3);
        }
        else
            for (int i = 0; i < 8; ++i)
            {
                auto kb = knobs[i].getBounds().toFloat();
                caps (g, knobs[i].getName(), { kb.getX() - 6, kb.getBottom() + 2, kb.getWidth() + 12, 11 }, 7.5f, Colour (0xff9a9aa5));
                label (g, knobText (i), { kb.getX() - 6, kb.getBottom() + 14, kb.getWidth() + 12, 13 }, 10, Colour (0xffe6e6ea), Justification::centred, 700);
            }
        label (g, "LEVEL", { (float) levelS.getX() - 60, (float) levelS.getY(), 56, (float) levelS.getHeight() }, 9.5f, Colour (0xff9a9aa5), Justification::centredLeft, 700);
        label (g, String (levelS.getValue(), 1) + " dB", { (float) levelS.getRight() - 60, (float) levelS.getY() - 4, 60, 12 }, 10, Colour (0xffe6e6ea), Justification::centredRight, 700);
        {
            auto tip = Rectangle<float> ((float) rightR.getX() + 14, (float) togglesBottom + 14, (float) rightR.getWidth() - 28, 96);
            g.setColour (Colour (0xff2b2418)); g.fillRoundedRectangle (tip, 8);
            g.setColour (Colour (0xff5a4520)); g.drawRoundedRectangle (tip.reduced (0.5f), 8, 1);
            wrapText (g, tipText(), tip.reduced (10, 8), 11.5f, Colour (0xfff2c27a), 5);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        for (int l = 0; l < count; ++l)
            if (rowRect (l).contains (p) && ! muteB[l]->getBounds().contains (p) && ! soloB[l]->getBounds().contains (p) && ! menuB[l]->getBounds().contains (p))
            {
                selectTrack (l);
                if (e.mods.isPopupMenu()) trackMenu (l);
                else if (e.getNumberOfClicks() >= 2 && plugin.synthSource (l) == synth::srcVst) plugin.showHostWindow (l);
                else { trackDrag = l; trackDragMoved = false; trackDragY0 = p.y; }   // sudrab joyini almashtirish
                return;
            }
        for (int si = 0; si < synth::numSections; ++si)
            if (sectionRect (si).contains (p) && e.mods.isPopupMenu()) { sectionMenu (si); return; }
            else if (sectionRect (si).contains (p)) { azgate::track ("synth_section"); tree().setProperty ("preview", si, plugin.um()); fitView(); repaint(); return; }
        if (chordR.getHeight() > 0)
            for (int i = 0; i < progN(); ++i)
                if (chordRect (i).contains (p)) { chordMenu (i); return; }
        if (! waveR.isEmpty() && waveR.contains (p) && plugin.synthSource (sel) == synth::srcSample) { waveDown (e); return; }
        if (keysR.contains (p)) { plugin.auditionSynth (sel, pitchAt ((float) p.y), 100); return; }
        if (gridR.contains (p) && harmOn() && ! e.mods.isPopupMenu()) { harmDown (e); return; }   // garmoniya indikatori
        if (gridR.contains (p)) rollDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (trackDrag >= 0)
        {
            if (! trackDragMoved && std::abs (e.getPosition().y - trackDragY0) < 6) return;
            trackDragMoved = true;
            const int pos = juce::jlimit (0, count - 1, (e.getPosition().y - (leftR.getY() + 34)) / juce::jmax (1, rowH));
            if (pos != posOf (trackDrag)) moveTrackTo (trackDrag, pos);
            return;
        }
        if (waveDrag >= 0) { waveMove (e.position.x); return; }
        if (bandSel)
        {
            bandR = juce::Rectangle<float> (bandA, e.position);
            for (int i = 0; i < (int) cachedNotes.size(); ++i)
            {
                const auto& n = cachedNotes[(size_t) i];
                const float x = xOf (n.start), w = juce::jmax (3.0f, xOf (n.start + n.len) - x), y = yOf (n.pitch);
                if (i < (int) selN.size()) selN[(size_t) i] = bandR.intersects (juce::Rectangle<float> (x, y, w, juce::jmax (3.0f, rowPx - 2)));
            }
            repaint (rollR); return;
        }
        if (dragIdx >= 0 && dragMode == 1 && isSel (dragIdx) && selCount() > 1 && dragOrigAll.size() == dragNotes.size())
        {   // belgilangan guruhni birga surish (vaqt va balandlik)
            const double beats = loopBeats();
            double db = snapRound (dragOrig.start + (beatAt (e.position.x) - dragBeat)) - dragOrig.start;
            int dp = pitchAt (e.position.y) - dragPitch;
            double mn = 1e9, mx = -1e9; int pl = 127, ph = 0;
            for (size_t i = 0; i < dragOrigAll.size(); ++i) if (selN[i]) { mn = juce::jmin (mn, (double) dragOrigAll[i].start); mx = juce::jmax (mx, (double) (dragOrigAll[i].start + dragOrigAll[i].len)); pl = juce::jmin (pl, dragOrigAll[i].pitch); ph = juce::jmax (ph, dragOrigAll[i].pitch); }
            db = juce::jlimit (-mn, beats - mx, db); dp = juce::jlimit (-pl, 127 - ph, dp);
            for (size_t i = 0; i < dragOrigAll.size(); ++i)
                if (selN[i]) { dragNotes[i].start = (float) (dragOrigAll[i].start + db); dragNotes[i].pitch = dragOrigAll[i].pitch + dp; }
            dragMoved = true; repaint (rollR); return;
        }
        if (dragIdx < 0 || dragIdx >= (int) dragNotes.size()) return;
        auto& n = dragNotes[(size_t) dragIdx];
        const double beats = loopBeats(), s = snapBeats();
        if (dragMode == 1)
        {   // ko'chirish
            const double nb = juce::jlimit (0.0, beats - n.len, snapRound (dragOrig.start + (beatAt (e.position.x) - dragBeat)));
            const int np = juce::jlimit (0, 127, dragOrig.pitch + (pitchAt (e.position.y) - dragPitch));
            if (np != n.pitch) plugin.auditionSynth (sel, np, n.vel);
            n.start = (float) nb; n.pitch = np;
        }
        else
        {   // uzunlik
            const double minL = s > 0 ? s : 1.0 / 32.0;
            const double end = juce::jlimit (n.start + minL, beats, snapRound (beatAt (e.position.x)));
            n.len = (float) juce::jmax (minL, end - n.start);
        }
        dragMoved = true;
        repaint (rollR);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (trackDrag >= 0) { if (trackDragMoved) azgate::track ("synth_track_move"); trackDrag = -1; trackDragMoved = false; return; }
        if (bandSel) { bandSel = false; if (selCount() > 0) azgate::track ("synth_band_select"); repaint (rollR); return; }
        if (waveDrag >= 0) { waveDrag = -1; azgate::track ("synth_sample_region"); juce::Timer::callAfterDelay (90, [sp = juce::Component::SafePointer<SynthEditor> (this)] { if (sp) sp->previewSample(); }); return; }
        if (dragIdx >= 0)
        {
            if (dragMoved || dragCreated)
            {
                if ((bool) tree()["autoQ"]) quantizeList (dragNotes);
                plugin.setSynthNotes (curPart(), plugin.synthNoteSrc (sel), dragNotes); azgate::track ("synth_note_edit");
            }
            dragIdx = -1; repaint (rollR);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        auto cur = juce::MouseCursor::NormalCursor;
        if (gridR.contains (e.getPosition()) && harmOn())
        {
            const int h = harmAt (e.position);
            if (h != harmHover) { harmHover = h; repaint (gridR); }
            setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : cur); return;
        }
        if (gridR.contains (e.getPosition()))
        {
            const int i = noteAt (e.position);
            if (i >= 0) cur = nearEnd (i, e.position.x) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor;
            else cur = juce::MouseCursor::CrosshairCursor;
        }
        setMouseCursor (cur);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! rollR.contains (e.getPosition())) { juce::Component::mouseWheelMove (e, w); return; }   // oyna aylantiriladi
        const float dy = w.deltaY != 0 ? w.deltaY : w.deltaX;
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) zoomH (dy > 0 ? 1.25 : 0.8, e.position.x);
        else if (e.mods.isAltDown()) zoomV (dy > 0 ? 1.15 : 0.87);
        else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        { hOff = juce::jlimit (0.0, juce::jmax (0.0, loopBeats() - visBeats()), hOff - (double) (w.deltaX != 0 ? w.deltaX : w.deltaY) * visBeats() * 0.5); updateBars(); repaint (rollR); }
        else { topPitch = juce::jlimit (visRows() - 1, 127, topPitch + (dy > 0 ? 3 : -3)); updateBars(); repaint (rollR); }
    }

    // ---- fayllarni sudrab tashlash: trekka — shu trek sample'i; bo'sh joyga — har fayl uchun yangi trek
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (isAudioFile (juce::File (f))) return true;
        return false;
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint (leftR); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint (leftR); }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        dropHover = false;
        juce::Array<juce::File> audio; for (auto& f : files) if (isAudioFile (juce::File (f))) audio.add (juce::File (f));
        if (audio.isEmpty()) return;
        if (! azgate::allow ("synth_sample")) { repaint(); return; }
        for (int l = 0; l < count; ++l)
            if (rowRect (l).contains (x, y)) { loadSampleInto (l, audio[0]); return; }
        addSampleTracks (audio);
    }

private:
    AzBeatPlugin& plugin;
    const juce::Colour gold { 0xfff2a33a }, teal { 0xff3bc9b0 };
    int sel = 0, count = synth::numLayers, rowH = 74, bodyY = 160, togglesBottom = 0;
    // notalar ko'rinishi
    double hZoom = 1.0, hOff = 0.0; float rowPx = 14.0f; int topPitch = 72; int viewKey = -1;
    int dragIdx = -1, dragMode = 0, dragPitch = 0; double dragBeat = 0; bool dragMoved = false, dragCreated = false; synth::Note dragOrig;
    bool dropHover = false;
    synth::NoteList dragNotes;
    juce::Rectangle<int> arpLabR, rulerR, infoR, variantR, leftR, centerR, rightR, structR, chordR, rollR, gridR, kickR, keysR, waveR, vstInfoR, rootLabR, snapLabR, hLabR, vLabR;
    juce::TextButton qB, autoQB, beatFollowB, smpPrevB, smpNextB, smpPlayB, fxB, barsDnB, barsUpB, octDnB, octUpB;
    // ---- notalarni belgilash: Ctrl+A — hammasi, Ctrl+bosish — qo'shish, bo'sh joyda Shift+sudrash — ramka,
    //      belgilangan notani sudrash — hammasi birga suriladi; Delete, Ctrl+C / Ctrl+V, Shift+↑↓ — oktava, ↑↓ — yarim ton
    std::vector<bool> selN; synth::NoteList dragOrigAll, clip; bool bandSel = false; juce::Rectangle<float> bandR; juce::Point<float> bandA;
    bool isSel (int i) const { return i >= 0 && i < (int) selN.size() && selN[(size_t) i]; }
    int selCount() const { int c = 0; for (bool b : selN) c += b; return c; }
    void fitSel (size_t n) { if (selN.size() != n) selN.assign (n, false); }
    void transposeSel (int st)
    {
        const int part = curPart(), src = plugin.synthNoteSrc (sel);
        auto notes = plugin.synthNotes (part, src); fitSel (notes.size());
        const bool any = selCount() > 0;
        for (size_t i = 0; i < notes.size(); ++i) if (! any || selN[i]) notes[i].pitch = juce::jlimit (0, 127, notes[i].pitch + st);
        plugin.setSynthNotes (part, src, notes);
        azgate::track (std::abs (st) == 12 ? "synth_octave" : "synth_transpose");
        if (st != 0) topPitch = juce::jlimit (12, 127, topPitch + st);
        repaint();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int part = curPart(), src = plugin.synthNoteSrc (sel);
        const bool cmd = k.getModifiers().isCommandDown();
        if (cmd && (k.getKeyCode() == 'A' || k.getKeyCode() == 'a'))
        { auto n = plugin.synthNotes (part, src); selN.assign (n.size(), true); azgate::track ("synth_select_all"); repaint (rollR); return true; }
        if (k.getKeyCode() == juce::KeyPress::escapeKey) { std::fill (selN.begin(), selN.end(), false); repaint (rollR); return true; }
        if (k.getKeyCode() == juce::KeyPress::upKey || k.getKeyCode() == juce::KeyPress::downKey)
        { transposeSel ((k.getKeyCode() == juce::KeyPress::upKey ? 1 : -1) * (k.getModifiers().isShiftDown() ? 12 : 1)); return true; }
        if (k.getKeyCode() == juce::KeyPress::deleteKey || k.getKeyCode() == juce::KeyPress::backspaceKey)
        {
            auto n = plugin.synthNotes (part, src); fitSel (n.size()); synth::NoteList out;
            for (size_t i = 0; i < n.size(); ++i) if (! selN[i]) out.push_back (n[i]);
            if (out.size() != n.size()) { plugin.setSynthNotes (part, src, out); selN.assign (out.size(), false); repaint (rollR); }
            return true;
        }
        if (cmd && (k.getKeyCode() == 'C' || k.getKeyCode() == 'c'))
        {
            auto n = plugin.synthNotes (part, src); fitSel (n.size()); clip.clear();
            const bool any = selCount() > 0;
            for (size_t i = 0; i < n.size(); ++i) if (! any || selN[i]) clip.push_back (n[i]);
            return true;
        }
        if (cmd && (k.getKeyCode() == 'V' || k.getKeyCode() == 'v'))
        {   // nusxa joriy bo'lim / trekka (vaqt o'rni saqlanadi), qo'yilganlari belgilanadi
            if (clip.empty()) return true;
            auto n = plugin.synthNotes (part, src); const double beats = loopBeats();
            selN.assign (n.size(), false);
            for (auto x : clip) if (x.start < beats) { x.len = (float) juce::jmin ((double) x.len, beats - x.start); n.push_back (x); selN.push_back (true); }
            plugin.setSynthNotes (part, src, n); azgate::track ("synth_paste"); repaint (rollR);
            return true;
        }
        return false;
    }
    FxPanel fxPanel;
    juce::Rectangle<int> barsR;
    juce::ComboBox arpBox;
    int waveDrag = -1;   // 0 start, 1 end, 2 fade in, 3 fade out
public:
    std::function<void()> onBeatChanged;   // janr beat'ni o'zgartirganda (AZ BEAT oynasini yangilash)
    std::function<void (int, bool)> onRenderTrack;   // trekni alohida audio qilib render (AZ BEAT plaginida)
    std::function<void()> onOpenLoops;     // "+ Yangi trek" -> AZ-LOOPS kutubxonasidan loop treki (AZ BEAT plaginida)
private:
    juce::TextButton genB, prevB, nextB, songB, onB, autoKeyB, addTrackB, srcB[3], sampleB, vstB, vstWinB, hInB, hOutB, vInB, vOutB, bigB, harmB;
    juce::OwnedArray<juce::TextButton> genreB, muteB, soloB, menuB, altB;
    juce::TextButton recB; int recSeen = 0;
    juce::ComboBox keyBox, modeBox, moodBox, presetBox, rootBox, snapBox;
    juce::Slider knobs[8], levelS;
    juce::ToggleButton toggles[4], oneShotT;
    juce::ScrollBar hBar { false }, vBar { true };
    SynthMidiChip midiChip;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String waveFile; std::vector<float> wavePk; double waveLen = 0, waveRate = 48000;
    // ---- sample to'lqini: S/E markerlari va fade dastaklari
    float waveX (int what)
    {
        auto c = plugin.synthLayer (sel);
        const float x0 = (float) waveR.getX() + 4, w = (float) waveR.getWidth() - 8;
        const double a = (double) c.getProperty ("smpStart", 0.0), b = (double) c.getProperty ("smpEnd", 1.0);
        const double dur = waveLen / juce::jmax (1.0, waveRate);
        auto fr = [&] (double ms) { return dur > 0 ? ms / 1000.0 / dur : 0.0; };
        switch (what)
        {
            case 0: return x0 + (float) a * w;
            case 1: return x0 + (float) b * w;
            case 2: return x0 + (float) juce::jmin (b, a + fr ((double) c.getProperty ("fadeIn", 2.0))) * w;
            default: return x0 + (float) juce::jmax (a, b - fr ((double) c.getProperty ("fadeOut", 10.0))) * w;
        }
    }
    void waveDown (const juce::MouseEvent& e)
    {
        const float x = e.position.x, y = e.position.y;
        if (y < waveR.getY() + 16)
        {
            const float d2 = std::abs (x - waveX (2)), d3 = std::abs (x - waveX (3));
            if (juce::jmin (d2, d3) < 12) { waveDrag = d2 <= d3 ? 2 : 3; return; }
        }
        const float d0 = std::abs (x - waveX (0)), d1 = std::abs (x - waveX (1));
        waveDrag = d0 <= d1 ? 0 : 1;
        waveMove (x);
    }
    void waveMove (float x)
    {
        auto c = plugin.synthLayer (sel);
        const float x0 = (float) waveR.getX() + 4, w = (float) waveR.getWidth() - 8;
        const double f = juce::jlimit (0.0, 1.0, (double) ((x - x0) / w));
        const double a = (double) c.getProperty ("smpStart", 0.0), b = (double) c.getProperty ("smpEnd", 1.0);
        const double dur = juce::jmax (0.001, waveLen / juce::jmax (1.0, waveRate));
        if (waveDrag == 0) c.setProperty ("smpStart", juce::jlimit (0.0, b - 0.01, f), nullptr);
        else if (waveDrag == 1) c.setProperty ("smpEnd", juce::jlimit (a + 0.01, 1.0, f), nullptr);
        else
        {
            const double half = (b - a) * dur * 1000.0 * 0.5;
            const double ms = waveDrag == 2 ? (f - a) * dur * 1000.0 : (b - f) * dur * 1000.0;
            c.setProperty (waveDrag == 2 ? "fadeIn" : "fadeOut", juce::jlimit (0.5, juce::jmax (0.5, half), ms), nullptr);
        }
        repaint (rightR);
    }
    void previewSample()
    {
        if (plugin.synthSource (sel) != synth::srcSample) return;
        plugin.auditionSynth (sel, (int) plugin.synthLayer (sel).getProperty ("root", 60), 110);
    }
    // papkadagi oldingi / keyingi audio fayl — darhol yuklanadi va eshitiladi
    void browseSample (int d)
    {
        const juce::File cur (plugin.synthLayer (sel)["smp"].toString());
        if (! cur.existsAsFile()) { chooseSample (sel, false); return; }
        auto files = cur.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*");
        juce::Array<juce::File> audio; for (auto& f : files) if (isAudioFile (f)) audio.add (f);
        if (audio.size() < 2) return;
        std::sort (audio.begin(), audio.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
        int i = audio.indexOf (cur); if (i < 0) i = 0;
        const auto f = audio[(i + d + audio.size()) % audio.size()];
        if (! plugin.setSynthSample (sel, f)) return;
        plugin.setSynthSource (sel, synth::srcSample);
        azgate::track ("synth_sample_browse");
        refreshControls(); repaint();
        juce::Timer::callAfterDelay (120, [sp = juce::Component::SafePointer<SynthEditor> (this)] { if (sp) sp->previewSample(); });
    }
    // ---- ARP banki: trek turiga qarab ro'yxat (Bass — bass usullari, Pluck/Keys — akkord o'ynash, qolganlari — arpedjio)
    int arpKind = -1;
    void fillArpBox()
    {
        const int role = plugin.synthRole (sel);
        const int kind = role == synth::lBass ? 1 : (role == synth::lPluck || role == synth::lKeys) ? 2 : 0;
        if (kind == arpKind && arpBox.getNumItems() > 0) return;
        arpKind = kind;
        arpBox.clear (juce::dontSendNotification);
        arpBox.addItem (juce::String::fromUTF8 (synth::arpStyles[0]), 1);
        if (kind == 1)
        {
            arpBox.addSectionHeading (juce::String::fromUTF8 ("Bass usullari (zamonaviy)"));
            for (int i = 0; i < synth::numBassArp; ++i) arpBox.addItem (juce::String::fromUTF8 (synth::bassArpStyles[i]), 101 + i + 1);
        }
        else if (kind == 2)
        {
            arpBox.addSectionHeading (juce::String::fromUTF8 ("Akkord o'ynash usullari"));
            for (int i = 0; i < synth::numChordArp; ++i) arpBox.addItem (juce::String::fromUTF8 (synth::chordArpStyles[i]), 201 + i + 1);
            arpBox.addSectionHeading (juce::String::fromUTF8 ("Arpedjio"));
            for (int i = 1; i < synth::numArpStyles; ++i) arpBox.addItem (juce::String::fromUTF8 (synth::arpStyles[i]), i + 1);
        }
        else
            for (int i = 1; i < synth::numArpStyles; ++i) arpBox.addItem (juce::String::fromUTF8 (synth::arpStyles[i]), i + 1);
        // foydalanuvchi MIDI banklari
        arpBox.addSectionHeading (juce::String::fromUTF8 ("Mening banklarim (MIDI)"));
        userBanks.clear();
        for (auto& b : AzBeatPlugin::loadUserBanks()) userBanks.add (b.name);
        for (int i = 0; i < userBanks.size(); ++i) arpBox.addItem (userBanks[i], 1000 + i);
        arpBox.addItem (juce::String::fromUTF8 ("+ Joriy notalarni bank qilib saqlash\xe2\x80\xa6"), 999);
        if (userBanks.size() > 0) arpBox.addItem (juce::String::fromUTF8 ("Bankni o'chirish\xe2\x80\xa6"), 998);
    }
    juce::StringArray userBanks;
    // ---- qo'shiq tuzilmasi: bo'limni (barcha treklar notalari) nusxalash va boshqa bo'limga qo'yish
    juce::StringArray secClip; juce::String secClipName; int secClipTrack = -1;   // -1 = barcha treklar
    void sectionMenu (int si)
    {
        const auto& S = synth::sections[si];
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 (S.name) + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (S.bars) + " takt");
        m.addItem (1, juce::String::fromUTF8 ("Copy All \xe2\x80\x94 barcha treklar notalari"));
        m.addItem (2, juce::String::fromUTF8 ("Copy \xe2\x80\x94 faqat \"") + plugin.synthTrackName (sel) + "\"");
        m.addSeparator();
        const bool can = secClip.size() > 0;
        m.addItem (3, can ? juce::String::fromUTF8 ("Paste \xe2\x80\x94 ") + secClipName + (secClipTrack < 0 ? juce::String::fromUTF8 (" (barcha treklar)") : juce::String::fromUTF8 (" (bitta trek)")) : juce::String ("Paste"), can);
        m.addItem (4, juce::String::fromUTF8 ("Bo'limni tozalash (barcha treklar)"));
        m.showMenuAsync (juce::PopupMenu::Options(), [this, si] (int r)
        {
            const int part = synth::sections[si].part; auto t = tree();
            auto key = [] (int pt, int l) { return "n" + juce::String (pt) + "_" + juce::String (l); };
            if (r == 1 || r == 2)
            {
                secClip.clear(); secClipTrack = r == 2 ? sel : -1; secClipName = juce::String::fromUTF8 (synth::sections[si].name);
                for (int l = 0; l < plugin.synthTrackCount(); ++l) secClip.add (t[key (part, l)].toString());
                azgate::track (r == 1 ? "synth_section_copy_all" : "synth_section_copy");
            }
            else if (r == 3 && secClip.size() > 0)
            {
                plugin.edit.getUndoManager().beginNewTransaction ("AZ SYNTH: bo'limni qo'yish");
                for (int l = 0; l < juce::jmin (secClip.size(), plugin.synthTrackCount()); ++l)
                    if (secClipTrack < 0 || l == secClipTrack) t.setProperty (key (part, secClipTrack < 0 ? l : sel), secClip[l], plugin.um());
                if (secClipTrack >= 0) t.setProperty (key (part, sel), secClip[secClipTrack], plugin.um());
                t.setProperty ("preview", si, plugin.um());
                azgate::track ("synth_section_paste");
            }
            else if (r == 4)
            {
                plugin.edit.getUndoManager().beginNewTransaction ("AZ SYNTH: bo'limni tozalash");
                for (int l = 0; l < plugin.synthTrackCount(); ++l) t.setProperty (key (part, l), juce::String(), plugin.um());
            }
            refreshAll();
        });
    }
    void saveBankDialog()
    {
        auto* aw = new juce::AlertWindow (juce::String::fromUTF8 ("MIDI bankni saqlash"), juce::String::fromUTF8 ("Bank nomi (ARP ro'yxatida \"Mening banklarim\" ichida chiqadi):"), juce::MessageBoxIconType::NoIcon, this);
        aw->addTextEditor ("name", plugin.synthTrackName (sel) + " " + juce::String (userBanks.size() + 1));
        aw->addButton (juce::String::fromUTF8 ("Saqlash"), 1, juce::KeyPress (juce::KeyPress::returnKey)); aw->addButton (juce::String::fromUTF8 ("Bekor"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int res)
        {
            const auto name = aw->getTextEditorContents ("name").trim().substring (0, 32);
            if (res == 1 && name.isNotEmpty())
            {
                plugin.saveUserBank (sel, name);
                plugin.synthLayer (sel).setProperty ("userBank", name, nullptr); plugin.synthLayer (sel).setProperty ("arp", 0, nullptr);
                azgate::track ("synth_bank_save");
            }
            arpKind = -1; refreshAll();
        }), true);
    }
    void deleteBankMenu()
    {
        juce::PopupMenu m; for (int i = 0; i < userBanks.size(); ++i) m.addItem (i + 1, userBanks[i]);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&arpBox), [this] (int r)
        {
            if (r <= 0) { refreshAll(); return; }
            auto banks = AzBeatPlugin::loadUserBanks(); const auto nm = userBanks[r - 1];
            for (int i = banks.size(); --i >= 0;) if (banks.getReference (i).name == nm) banks.remove (i);
            AzBeatPlugin::saveUserBanks (banks);
            for (int l = 0; l < plugin.synthTrackCount(); ++l) if (plugin.synthLayer (l)["userBank"].toString() == nm) plugin.synthLayer (l).removeProperty ("userBank", nullptr);
            arpKind = -1; refreshAll();
        });
    }
    void showFx (bool on)
    {
        if (on && ! azgate::allow ("synth_fx")) { repaint(); return; }
        if (on) { fxPanel.refresh(); fxPanel.toFront (false); azgate::track ("synth_fx_open"); }
        fxPanel.setVisible (on);
    }
    void updateFxButton()
    {
        const auto p = plugin.synthFx (sel);
        juce::StringArray on;
        if (p.sat.on) on.add ("Sat"); if (p.dbl.on) on.add ("Dbl"); if (p.cho.on) on.add ("Cho"); if (p.pha.on) on.add ("Pha"); if (p.dly.on) on.add ("Dly"); if (p.rev.on) on.add ("Rev");
        fxB.setButtonText (on.isEmpty() ? juce::String ("Effect") : juce::String::fromUTF8 ("Effect \xc2\xb7 ") + on.joinIntoString (" + "));
    }
    void stepBars (int d)
    {
        static const int opts[] = { 1, 2, 4, 8, 16 };
        int i = 2; for (int k = 0; k < 5; ++k) if (opts[k] == plugin.synthBars()) i = k;
        i = juce::jlimit (0, 4, i + d);
        plugin.setSynthBars (opts[i]);
        azgate::track ("synth_bars");
        hOff = 0; updateBars(); repaint();
    }
    // ---- quantize
    void quantizeList (synth::NoteList& v)
    {
        const double s = snapBeats(); if (s <= 0) return;
        const double beats = loopBeats();
        for (auto& n : v)
        {
            n.start = (float) juce::jlimit (0.0, beats - s, std::round (n.start / s) * s);
            n.len = (float) juce::jmax (s, std::round (n.len / s) * s);
            n.len = (float) juce::jmin ((double) n.len, beats - n.start);
        }
        // bir xil joyga tushib qolgan bir xil notalar bitta bo'ladi
        std::sort (v.begin(), v.end(), [] (const synth::Note& a, const synth::Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
        v.erase (std::unique (v.begin(), v.end(), [] (const synth::Note& a, const synth::Note& b) { return a.pitch == b.pitch && std::abs (a.start - b.start) < 1e-4f; }), v.end());
    }
    void quantizeTrack (int l)
    {
        for (int part = 0; part < synth::numParts; ++part) { auto v = plugin.synthNotes (part, l); quantizeList (v); plugin.setSynthNotes (part, l, v); }
        repaint (rollR);
    }

    juce::ValueTree tree() { return plugin.synthTree(); }
    static juce::Array<int> intList (const juce::var& v, int n = 4)
    {
        juce::StringArray a; a.addTokens (v.toString(), ",", ""); a.removeEmptyStrings(); juce::Array<int> r;
        for (int i = 0; i < n; ++i) r.add (a.isEmpty() ? 0 : a[i % a.size()].getIntValue());
        return r;
    }
    // akkord kartochkalari soni: takt soniga teng (kamida 4, ko'pi 16)
    int progN() { return juce::jlimit (4, synth::maxProg, plugin.synthBars()); }
    juce::Array<int> progList() { return intList (tree()["prog"], progN()); }
    // xromatik akkord (lad tashqarisidan) — "progX": har takt uchun "" yoki xromatik indeks
    int chromAt (int i)
    {
        juce::StringArray a; a.addTokens (tree()["progX"].toString(), ",", "");
        return i < a.size() && a[i].isNotEmpty() ? juce::jlimit (0, synth::numChrom - 1, a[i].getIntValue()) : -1;
    }
    void setChromAt (int i, int c)
    {
        juce::StringArray a; a.addTokens (tree()["progX"].toString(), ",", "");
        while (a.size() <= i) a.add ({});
        a.set (i, c < 0 ? juce::String() : juce::String (c));
        bool any = false; for (auto& x : a) any |= x.isNotEmpty();
        if (any) tree().setProperty ("progX", a.joinIntoString (","), plugin.um()); else tree().removeProperty ("progX", plugin.um());
    }
    bool sevenths() { const int g = juce::jlimit (0, synth::numGenres - 1, juce::jmax (0, (int) tree()["genre"])); return synth::genres[g].sevenths; }
    juce::String barChordName (int i)
    {
        auto t = tree(); const int key = (int) t["key"], mode = juce::jlimit (0, synth::numModes - 1, (int) t["mode"]);
        const int c = chromAt (i);
        return c >= 0 ? synth::chromName (key, mode, c, sevenths()) : synth::chordName (key, mode, progList()[i], sevenths());
    }
    std::vector<int> barChordPcs (int i)
    {
        auto t = tree(); const int key = (int) t["key"], mode = juce::jlimit (0, synth::numModes - 1, (int) t["mode"]);
        const int c = chromAt (i);
        if (c >= 0) return synth::chromTones (key, mode, c, sevenths());
        std::vector<int> v; for (auto x : synth::chordTones (key, mode, progList()[i], 4, sevenths())) v.push_back (x % 12);
        return v;
    }
    static bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"); }
    int curPart() { return synth::sections[juce::jlimit (0, synth::numSections - 1, (int) tree()["preview"])].part; }
    double loopBeats() { return plugin.synthBars() * juce::jmax (2, (int) tree().getProperty ("bpb", 4)); }
    int playingBar()
    {
        const double b = plugin.synthPlayBeat(); if (b < 0) return -1;
        const int bpb = juce::jmax (2, (int) tree().getProperty ("bpb", 4));
        return (int) (std::fmod (b, loopBeats()) / bpb) % progN();
    }
    juce::Rectangle<int> rowRectAt (int pos) const { return { leftR.getX() + 12, leftR.getY() + 34 + pos * rowH, leftR.getWidth() - 24, rowH - 8 }; }
    juce::Rectangle<int> rowRect (int l) const { return rowRectAt (posOf (l)); }
    // treklar tartibi (sichqoncha bilan sudrab almashtiriladi): "order" = ko'rinish tartibidagi trek indekslari
    std::vector<int> order() const
    {
        std::vector<int> o; juce::StringArray a; a.addTokens (plugin.synthTree()["order"].toString(), ",", ""); a.removeEmptyStrings();
        const int cnt = plugin.synthTrackCount();
        for (auto& x : a) { const int v = x.getIntValue(); if (v >= 0 && v < cnt && std::find (o.begin(), o.end(), v) == o.end()) o.push_back (v); }
        for (int l = 0; l < cnt; ++l) if (std::find (o.begin(), o.end(), l) == o.end()) o.push_back (l);
        return o;
    }
    int posOf (int l) const
    {
        if (l >= plugin.synthTrackCount()) return l;
        const auto o = order();
        for (int i = 0; i < (int) o.size(); ++i) if (o[(size_t) i] == l) return i;
        return l;
    }
    void moveTrackTo (int l, int pos)
    {
        auto o = order();
        o.erase (std::remove (o.begin(), o.end(), l), o.end());
        o.insert (o.begin() + juce::jlimit (0, (int) o.size(), pos), l);
        juce::StringArray a; for (int v : o) a.add (juce::String (v));
        plugin.synthTree().setProperty ("order", a.joinIntoString (","), nullptr);
        resized(); repaint();
    }
    int trackDrag = -1; bool trackDragMoved = false; int trackDragY0 = 0;
    juce::Rectangle<int> sectionRect (int si) const
    {
        const int x0 = structR.getX() + 14, w = structR.getWidth() - 28, total = synth::songBars();
        int acc = 0; for (int i = 0; i < si; ++i) acc += synth::sections[i].bars;
        const int n = synth::numSections, minW = 56, free = w - n * minW - (n - 1) * 4;
        const int x = x0 + si * (minW + 4) + free * acc / total;
        return { x, structR.getY() + 34, minW + free * synth::sections[si].bars / total, 44 };
    }
    juce::Rectangle<int> chordRect (int i)
    {
        const int n = progN(), perRow = juce::jmin (n, 8), rows = (n + perRow - 1) / perRow;
        const int gap = n > 4 ? 4 : 6;
        const int x0 = chordR.getX() + 14, w = (chordR.getWidth() - 28 - gap * (perRow - 1)) / perRow;
        const int h = (76 - 4 * (rows - 1)) / rows;
        return { x0 + (i % perRow) * (w + gap), chordR.getY() + 54 + (i / perRow) * (h + 4), w, h };
    }

    // ---------------------------------------------------------------- treklar
    void paintRow (juce::Graphics& g, int l)
    {
        using namespace juce;
        auto r = rowRect (l).toFloat();
        auto c = plugin.synthLayer (l);
        const bool s = l == sel, locked = ! azgate::synthLayerAllowed (l);
        const int src = plugin.synthSource (l);
        g.setColour (s ? Colour (0xff1c1a16) : Colour (0xff16161b)); g.fillRoundedRectangle (r, 8);
        g.setColour (s ? Colour (0xff5a4520) : Colour (0xff23232b)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
        const auto col = synth::trackColour (l);
        g.setColour (col); g.fillRoundedRectangle (r.getX() + 8, r.getY() + 9, 6, r.getHeight() - 18, 3);
        const bool compact = r.getHeight() < 56;
        const float nameW = r.getWidth() - 24 - (l == sel ? 126 : 88);
        label (g, plugin.synthTrackName (l), { r.getX() + 24, r.getY() + (compact ? 4.0f : 8.0f), nameW, 18 }, 13, Colour (0xffe6e6ea), Justification::centredLeft, 700);
        // ikkinchi qator: manba
        String sub; Colour subC (0xff9a9aa5);
        if (src == synth::srcSample) sub = String::fromUTF8 ("\xe2\x99\xaa ") + File (c["smp"].toString()).getFileNameWithoutExtension();
        else if (src == synth::srcVst)
        {
            const int st = plugin.hostStatus (l);
            sub = String::fromUTF8 ("VST \xc2\xb7 ") + c["vstName"].toString() + (st == 1 ? String::fromUTF8 (" \xc2\xb7 yuklanmoqda\xe2\x80\xa6") : st == 3 ? String::fromUTF8 (" \xc2\xb7 xato") : String());
            if (st == 3) subC = Colour (0xffe5484d); else subC = Colour (0xffc38bff);
        }
        else sub = String::fromUTF8 (synth::presets[jlimit (0, synth::numPresets - 1, (int) c["preset"])].name);
        label (g, sub, { r.getX() + 24, r.getY() + (compact ? 22.0f : 27.0f), r.getWidth() - 96, 15 }, 11, subC, Justification::centredLeft, 500);
        if (! compact) label (g, linkText (l, c), { r.getX() + 24, r.getY() + 44, r.getWidth() - 96, 14 }, 10, teal, Justification::centredLeft, 600);
        // metr
        const float pk = jlimit (0.0f, 1.0f, std::sqrt (plugin.synthLayerPeak (l)) * 1.6f);
        auto m = Rectangle<float> (r.getRight() - 80, r.getBottom() - (compact ? 9.0f : 14.0f), 74, 4);
        g.setColour (Colour (0xff22222a)); g.fillRoundedRectangle (m, 2);
        g.setColour (col); g.fillRoundedRectangle (m.withWidth (m.getWidth() * pk), 2);
        if (locked)
        {
            auto b = Rectangle<float> (r.getRight() - (l == sel ? 156.0f : 118.0f), r.getY() + 10, 32, 14);
            g.setColour (gold); g.fillRoundedRectangle (b, 3);
            label (g, "PRO", b, 8.5f, Colour (0xff141414), Justification::centred, 800);
        }
    }
    void selectTrack (int l)
    {
        sel = juce::jlimit (0, count - 1, l); tree().setProperty ("sel", sel, nullptr);
        if (plugin.synthArm.load() >= 0) plugin.synthArm = sel;   // REC tanlangan trekka ergashadi
        if (! azgate::synthLayerAllowed (sel)) azgate::allow ("synth_layers");
        resized(); refreshControls(); fitView(); repaint();
    }
    juce::String linkText (int l, juce::ValueTree c)
    {
        if ((bool) c["mute"]) return juce::String::fromUTF8 ("O'chirilgan (M)");
        if (const int f = plugin.synthNoteSrc (l); f != l) return juce::String::fromUTF8 ("MIDI \xe2\x86\x90 ") + plugin.synthTrackName (f);
        if (const auto ub = c["userBank"].toString(); ub.isNotEmpty()) return juce::String::fromUTF8 ("BANK \xc2\xb7 ") + ub;
        if (const int a = plugin.synthArp (l); a > 0) return juce::String::fromUTF8 ("ARP \xc2\xb7 ") + synth::arpStyleName (a);
        const bool lock = c.getProperty ("lock", true);
        switch (plugin.synthRole (l))
        {
            case -1:            return juce::String::fromUTF8 ("Qo'lda chiziladi \xc2\xb7 barcha bo'limlar");
            case synth::lBass:  return lock ? juce::String::fromUTF8 ("Kick bilan qulflangan") : juce::String::fromUTF8 ("Erkin (zarblarda)");
            case synth::lPad:   return juce::String::fromUTF8 ("Sidechain \xc2\xb7 kick");
            case synth::lLead:  return juce::String::fromUTF8 ("Naqoratda \xc2\xb7 groove");
            case synth::lPluck: return lock ? juce::String::fromUTF8 ("Hi-hat ritmida") : juce::String::fromUTF8 ("1/8 ritmda");
            case synth::lArp:   return juce::String::fromUTF8 ("Beat tempida arpedjio");
            default:            return juce::String::fromUTF8 ("Akkord ritmi \xc2\xb7 janrdan");
        }
    }
    static juce::String roleName (int r) { return r < 0 ? juce::String::fromUTF8 ("Bo'sh (o'zim chizaman)") : juce::String::fromUTF8 (synth::layerNames[r]); }
    void trackMenu (int l)
    {
        selectTrack (l);
        const int src = plugin.synthSource (l), role = plugin.synthRole (l);
        juce::PopupMenu m, roles;
        m.addSectionHeader (plugin.synthTrackName (l));
        m.addItem (1, juce::String::fromUTF8 ("Synth (ichki ovoz)"), true, src == synth::srcSynth);
        m.addItem (2, juce::String::fromUTF8 ("Audio sample yuklash\xe2\x80\xa6"), true, src == synth::srcSample);
        m.addItem (3, juce::String::fromUTF8 ("VST instrument (Nexus, Spire, Serum\xe2\x80\xa6)"), true, src == synth::srcVst);
        if (src == synth::srcVst) m.addItem (4, juce::String::fromUTF8 ("VST oynasini ochish"), plugin.hostStatus (l) == 2);
        m.addSeparator();
        m.addItem (5, juce::String::fromUTF8 ("Nomini o'zgartirish\xe2\x80\xa6"));
        if (l >= synth::numLayers)
        {
            for (int r = -1; r < synth::numLayers; ++r) roles.addItem (100 + r + 1, roleName (r), true, r == role);
            m.addSubMenu (juce::String::fromUTF8 ("Generator roli"), roles);
        }
        if (role >= 0) m.addItem (6, juce::String::fromUTF8 ("Notalarni qayta yaratish"));
        m.addItem (7, juce::String::fromUTF8 ("Shu bo'lim notalarini tozalash"));
        {
            juce::PopupMenu fm; const int cur = plugin.synthNoteSrc (l);
            fm.addItem (300, juce::String::fromUTF8 ("O'z notalari"), true, cur == l);
            for (int k = 0; k < plugin.synthTrackCount(); ++k)
                if (k != l) fm.addItem (301 + k, plugin.synthTrackName (k) + juce::String::fromUTF8 (" notalari"), (int) plugin.synthLayer (k).getProperty ("follow", -1) < 0, cur == k);
            m.addSubMenu (juce::String::fromUTF8 ("MIDI manba (boshqa trek notalarini chalish)"), fm);
        }
        if (onRenderTrack)
        {
            juce::PopupMenu rm;
            rm.addItem (400, juce::String::fromUTF8 ("Halqa (") + juce::String (plugin.synthBars()) + juce::String::fromUTF8 (" takt)"));
            rm.addItem (401, juce::String::fromUTF8 ("Butun qo'shiq (barcha bo'limlar)"));
            m.addSeparator();
            m.addSubMenu (juce::String::fromUTF8 ("Render DAW \xe2\x80\x94 shu trekni audio (WAV) qilish"), rm);
        }
        if (l >= synth::numLayers) { m.addSeparator(); m.addItem (9, juce::String::fromUTF8 ("Trekni o'chirish")); }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuB[l]), [this, l] (int r)
        {
            if (r <= 0 || l >= plugin.synthTrackCount()) return;
            if (r >= 1 && r <= 3) chooseSource (l, r - 1);
            else if (r == 4) plugin.showHostWindow (l);
            else if (r == 400 || r == 401) { if (onRenderTrack) onRenderTrack (l, r == 401); }
            else if (r == 5) renameTrack (l);
            else if (r == 6) { plugin.synthGenerateTrack (l); azgate::track ("synth_track_regen"); }
            else if (r == 7) { plugin.setSynthNotes (curPart(), l, {}); }
            else if (r >= 300 && r < 400)
            {
                plugin.synthLayer (l).setProperty ("follow", r == 300 ? -1 : r - 301, plugin.um());
                azgate::track ("synth_midi_follow"); refreshAll();
            }
            else if (r == 9) { plugin.removeSynthTrack (l); azgate::track ("synth_track_remove"); sel = juce::jmin (sel, plugin.synthTrackCount() - 1); }
            else if (r >= 100)
            {
                const int role2 = r - 101;
                plugin.synthLayer (l).setProperty ("role", role2, nullptr);
                if (role2 >= 0) plugin.synthGenerateTrack (l);
            }
            refreshAll(); fitView();
        });
    }
    void addTrackMenu()
    {
        if (count >= synth::maxLayers) return;
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 ("Yangi trek \xe2\x80\x94 notalarni kim yozadi?"));
        for (int r = 0; r < synth::numLayers; ++r) m.addItem (10 + r, juce::String::fromUTF8 (synth::layerNames[r]) + juce::String::fromUTF8 (" \xe2\x80\x94 generator yozadi"));
        m.addItem (9, roleName (-1));
        m.addSeparator();
        m.addItem (20, juce::String::fromUTF8 ("Audio sample'lardan (bir nechta fayl)\xe2\x80\xa6"));
        m.addItem (21, juce::String::fromUTF8 ("VST instrument bilan\xe2\x80\xa6"));
        if (onOpenLoops)
        {
            m.addSeparator();
            m.addItem (22, juce::String::fromUTF8 ("AZ-LOOPS: kutubxonadan loop / percussion treki\xe2\x80\xa6"));
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addTrackB), [this] (int r)
        {
            if (r <= 0) return;
            if (r == 22) { if (onOpenLoops) onOpenLoops(); return; }
            if (! azgate::allow ("synth_tracks")) { repaint(); return; }
            if (r == 20) { chooseSample (-1, true); return; }
            const int role = r == 9 || r == 21 ? -1 : r - 10;
            const int l = plugin.addSynthTrack (r == 21 ? synth::lKeys : role, {});
            if (l < 0) return;
            azgate::track ("synth_track_add");
            refreshAll(); selectTrack (l);
            if (r == 21) chooseSource (l, synth::srcVst);
        });
    }
    void renameTrack (int l)
    {
        auto* aw = new juce::AlertWindow (juce::String::fromUTF8 ("Trek nomi"), {}, juce::MessageBoxIconType::NoIcon, this);
        aw->addTextEditor ("name", plugin.synthTrackName (l));
        aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey)); aw->addButton (juce::String::fromUTF8 ("Bekor"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, l, aw] (int res)
        {
            if (res == 1 && l < plugin.synthTrackCount()) { plugin.synthLayer (l).setProperty ("name", aw->getTextEditorContents ("name").trim().substring (0, 24), nullptr); repaint(); }
        }), true);
    }
    void chooseSource (int l, int src)
    {
        if (src == synth::srcSynth) { plugin.setSynthSource (l, synth::srcSynth); azgate::track ("synth_src_synth"); refreshAll(); return; }
        if (src == synth::srcSample)
        {
            if (plugin.synthLayer (l)["smp"].toString().isNotEmpty() && plugin.synthSource (l) != synth::srcSample)
            { if (! azgate::allow ("synth_sample")) return; plugin.setSynthSource (l, synth::srcSample); refreshAll(); return; }
            chooseSample (l, false); return;
        }
        vstMenu (l);
    }
    void chooseSample (int l, bool many)
    {
        if (! azgate::allow ("synth_sample")) { repaint(); return; }
        auto start = juce::File (tree().getProperty ("lastSmpDir", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getFullPathName()).toString());
        chooser = std::make_unique<juce::FileChooser> (many ? juce::String::fromUTF8 ("Audio sample'lar (har biri yangi trek)") : juce::String::fromUTF8 ("Audio sample tanlang"),
                                                      start, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | (many ? juce::FileBrowserComponent::canSelectMultipleItems : 0);
        chooser->launchAsync (flags, [this, l, many] (const juce::FileChooser& fc)
        {
            auto files = az::chooserFiles (fc); if (files.isEmpty()) return;
            tree().setProperty ("lastSmpDir", files[0].getParentDirectory().getFullPathName(), nullptr);
            if (many || l < 0) addSampleTracks (files);
            else loadSampleInto (l, files[0]);
        });
    }
    void loadSampleInto (int l, const juce::File& f)
    {
        if (! plugin.setSynthSample (l, f))
        { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "AZ SYNTH", juce::String::fromUTF8 ("Faylni o'qib bo'lmadi: ") + f.getFileName()); return; }
        plugin.setSynthSource (l, synth::srcSample);
        azgate::track ("synth_sample");
        refreshAll(); selectTrack (l);
    }
    static int roleFromName (const juce::String& n)
    {
        const auto s = n.toLowerCase();
        if (s.contains ("bass") || s.contains ("808") || s.contains ("sub")) return synth::lBass;
        if (s.contains ("pad") || s.contains ("string") || s.contains ("choir") || s.contains ("atmo")) return synth::lPad;
        if (s.contains ("lead") || s.contains ("vox") || s.contains ("vocal") || s.contains ("flute") || s.contains ("ney") || s.contains ("sax")) return synth::lLead;
        if (s.contains ("pluck") || s.contains ("bell") || s.contains ("marimba") || s.contains ("kalimba") || s.contains ("guitar") || s.contains ("dutar") || s.contains ("rubob")) return synth::lPluck;
        if (s.contains ("arp")) return synth::lArp;
        return synth::lKeys;
    }
    void addSampleTracks (const juce::Array<juce::File>& files)
    {
        if (! azgate::allow ("synth_tracks")) { repaint(); return; }
        int last = -1;
        for (auto& f : files)
        {
            if (plugin.synthTrackCount() >= synth::maxLayers) break;
            const int l = plugin.addSynthTrack (roleFromName (f.getFileNameWithoutExtension()), f.getFileNameWithoutExtension().substring (0, 24));
            if (l < 0) break;
            if (plugin.setSynthSample (l, f)) { plugin.setSynthSource (l, synth::srcSample); last = l; }
            else plugin.removeSynthTrack (l);
        }
        azgate::track ("synth_sample_tracks");
        refreshAll();
        if (last >= 0) selectTrack (last);
    }
    // ---- VST tanlash
    void vstMenu (int l)
    {
       #if JUCE_ANDROID || JUCE_IOS
        juce::ignoreUnused (l);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "AZ SYNTH",
            juce::String::fromUTF8 ("Telefonda tashqi VST instrumentlar ishlamaydi. Trek uchun AZ SYNTH yoki o'z audio sample'ingizni tanlang."));
        return;
       #endif
        if (! azgate::allow ("synth_vst")) { repaint(); return; }
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 ("VST instrument \xe2\x80\x94 ") + plugin.synthTrackName (l));
        addVstItems (m, 1, 1000);
        m.addItem (2, juce::String::fromUTF8 ("Fayldan tanlash (.vst3)\xe2\x80\xa6"));
        m.addItem (3, juce::String::fromUTF8 ("Ro'yxatni yangilash"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (vstB.isVisible() ? (juce::Component*) &vstB : (juce::Component*) menuB[l]), [this, l] (int r)
        {
            if (r <= 0) return;
            if (r == 3) { plugin.listVstInstruments (true); vstMenu (l); return; }
            if (r == 2) { chooseVstFile (l); return; }
            const auto& list2 = plugin.listVstInstruments();
            if (r - 1000 < (int) list2.size()) loadVst (l, list2[(size_t) (r - 1000)].format, list2[(size_t) (r - 1000)].id);
        });
    }
    // VST ro'yxati menyusi: kind — 1 instrumentlar, 2 effektlar
    void addVstItems (juce::PopupMenu& m, int wantKind, int base)
    {
        const auto& list = plugin.listVstInstruments();
        std::vector<int> idx, unk;
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const int k = list[(size_t) i].kind;
            if (k == wantKind) idx.push_back (i);
            else if (k == 0) unk.push_back (i);
        }
        const bool many = idx.size() > 36;
        std::map<juce::String, juce::PopupMenu> groups;
        for (auto i : idx)
        {
            const auto& e = list[(size_t) i];
            const auto text = e.name + (e.format == "AudioUnit" ? "  (AU)" : "");
            if (many) groups[e.name.substring (0, 1).toUpperCase()].addItem (base + i, text);
            else m.addItem (base + i, text);
        }
        for (auto& [k, sub] : groups) m.addSubMenu (k, sub);
        if (idx.empty()) m.addItem (-1, wantKind == 1 ? juce::String::fromUTF8 ("Instrument topilmadi") : juce::String::fromUTF8 ("Effekt topilmadi"), false);
        if (! unk.empty())
        {
            juce::PopupMenu u;
            for (auto i : unk) u.addItem (base + i, list[(size_t) i].name);
            m.addSubMenu (juce::String::fromUTF8 ("Turi aniqlanmoqda (") + juce::String ((int) unk.size()) + ")", u);
            plugin.classifyUnknownVsts();
        }
        m.addSeparator();
        m.addItem (-2, juce::String::fromUTF8 ("Eski VST2 (.dll) plaginlar ochilmaydi \xe2\x80\x94 ularning VST3 versiyasini o'rnating"), false);
    }
    void insertMenu (int s2, juce::Component* target)
    {
        if (! azgate::allow ("synth_vst")) { repaint(); return; }
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 ("VST effekt ") + juce::String (s2 + 1) + juce::String::fromUTF8 (" \xe2\x80\x94 ") + plugin.synthTrackName (sel));
        addVstItems (m, 2, 1000);
        m.addItem (2, juce::String::fromUTF8 ("Fayldan tanlash (.vst3)\xe2\x80\xa6"));
        m.addItem (3, juce::String::fromUTF8 ("Ro'yxatni yangilash"));
        if (plugin.insertName (sel, s2).isNotEmpty()) { m.addSeparator(); m.addItem (4, juce::String::fromUTF8 ("Effektni olib tashlash")); }
        const int l = sel;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this, l, s2, target] (int r)
        {
            if (r <= 0 || l != sel) return;
            if (r == 3) { plugin.listVstInstruments (true); insertMenu (s2, target); return; }
            if (r == 4) { plugin.setInsert (l, s2, nullptr); fxPanel.refreshInserts(); return; }
            if (r == 2)
            {
                chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("VST3 effekt tanlang"), juce::File(), "*.vst3");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories,
                                      [this, l, s2] (const juce::FileChooser& fc) { const auto f = fc.getResult(); if (f != juce::File()) loadInsert (l, s2, "VST3", f.getFullPathName()); });
                return;
            }
            const auto& list2 = plugin.listVstInstruments();
            if (r - 1000 < (int) list2.size()) loadInsert (l, s2, list2[(size_t) (r - 1000)].format, list2[(size_t) (r - 1000)].id);
        });
    }
    void loadInsert (int l, int s2, const juce::String& format, const juce::String& id)
    {
        auto descs = plugin.describeEffect (format, id);
        if (descs.isEmpty())
        { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "AZ SYNTH", juce::String::fromUTF8 ("Bu faylda effekt topilmadi yoki u ochilmadi:\n") + id); return; }
        auto apply = [this, l, s2] (const juce::PluginDescription& d)
        {
            if (l >= plugin.synthTrackCount()) return;
            if (d.isInstrument) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "AZ SYNTH", juce::String::fromUTF8 ("Bu plagin \xe2\x80\x94 instrument. Uni trek manbasi (VST) sifatida tanlang.")); return; }
            plugin.setInsert (l, s2, &d);
            azgate::track ("synth_vst_fx");
            fxPanel.refreshInserts();
            insOpenWhenReady = s2; insOpenAt = juce::Time::getMillisecondCounter();
        };
        if (descs.size() == 1) { apply (*descs[0]); return; }
        juce::PopupMenu m;
        for (int i = 0; i < descs.size(); ++i) m.addItem (i + 1, descs[i]->name);
        auto shared = std::make_shared<juce::OwnedArray<juce::PluginDescription>> (); shared->swapWith (descs);
        m.showMenuAsync ({}, [shared, apply] (int r) { if (r > 0) apply (*(*shared)[r - 1]); });
    }
    int insOpenWhenReady = -1; juce::uint32 insOpenAt = 0;
    void chooseVstFile (int l)
    {
       #if JUCE_WINDOWS
        const auto dir = juce::File ("C:\\Program Files\\Common Files\\VST3");
       #elif JUCE_MAC
        const auto dir = juce::File ("/Library/Audio/Plug-Ins/VST3");
       #else
        const auto dir = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".vst3");
       #endif
        chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("VST3 instrument tanlang"), dir, "*.vst3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories,
                              [this, l] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult(); if (f == juce::File()) return;
            loadVst (l, "VST3", f.getFullPathName());
        });
    }
    void loadVst (int l, const juce::String& format, const juce::String& id)
    {
        auto descs = plugin.describePlugin (format, id);
        if (descs.isEmpty())
        { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "AZ SYNTH", juce::String::fromUTF8 ("Bu faylda instrument topilmadi yoki u ochilmadi:\n") + id); return; }
        auto apply = [this, l] (const juce::PluginDescription& d)
        {
            if (l >= plugin.synthTrackCount()) return;
            plugin.setSynthVst (l, d);
            azgate::track ("synth_vst");
            if (plugin.synthTrackName (l).startsWith ("Trek ")) plugin.synthLayer (l).setProperty ("name", d.name.substring (0, 24), nullptr);
            refreshAll(); selectTrack (l);
            openWhenReady = l; openWhenReadyAt = juce::Time::getMillisecondCounter();
        };
        if (descs.size() == 1) { apply (*descs[0]); return; }
        juce::PopupMenu m;
        for (int i = 0; i < descs.size(); ++i) m.addItem (i + 1, descs[i]->name);
        auto shared = std::make_shared<juce::OwnedArray<juce::PluginDescription>> (); shared->swapWith (descs);
        m.showMenuAsync ({}, [shared, apply] (int r) { if (r > 0) apply (*(*shared)[r - 1]); });
    }
    int openWhenReady = -1; juce::uint32 openWhenReadyAt = 0;

    // ---------------------------------------------------------------- ovoz paneli
    juce::String knobText (int i)
    {
        const double v = knobs[i].getValue();
        switch (i)
        {
            case 0: return v >= 13900 && plugin.synthSource (sel) == synth::srcSample ? juce::String::fromUTF8 ("Ochiq") : v >= 1000 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String ((int) v) + " Hz";
            case 2: case 3: case 4: return juce::String ((int) v) + " ms";
            default: return juce::String (juce::roundToInt (v * 100)) + "%";
        }
    }
    juce::String tipText()
    {
        auto c = plugin.synthLayer (sel);
        const int src = plugin.synthSource (sel);
        if (src == synth::srcSample)
            return juce::String::fromUTF8 ("Sample har notada balandligi o'zgarib chalinadi. Asosiy nota: ") + synth::noteName ((int) c.getProperty ("root", 60))
                   + ((bool) c["rootAuto"] ? juce::String::fromUTF8 (" (avtomatik aniqlandi)") : juce::String())
                   + juce::String::fromUTF8 (". Noto'g'ri bo'lsa, ro'yxatdan to'g'rilang.");
        if (src == synth::srcVst)
            return juce::String::fromUTF8 ("Notalar AZ SYNTH generatoridan VST'ga boradi. VST'ning o'z presetini tanlang \xe2\x80\x94 holati DAW loyihasi bilan saqlanadi.");
        const auto info = tree().getProperty ("beatInfo", "").toString();
        if (const int a = plugin.synthArp (sel); a > 0)
            return juce::String::fromUTF8 ("ARP banki: ") + synth::arpStyleName (a)
                   + juce::String::fromUTF8 (". Notalar akkordlardan shu usulda yoziladi; GRID va Q bilan tekislang, Generatsiya \xe2\x80\x94 yangi variant.");
        switch (plugin.synthRole (sel))
        {
            case -1: return juce::String::fromUTF8 ("Bo'sh trek: notalarni pastdagi maydonga o'zingiz chizasiz. Generatsiya bu trekka tegmaydi.");
            case synth::lBass:
                return (bool) c.getProperty ("lock", true)
                    ? juce::String::fromUTF8 ("Bass kick zarblariga qulflandi (") + info.fromFirstOccurrenceOf ("Kick ", false, false).upToFirstOccurrenceOf (juce::String::fromUTF8 (" \xc2\xb7"), false, false)
                      + juce::String::fromUTF8 ("). Sidechain ") + juce::String (juce::roundToInt ((double) c["sidechain"] * 100)) + juce::String::fromUTF8 ("% \xe2\x80\x94 past chastotalar kick bilan to'qnashmaydi.")
                    : juce::String::fromUTF8 ("Bass erkin: kick'ka bog'lanmagan, akkord zarblarida chaladi.");
            case synth::lPad:   return juce::String::fromUTF8 ("Pad har taktda bitta akkord, ovozlar silliq o'tadi (voice leading). Naqoratda yuqori oktava qo'shiladi.");
            case synth::lLead:  return juce::String::fromUTF8 ("Lead faqat naqoratda: 2 taktlik motiv va javob, oxiri tonikada. Generatsiya \xe2\x80\x94 yangi motiv.");
            case synth::lPluck: return juce::String::fromUTF8 ("Pluck hi-hat ritmini akkord tovushlari bilan takrorlaydi \xe2\x80\x94 beat bilan bir nafasda.");
            case synth::lArp:   return juce::String::fromUTF8 ("Arp yuqoriga-pastga, 2 oktava. Kuplet B va Bridge'da yoqiladi.");
            default:            return juce::String::fromUTF8 ("Keys ritmi janrdan: offbeat stab, lo-fi, blok akkord yoki montuno.");
        }
    }
    void paintSample (juce::Graphics& g)
    {
        using namespace juce;
        auto c = plugin.synthLayer (sel);
        const String file = c["smp"].toString();
        if (file != waveFile)
        {
            waveFile = file; wavePk.clear();
            double sr = 0;
            if (auto b = plugin.synthSampleBuffer (file, sr))
            {
                const int N = b->getNumSamples(), bins = 240;
                waveLen = N; waveRate = sr;
                for (int i = 0; i < bins; ++i)
                {
                    const int a = (int) ((juce::int64) i * N / bins), e = (int) ((juce::int64) (i + 1) * N / bins);
                    wavePk.push_back (b->getMagnitude (0, a, jmax (1, e - a)));
                }
            }
        }
        auto r = waveR.toFloat();
        g.setColour (Colour (0xff16161c)); g.fillRoundedRectangle (r, 6);
        const auto col = synth::trackColour (sel);
        float mx = 1e-4f; for (auto v : wavePk) mx = jmax (mx, v);
        g.setColour (col.withAlpha (0.85f));
        for (size_t i = 0; i < wavePk.size(); ++i)
        {
            const float x = r.getX() + 4 + (float) i * (r.getWidth() - 8) / (float) wavePk.size();
            const float h = jmax (1.0f, wavePk[i] / mx * (r.getHeight() * 0.42f));
            g.fillRect (x, r.getCentreY() - h, jmax (1.0f, (r.getWidth() - 8) / (float) wavePk.size() - 0.4f), h * 2);
        }
        if (wavePk.empty()) label (g, String::fromUTF8 ("Fayl topilmadi"), r, 11, Colour (0xffe5484d), Justification::centred, 600);
        else
        {   // tanlangan qism (S / E) va fade in / fade out
            const auto xs = waveX (0), xe = waveX (1), xfi = waveX (2), xfo = waveX (3);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.fillRect (Rectangle<float> (r.getX(), r.getY(), xs - r.getX(), r.getHeight()));
            g.fillRect (Rectangle<float> (xe, r.getY(), r.getRight() - xe, r.getHeight()));
            Path fp; fp.startNewSubPath (xs, r.getBottom() - 2); fp.lineTo (xfi, r.getY() + 8); fp.lineTo (xfo, r.getY() + 8); fp.lineTo (xe, r.getBottom() - 2);
            g.setColour (teal.withAlpha (0.9f)); g.strokePath (fp, PathStrokeType (1.4f));
            for (float hx : { xfi, xfo }) { g.setColour (teal); g.fillRect (hx - 4, r.getY() + 4, 8.0f, 8.0f); }
            for (int k = 0; k < 2; ++k)
            {
                const float x = k == 0 ? xs : xe;
                g.setColour (gold); g.fillRect (x - 1, r.getY(), 2.0f, r.getHeight());
                auto flag = Rectangle<float> (k == 0 ? x : x - 12, r.getBottom() - 13, 12, 12);
                g.fillRect (flag); label (g, k == 0 ? "S" : "E", flag, 8.5f, Colour (0xff141414), Justification::centred, 800);
            }
            const double sr0 = waveRate, dur = wavePk.empty() ? 0 : waveLen / jmax (1.0, sr0);
            const double a = (double) c.getProperty ("smpStart", 0.0), b = (double) c.getProperty ("smpEnd", 1.0);
            label (g, String ((b - a) * dur, 2) + String::fromUTF8 (" s \xc2\xb7 fade ") + String ((int) (double) c.getProperty ("fadeIn", 2.0)) + " / " + String ((int) (double) c.getProperty ("fadeOut", 10.0)) + " ms",
                   { r.getX() + 6, r.getY() + 1, r.getWidth() - 12, 12 }, 8.5f, Colour (0xffc8c8d0), Justification::centredRight, 600);
        }
        label (g, "ROOT", rootLabR.toFloat(), 9.5f, Colour (0xff9a9aa5), Justification::centredLeft, 700);
    }
    void refreshControls()
    {
        auto c = plugin.synthLayer (sel);
        const int src = plugin.synthSource (sel), role = plugin.synthRole (sel);
        for (int i = 0; i < 3; ++i) srcB[i].setToggleState (i == src, juce::dontSendNotification);
        presetBox.clear (juce::dontSendNotification);
        const int own = role >= 0 ? role : synth::lKeys;
        for (int pass = 0; pass < 2; ++pass)
            for (int r = 0; r < synth::numLayers; ++r)
            {
                if ((pass == 0) != (r == own)) continue;
                presetBox.addSectionHeading (juce::String::fromUTF8 (synth::layerNames[r]));
                for (int i = 0; i < synth::numPresets; ++i) if (synth::presets[i].layer == r) presetBox.addItem (juce::String::fromUTF8 (synth::presets[i].name), i + 1);
            }
        presetBox.setSelectedId ((int) c["preset"] + 1, juce::dontSendNotification);
        sampleB.setButtonText (juce::String::fromUTF8 ("\xe2\x99\xaa  ") + juce::File (c["smp"].toString()).getFileName());
        vstB.setButtonText (c["vstName"].toString().isNotEmpty() ? c["vstName"].toString() + juce::String::fromUTF8 ("  \xe2\x96\xbe") : juce::String::fromUTF8 ("VST tanlash  \xe2\x96\xbe"));
        rootBox.setSelectedId ((int) c.getProperty ("root", 60) + 1, juce::dontSendNotification);
        oneShotT.setToggleState ((bool) c["oneShot"], juce::dontSendNotification);
        fillArpBox();
        if (const auto ub = plugin.synthLayer (sel)["userBank"].toString(); ub.isNotEmpty() && userBanks.contains (ub)) arpBox.setSelectedId (1000 + userBanks.indexOf (ub), juce::dontSendNotification);
        else arpBox.setSelectedId (plugin.synthArp (sel) + 1, juce::dontSendNotification);
        updateFxButton();
        if (fxPanel.isVisible()) fxPanel.refresh();
        const char* ids[] = { "cutoff", "reso", "attack", "release", "glide", "drive", "width", "sidechain" };
        for (int i = 0; i < 8; ++i) knobs[i].setValue ((double) c[ids[i]], juce::dontSendNotification);
        levelS.setValue ((double) c["level"], juce::dontSendNotification);
        toggles[0].setToggleState ((bool) c.getProperty ("lock", true), juce::dontSendNotification);
        toggles[1].setToggleState ((bool) c.getProperty ("groove", true), juce::dontSendNotification);
        toggles[2].setToggleState ((double) c["sidechain"] > 0.001, juce::dontSendNotification);
        toggles[3].setToggleState ((bool) c.getProperty ("human", false), juce::dontSendNotification);
        toggles[0].setEnabled (role == synth::lBass || role == synth::lPluck);
        repaint();
    }
    void onKnob (int i)
    {
        const char* ids[] = { "cutoff", "reso", "attack", "release", "glide", "drive", "width", "sidechain" };
        plugin.synthLayer (sel).setProperty (ids[i], knobs[i].getValue(), nullptr);
        if (i == 7) toggles[2].setToggleState (knobs[7].getValue() > 0.001, juce::dontSendNotification);
        azgate::trackT ("synth_knob");
        repaint (rightR);
    }
    void onToggle (int i)
    {
        auto c = plugin.synthLayer (sel);
        const bool on = toggles[i].getToggleState();
        azgate::track ("synth_toggle");
        if (i == 0) { c.setProperty ("lock", on, plugin.um()); plugin.synthGenerate (false, true); }
        else if (i == 1) c.setProperty ("groove", on, plugin.um());
        else if (i == 2) { c.setProperty ("sidechain", on ? 0.35 : 0.0, plugin.um()); knobs[7].setValue (on ? 0.35 : 0.0, juce::dontSendNotification); }
        else c.setProperty ("human", on, plugin.um());
        repaint();
    }
    void stepVariant (int d)
    {
        const int s = (int) tree()["seed"] + d;
        if (s < 1) return;
        if (s > azgate::freeVariants && d > 0) AZ_GATE ("synth_variants");
        azgate::track ("synth_variant");
        tree().setProperty ("seed", s, plugin.um());
        plugin.synthGenerate (false, true);
        refreshAll();
    }
    void regenKeep() { plugin.synthGenerate (false, true); refreshAll(); }
    void applyAlt (int i)
    {
        const int m = (int) altB[i]->getProperties()["mood"];
        const int g = juce::jmax (0, (int) tree()["genre"]);
        juce::StringArray ps; for (int k = 0; k < progN(); ++k) ps.add (juce::String (synth::genres[g].prog[m][k % 4]));
        tree().setProperty ("prog", ps.joinIntoString (","), plugin.um());
        tree().removeProperty ("progX", plugin.um());
        azgate::track ("synth_chord");
        regenKeep();
    }
    void auditionChord (const std::vector<int>& pcs)
    {
        for (auto pc : pcs) plugin.auditionSynth (synth::lPad, 60 + pc, 90);
    }
    void setProgAt (int i, int deg)
    {
        auto pr2 = progList(); pr2.set (i, juce::jlimit (0, 6, deg));
        juce::StringArray ps; for (auto x : pr2) ps.add (juce::String (x));
        tree().setProperty ("prog", ps.joinIntoString (","), plugin.um());
    }
    void chordMenu (int i)
    {
        auto t = tree(); const int key = (int) t["key"], mode = jlimitMode();
        auto pr = progList(); const bool sev = sevenths(); const int cx = chromAt (i);
        auditionChord (barChordPcs (i));
        juce::PopupMenu m, ch;
        m.addSectionHeader (juce::String::fromUTF8 ("Akkordni almashtirish \xc2\xb7 ") + juce::String (i + 1) + "-takt");
        for (int d = 0; d < 7; ++d)
            m.addItem (d + 1, synth::degreeName (mode, d) + "   " + synth::chordName (key, mode, d, sev), true, cx < 0 && d == pr[i]);
        for (int c = 0; c < synth::numChrom; ++c)
            ch.addItem (100 + c, juce::String::fromUTF8 (synth::chromAtMode (mode, c).deg) + "   " + synth::chromName (key, mode, c, sev), true, cx == c);
        m.addSeparator();
        m.addSubMenu (juce::String::fromUTF8 ("Xromatik akkord (notalar ergashadi)"), ch);
        m.addItem (50, juce::String::fromUTF8 ("Shu akkordga notalarni ergashtirish (qayta yaratmasdan)\xe2\x80\xa6"), false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (chordRect (i))), [this, i] (int r)
        {
            if (r <= 0) return;
            if (r >= 100) { followBar (i, -1, r - 100, false); return; }
            setChromAt (i, -1);
            setProgAt (i, r - 1);
            azgate::track ("synth_chord");
            regenKeep();
        });
    }
    int jlimitMode() { return juce::jlimit (0, synth::numModes - 1, (int) tree()["mode"]); }
    // takt akkordini almashtirib, mavjud notalarni yangi akkordga ergashtirish (qayta yaratilmaydi, qo'lda yozilgan notalar saqlanadi)
    // deg >= 0 — lad akkordi, chrom >= 0 — xromatik akkord; onlyCur — faqat tanlangan trek
    void followBar (int bar, int deg, int chrom, bool onlyCur)
    {
        auto t = tree(); const int key = (int) t["key"], mode = jlimitMode();
        const auto oldPc = barChordPcs (bar);
        if (auto* u = plugin.um()) u->beginNewTransaction ("AZ SYNTH garmoniya");
        if (chrom >= 0) setChromAt (bar, chrom);
        else { setChromAt (bar, -1); setProgAt (bar, deg); }
        const auto newPc = barChordPcs (bar);
        transformBar (bar, onlyCur, [&] (synth::NoteList& nl, double b0, double b1) { synth::followChord (nl, b0, b1, oldPc, newPc, key, mode, chrom < 0); });
        azgate::track ("synth_harmony_follow");
        auditionChord (newPc);
        repaint();
    }
    template <typename F> void transformBar (int bar, bool onlyCur, F&& fn)
    {
        const int bpb = juce::jmax (2, (int) tree().getProperty ("bpb", 4));
        const double b0 = bar * (double) bpb, b1 = b0 + bpb;
        for (int l = 0; l < plugin.synthTrackCount(); ++l)
        {
            if (onlyCur && l != plugin.synthNoteSrc (sel)) continue;
            if (plugin.synthNoteSrc (l) != l) continue;   // boshqa trekka ergashuvchi trek — manbasi o'zgaradi
            for (int part = 0; part < synth::numParts; ++part)
            {
                auto nl = plugin.synthNotes (part, l);
                if (nl.empty()) continue;
                const auto before = synth::notesToString (nl);
                fn (nl, b0, b1);
                if (synth::notesToString (nl) != before) plugin.setSynthNotes (part, l, nl);
            }
        }
    }
    // taktdagi notalarni xromatik (yarim ton) surish
    void shiftBar (int bar, int semis, bool onlyCur)
    {
        if (auto* u = plugin.um()) u->beginNewTransaction ("AZ SYNTH garmoniya");
        transformBar (bar, onlyCur, [semis] (synth::NoteList& nl, double b0, double b1)
        { for (auto& n : nl) if (n.start >= b0 - 1e-4 && n.start < b1 - 1e-4) n.pitch = juce::jlimit (0, 127, n.pitch + semis); });
        azgate::track ("synth_harmony_shift");
        repaint();
    }
    // nota aylanmasi: taktdagi har akkord (bir vaqtda chalinadigan notalar) ning eng pastki notasi bir oktava yuqoriga
    void invertBar (int bar, bool onlyCur)
    {
        if (auto* u = plugin.um()) u->beginNewTransaction ("AZ SYNTH garmoniya");
        transformBar (bar, onlyCur, [] (synth::NoteList& nl, double b0, double b1)
        {
            std::map<int, int> low;   // boshlanish (1/64) -> eng past nota indeksi
            for (int i = 0; i < (int) nl.size(); ++i)
            {
                const auto& n = nl[(size_t) i]; if (n.start < b0 - 1e-4 || n.start >= b1 - 1e-4) continue;
                const int k = (int) std::round (n.start * 16);
                auto it = low.find (k);
                if (it == low.end() || nl[(size_t) it->second].pitch > n.pitch) low[k] = i;
            }
            for (auto& [k, i] : low)
            {
                int cnt = 0; for (auto& n : nl) if ((int) std::round (n.start * 16) == k) ++cnt;
                if (cnt >= 2 && nl[(size_t) i].pitch + 12 <= 127) nl[(size_t) i].pitch += 12;
            }
        });
        azgate::track ("synth_harmony_invert");
        repaint();
    }
    // ---- garmoniya indikatori: har takt ustida shaffof "spektr" ustun — 7 lad akkordi, xromatik akkordlar, ♭ ↻ ♯
    struct HarmCell { juce::Rectangle<float> r; int bar, kind, val; };   // kind: 0 lad, 1 xromatik, 2 surish, 3 aylanma
    std::vector<HarmCell> harmCells;
    int harmHover = -1;
    bool harmOn() { return (bool) tree().getProperty ("harmOv", false); }
    void layoutHarm()
    {
        harmCells.clear();
        const int bpb = juce::jmax (2, (int) tree().getProperty ("bpb", 4));
        const int bars = plugin.synthBars();
        const float top = (float) gridR.getY(), H = (float) gridR.getHeight();
        const float hdr = 18.0f, chromH = juce::jlimit (28.0f, 60.0f, H * 0.2f);
        const float diaH = (H - hdr - chromH - 4) / 7.0f;
        for (int b = 0; b < bars; ++b)
        {
            const float x0 = xOf (b * (double) bpb), x1 = xOf ((b + 1) * (double) bpb);
            if (x1 < gridR.getX() || x0 > gridR.getRight()) continue;
            const float w = x1 - x0 - 4, x = x0 + 2;
            if (w < 12) continue;
            const float bw = (w - 4) / 3.0f;
            harmCells.push_back ({ { x, top + 1, bw, hdr - 2 }, b, 2, -1 });
            harmCells.push_back ({ { x + bw + 2, top + 1, bw, hdr - 2 }, b, 3, 0 });
            harmCells.push_back ({ { x + 2 * (bw + 2), top + 1, bw, hdr - 2 }, b, 2, 1 });
            for (int d = 0; d < 7; ++d)   // pastdan yuqoriga: I ... VII
                harmCells.push_back ({ { x, top + hdr + (6 - d) * diaH + 1, w, diaH - 2 }, b, 0, d });
            const float cy = top + hdr + 7 * diaH + 4, cw = (w - 4) / 3.0f, chh = (chromH - 2) / 2.0f;
            for (int c = 0; c < synth::numChrom; ++c)
                harmCells.push_back ({ { x + (c % 3) * (cw + 2), cy + (c / 3) * (chh + 2), cw, chh }, b, 1, c });
        }
    }
    void drawHarm (juce::Graphics& g)
    {
        using namespace juce;
        layoutHarm();
        auto t = tree(); const int key = (int) t["key"], mode = jlimitMode(); const bool sev = sevenths();
        auto pr = progList();
        for (int i = 0; i < (int) harmCells.size(); ++i)
        {
            const auto& c = harmCells[(size_t) i];
            const bool hov = i == harmHover;
            const int cx = chromAt (c.bar);
            bool act = false; Colour base; String txt;
            if (c.kind == 0) { act = cx < 0 && pr[c.bar] == c.val; base = Colour::fromHSV ((float) c.val / 7.0f * 0.85f, 0.7f, 0.95f, 1.0f); txt = synth::degreeName (mode, c.val) + "  " + synth::chordName (key, mode, c.val, sev); }
            else if (c.kind == 1) { act = cx == c.val; base = Colour (0xffb07cff); txt = String::fromUTF8 (synth::chromAtMode (mode, c.val).deg) + " " + synth::chromName (key, mode, c.val, sev); }
            else if (c.kind == 2) { base = Colour (0xff9a9aa5); txt = String::fromUTF8 (c.val < 0 ? "\xe2\x99\xad" : "\xe2\x99\xaf"); }
            else { base = Colour (0xff9a9aa5); txt = String::fromUTF8 ("\xe2\x86\xbb"); }
            const float a = act ? 0.34f : hov ? 0.26f : 0.10f;
            g.setColour (base.withAlpha (a)); g.fillRoundedRectangle (c.r, 3);
            g.setColour (base.withAlpha (act ? 0.9f : hov ? 0.7f : 0.22f)); g.drawRoundedRectangle (c.r, 3, act ? 1.5f : 1.0f);
            if (c.r.getHeight() >= 10 && c.r.getWidth() >= 16)
                label (g, txt, c.r.reduced (4, 0), jmin (11.0f, c.r.getHeight() - 2), Colours::white.withAlpha (act || hov ? 0.95f : 0.55f), c.kind >= 2 ? Justification::centred : Justification::centredLeft, act ? 800 : 600);
        }
    }
    int harmAt (juce::Point<float> p) { for (int i = 0; i < (int) harmCells.size(); ++i) if (harmCells[(size_t) i].r.contains (p)) return i; return -1; }
    bool harmDown (const juce::MouseEvent& e)
    {
        layoutHarm();
        const int i = harmAt (e.position); if (i < 0) return false;
        const auto c = harmCells[(size_t) i];
        const bool only = e.mods.isShiftDown();
        if (c.kind == 0) followBar (c.bar, c.val, -1, only);
        else if (c.kind == 1) followBar (c.bar, -1, c.val, only);
        else if (c.kind == 2) shiftBar (c.bar, c.val, only);
        else invertBar (c.bar, only);
        return true;
    }

    // ---------------------------------------------------------------- notalar (piano roll): zoom, grid, scroll
    double snapBeats()
    {
        static const double v[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0, 0.0 };
        return v[juce::jlimit (0, 6, (int) tree().getProperty ("snap", 2))];
    }
    double snapRound (double x) { const double s = snapBeats(); return s > 0 ? std::round (x / s) * s : x; }
    double snapFloor (double x) { const double s = snapBeats(); return s > 0 ? std::floor (x / s + 1e-6) * s : x; }
    double visBeats() { return loopBeats() / hZoom; }
    int visRows() const { return juce::jmax (1, (int) (gridR.getHeight() / rowPx)); }
    float xOf (double beat) { return (float) gridR.getX() + (float) ((beat - hOff) / visBeats()) * (float) gridR.getWidth(); }
    double beatAt (float x) { return hOff + (x - gridR.getX()) / (double) gridR.getWidth() * visBeats(); }
    float yOf (int pitch) const { return (float) gridR.getY() + (float) (topPitch - pitch) * rowPx; }
    int pitchAt (float y) const { return juce::jlimit (0, 127, topPitch - (int) std::floor ((y - gridR.getY()) / rowPx)); }
    void fitView()
    {
        const int key = sel * 100 + curPart();
        viewKey = key;
        auto notes = plugin.synthNotes (curPart(), plugin.synthNoteSrc (sel));
        int lo = 127, hi = 0;
        for (auto& n : notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
        if (notes.empty()) { const int r = plugin.synthRole (sel); lo = r == synth::lBass ? 28 : 55; hi = lo + 19; }
        const int span = juce::jmax (18, hi - lo + 5);
        rowPx = juce::jlimit (7.0f, 26.0f, (float) gridR.getHeight() / (float) span);
        topPitch = juce::jlimit (visRows() - 1, 127, (lo + hi) / 2 + visRows() / 2);
        hZoom = 1.0; hOff = 0;
        updateBars();
    }
    void zoomH (double f, float anchorX)
    {
        const double ax = anchorX >= 0 ? beatAt (anchorX) : hOff + visBeats() * 0.5;
        const double frac = (ax - hOff) / visBeats();
        hZoom = juce::jlimit (1.0, 16.0, hZoom * f);
        hOff = juce::jlimit (0.0, juce::jmax (0.0, loopBeats() - visBeats()), ax - frac * visBeats());
        azgate::trackT ("synth_zoom");
        updateBars(); repaint (rollR);
    }
    void zoomV (double f)
    {
        const int mid = topPitch - visRows() / 2;
        rowPx = juce::jlimit (6.0f, 32.0f, (float) (rowPx * f));
        topPitch = juce::jlimit (visRows() - 1, 127, mid + visRows() / 2);
        azgate::trackT ("synth_zoom");
        updateBars(); repaint (rollR);
    }
    void updateBars()
    {
        if (gridR.isEmpty()) return;
        hBar.setRangeLimits (0.0, loopBeats(), juce::dontSendNotification); hBar.setCurrentRange (hOff, visBeats(), juce::dontSendNotification);
        vBar.setRangeLimits (0.0, 128.0, juce::dontSendNotification); vBar.setCurrentRange (127 - topPitch, visRows(), juce::dontSendNotification);
    }
    void scrollBarMoved (juce::ScrollBar* sb, double start) override
    {
        if (sb == &hBar) hOff = juce::jlimit (0.0, juce::jmax (0.0, loopBeats() - visBeats()), start);
        else topPitch = juce::jlimit (visRows() - 1, 127, 127 - (int) std::round (start));
        repaint (rollR);
    }
    int noteAt (juce::Point<float> p)
    {
        const auto& notes = dragIdx >= 0 ? dragNotes : cachedNotes;
        const int pitch = pitchAt (p.y); const double b = beatAt (p.x);
        for (int i = (int) notes.size(); --i >= 0;)
        {
            const auto& n = notes[(size_t) i];
            if (n.pitch == pitch && b >= n.start - 1e-6 && b < n.start + n.len) return i;
        }
        return -1;
    }
    bool nearEnd (int i, float x)
    {
        const auto& notes = dragIdx >= 0 ? dragNotes : cachedNotes;
        if (i < 0 || i >= (int) notes.size()) return false;
        const auto& n = notes[(size_t) i];
        const float xe = xOf (n.start + n.len), xs = xOf (n.start);
        return x >= xe - juce::jmin (7.0f, (xe - xs) * 0.35f);
    }
    synth::NoteList cachedNotes;
    void drawRoll (juce::Graphics& g)
    {
        using namespace juce;
        auto t = tree();
        const int part = curPart();
        if (viewKey != sel * 100 + part) fitView();
        caps (g, String::fromUTF8 ("NOTALAR \xc2\xb7 ") + plugin.synthTrackName (sel).toUpperCase() + String::fromUTF8 (" \xc2\xb7 ") + String::fromUTF8 (synth::partNames[part]).toUpperCase()
                 + (plugin.synthRole (sel) == synth::lBass && (bool) plugin.synthLayer (sel).getProperty ("lock", true) ? String::fromUTF8 (" (KICK BILAN QULFLANGAN)") : String()),
              { (float) rollR.getX() + 14, (float) rollR.getY() + 12, 430, 12 }, 8.5f, Colour (0xff8b8b96));
        label (g, String (plugin.synthBars()) + " takt", barsR.toFloat(), 10, Colour (0xffe6e6ea), Justification::centred, 700);
        label (g, "GRID", snapLabR.toFloat(), 9, Colour (0xff9a9aa5), Justification::centredLeft, 700);
        label (g, String::fromUTF8 ("\xe2\x86\x94"), hLabR.toFloat(), 13, Colour (0xff9a9aa5), Justification::centred, 700);
        label (g, String::fromUTF8 ("\xe2\x86\x95"), vLabR.toFloat(), 13, Colour (0xff9a9aa5), Justification::centred, 700);
        label (g, "ARP", arpLabR.toFloat(), 9, Colour (0xff9a9aa5), Justification::centredLeft, 700);
        const int bpb = jmax (2, (int) t.getProperty ("bpb", 4));
        const double beats = loopBeats();
        cachedNotes = plugin.synthNotes (part, plugin.synthNoteSrc (sel));
        const auto& notes = dragIdx >= 0 ? dragNotes : cachedNotes;
        // o'lchov chizg'ichi: takt (1, 2, 3 ...) va zarblar (1.2, 1.3 ...)
        {
            Graphics::ScopedSaveState rs (g); g.reduceClipRegion (rulerR.withRight (rulerR.getRight() + 20));
            const double pxBeat = gridR.getWidth() / visBeats();
            for (int b = (int) std::floor (hOff); b <= (int) std::ceil (hOff + visBeats()); ++b)
            {
                const float x = xOf (b);
                const bool bar = b % bpb == 0;
                if (! bar && pxBeat < 26) continue;
                const String txt = bar ? String (b / bpb + 1) : String (b / bpb + 1) + "." + String (b % bpb + 1);
                g.setColour (bar ? Colour (0xff6b6b76) : Colour (0xff3a3a44)); g.fillRect (x, (float) rulerR.getY() + (bar ? 0.0f : 5.0f), 1.0f, bar ? 13.0f : 8.0f);
                label (g, txt, { x + 3, (float) rulerR.getY() - 1, 40, 13 }, bar ? 10.0f : 8.5f, bar ? Colour (0xffc8c8d0) : Colour (0xff6b6b76), Justification::centredLeft, bar ? 700 : 500);
            }
        }
        // kick qatori (beat'dan)
        label (g, "KICK", { (float) rollR.getX() + 14, (float) kickR.getY() - 1, 40, 14 }, 9.5f, Colour (0xffe5484d), Justification::centredLeft, 800);
        {
            Graphics::ScopedSaveState ss (g); g.reduceClipRegion (kickR);
            const int cells = (int) (beats * 4);
            auto kicks = plugin.analyseBeatCached();
            const float cw = (float) gridR.getWidth() / (float) (visBeats() * 4);
            for (int i = 0; i < cells; ++i)
            {
                const float x = xOf (i / 4.0); if (x + cw < kickR.getX() || x > kickR.getRight()) continue;
                const double pos = std::fmod (i / 4.0, (double) bpb);
                bool k = false; for (auto kk : kicks) if (std::abs (kk - pos) < 0.01) k = true;
                g.setColour (k ? Colour (0xffe5484d) : Colour (0xff22222a));
                g.fillRoundedRectangle (x + 1, (float) kickR.getY(), jmax (1.0f, cw - 2), (float) kickR.getHeight(), 2);
            }
        }
        // klavishlar
        g.setColour (Colour (0xff16161c)); g.fillRoundedRectangle (gridR.toFloat(), 6);
        {
            Graphics::ScopedSaveState ss (g); g.reduceClipRegion (keysR.withRight (gridR.getRight()));
            for (int p = topPitch; p >= 0 && yOf (p) < (float) gridR.getBottom(); --p)
            {
                const float y = yOf (p);
                const bool black = (p % 12 == 1 || p % 12 == 3 || p % 12 == 6 || p % 12 == 8 || p % 12 == 10);
                g.setColour (black ? Colour (0xff1e1e24) : Colour (0xff2c2c34)); g.fillRect ((float) keysR.getX(), y + 0.5f, (float) keysR.getWidth() - 4, rowPx - 1);
                if (black) { g.setColour (Colour (0xff131318)); g.fillRect ((float) gridR.getX(), y, (float) gridR.getWidth(), rowPx); }
                if (p % 12 == 0 || rowPx >= 15)
                    label (g, synth::noteName (p), { (float) keysR.getX() + 3, y, (float) keysR.getWidth() - 8, rowPx }, jmin (10.0f, rowPx - 1), p % 12 == 0 ? Colour (0xffe6e6ea) : Colour (0xff8b8b96), Justification::centredLeft, p % 12 == 0 ? 700 : 500);
                if (p % 12 == 0) { g.setColour (Colour (0xff2a2a33)); g.drawHorizontalLine ((int) (y + rowPx), (float) gridR.getX(), (float) gridR.getRight()); }
            }
        }
        {
        Graphics::ScopedSaveState clip (g); g.reduceClipRegion (gridR);
        // to'r: grid (snap), zarb, takt
        {
            double s = snapBeats(); if (s <= 0) s = 0.25;
            const double pxPer = gridR.getWidth() / visBeats();
            while (s * pxPer < 5) s *= 2;
            const double b0 = std::floor (hOff / s) * s, b1 = hOff + visBeats();
            for (double b = b0; b <= b1 + 1e-6; b += s)
            {
                const float x = xOf (b);
                const bool bar = std::abs (std::fmod (b + 1e-6, (double) bpb)) < 2e-6, beat = std::abs (b - std::round (b)) < 1e-6;
                g.setColour (bar ? Colour (0xff4a4a56) : beat ? Colour (0xff2c2c36) : Colour (0xff1e1e25));
                g.drawVerticalLine ((int) x, (float) gridR.getY(), (float) gridR.getBottom());
            }
            for (int bb = 0; bb <= (int) (beats / bpb); ++bb)
            {
                const float x = xOf (bb * (double) bpb);
                if (x >= gridR.getX() - 1 && x <= gridR.getRight()) { g.setColour (Colour (0xff4a4a56)); g.drawVerticalLine ((int) x, (float) gridR.getY(), (float) gridR.getBottom()); }
            }
            if (rowPx >= 10)
                for (int p = topPitch; p >= 0 && yOf (p) < (float) gridR.getBottom(); --p)
                { g.setColour (Colour (0xff1a1a20)); g.drawHorizontalLine ((int) yOf (p), (float) gridR.getX(), (float) gridR.getRight()); }
        }
        const auto col = synth::trackColour (sel);
        for (int i = 0; i < (int) notes.size(); ++i)
        {
            const auto& n = notes[(size_t) i];
            const float y = yOf (n.pitch);
            if (y + rowPx < gridR.getY() || y > gridR.getBottom()) continue;
            const float x = xOf (n.start), w = jmax (3.0f, xOf (n.start + n.len) - x);
            auto r = Rectangle<float> (x + 0.5f, y + 1, w - 1, jmax (3.0f, rowPx - 2));
            g.setColour (col.withAlpha (0.45f + 0.55f * n.vel / 127.0f)); g.fillRoundedRectangle (r, 3);
            const bool sn = isSel (i);
            if (sn) { g.setColour (Colours::white.withAlpha (0.35f)); g.fillRoundedRectangle (r, 3); }
            g.setColour (i == dragIdx || sn ? Colours::white : col.brighter (0.4f)); g.drawRoundedRectangle (r, 3, i == dragIdx || sn ? 1.6f : 1.0f);
            if (rowPx >= 14 && w > 30) label (g, synth::noteName (n.pitch), r.reduced (4, 0), jmin (9.5f, rowPx - 4), Colour (0xff141414), Justification::centredLeft, 700);
        }
        if (bandSel) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRect (bandR); g.setColour (Colours::white.withAlpha (0.6f)); g.drawRect (bandR, 1.0f); }
        if (harmOn()) drawHarm (g);
        if (const int sc2 = selCount(); sc2 > 0)
            label (g, String (sc2) + String::fromUTF8 (" ta nota belgilangan \xc2\xb7 sudrang \xe2\x80\x94 hammasi suriladi \xc2\xb7 Okt \xc2\xb1 / Shift+\xe2\x86\x91\xe2\x86\x93 \xc2\xb7 Esc"),
                   { (float) gridR.getX() + 6, (float) gridR.getY() + 4, (float) gridR.getWidth() - 12, 14 }, 9.5f, Colours::white.withAlpha (0.8f), Justification::topRight, 700);
        if (! azgate::synthLayerAllowed (sel))
        {
            g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (gridR.toFloat());
            label (g, String::fromUTF8 ("PRO \xe2\x80\x94 bu trek DEMO'da chalinmaydi"), gridR.toFloat(), 14, gold, Justification::centred, 800);
        }
        // o'ynash chizig'i
        if (const double pb = plugin.synthPlayBeat(); pb >= 0)
        {
            const float x = xOf (std::fmod (pb, beats));
            g.setColour (Colours::white.withAlpha (0.75f)); g.fillRect (x - 0.5f, (float) gridR.getY(), 1.5f, (float) gridR.getHeight());
        }
        }
        label (g, String::fromUTF8 ("Bosing \xe2\x80\x94 nota (sudrab uzaytiring) \xc2\xb7 notani sudrang \xe2\x80\x94 ko'chirish \xc2\xb7 chetini \xe2\x80\x94 uzunlik \xc2\xb7 ikki marta / o'ng tugma \xe2\x80\x94 o'chirish \xc2\xb7 Ctrl+g'ildirak \xe2\x80\x94 zoom"),
               { (float) rollR.getX() + 14, (float) rollR.getBottom() - 24, (float) rollR.getWidth() - 28, 16 }, 10, Colour (0xff8b8b96), Justification::centredLeft, 500);
    }
    void rollDown (const juce::MouseEvent& e)
    {
        grabKeyboardFocus();
        const int part = curPart();
        auto notes = plugin.synthNotes (part, plugin.synthNoteSrc (sel));
        cachedNotes = notes; fitSel (notes.size());
        {
            const int h = noteAt (e.position);
            if (h >= 0 && e.mods.isCommandDown() && ! e.mods.isPopupMenu()) { selN[(size_t) h] = ! selN[(size_t) h]; repaint (rollR); return; }   // Ctrl+bosish
            if (h < 0 && e.mods.isShiftDown()) { bandSel = true; bandA = e.position; bandR = {}; return; }                                     // ramka bilan belgilash
            if (h >= 0 && ! isSel (h)) std::fill (selN.begin(), selN.end(), false);
            if (h < 0 && ! e.mods.isPopupMenu()) std::fill (selN.begin(), selN.end(), false);
        }
        const double beats = loopBeats();
        const int pitch = pitchAt (e.position.y);
        const int hit = noteAt (e.position);
        if (hit >= 0)
        {
            if (e.mods.isPopupMenu() || e.getNumberOfClicks() >= 2)
            {
                notes.erase (notes.begin() + hit);
                plugin.setSynthNotes (part, plugin.synthNoteSrc (sel), notes);
                azgate::track ("synth_note_edit");
                repaint (rollR); return;
            }
            dragNotes = notes; dragIdx = hit; dragOrig = notes[(size_t) hit]; dragOrigAll = notes;
            dragMode = nearEnd (hit, e.position.x) ? 2 : 1;
            dragBeat = beatAt (e.position.x); dragPitch = pitch; dragMoved = false; dragCreated = false;
            plugin.auditionSynth (sel, dragOrig.pitch, dragOrig.vel);
            repaint (rollR); return;
        }
        if (e.mods.isPopupMenu()) return;
        const double s = snapBeats();
        synth::Note n;
        n.start = (float) juce::jlimit (0.0, beats - 1.0 / 32.0, snapFloor (beatAt (e.position.x)));
        n.len = (float) juce::jmin (beats - n.start, s > 0 ? s : 0.25);
        n.pitch = pitch; n.vel = 100;
        notes.push_back (n); selN.push_back (false);
        dragNotes = notes; dragIdx = (int) notes.size() - 1; dragOrig = n; dragMode = 2; dragMoved = false; dragCreated = true; dragOrigAll = notes;
        plugin.auditionSynth (sel, pitch, 100);
        repaint (rollR);
    }
    juce::String extSig;   // tashqaridan (DJ moslash, loyiha) o'zgarsa oyna yangilanadi
    void timerCallback() override
    {
        {
            auto t = tree();
            const auto sig = t["key"].toString() + "|" + t["mode"].toString() + "|" + t["genre"].toString() + "|" + t["seed"].toString() + "|" + t["bars"].toString() + "|" + t["prog"].toString() + "|" + t["progX"].toString();
            if (sig != extSig) { const bool first = extSig.isEmpty(); extSig = sig; if (! first) refreshAll(); }
        }
        if (plugin.synthTrackCount() != count) refreshAll();
        if (fxPanel.isVisible() && fxPanel.hasInserts()) fxPanel.refreshInserts();
        recB.setToggleState (plugin.synthArm.load() >= 0, juce::dontSendNotification);
        if (const int ra = plugin.recAdded.load(); ra != recSeen)
        { recSeen = ra; if ((bool) tree()["autoQ"]) quantizeTrack (sel); repaint (rollR); }
        if (plugin.synthArm.load() >= 0 && plugin.synthPlayBeat() >= 0) repaint (rollR);
        if (insOpenWhenReady >= 0)
        {
            const int st = plugin.insertStatus (sel, insOpenWhenReady);
            if (st == 2) { plugin.showInsertWindow (sel, insOpenWhenReady); insOpenWhenReady = -1; }
            else if (st != 1 || juce::Time::getMillisecondCounter() - insOpenAt > 30000) insOpenWhenReady = -1;
        }
        if (openWhenReady >= 0)
        {
            const int st = plugin.hostStatus (openWhenReady);
            if (st == 2) { plugin.showHostWindow (openWhenReady); openWhenReady = -1; refreshControls(); }
            else if (st != 1 || juce::Time::getMillisecondCounter() - openWhenReadyAt > 30000) { openWhenReady = -1; refreshControls(); }
        }
        repaint (leftR); repaint (rollR); repaint (structR); if (chordR.getHeight() > 0) repaint (chordR);
        if (plugin.synthSource (sel) == synth::srcVst) repaint (rightR);
    }
};
