// =============================================================================
//  AZ-4000 — oyna: chapda limiter (IN / GR / OUT metrlar, CEILING, THRESHOLD, KNEE, RELEASE, MODE),
//  o'ngda 4 polosa (MAIN) yoki crossover grafigi (X-OVER). Dizayn o'lchami: 1080 × 600
// =============================================================================
#pragma once
#include "Az4000.h"
#include "AzGate.h"

namespace az4000
{
using az::label; using az::caps; using az::U;

inline const Colour steel { 0xff1b2430 }, steel2 { 0xff111821 }, cyan { 0xff4ad6ff };
inline Colour bandColour (int b) { static const uint32 c[] = { 0xffff9a4a, 0xffe8d45a, 0xff4fd17a, 0xff4a8dff }; return Colour (c[b & 3]); }

class Panel : public Component, private Timer
{
public:
    static constexpr int W = 1080, H = 600;
    std::function<void()> onClose;
    std::function<void (bool)> onPower;     // latency yangilansin

    explicit Panel (Processor& pr) : proc (pr)
    {
        auto tb = [this] (TextButton& b, const String& t, bool toggle = false, Colour on = cyan)
        {
            addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", 4.0f); b.setWantsKeyboardFocus (false);
            if (toggle) { b.setClickingTogglesState (true); b.setColour (TextButton::buttonOnColourId, on); b.setColour (TextButton::textColourOnId, Colour (0xff0d1015)); }
        };
        tb (closeB, String::fromUTF8 ("\xe2\x9c\x95")); closeB.onClick = [this] { if (onClose) onClose(); };
        tb (powerB, "ON", true, Colour (0xff3ddc97)); powerB.onClick = [this] { auto p = cur(); p.on = powerB.getToggleState(); push (p); if (onPower) onPower (p.on); };
        tb (prevB, String::fromUTF8 ("\xe2\x97\x80")); tb (nextB, String::fromUTF8 ("\xe2\x96\xb6")); tb (presetB, "Default");
        prevB.onClick = [this] { loadPreset ((presetIdx + numPresets - 1) % numPresets); };
        nextB.onClick = [this] { loadPreset ((presetIdx + 1) % numPresets); };
        presetB.onClick = [this]
        {
            PopupMenu m; for (int i = 0; i < numPresets; ++i) m.addItem (i + 1, preset (i).preset, true, i == presetIdx);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetB), [this] (int r) { if (r > 0) loadPreset (r - 1); });
        };
        tb (modeB, "CLEAN"); modeB.onClick = [this]
        {
            PopupMenu m;
            const char* d[] = { "CLEAN \xe2\x80\x94 shaffof, tabiiy", "SMOOTH \xe2\x80\x94 uzoq siqilishda sekin release (pompalamaydi)",
                                "DYNAMIC \xe2\x80\x94 tez release, zarblar saqlanadi", "LOUD \xe2\x80\x94 yumshoq to'yinish + limiter, maksimal zichlik" };
            for (int i = 0; i < 4; ++i) m.addItem (i + 1, String::fromUTF8 (d[i]), true, cur().mode == i);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&modeB), [this] (int r) { if (r > 0) { auto p = cur(); p.mode = r - 1; push (p); } });
        };
        tb (tpB, "TRUE PEAK", true); tpB.onClick = [this] { auto p = cur(); p.truePeak = tpB.getToggleState(); push (p); };
        tb (mbB, "MULTIBAND", true); mbB.onClick = [this] { auto p = cur(); p.multiband = mbB.getToggleState(); push (p); };
        tb (mainB, "MAIN", true, Colour (0xff3ddc97)); tb (xoB, "X-OVER", true, Colour (0xff3ddc97));
        mainB.setRadioGroupId (41); xoB.setRadioGroupId (41); mainB.setToggleState (true, dontSendNotification);
        mainB.onClick = [this] { showX = false; layoutBands(); repaint(); };
        xoB.onClick = [this] { showX = true; layoutBands(); repaint(); };

        // limiter knoblari
        auto knob = [this] (Slider& k, double lo, double hi, double def, double step, const String& suf, double skewMid = 0)
        {
            addAndMakeVisible (k); k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag); k.setTextBoxStyle (Slider::TextBoxBelow, false, 66, 18);
            k.setRange (lo, hi, step); if (skewMid > 0) k.setSkewFactorFromMidPoint (skewMid);
            k.setDoubleClickReturnValue (true, def); k.setTextValueSuffix (suf);
            k.onValueChange = [this] { fromControls(); };
        };
        knob (ceilK, -3.0, 0.0, -0.3, 0.01, " dB"); knob (thrK, -24.0, 0.0, -6.0, 0.01, " dB"); knob (kneeK, 0.0, 10.0, 0.0, 0.01, " dB"); knob (relK, 1.0, 1000.0, 60.0, 0.1, " ms", 80);
        // crossoverlar
        for (int i = 0; i < 3; ++i)
        {
            auto& s = xS[i]; addAndMakeVisible (s);
            s.setSliderStyle (Slider::LinearBar); s.setTextBoxStyle (Slider::TextBoxLeft, false, 70, 22);
            s.setRange (i == 0 ? 30 : i == 1 ? 200 : 1500, i == 0 ? 500 : i == 1 ? 6000 : 18000, 1);
            s.setSkewFactorFromMidPoint (i == 0 ? 120 : i == 1 ? 1100 : 6000);
            s.setTextValueSuffix (" Hz"); s.onValueChange = [this] { fromControls(); };
            s.setColour (Slider::trackColourId, cyan.withAlpha (0.25f));
        }
        // polosalar
        static const char* rows[] = { "THR", "RATIO", "KNEE", "ATTACK", "RELEASE", "GATE/EXP", "RANGE", "GAIN" };
        for (int b = 0; b < 4; ++b)
        {
            auto& B = band[b];
            for (int r = 0; r < 8; ++r)
            {
                auto* s = B.s.add (new Slider()); addAndMakeVisible (s);
                s->setSliderStyle (Slider::LinearBar); s->setTextBoxStyle (Slider::TextBoxLeft, false, 50, 18);
                s->setColour (Slider::trackColourId, bandColour (b).withAlpha (0.32f));
                s->setTooltip (rows[r]);
                s->onValueChange = [this] { fromControls(); };
            }
            B.s[0]->setRange (-60, 0, 0.1);  B.s[0]->setTextValueSuffix (" dB");
            B.s[1]->setRange (1, 20, 0.01);  B.s[1]->setSkewFactorFromMidPoint (3); B.s[1]->setTextValueSuffix (":1");
            B.s[2]->setRange (0, 24, 0.1);   B.s[2]->setTextValueSuffix (" dB");
            B.s[3]->setRange (0.1, 200, 0.01); B.s[3]->setSkewFactorFromMidPoint (15); B.s[3]->setTextValueSuffix (" ms");
            B.s[4]->setRange (5, 2000, 0.1); B.s[4]->setSkewFactorFromMidPoint (200); B.s[4]->setTextValueSuffix (" ms");
            B.s[5]->setRange (-90, -10, 0.1); B.s[5]->setTextValueSuffix (" dB");
            B.s[6]->setRange (0, 60, 0.1);   B.s[6]->setTextValueSuffix (" dB");
            B.s[7]->setRange (-12, 12, 0.01); B.s[7]->setTextValueSuffix (" dB"); B.s[7]->setDoubleClickReturnValue (true, 0);
            tb (B.gate, "GATE", true, Colour (0xffe8d45a)); tb (B.exp, "EXP", true, Colour (0xffb0d45a)); tb (B.comp, "COMP", true, cyan);
            tb (B.m, "M", true, az::yellow); tb (B.so, "S", true, az::green);
            for (auto* t : { &B.gate, &B.exp, &B.comp, &B.m, &B.so }) t->onClick = [this] { fromControls(); };
        }
        setSize (W, H);
        toControls();
        startTimerHz (24);
    }

    void refresh() { toControls(); }

    void resized() override
    {
        closeB.setBounds (W - 34, 10, 24, 22);
        powerB.setBounds (250, 14, 46, 24);
        prevB.setBounds (308, 14, 24, 24); presetB.setBounds (334, 14, 190, 24); nextB.setBounds (526, 14, 24, 24);
        tpB.setBounds (560, 14, 88, 24); mbB.setBounds (652, 14, 92, 24);
        // limiter
        const int kx = 196, ky = 74;
        ceilK.setBounds (kx, ky, 78, 92); thrK.setBounds (kx + 84, ky, 78, 92);
        kneeK.setBounds (kx, ky + 112, 78, 92); relK.setBounds (kx + 84, ky + 112, 78, 92);
        modeB.setBounds (kx + 10, ky + 236, 142, 26);
        // o'ng
        mainB.setBounds (384, 60, 64, 24); xoB.setBounds (452, 60, 72, 24);
        for (int i = 0; i < 3; ++i) xS[i].setBounds (560 + i * 172, 60, 160, 24);
        layoutBands();
    }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setGradientFill (ColourGradient (steel, 0, 0, steel2, 0, (float) H, false)); g.fillRoundedRectangle (r, 12);
        g.setColour (cyan.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 12, 1.2f);
        label (g, "AZ-4000", { 18, 8, 190, 34 }, 28, Colours::white, Justification::centredLeft, 800, 0.02f);
        caps (g, U ("MULTI-BAND DYNAMICS \xc2\xb7 MASTERING LIMITER"), { 20, 40, 300, 12 }, 7.5f, cyan);
        caps (g, "AZIMXODJAYEV MUSIC", { (float) W - 240, 16, 196, 12 }, 7.5f, az::dim, Justification::centredRight);
        // chap panel
        auto lp = Rectangle<float> (12, 60, 356, (float) H - 72);
        g.setColour (Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (lp, 10);
        g.setColour (Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (lp.reduced (0.5f), 10, 1.0f);
        caps (g, "CEILING", { 196, 66, 78, 10 }, 8, az::silver, Justification::centred); caps (g, "THRESHOLD", { 280, 66, 78, 10 }, 8, az::silver, Justification::centred);
        caps (g, "KNEE", { 196, 178, 78, 10 }, 8, az::silver, Justification::centred); caps (g, "RELEASE", { 280, 178, 78, 10 }, 8, az::silver, Justification::centred);
        caps (g, "MODE", { 196, 296, 162, 10 }, 8, az::silver, Justification::centred);
        paintMeters (g, { 22, 70, 160, (float) H - 96 });
        // limiter egri chizig'i (kirish -> chiqish)
        paintLimCurve (g, { 200, 352, 156, 180 });
        // o'ng panel
        auto rp = Rectangle<float> (378, 52, (float) W - 390, (float) H - 64);
        g.setColour (Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (rp, 10);
        g.setColour (Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (rp.reduced (0.5f), 10, 1.0f);
        for (int i = 0; i < 3; ++i) caps (g, "X" + String (i + 1), { (float) xS[i].getX(), 86, 40, 12 }, 8, az::dim);
        if (showX) paintXover (g, { 392, 104, (float) W - 418, (float) H - 130 });
        else for (int b = 0; b < 4; ++b) paintBand (g, b);
    }

private:
    // ---------------------------------------------------------------- holat
    Params cur() const { return proc.params(); }
    void push (const Params& p) { proc.setParams (p); toControls(); }
    void loadPreset (int i)
    {
        presetIdx = i; auto p = preset (i); p.on = true;
        proc.setParams (p); toControls(); if (onPower) onPower (true);
        azgate::track ("az4000_preset");
    }
    void toControls()
    {
        updating = true;
        const auto p = cur();
        powerB.setToggleState (p.on, dontSendNotification); powerB.setButtonText (p.on ? "ON" : "OFF");
        presetB.setButtonText (p.preset); tpB.setToggleState (p.truePeak, dontSendNotification); mbB.setToggleState (p.multiband, dontSendNotification);
        modeB.setButtonText (String ("MODE: ") + modeName (p.mode));
        ceilK.setValue (p.ceiling, dontSendNotification); thrK.setValue (p.threshold, dontSendNotification);
        kneeK.setValue (p.knee, dontSendNotification); relK.setValue (p.release, dontSendNotification);
        for (int i = 0; i < 3; ++i) xS[i].setValue (p.x[i], dontSendNotification);
        for (int b = 0; b < 4; ++b)
        {
            auto& B = band[b]; const auto& x = p.band[b];
            const float v[] = { x.thr, x.ratio, x.knee, x.attack, x.release, x.gthr, x.range, x.gain };
            for (int r = 0; r < 8; ++r) B.s[r]->setValue (v[r], dontSendNotification);
            B.gate.setToggleState (x.gate, dontSendNotification); B.exp.setToggleState (x.exp, dontSendNotification); B.comp.setToggleState (x.comp, dontSendNotification);
            B.m.setToggleState (x.mute, dontSendNotification); B.so.setToggleState (x.solo, dontSendNotification);
        }
        for (int i = 0; i < numPresets; ++i) if (preset (i).preset == p.preset) presetIdx = i;
        updating = false;
        repaint();
    }
    void fromControls()
    {
        if (updating) return;
        auto p = cur();
        p.ceiling = (float) ceilK.getValue(); p.threshold = (float) thrK.getValue(); p.knee = (float) kneeK.getValue(); p.release = (float) relK.getValue();
        for (int i = 0; i < 3; ++i) p.x[i] = (float) xS[i].getValue();
        for (int b = 0; b < 4; ++b)
        {
            auto& B = band[b]; auto& x = p.band[b];
            x.thr = (float) B.s[0]->getValue(); x.ratio = (float) B.s[1]->getValue(); x.knee = (float) B.s[2]->getValue(); x.attack = (float) B.s[3]->getValue();
            x.release = (float) B.s[4]->getValue(); x.gthr = (float) B.s[5]->getValue(); x.range = (float) B.s[6]->getValue(); x.gain = (float) B.s[7]->getValue();
            x.gate = B.gate.getToggleState(); x.exp = B.exp.getToggleState() && ! x.gate; x.comp = B.comp.getToggleState();
            x.mute = B.m.getToggleState(); x.solo = B.so.getToggleState();
        }
        if (! p.preset.endsWith ("*")) p.preset << "*";
        proc.setParams (p);
        presetB.setButtonText (p.preset);
        azgate::trackT ("az4000_edit");
        repaint();
    }

    // ---------------------------------------------------------------- polosalar
    Rectangle<float> bandRect (int b) const { const float bw = (W - 418 - 3 * 10) / 4.0f; return { 392 + b * (bw + 10), 104, bw, (float) H - 130 }; }
    void layoutBands()
    {
        for (int b = 0; b < 4; ++b)
        {
            auto r = bandRect (b).toNearestInt(); auto& B = band[b];
            const bool vis = ! showX;
            int y = r.getY() + 156;
            B.m.setBounds (r.getX() + 8, r.getY() + 112, 24, 20); B.so.setBounds (r.getX() + 34, r.getY() + 112, 24, 20);
            B.s[7]->setBounds (r.getX() + 64, r.getY() + 112, r.getWidth() - 72, 20);
            for (int k = 0; k < 7; ++k) { B.s[k]->setBounds (r.getX() + 72, y, r.getWidth() - 80, 20); y += 25; }
            const int gw = (r.getWidth() - 16 - 8) / 3;
            B.gate.setBounds (r.getX() + 8, r.getBottom() - 30, gw, 22); B.exp.setBounds (r.getX() + 12 + gw, r.getBottom() - 30, gw, 22); B.comp.setBounds (r.getX() + 16 + 2 * gw, r.getBottom() - 30, gw, 22);
            for (Component* c : { (Component*) &B.m, (Component*) &B.so, (Component*) &B.gate, (Component*) &B.exp, (Component*) &B.comp }) c->setVisible (vis);
            for (auto* s : B.s) s->setVisible (vis);
        }
    }
    void paintBand (Graphics& g, int b)
    {
        auto r = bandRect (b); const auto col = bandColour (b); const auto p = cur(); const auto& x = p.band[b];
        g.setColour (Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (r, 8);
        g.setColour (col.withAlpha (0.4f)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.0f);
        // egri chiziq: kirish -> chiqish (COMP + GATE/EXP)
        auto c = Rectangle<float> (r.getX() + 8, r.getY() + 8, r.getWidth() - 46, 96);
        g.setColour (Colour (0xff0b0f14)); g.fillRoundedRectangle (c, 5);
        label (g, String (b + 1), c.reduced (6, 2), 22, col, Justification::topLeft, 800);
        Path pth; bool first = true;
        for (int i = 0; i <= 60; ++i)
        {
            const float in = -60.0f + i;
            float gr = x.comp ? compGr (in, x.thr, x.ratio, x.knee) : 0.0f;
            if (x.gate && in < x.gthr) gr -= x.range; else if (x.exp && in < x.gthr) gr += jmax (-x.range, in - x.gthr);
            const float out = jlimit (-60.0f, 0.0f, in + gr + x.gain);
            const float px = c.getX() + c.getWidth() * i / 60.0f, py = c.getBottom() - c.getHeight() * (out + 60.0f) / 60.0f;
            if (first) { pth.startNewSubPath (px, py); first = false; } else pth.lineTo (px, py);
        }
        Path fill (pth); fill.lineTo (c.getRight(), c.getBottom()); fill.lineTo (c.getX(), c.getBottom()); fill.closeSubPath();
        g.setGradientFill (ColourGradient (col.withAlpha (0.55f), c.getRight(), c.getY(), col.withAlpha (0.05f), c.getX(), c.getBottom(), false)); g.fillPath (fill);
        g.setColour (col); g.strokePath (pth, PathStrokeType (1.6f));
        // joriy kirish nuqtasi
        const float lv = Decibels::gainToDecibels (proc.bandIn[b].load(), -60.0f);
        g.setColour (Colours::white.withAlpha (0.5f)); g.drawVerticalLine ((int) (c.getX() + c.getWidth() * (lv + 60) / 60), c.getY(), c.getBottom());
        // GR va daraja metrlari
        auto gm = Rectangle<float> (c.getRight() + 6, c.getY(), 10, c.getHeight()), lm = gm.translated (14, 0);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (gm, 2); g.fillRoundedRectangle (lm, 2);
        const float gr = jlimit (0.0f, 24.0f, -proc.bandGr[b].load());
        g.setColour (Colour (0xffffb04a)); g.fillRoundedRectangle (gm.withHeight (gm.getHeight() * gr / 24.0f), 2);
        const float ld = Decibels::gainToDecibels (proc.bandLvl[b].load(), -60.0f);
        g.setColour (ld > -0.5f ? az::red : az::green); g.fillRoundedRectangle (lm.withTop (lm.getBottom() - lm.getHeight() * jlimit (0.0f, 1.0f, (ld + 60) / 60)), 2);
        caps (g, "GR", { gm.getX() - 2, gm.getBottom() + 1, 14, 9 }, 6.5f, az::dim2, Justification::centred);
        // PEAK
        caps (g, U ("GAIN"), { r.getX() + 64, r.getY() + 134, 60, 12 }, 7, az::dim2);
        label (g, "PEAK", { r.getX() + 8, r.getY() + 134, 60, 12 }, 7.5f, az::dim2, Justification::centredLeft, 600);
        label (g, String (ld, 1), { r.getX() + 8, r.getY() + 134, r.getWidth() - 16, 12 }, 9, az::silver, Justification::centredRight, 700);
        static const char* rows[] = { "THR", "RATIO", "KNEE", "ATTACK", "RELEASE", "GATE/EXP", "RANGE" };
        float y = r.getY() + 156;
        for (int k = 0; k < 7; ++k) { caps (g, rows[k], { r.getX() + 8, y, 64, 20 }, 7.5f, k >= 5 ? Colour (0xffe8d45a) : az::silver); y += 25; }
    }
    void paintXover (Graphics& g, Rectangle<float> r)
    {
        g.setColour (Colour (0xff0b0f14)); g.fillRoundedRectangle (r, 8);
        const auto p = cur();
        auto fx = [&r] (double f) { return r.getX() + 10 + (r.getWidth() - 20) * (float) (std::log10 (f / 20.0) / 3.0); };
        auto fy = [&r] (double db) { return r.getY() + 20 + (r.getHeight() - 50) * (float) (-db / 36.0); };
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            g.setColour (Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) fx (f), r.getY() + 10, r.getBottom() - 24);
            label (g, f >= 1000 ? String (f / 1000, 0) + "k" : String ((int) f), { fx (f) - 20, r.getBottom() - 22, 40, 14 }, 8.5f, az::dim2, Justification::centred, 500);
        }
        for (int db = 0; db >= -36; db -= 12) { g.setColour (Colours::white.withAlpha (0.05f)); g.drawHorizontalLine ((int) fy (db), r.getX() + 8, r.getRight() - 8); }
        // LR4 polosa javoblari (analitik)
        auto lr4 = [] (double f, double fc, bool hi) { const double q = std::pow (f / fc, 4.0); return hi ? q / (1 + q) : 1 / (1 + q); };
        for (int b = 0; b < 4; ++b)
        {
            Path pth;
            for (int i = 0; i <= 300; ++i)
            {
                const double f = 20.0 * std::pow (1000.0, i / 300.0);
                double m = 1;
                if (b == 0) m = lr4 (f, p.x[1], false) * lr4 (f, p.x[0], false);
                if (b == 1) m = lr4 (f, p.x[1], false) * lr4 (f, p.x[0], true);
                if (b == 2) m = lr4 (f, p.x[1], true) * lr4 (f, p.x[2], false);
                if (b == 3) m = lr4 (f, p.x[1], true) * lr4 (f, p.x[2], true);
                const double db = jmax (-36.0, Decibels::gainToDecibels (m) + p.band[b].gain);
                if (i == 0) pth.startNewSubPath (fx (f), fy (db)); else pth.lineTo (fx (f), fy (db));
            }
            g.setColour (bandColour (b)); g.strokePath (pth, PathStrokeType (2.0f));
        }
        for (int i = 0; i < 3; ++i) { g.setColour (cyan.withAlpha (0.8f)); g.drawVerticalLine ((int) fx (p.x[i]), r.getY() + 10, r.getBottom() - 24); label (g, "X" + String (i + 1), { fx (p.x[i]) + 3, r.getY() + 6, 30, 12 }, 8.5f, cyan, Justification::centredLeft, 700); }
        label (g, U ("Linkwitz-Riley 24 dB/okt \xc2\xb7 polosalar yig'indisi tekis (fazasi tenglangan)"), r.reduced (12, 6).withHeight (14).withY (r.getBottom() - 40), 9, az::dim, Justification::centredRight, 500);
    }
    void paintMeters (Graphics& g, Rectangle<float> r)
    {
        g.setColour (Colour (0xff0b0f14)); g.fillRoundedRectangle (r, 8);
        auto top = r.removeFromTop (54).reduced (8, 6);
        auto dbs = [] (float v) { return v <= 1e-6f ? String::fromUTF8 ("-\xe2\x88\x9e") : String (Decibels::gainToDecibels (v), 1); };
        caps (g, "IN", top.withWidth (40), 8, az::dim, Justification::topLeft); caps (g, "OUT", top, 8, az::dim, Justification::topRight);
        caps (g, "PEAK", top, 8, az::silver, Justification::centredTop);
        label (g, dbs (proc.inL.load()) + "  " + dbs (proc.inR.load()), top.withTrimmedTop (14), 10, az::silver, Justification::centredLeft, 700);
        label (g, dbs (proc.outL.load()) + "  " + dbs (proc.outR.load()), top.withTrimmedTop (14), 10, az::silver, Justification::centredRight, 700);
        auto m = r.reduced (8, 6).withTrimmedBottom (18);
        const float bw = 14, gap = 8;
        const float vals[] = { proc.inL.load(), proc.inR.load(), -1, proc.outL.load(), proc.outR.load() };
        float x = m.getCentreX() - (5 * bw + 4 * gap) * 0.5f;
        auto Y = [&m] (float db) { return m.getY() + m.getHeight() * jlimit (0.0f, 1.0f, -db / 60.0f); };
        for (float db : { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -60.0f })
        {
            label (g, String ((int) db), { m.getX() - 4, Y (db) - 5, 20, 10 }, 7, az::dim2, Justification::centredLeft, 500);
            label (g, String ((int) db), { m.getRight() - 16, Y (db) - 5, 20, 10 }, 7, az::dim2, Justification::centredLeft, 500);
        }
        for (int i = 0; i < 5; ++i, x += bw + gap)
        {
            auto bar = Rectangle<float> (x, m.getY(), bw, m.getHeight());
            g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (bar, 2);
            if (i == 2)
            {   // GR (yuqoridan pastga)
                const float gr = jlimit (0.0f, 24.0f, -proc.limGr.load());
                g.setColour (Colour (0xffffb04a)); g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * gr / 24.0f), 2);
                continue;
            }
            const float db = Decibels::gainToDecibels (vals[i], -60.0f);
            auto f = bar.withTop (Y (db));
            g.setGradientFill (ColourGradient (Colour (0xff3ddc97), 0, bar.getBottom(), Colour (0xffffd84a), 0, Y (-12), false));
            g.fillRoundedRectangle (f, 2);
            if (db > -6) { g.setColour (db > -0.1f ? az::red : Colour (0xffff9a4a)); g.fillRoundedRectangle (f.withHeight (jmax (0.0f, Y (-6) - f.getY())), 2); }
        }
        caps (g, "IN", { m.getCentreX() - 2.5f * bw - 2 * gap, m.getBottom() + 4, 2 * bw + gap, 10 }, 8, az::dim, Justification::centred);
        caps (g, "GR", { m.getCentreX() - bw * 0.5f, m.getBottom() + 4, bw, 10 }, 8, Colour (0xffffb04a), Justification::centred);
        caps (g, "OUT", { m.getCentreX() + 0.5f * bw + gap, m.getBottom() + 4, 2 * bw + gap, 10 }, 8, az::dim, Justification::centred);
    }
    void paintLimCurve (Graphics& g, Rectangle<float> r)
    {
        g.setColour (Colour (0xff0b0f14)); g.fillRoundedRectangle (r, 6);
        const auto p = cur();
        caps (g, U ("LIMITER: KIRISH \xe2\x86\x92 CHIQISH"), r.reduced (6, 4).withHeight (10), 7, az::dim2);
        auto c = r.reduced (8, 18);
        Path pth;
        for (int i = 0; i <= 60; ++i)
        {
            const float in = -30.0f + i * 0.6f, lv = in - p.threshold;
            float gr;
            if (p.knee > 0.01f) { const float T = p.ceiling - p.knee * 0.5f, d = lv - T; gr = d <= -p.knee * 0.5f ? 0.0f : d < p.knee * 0.5f ? -(d + p.knee * 0.5f) * (d + p.knee * 0.5f) / (2 * p.knee) : -d; }
            else gr = jmin (0.0f, p.ceiling - lv);
            const float out = lv + gr;
            const float px = c.getX() + c.getWidth() * i / 60.0f, py = c.getBottom() - c.getHeight() * jlimit (0.0f, 1.0f, (out + 30) / 30);
            if (i == 0) pth.startNewSubPath (px, py); else pth.lineTo (px, py);
        }
        g.setColour (cyan); g.strokePath (pth, PathStrokeType (1.8f));
        const float cy = c.getBottom() - c.getHeight() * (p.ceiling + 30) / 30;
        g.setColour (az::red.withAlpha (0.6f)); g.drawHorizontalLine ((int) cy, c.getX(), c.getRight());
        label (g, "ceiling " + String (p.ceiling, 2), { c.getX(), cy - 12, c.getWidth(), 10 }, 7.5f, az::redSoft, Justification::centredRight, 600);
    }
    void timerCallback() override { repaint(); }

    struct BandCtl { OwnedArray<Slider> s; TextButton gate, exp, comp, m, so; };
    Processor& proc;
    TextButton closeB, powerB, prevB, nextB, presetB, modeB, tpB, mbB, mainB, xoB;
    Slider ceilK, thrK, kneeK, relK, xS[3];
    BandCtl band[4];
    bool updating = false, showX = false;
    int presetIdx = 0;
};
} // namespace az4000
