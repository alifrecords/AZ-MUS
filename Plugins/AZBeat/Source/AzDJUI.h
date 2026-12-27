// =============================================================================
//  AZ DJ — interfeys (DJ tab): 2 deka (jog, waveform, padlar, loop), mikser, BEAT FX, sampler/sequencer, treklar ro'yxati
//  Dizayn o'lchami: 1240 × 880 (tepada 600 — pult, pastda — treklar ro'yxati)
// =============================================================================
#pragma once
#include "AzDJ.h"

namespace azdj
{
using namespace juce;
using az::label; using az::caps;

inline const Colour teal { 0xff3ddcc8 }, orange { 0xffff9a4a };
inline Colour padModeColour (int m)
{
    switch (m) { case pmHotCue: return Colours::white; case pmPadFx: return az::violet; case pmBeatJump: return az::blue;
                 case pmSlicer: return teal; case pmSampler: return orange; case pmRoll: return az::green; default: return az::red; }
}
inline String fmtTime (double sec)
{
    sec = jmax (0.0, sec); const int m = (int) (sec / 60); const double s = sec - m * 60;
    return String (m) + ":" + String (s, 1).paddedLeft ('0', 4);
}

// ----------------------------------------------------------------------------- zoom waveform (ikkala deka uchun umumiy uslub)
class ZoomWave : public Component
{
public:
    ZoomWave (Engine& e, int d) : eng (e), di (d) { setOpaque (true); setInterceptsMouseClicks (true, false); }
    double secondsVisible = 8.0;
    void paint (Graphics& g) override
    {
        auto& dk = eng.deck[di];
        g.fillAll (Colour (0xff060608));
        const float W = (float) getWidth(), H = (float) getHeight(), cy = H * 0.5f, cx = W * 0.5f;
        auto* t = dk.uiTrack.load();
        if (t == nullptr || t->wLo.empty())
        {
            caps (g, eng.isLoading (di) ? az::U ("YUKLANMOQDA...") : az::U ("TREK YUKLANG"), getLocalBounds().toFloat(), 10, az::dim2, Justification::centred);
            return;
        }
        const double pos = dk.uiPos.load();
        const double fpp = secondsVisible * t->sr / W;       // kadr / piksel
        // loop hududi
        if (dk.uiLoopIn.load() >= 0 && dk.uiLoopOut.load() > dk.uiLoopIn.load())
        {
            const float x0 = cx + (float) ((dk.uiLoopIn.load() - pos) / fpp), x1 = cx + (float) ((dk.uiLoopOut.load() - pos) / fpp);
            g.setColour ((dk.uiLoop.load() ? az::yellow : az::dim2).withAlpha (0.16f)); g.fillRect (x0, 0.0f, x1 - x0, H);
        }
        // waveform: past — qizil, o'rta — to'q sariq, yuqori — oq
        const int n = (int) t->wLo.size();
        for (int x = 0; x < (int) W; ++x)
        {
            const double f0 = pos + (x - cx) * fpp, f1 = f0 + fpp;
            int k0 = (int) (f0 / t->wfHop), k1 = jmax (k0 + 1, (int) (f1 / t->wfHop));
            if (k1 <= 0 || k0 >= n) continue;
            k0 = jmax (0, k0); k1 = jmin (n, k1);
            int lo = 0, mi = 0, hi = 0;
            for (int k = k0; k < k1; ++k) { lo = jmax (lo, (int) t->wLo[(size_t) k]); mi = jmax (mi, (int) t->wMid[(size_t) k]); hi = jmax (hi, (int) t->wHi[(size_t) k]); }
            const bool played = x < cx;
            const float a = played ? 0.55f : 1.0f;
            const float hl = lo / 255.0f * cy * 0.95f, hm = mi / 255.0f * cy * 0.8f, hh = hi / 255.0f * cy * 0.55f;
            g.setColour (az::red.withAlpha (0.9f * a));     g.fillRect ((float) x, cy - hl, 1.0f, hl * 2);
            g.setColour (orange.withAlpha (0.85f * a));     g.fillRect ((float) x, cy - hm, 1.0f, hm * 2);
            g.setColour (Colours::white.withAlpha (0.8f * a)); g.fillRect ((float) x, cy - hh, 1.0f, hh * 2);
        }
        // beat grid
        const double bl = t->beatLen();
        const double b0 = std::floor (t->beatsAt (pos - cx * fpp)), b1 = t->beatsAt (pos + (W - cx) * fpp);
        for (double b = b0; b <= b1; b += 1)
        {
            const float x = cx + (float) ((t->posAtBeats (b) - pos) / fpp);
            const bool bar = ((int64) std::floor (b) % 4 + 4) % 4 == 0;
            g.setColour (Colours::white.withAlpha (bar ? 0.55f : 0.18f)); g.fillRect (x, 0.0f, bar ? 1.5f : 1.0f, bar ? H : H * 0.18f);
            if (! bar) g.fillRect (x, H * 0.82f, 1.0f, H * 0.18f);
        }
        juce::ignoreUnused (bl);
        // hot cue va cue belgilari
        for (int h = 0; h < numHot; ++h)
            if (const double hp = dk.uiHot[h].load(); hp >= 0)
            {
                const float x = cx + (float) ((hp - pos) / fpp);
                if (x < -10 || x > W + 10) continue;
                g.setColour (hotColours[h]); g.fillRect (x - 0.5f, 0.0f, 2.0f, H);
                Path p; p.addTriangle (x - 5, 0, x + 6, 0, x + 0.5f, 7); g.fillPath (p);
                label (g, String::charToString ((juce_wchar) ('A' + h)), { x + 3, 1, 12, 10 }, 8.5f, Colours::black, Justification::centredLeft, 700);
            }
        {
            const float x = cx + (float) ((dk.uiCue.load() - pos) / fpp);
            g.setColour (orange); Path p; p.addTriangle (x - 5, H, x + 6, H, x + 0.5f, H - 7); g.fillPath (p);
        }
        if (const double sp = dk.uiSlipPos.load(); sp >= 0)
        {
            const float x = cx + (float) ((sp - pos) / fpp);
            g.setColour (az::blue.withAlpha (0.8f)); g.fillRect (x - 0.5f, 0.0f, 1.5f, H);
        }
        g.setColour (Colours::white); g.fillRect (cx - 1, 0.0f, 2.0f, H);
        g.setColour (az::red); g.fillRect (cx - 3, 0.0f, 6.0f, 2.0f); g.fillRect (cx - 3, H - 2, 6.0f, 2.0f);
    }
    void mouseDown (const MouseEvent& e) override { lastX = e.position.x; wasPlaying = eng.deck[di].uiPlaying.load(); }
    void mouseDrag (const MouseEvent& e) override   // sudrab qidirish
    {
        auto* t = eng.deck[di].uiTrack.load(); if (t == nullptr) return;
        const double fpp = secondsVisible * t->sr / getWidth();
        atomicAdd (eng.deck[di].jogDelta, -(e.position.x - lastX) * fpp);
        lastX = e.position.x;
        juce::ignoreUnused (wasPlaying);
    }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { secondsVisible = jlimit (2.0, 32.0, secondsVisible * (w.deltaY > 0 ? 0.8 : 1.25)); }
private:
    Engine& eng; int di; float lastX = 0; bool wasPlaying = false;
};

// ----------------------------------------------------------------------------- umumiy ko'rinish (overview) — bosib o'tish
class Overview : public Component
{
public:
    Overview (Engine& e, int d) : eng (e), di (d) {}
    void paint (Graphics& g) override
    {
        auto& dk = eng.deck[di];
        auto r = getLocalBounds().toFloat();
        g.setColour (Colour (0xff060608)); g.fillRoundedRectangle (r, 4);
        auto* t = dk.uiTrack.load();
        if (t == nullptr) return;
        if (t != cached || img.getWidth() != getWidth() || img.getHeight() != getHeight()) render (t);
        g.drawImageAt (img, 0, 0);
        const float W = r.getWidth(), H = r.getHeight();
        const double len = (double) std::max<int64> (1, t->frames);
        const float px = (float) (dk.uiPos.load() / len) * W;
        g.setColour (Colours::black.withAlpha (0.45f)); g.fillRect (0.0f, 0.0f, px, H);
        if (dk.uiLoopIn.load() >= 0 && dk.uiLoopOut.load() > dk.uiLoopIn.load())
        {
            g.setColour (az::yellow.withAlpha (0.35f));
            g.fillRect ((float) (dk.uiLoopIn.load() / len) * W, 0.0f, jmax (2.0f, (float) ((dk.uiLoopOut.load() - dk.uiLoopIn.load()) / len) * W), H);
        }
        for (int h = 0; h < numHot; ++h)
            if (const double hp = dk.uiHot[h].load(); hp >= 0) { g.setColour (hotColours[h]); g.fillRect ((float) (hp / len) * W - 1, 0.0f, 2.0f, H * 0.4f); }
        g.setColour (orange); g.fillRect ((float) (dk.uiCue.load() / len) * W - 1, H * 0.6f, 2.0f, H * 0.4f);
        g.setColour (Colours::white); g.fillRect (px - 1, 0.0f, 2.0f, H);
        // tugashiga 30 soniya qolsa — ogohlantirish
        const double rem = (len - dk.uiPos.load()) / t->sr;
        if (rem < 30 && dk.uiPlaying.load() && ((Time::getMillisecondCounter() / 300) & 1)) { g.setColour (az::red.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), 4, 1.5f); }
    }
    void mouseDown (const MouseEvent& e) override { seek (e); }
    void mouseDrag (const MouseEvent& e) override { seek (e); }
private:
    void seek (const MouseEvent& e)
    {
        if (eng.deck[di].uiTrack.load() == nullptr) return;
        if (eng.deck[di].uiPlaying.load() && ! e.mods.isShiftDown() && e.mouseWasDraggedSinceMouseDown()) return;
        eng.send (cSeek, di, 0, jlimit (0.0, 1.0, (double) e.position.x / getWidth()));
    }
    void render (Track* t)
    {
        cached = t; img = Image (Image::ARGB, jmax (1, getWidth()), jmax (1, getHeight()), true);
        Graphics g (img);
        const int W = img.getWidth(); const float H = (float) img.getHeight(), cy = H * 0.5f;
        const int n = (int) t->wLo.size();
        for (int x = 0; x < W; ++x)
        {
            const int k0 = x * n / W, k1 = jmax (k0 + 1, (x + 1) * n / W);
            int lo = 0, mi = 0, hi = 0;
            for (int k = k0; k < k1 && k < n; ++k) { lo = jmax (lo, (int) t->wLo[(size_t) k]); mi = jmax (mi, (int) t->wMid[(size_t) k]); hi = jmax (hi, (int) t->wHi[(size_t) k]); }
            const float hl = lo / 255.0f * cy, hm = mi / 255.0f * cy * 0.8f, hh = hi / 255.0f * cy * 0.5f;
            g.setColour (az::red.withAlpha (0.85f)); g.fillRect ((float) x, cy - hl, 1.0f, hl * 2);
            g.setColour (orange.withAlpha (0.8f));   g.fillRect ((float) x, cy - hm, 1.0f, hm * 2);
            g.setColour (Colours::white.withAlpha (0.75f)); g.fillRect ((float) x, cy - hh, 1.0f, hh * 2);
        }
    }
    Engine& eng; int di; Track* cached = nullptr; Image img;
};

// ----------------------------------------------------------------------------- jog g'ildiragi
class Jog : public Component
{
public:
    Jog (Engine& e, int d) : eng (e), di (d) {}
    void paint (Graphics& g) override
    {
        auto& dk = eng.deck[di];
        auto r = getLocalBounds().toFloat().reduced (2);
        const float R = jmin (r.getWidth(), r.getHeight()) * 0.5f; const auto c = r.getCentre();
        // tashqi halqa
        g.setGradientFill (ColourGradient (Colour (0xff2a2629), c.x, c.y - R, Colour (0xff0b0a0c), c.x, c.y + R, false));
        g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
        for (int i = 0; i < 72; ++i)   // tishli halqa
        {
            const float a = i * MathConstants<float>::twoPi / 72;
            g.setColour (Colours::white.withAlpha (0.09f));
            g.drawLine (c.x + std::sin (a) * R * 0.86f, c.y - std::cos (a) * R * 0.86f, c.x + std::sin (a) * R * 0.97f, c.y - std::cos (a) * R * 0.97f, 1.6f);
        }
        // yorug'lik halqasi
        const bool play = dk.uiPlaying.load();
        g.setColour ((dk.uiLoop.load() ? az::yellow : play ? az::red : az::dim2).withAlpha (play ? 0.85f : 0.4f));
        g.drawEllipse (c.x - R * 0.84f, c.y - R * 0.84f, R * 1.68f, R * 1.68f, 2.2f);
        // plastinka (vinyl)
        const float Rt = R * 0.78f;
        g.setGradientFill (ColourGradient (Colour (0xff1d1a1d), c.x - Rt * 0.4f, c.y - Rt * 0.6f, Colour (0xff050505), c.x + Rt, c.y + Rt, true));
        g.fillEllipse (c.x - Rt, c.y - Rt, Rt * 2, Rt * 2);
        g.setColour (Colours::white.withAlpha (touching ? 0.25f : 0.06f)); g.drawEllipse (c.x - Rt, c.y - Rt, Rt * 2, Rt * 2, touching ? 2.0f : 1.0f);
        for (float k = 0.45f; k < 0.95f; k += 0.08f) { g.setColour (Colours::white.withAlpha (0.035f)); g.drawEllipse (c.x - Rt * k, c.y - Rt * k, Rt * 2 * k, Rt * 2 * k, 1.0f); }
        // aylanish belgisi (33⅓ rpm: 1.8 s = 1 aylanish)
        double ang = 0;
        if (auto* t = dk.uiTrack.load()) ang = dk.uiPos.load() / (t->sr * 1.8) * MathConstants<double>::twoPi;
        const float a = (float) ang;
        g.setColour (az::red);
        g.drawLine (c.x + std::sin (a) * Rt * 0.35f, c.y - std::cos (a) * Rt * 0.35f, c.x + std::sin (a) * Rt * 0.95f, c.y - std::cos (a) * Rt * 0.95f, 3.0f);
        // markaz: deka harfi va pozitsiya
        const float Rc = R * 0.3f;
        g.setColour (Colour (0xff121014)); g.fillEllipse (c.x - Rc, c.y - Rc, Rc * 2, Rc * 2);
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawEllipse (c.x - Rc, c.y - Rc, Rc * 2, Rc * 2, 1.0f);
        label (g, di == 0 ? "A" : "B", { c.x - Rc, c.y - Rc * 0.75f, Rc * 2, Rc * 0.8f }, Rc * 0.55f, Colours::white, Justification::centred, 700);
        caps (g, dk.vinyl.load() ? "VINYL" : "CDJ", { c.x - Rc, c.y + Rc * 0.05f, Rc * 2, Rc * 0.5f }, jmax (7.0f, Rc * 0.22f), az::dim, Justification::centred);
    }
    void mouseDown (const MouseEvent& e) override
    {
        auto r = getLocalBounds().toFloat(); const auto c = r.getCentre(); const float R = jmin (r.getWidth(), r.getHeight()) * 0.5f;
        top = e.position.getDistanceFrom (c) < R * 0.78f;
        lastA = angleOf (e.position); lastT = Time::getMillisecondCounterHiRes();
        touching = top && eng.deck[di].vinyl.load();
        if (touching) { eng.everUsed = true; eng.deck[di].jogTouch = true; }
        repaint();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        auto& dk = eng.deck[di];
        auto* t = dk.uiTrack.load(); if (t == nullptr) return;
        double a = angleOf (e.position), da = a - lastA;
        if (da > MathConstants<double>::pi) da -= MathConstants<double>::twoPi;
        if (da < -MathConstants<double>::pi) da += MathConstants<double>::twoPi;
        lastA = a;
        const double frames = da / MathConstants<double>::twoPi * t->sr * 1.8;
        if (touching || ! dk.uiPlaying.load()) atomicAdd (dk.jogDelta, frames);   // scratch yoki qidirish
        else
        {
            const double now = Time::getMillisecondCounterHiRes(), dt = jmax (4.0, now - lastT); lastT = now;
            atomicAdd (dk.bendDelta, jlimit (-0.6, 0.6, da / dt * 18.0));         // pitch bend (nudge)
        }
    }
    void mouseUp (const MouseEvent&) override { touching = false; eng.deck[di].jogTouch = false; repaint(); }
private:
    double angleOf (Point<float> p) const { const auto c = getLocalBounds().toFloat().getCentre(); return std::atan2 ((double) (p.x - c.x), (double) (c.y - p.y)); }
    Engine& eng; int di; bool top = false, touching = false; double lastA = 0, lastT = 0;
};

// ----------------------------------------------------------------------------- 8 performance pad
class PadGrid : public Component
{
public:
    PadGrid (Engine& e, int d) : eng (e), di (d) {}
    void paint (Graphics& g) override
    {
        auto& dk = eng.deck[di];
        const int m = dk.padMode.load();
        const auto mc = padModeColour (m);
        const int held = dk.uiPadHeld.load();
        for (int i = 0; i < numPadsDJ; ++i)
        {
            auto r = padRect (i);
            bool lit = false; Colour c = mc; String txt, sub;
            switch (m)
            {
                case pmHotCue:
                {
                    const double h = dk.uiHot[i].load(); lit = h >= 0; c = hotColours[i];
                    txt = String::charToString ((juce_wchar) ('A' + i));
                    if (lit) if (auto* t = dk.uiTrack.load()) sub = fmtTime (h / t->sr);
                    break;
                }
                case pmPadFx:    lit = true; txt = padFxName (i); break;
                case pmBeatJump: lit = true; txt = (jumpBeats[i] < 0 ? String::fromUTF8 ("\xe2\x97\x80 ") : String::fromUTF8 ("\xe2\x96\xb6 ")) + String (std::abs (jumpBeats[i])); sub = "BEAT"; break;
                case pmRoll:     lit = true; txt = beatLabel (rollBeats[i]); sub = "ROLL"; break;
                case pmSlicer:
                {
                    lit = true; txt = String (i + 1);
                    const double ss = dk.uiSlicerStart.load();
                    if (auto* t = dk.uiTrack.load(); t != nullptr && ss >= 0)
                    {
                        const double b = t->beatsAt (dk.uiPos.load()) - ss;
                        if ((int) std::floor (b) == i) c = Colours::white;
                    }
                    break;
                }
                case pmSampler:
                {
                    lit = true; const int p = i + 8 * eng.samplerBank.load();
                    txt = p < 20 ? "PAD " + String (p + 1) : String ("-"); if (p >= 20) lit = false;
                    break;
                }
                default: break;
            }
            const bool down = (held == i) || pressed[i];
            g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (0, 1.5f), 6);
            if (lit)
            {
                g.setGradientFill (ColourGradient (c.withAlpha (down ? 0.95f : 0.55f), r.getX(), r.getY(), c.withAlpha (down ? 0.75f : 0.28f), r.getRight(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 6);
                g.setColour (c.brighter (0.4f).withAlpha (down ? 1.0f : 0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 6, down ? 2.0f : 1.0f);
            }
            else
            {
                g.setColour (Colour (0xff141216)); g.fillRoundedRectangle (r, 6);
                g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1.0f);
            }
            const auto tc = lit ? (c.getPerceivedBrightness() > 0.7f && down ? Colours::black : Colours::white) : az::dim2;
            label (g, txt, r.withTrimmedBottom (sub.isEmpty() ? 0 : r.getHeight() * 0.3f), jmin (15.0f, r.getHeight() * 0.3f), tc, Justification::centred, 700);
            if (sub.isNotEmpty()) caps (g, sub, r.withTrimmedTop (r.getHeight() * 0.58f), 8.5f, tc.withAlpha (0.75f), Justification::centred);
        }
    }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = padAt (e.position); if (i < 0) return;
        const int src = e.source.getIndex() & 15; srcPad[src] = i; pressed[i] = true;
        auto& dk = eng.deck[di];
        if (e.mods.isShiftDown() || e.mods.isPopupMenu())
        {
            if (dk.padMode.load() == pmHotCue && dk.uiHot[i].load() >= 0) eng.send (cHotDelete, di, i);
            repaint(); return;
        }
        // velocity: padning tepasi = kuchli, pasti = yumshoq
        const auto r = padRect (i);
        const double vel = jlimit (40.0, 127.0, 127.0 - (e.position.y - r.getY()) / jmax (1.0f, r.getHeight()) * 70.0);
        eng.send (cPadDown, di, i, vel);
        if (dk.padMode.load() == pmHotCue) azgate::track ("dj_hotcue");
        repaint();
    }
    void mouseUp (const MouseEvent& e) override
    {
        const int src = e.source.getIndex() & 15;
        const int i = srcPad[src]; if (i < 0) return;
        srcPad[src] = -1; pressed[i] = false;
        if (! e.mods.isShiftDown() && ! e.mods.isPopupMenu()) eng.send (cPadUp, di, i);
        repaint();
    }
    void mouseDoubleClick (const MouseEvent& e) override   // telefon: hot cue o'chirish = ikki marta bosib turish o'rniga
    {
        juce::ignoreUnused (e);
    }
private:
    Rectangle<float> padRect (int i) const
    {
        const float w = getWidth() / 4.0f, h = getHeight() / 2.0f;
        return { (i % 4) * w + 3, (i / 4) * h + 3, w - 6, h - 6 };
    }
    int padAt (Point<float> p) const { for (int i = 0; i < numPadsDJ; ++i) if (padRect (i).expanded (3).contains (p)) return i; return -1; }
    Engine& eng; int di; int srcPad[16] { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }; bool pressed[numPadsDJ] {};
};

// ----------------------------------------------------------------------------- XY pad (BEAT FX)
class XYPad : public Component
{
public:
    explicit XYPad (Engine& e) : eng (e) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (Colour (0xff0b0a0d)); g.fillRoundedRectangle (r, 6);
        g.setColour (Colours::white.withAlpha (0.05f));
        for (int i = 1; i < 4; ++i) { g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 4), r.getY(), r.getBottom()); g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * i / 4), r.getX(), r.getRight()); }
        g.setColour ((eng.fxOn.load() ? az::red : Colours::white).withAlpha (eng.fxOn.load() ? 0.7f : 0.12f)); g.drawRoundedRectangle (r, 6, 1.2f);
        const float x = r.getX() + r.getWidth() * (float) eng.fxBeatIdx.load() / (numFxBeats - 1), y = r.getBottom() - r.getHeight() * eng.fxDepth.load();
        g.setColour (az::red.withAlpha (eng.fxOn.load() ? 0.9f : 0.35f)); g.fillEllipse (x - 7, y - 7, 14, 14);
        caps (g, "XY", r.reduced (5), 8, az::dim2, Justification::topLeft);
    }
    void mouseDown (const MouseEvent& e) override { eng.everUsed = true; eng.fxOn = true; set (e); azgate::track ("dj_xy"); }
    void mouseDrag (const MouseEvent& e) override { set (e); }
    void mouseUp (const MouseEvent&) override { if (! latch) eng.fxOn = false; repaint(); if (onChange) onChange(); }
    bool latch = false; std::function<void()> onChange;
private:
    void set (const MouseEvent& e)
    {
        auto r = getLocalBounds().toFloat();
        eng.fxBeatIdx = jlimit (0, numFxBeats - 1, roundToInt ((e.position.x - r.getX()) / r.getWidth() * (numFxBeats - 1)));
        eng.fxDepth = jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
        repaint(); if (onChange) onChange();
    }
    Engine& eng;
};

// ----------------------------------------------------------------------------- treklar ro'yxati (crate)
class Crate : public Component, public ListBoxModel
{
public:
    explicit Crate (Engine& e) : eng (e)
    {
        addAndMakeVisible (list); list.setModel (this); list.setRowHeight (26); list.setColour (ListBox::backgroundColourId, Colour (0xff09080b));
        list.setMultipleSelectionEnabled (false);
        addAndMakeVisible (search); search.setTextToShowWhenEmpty (az::U ("Qidirish..."), az::dim2); search.onTextChange = [this] { refilter(); };
        search.setColour (TextEditor::outlineColourId, Colours::white.withAlpha (0.08f));
    }
    StringArray paths;                     // to'liq ro'yxat (holat bilan saqlanadi)
    std::function<void (int deck, File)> onLoad;
    std::function<void()> onAdd, onRemoveSel;
    int getNumRows() override { return shown.size(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool sel) override
    {
        if (row < 0 || row >= shown.size()) return;
        const File f (shown[row]);
        if (sel) { g.setColour (az::red.withAlpha (0.18f)); g.fillRect (0, 0, w, h); }
        else if (row & 1) { g.setColour (Colours::white.withAlpha (0.02f)); g.fillRect (0, 0, w, h); }
        const bool missing = ! f.existsAsFile();
        label (g, String (row + 1), { 6, 0, 30, (float) h }, 11, az::dim2, Justification::centredLeft, 500);
        label (g, f.getFileNameWithoutExtension(), { 38, 0, (float) w - 200, (float) h }, 12.5f, missing ? az::dim2 : az::text, Justification::centredLeft, 500);
        caps (g, f.getFileExtension().substring (1).toUpperCase(), { (float) w - 160, 0, 50, (float) h }, 9, az::dim, Justification::centredLeft);
        // A / B yuklash tugmalari
        for (int d = 0; d < 2; ++d)
        {
            auto r = Rectangle<float> ((float) w - 100 + d * 48, 3, 44, (float) h - 6);
            g.setColour (Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (r, 5);
            g.setColour ((d == 0 ? az::red : az::blue).withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1);
            label (g, d == 0 ? "A" : "B", r, 11, Colours::white, Justification::centred, 700);
        }
    }
    void listBoxItemClicked (int row, const MouseEvent& e) override
    {
        if (row < 0 || row >= shown.size()) return;
        const int w = list.getWidth() - list.getVerticalScrollBar().getWidth() * (list.getVerticalScrollBar().isVisible() ? 1 : 0);
        const float x = e.position.x;
        if (x >= w - 100 && x < w - 56 && onLoad) onLoad (0, File (shown[row]));
        else if (x >= w - 52 && x < w - 8 && onLoad) onLoad (1, File (shown[row]));
    }
    void listBoxItemDoubleClicked (int row, const MouseEvent&) override
    {
        if (row >= 0 && row < shown.size() && onLoad) onLoad (eng.deck[0].uiPlaying.load() && ! eng.deck[1].uiPlaying.load() ? 1 : 0, File (shown[row]));
    }
    void deleteKeyPressed (int) override { removeSelected(); }
    void removeSelected()
    {
        const int r = list.getSelectedRow(); if (r < 0 || r >= shown.size()) return;
        paths.removeString (shown[r]); refilter();
    }
    void addFiles (const Array<File>& fs)
    {
        for (auto& f : fs) if (f.existsAsFile()) paths.addIfNotAlreadyThere (f.getFullPathName());
        refilter();
    }
    void refilter()
    {
        shown.clear(); const auto q = search.getText().trim().toLowerCase();
        for (auto& p : paths) if (q.isEmpty() || File (p).getFileName().toLowerCase().contains (q)) shown.add (p);
        list.updateContent(); list.repaint(); list.setVisible (! paths.isEmpty());
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (28);
        search.setBounds (top.removeFromRight (220).reduced (0, 2));
        r.removeFromTop (4);
        list.setBounds (r);
    }
    void paint (Graphics& g) override
    {
        caps (g, az::U ("TREKLAR RO'YXATI"), { 0, 0, 200, 28 }, 10, az::dim, Justification::centredLeft);
        if (paths.isEmpty())
            label (g, az::U ("Trek qo'shish uchun \"+ TREK\" tugmasini bosing yoki fayllarni shu yerga tashlang"), getLocalBounds().toFloat().withTrimmedTop (40),
                   12, az::dim2, Justification::centredTop, 500);
    }
    ListBox list { "crate" }; TextEditor search;
private:
    Engine& eng; StringArray shown;
};

// ============================================================================= DJ oynasi
class DJView : public Component, public FileDragAndDropTarget, private Timer
{
public:
    static constexpr int designW = 1240, deckH = 600, designH = 880;

    std::function<void()> toggleBeatPlay;
    std::function<void (int)> adaptDeck;         // BEAT + SYNTH'ni dekadagi trek BPM va tonalligiga moslash
    std::function<String()> adaptStatus;
    std::function<bool()> beatIsPlaying;
    std::function<juce::ValueTree()> getCrate;  // holatdan treklar ro'yxati
    std::function<void (juce::ValueTree)> setCrate;

    explicit DJView (Engine& e) : eng (e)
    {
        for (int d = 0; d < numDecks; ++d) buildDeck (d);
        buildMixer();
        addAndMakeVisible (crate);
        crate.onLoad = [this] (int d, File f) { load (d, f); };
        auto btn = [this] (TextButton& b, const String& t, Colour acc = az::red, float rad = 6)
        { addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", rad); b.getProperties().set ("accent", (int64) acc.getARGB()); b.setWantsKeyboardFocus (false); };
        btn (addB, "+ TREK"); btn (remB, az::U ("O'CHIRISH"));
        // vokal / trek → AZ BEAT + AZ SYNTH (BPM va tonallik)
        button (adaptAutoB, az::U ("AVTO MOS"), az::green, true);
        adaptAutoB.setTooltip (az::U ("Yoqilsa: dekaga vokal yoki trek yuklanganda AZ BEAT tempi va AZ SYNTH tonalligi o'zi unga moslashadi"));
        adaptAutoB.onClick = [this] { eng.autoAdapt = adaptAutoB.getToggleState(); };
        for (int d = 0; d < numDecks; ++d)
        {
            button (adaptB[d], String (d == 0 ? "A" : "B") + String::fromUTF8 (" \xe2\x86\x92 BEAT"), d == 0 ? az::red : az::blue);
            adaptB[d].setTooltip (az::U ("Shu dekadagi trekka hozir moslash: BPM, tonallik (beat va synth)"));
            adaptB[d].onClick = [this, d] { lastAdapted = d; if (adaptDeck) adaptDeck (d); azgate::track ("dj_adapt"); repaint(); };
        }
        button (keyDnB, String::fromUTF8 ("KEY \xe2\x88\x92"), az::dim); button (keyUpB, "KEY +", az::dim);
        keyDnB.setTooltip (az::U ("Synth tonalligini yarim tonga pasaytirish (keyingi moslashda ham saqlanadi)"));
        keyDnB.onClick = [this] { eng.adaptKey = jlimit (-6, 6, eng.adaptKey.load() - 1); reAdapt(); };
        keyUpB.onClick = [this] { eng.adaptKey = jlimit (-6, 6, eng.adaptKey.load() + 1); reAdapt(); };
        button (halfB, String::fromUTF8 ("\xc2\xbd BPM"), az::dim); button (dblB, String::fromUTF8 ("2\xc3\x97 BPM"), az::dim);
        halfB.onClick = [this] { eng.adaptMul = jmax (0.25, eng.adaptMul.load() * 0.5); reAdapt(); };
        dblB.onClick = [this] { eng.adaptMul = jmin (4.0, eng.adaptMul.load() * 2.0); reAdapt(); };
        addB.onClick = [this] { chooseFiles (-1); };
        remB.onClick = [this] { crate.removeSelected(); saveCrate(); };
        startTimerHz (30);
        setSize (designW, designH);
        refreshAll();
    }
    ~DJView() override { saveCrate(); }

    void refreshAll()
    {
        if (getCrate) { auto v = getCrate(); crate.paths = StringArray::fromLines (v.getProperty ("list").toString()); crate.paths.removeEmptyStrings(); crate.refilter(); }
        syncControls();
    }

    // ---------------------------------------------------------------- tartib
    void resized() override
    {
        const int W = getWidth();
        const float sx = W / (float) designW;
        juce::ignoreUnused (sx);
        // zoom waveformlar
        for (int d = 0; d < numDecks; ++d) dk[d].zoom->setBounds (160, 8 + d * 52, W - 166, 48);
        // deka panellari
        for (int d = 0; d < numDecks; ++d) layoutDeck (d, d == 0 ? Rectangle<int> (6, 118, 420, 478) : Rectangle<int> (W - 426, 118, 420, 478));
        layoutMixer ({ 432, 118, W - 864, 478 });
        // treklar ro'yxati
        const int cy = deckH + 6;
        addB.setBounds (W - 236 - 200, cy, 90, 26); remB.setBounds (W - 236 - 104, cy, 96, 26);
        {
            auto row = Rectangle<int> (196, cy + 2, W - 236 - 200 - 8 - 196, 22);
            adaptAutoB.setBounds (row.removeFromLeft (76)); row.removeFromLeft (3);
            for (auto& b : adaptB) { b.setBounds (row.removeFromLeft (64)); row.removeFromLeft (3); }
            keyDnB.setBounds (row.removeFromLeft (44)); row.removeFromLeft (2); keyUpB.setBounds (row.removeFromLeft (44)); row.removeFromLeft (3);
            halfB.setBounds (row.removeFromLeft (48)); row.removeFromLeft (2); dblB.setBounds (row.removeFromLeft (48)); row.removeFromLeft (6);
            adaptR = row;
        }
        crate.setBounds (6, cy, W - 12, getHeight() - cy - 6);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (az::bg0);
        // deka ma'lumot qutilari (waveform chap tomonida)
        for (int d = 0; d < numDecks; ++d) paintInfo (g, d, { 6.0f, 8.0f + d * 52, 150, 48 });
        for (int d = 0; d < numDecks; ++d)
        {
            auto r = (d == 0 ? Rectangle<float> (6, 118, 420, 478) : Rectangle<float> ((float) getWidth() - 426, 118, 420, 478));
            az::panel (g, r, 10, 0.02f, 0.07f);
            auto* t = eng.deck[d].uiTrack.load();
            const String title = eng.isLoading (d) ? az::U ("Yuklanmoqda...") : t ? t->title : az::U ("Trek yo'q — LOAD");
            label (g, title, { r.getX() + 10, r.getY() + 6, r.getWidth() - 90, 16 }, 13, t ? az::text : az::dim2, Justification::centredLeft, 600);
            if (t && t->artist.isNotEmpty()) caps (g, t->artist, { r.getX() + 10, r.getY() + 20, r.getWidth() - 90, 10 }, 8, az::dim);
            // pad rejim sarlavhasi
            caps (g, padModeName (eng.deck[d].padMode.load()), { r.getX() + 10, r.getY() + 330, 200, 10 }, 8, padModeColour (eng.deck[d].padMode.load()));
        }
        // mikser paneli
        auto m = Rectangle<float> (432, 118, (float) getWidth() - 864, 478);
        az::panel (g, m, 10, 0.03f, 0.08f);
        paintMixer (g, m);
        g.setColour (Colours::white.withAlpha (0.06f)); g.drawHorizontalLine (deckH + 1, 6, (float) getWidth() - 6);
        {
            String st = adaptStatus ? adaptStatus() : String();
            const int ks = eng.adaptKey.load(); const double mul = eng.adaptMul.load();
            if (ks != 0) st << String::fromUTF8 ("  \xc2\xb7  KEY ") << (ks > 0 ? "+" : "") << ks;
            if (std::abs (mul - 1.0) > 1e-6) st << String::fromUTF8 ("  \xc2\xb7  BPM \xc3\x97") << String (mul, mul < 1 ? 2 : 0);
            label (g, st, adaptR.toFloat(), 10.5f, az::green, Justification::centredLeft, 600);
        }
    }

    // ---------------------------------------------------------------- fayllar
    bool isInterestedInFileDrag (const StringArray& fs) override
    {
        for (auto& f : fs) if (File (f).hasFileExtension ("mp3;wav;aif;aiff;flac;ogg;m4a")) return true;
        return false;
    }
    void filesDropped (const StringArray& fs, int x, int y) override
    {
        Array<File> files; for (auto& f : fs) if (File (f).hasFileExtension ("mp3;wav;aif;aiff;flac;ogg;m4a")) files.add (File (f));
        if (files.isEmpty()) return;
        if (y < deckH) load (x < getWidth() / 2 ? 0 : 1, files[0]);
        crate.addFiles (files); saveCrate();
    }

private:
    Engine& eng;
    struct DeckUI
    {
        std::unique_ptr<ZoomWave> zoom; std::unique_ptr<Overview> over; std::unique_ptr<Jog> jog; std::unique_ptr<PadGrid> pads;
        TextButton load, key, slip, rev, vinyl, range, sync, master, cue, play, autoLoop, half, dbl, in, out, reloop, jumpL, jumpR, tempoReset;
        TextButton mode[numPadModes];
        Slider tempo;
        double jumpSize = 4;
    } dk[numDecks];
    // mikser
    Slider trim[numCh], hi[numCh], mid[numCh], lo[numCh], color[numCh], fader[numCh], xfader, master, depth;
    TextButton xfA[numCh], xfT[numCh], xfB[numCh];
    TextButton colorB[numColorFx];
    TextButton quantB, beatSyncB, beatPlayB, xfCurveB;
    TextButton fxTypeB, fxBeatL, fxBeatR, fxChB[4], fxOnB, fxRelB;
    TextButton bankB, seqRecB, seqPlayB, seqClrB;
    XYPad xy { eng };
    Crate crate { eng };
    TextButton addB, remB, adaptAutoB, adaptB[numDecks], keyDnB, keyUpB, halfB, dblB;
    Rectangle<int> adaptR;
    int lastAdapted = -1;
    void reAdapt()
    {
        eng.everUsed = true;
        int d = lastAdapted; if (d < 0) for (int k = 0; k < numDecks; ++k) if (eng.deck[k].uiTrack.load() != nullptr) { d = k; break; }
        if (d >= 0 && adaptDeck) adaptDeck (d);
        repaint();
    }
    std::unique_ptr<FileChooser> chooser;
    bool syncing = false;

    void button (TextButton& b, const String& t, Colour acc = az::red, bool toggle = false, float rad = 6)
    {
        addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", rad);
        b.getProperties().set ("accent", (int64) acc.getARGB()); b.setWantsKeyboardFocus (false);
        b.setClickingTogglesState (toggle);
    }
    void knob (Slider& s, double lo_, double hi_, double def, bool bip = true, Colour c = az::red)
    {
        addAndMakeVisible (s); s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRange (lo_, hi_, 0.0); s.setValue (def, dontSendNotification); s.setDoubleClickReturnValue (true, def);
        s.getProperties().set ("bipolar", bip); s.setColour (Slider::rotarySliderFillColourId, c);
        s.setMouseDragSensitivity (160);
    }

    void buildDeck (int d)
    {
        auto& u = dk[d];
        u.zoom = std::make_unique<ZoomWave> (eng, d); addAndMakeVisible (*u.zoom);
        u.over = std::make_unique<Overview> (eng, d); addAndMakeVisible (*u.over);
        u.jog  = std::make_unique<Jog> (eng, d);      addAndMakeVisible (*u.jog);
        u.pads = std::make_unique<PadGrid> (eng, d);  addAndMakeVisible (*u.pads);
        auto& D = eng.deck[d];
        button (u.load, "LOAD", az::red); u.load.onClick = [this, d] { chooseFiles (d); };
        button (u.key, "KEY LOCK", az::blue, true);  u.key.onClick = [this, d] { eng.deck[d].keyLock = dk[d].key.getToggleState(); eng.everUsed = true; };
        button (u.slip, "SLIP", az::blue, true);     u.slip.onClick = [this, d] { eng.deck[d].slip = dk[d].slip.getToggleState(); };
        button (u.rev, "REV", orange, true);         u.rev.onClick = [this, d] { eng.deck[d].reverse = dk[d].rev.getToggleState(); };
        button (u.vinyl, "VINYL", az::green, true);  u.vinyl.onClick = [this, d] { eng.deck[d].vinyl = dk[d].vinyl.getToggleState(); };
        button (u.range, String::fromUTF8 ("\xc2\xb1") + "10%", az::dim);
        u.range.onClick = [this, d] { auto& D2 = eng.deck[d]; D2.tempoRange = (D2.tempoRange.load() + 1) % 4; syncControls(); };
        button (u.sync, "SYNC", az::yellow);  u.sync.onClick = [this, d] { eng.send (cSync, d); azgate::track ("dj_sync"); };
        button (u.master, "MASTER", orange);  u.master.onClick = [this, d] { eng.send (cMaster, d); };
        button (u.tempoReset, "RESET", az::dim, false, 4); u.tempoReset.onClick = [this, d] { eng.send (cTempoReset, d); dk[d].tempo.setValue (0, dontSendNotification); };
        // CUE / PLAY (bosib turish — CDJ uslubi)
        button (u.cue, "CUE", orange, false, 30); button (u.play, String::fromUTF8 ("\xe2\x96\xb6\xe2\x80\x96"), az::green, false, 30);
        u.cue.getProperties().set ("emboss", true); u.play.getProperties().set ("emboss", true);
        u.cue.onStateChange = [this, d]
        {
            const bool down = dk[d].cue.isDown();
            if (down != cueDown[d]) { cueDown[d] = down; eng.send (down ? cCueDown : cCueUp, d); }
        };
        u.play.onClick = [this, d] { eng.send (cPlay, d); azgate::track ("dj_play"); };
        // loop
        button (u.autoLoop, "4 BEAT LOOP", az::yellow); u.autoLoop.onClick = [this, d] { eng.send (cLoopAuto, d); azgate::track ("dj_loop"); };
        button (u.half, String::fromUTF8 ("\xc2\xbd" "X"), az::yellow); u.half.onClick = [this, d] { eng.send (cLoopHalf, d); };
        button (u.dbl, "2X", az::yellow);  u.dbl.onClick = [this, d] { eng.send (cLoopDouble, d); };
        button (u.in, "IN", az::yellow);   u.in.onClick = [this, d] { eng.send (cLoopIn, d); };
        button (u.out, "OUT", az::yellow); u.out.onClick = [this, d] { eng.send (cLoopOut, d); };
        button (u.reloop, "RELOOP / EXIT", az::yellow); u.reloop.onClick = [this, d] { eng.send (cReloop, d); };
        button (u.jumpL, String::fromUTF8 ("\xe2\x97\x80 JUMP"), az::blue); u.jumpL.onClick = [this, d] { eng.send (cJump, d, 0, -dk[d].jumpSize); };
        button (u.jumpR, String::fromUTF8 ("JUMP \xe2\x96\xb6"), az::blue); u.jumpR.onClick = [this, d] { eng.send (cJump, d, 0, dk[d].jumpSize); };
        for (int m = 0; m < numPadModes; ++m)
        {
            button (u.mode[m], padModeName (m), padModeColour (m), false, 5);
            u.mode[m].onClick = [this, d, m] { eng.deck[d].padMode = m; azgate::track ("dj_padmode"); syncControls(); };
        }
        // tempo fader (vertikal: yuqori = sekin, Pioneer kabi)
        addAndMakeVisible (u.tempo); u.tempo.setSliderStyle (Slider::LinearVertical); u.tempo.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        u.tempo.setRange (-1.0, 1.0, 0.0); u.tempo.setValue (0, dontSendNotification); u.tempo.setDoubleClickReturnValue (true, 0.0);
        u.tempo.onValueChange = [this, d] { eng.deck[d].tempo = (float) -dk[d].tempo.getValue(); eng.everUsed = true; };
        juce::ignoreUnused (D);
    }

    void layoutDeck (int d, Rectangle<int> r)
    {
        auto& u = dk[d];
        u.load.setBounds (r.getRight() - 70, r.getY() + 6, 62, 22);
        u.over->setBounds (r.getX() + 8, r.getY() + 34, r.getWidth() - 16, 28);
        // toggle qatori
        {
            auto row = Rectangle<int> (r.getX() + 8, r.getY() + 68, r.getWidth() - 16, 22);
            const int w = (row.getWidth() - 4 * 4) / 5;
            for (auto* b : { &u.key, &u.slip, &u.rev, &u.vinyl, &u.range }) { b->setBounds (row.removeFromLeft (w)); row.removeFromLeft (4); }
        }
        // jog / tugmalar ustuni / tempo fader
        const int top = r.getY() + 96, jogS = 228;
        const bool left = d == 0;
        const int jogX = left ? r.getX() + 6 : r.getRight() - 6 - jogS;
        u.jog->setBounds (jogX, top, jogS, jogS);
        const int fx = left ? r.getRight() - 38 : r.getX() + 8;
        u.tempo.setBounds (fx, top + 4, 30, 196);
        u.tempoReset.setBounds (fx - 4, top + 204, 38, 18);
        const int colX = left ? jogX + jogS + 6 : fx + 40, colW = left ? fx - 6 - colX : jogX - 6 - colX;
        int y = top;
        auto rowOf = [&] (int h) { auto rr = Rectangle<int> (colX, y, colW, h); y += h + 5; return rr; };
        { auto rr = rowOf (24); u.sync.setBounds (rr.removeFromLeft (colW / 2 - 2)); rr.removeFromLeft (4); u.master.setBounds (rr); }
        u.autoLoop.setBounds (rowOf (26));
        { auto rr = rowOf (24); u.half.setBounds (rr.removeFromLeft (colW / 2 - 2)); rr.removeFromLeft (4); u.dbl.setBounds (rr); }
        { auto rr = rowOf (24); u.in.setBounds (rr.removeFromLeft (colW / 2 - 2)); rr.removeFromLeft (4); u.out.setBounds (rr); }
        u.reloop.setBounds (rowOf (24));
        { auto rr = rowOf (24); u.jumpL.setBounds (rr.removeFromLeft (colW / 2 - 2)); rr.removeFromLeft (4); u.jumpR.setBounds (rr); }
        // pastki qism: CUE / PLAY + pad rejimlari + padlar
        const int by = r.getY() + 342;
        const int tpX = left ? r.getX() + 8 : r.getRight() - 8 - 62;
        u.cue.setBounds (tpX, by, 62, 62); u.play.setBounds (tpX, by + 68, 62, 62);
        const int px = left ? tpX + 70 : r.getX() + 8, pw = r.getWidth() - 16 - 70;
        {
            auto row = Rectangle<int> (px, by, pw, 20);
            const int w = (pw - 5 * 3) / 6;
            for (auto& b : u.mode) { b.setBounds (row.removeFromLeft (w)); row.removeFromLeft (3); }
        }
        u.pads->setBounds (px - 3, by + 23, pw + 6, 112);
    }

    void buildMixer()
    {
        for (int c = 0; c < numCh; ++c)
        {
            auto& C = eng.ch[c];
            knob (trim[c], -12, 12, 0, true, az::dim); trim[c].onValueChange = [this, c] { eng.ch[c].trim = (float) trim[c].getValue(); };
            knob (hi[c], -26, 6, 0);  hi[c].onValueChange  = [this, c] { eng.ch[c].hi  = (float) hi[c].getValue();  eng.everUsed = true; };
            knob (mid[c], -26, 6, 0); mid[c].onValueChange = [this, c] { eng.ch[c].mid = (float) mid[c].getValue(); eng.everUsed = true; };
            knob (lo[c], -26, 6, 0);  lo[c].onValueChange  = [this, c] { eng.ch[c].lo  = (float) lo[c].getValue();  eng.everUsed = true; };
            for (auto* s : { &hi[c], &mid[c], &lo[c] }) { s->setSkewFactorFromMidPoint (0.0); s->setValue (0, dontSendNotification); }
            knob (color[c], -1, 1, 0, true, teal); color[c].onValueChange = [this, c] { eng.ch[c].color = (float) color[c].getValue(); eng.everUsed = true; };
            addAndMakeVisible (fader[c]); fader[c].setSliderStyle (Slider::LinearVertical); fader[c].setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            fader[c].setRange (0, 1, 0); fader[c].setValue (1, dontSendNotification);
            fader[c].onValueChange = [this, c] { eng.ch[c].fader = (float) fader[c].getValue(); eng.everUsed = true; };
            for (int k = 0; k < 3; ++k)
            {
                auto& b = k == 0 ? xfA[c] : k == 1 ? xfT[c] : xfB[c];
                button (b, k == 0 ? "A" : k == 1 ? "THRU" : "B", az::blue, false, 4);
                b.onClick = [this, c, k] { eng.ch[c].xf = k; eng.everUsed = true; syncControls(); };
            }
            juce::ignoreUnused (C);
        }
        addAndMakeVisible (xfader); xfader.setSliderStyle (Slider::LinearHorizontal); xfader.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        xfader.setRange (-1, 1, 0); xfader.setValue (0, dontSendNotification); xfader.setDoubleClickReturnValue (true, 0);
        xfader.onValueChange = [this] { eng.xfader = (float) xfader.getValue(); eng.everUsed = true; };
        knob (master, 0, 1.2, 0.85, false, az::red); master.onValueChange = [this] { eng.masterLevel = (float) master.getValue(); };
        for (int t = 0; t < numColorFx; ++t)
        {
            button (colorB[t], colorFxName (t), teal, false, 4);
            colorB[t].onClick = [this, t] { eng.colorType = t; azgate::track ("dj_colorfx"); syncControls(); };
        }
        button (quantB, "QUANTIZE", az::red, true); quantB.onClick = [this] { eng.quantizeOn = quantB.getToggleState(); };
        button (beatSyncB, "BEAT SYNC", az::yellow, true); beatSyncB.onClick = [this] { eng.beatSync = beatSyncB.getToggleState(); eng.everUsed = true; };
        beatSyncB.setTooltip (az::U ("AZ BEAT tempi va zarbini master dekaga bog'lash"));
        button (beatPlayB, String::fromUTF8 ("\xe2\x96\xb6 BEAT"), az::green, true);
        beatPlayB.onClick = [this] { if (toggleBeatPlay) toggleBeatPlay(); eng.everUsed = true; };
        button (xfCurveB, "XF: SMOOTH", az::dim); xfCurveB.onClick = [this] { eng.xfCurve = 1 - eng.xfCurve.load(); syncControls(); };
        // BEAT FX
        button (fxTypeB, beatFxName (eng.fxType.load()), az::red);
        fxTypeB.onClick = [this]
        {
            PopupMenu m; for (int t = 0; t < numBeatFx; ++t) m.addItem (t + 1, beatFxName (t), true, eng.fxType.load() == t);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&fxTypeB), [this] (int r) { if (r > 0) { eng.fxType = r - 1; syncControls(); } });
        };
        button (fxBeatL, String::fromUTF8 ("\xe2\x97\x80"), az::dim); fxBeatL.onClick = [this] { eng.fxBeatIdx = jmax (0, eng.fxBeatIdx.load() - 1); syncControls(); };
        button (fxBeatR, String::fromUTF8 ("\xe2\x96\xb6"), az::dim); fxBeatR.onClick = [this] { eng.fxBeatIdx = jmin (numFxBeats - 1, eng.fxBeatIdx.load() + 1); syncControls(); };
        const char* chn[] = { "A", "BEAT", "B", "M" };
        for (int k = 0; k < 4; ++k) { button (fxChB[k], chn[k], az::blue, false, 4); fxChB[k].onClick = [this, k] { eng.fxCh = k; syncControls(); }; }
        button (fxOnB, "ON", az::red, true); fxOnB.onClick = [this] { eng.fxOn = fxOnB.getToggleState(); eng.everUsed = true; xy.latch = fxOnB.getToggleState(); azgate::track ("dj_beatfx"); };
        button (fxRelB, "RELEASE FX", az::red);
        fxRelB.onStateChange = [this] { eng.fxRelease = fxRelB.isDown(); if (fxRelB.isDown()) { eng.fxOn = false; fxOnB.setToggleState (false, dontSendNotification); } };
        knob (depth, 0, 1, 0.5, false, az::red); depth.onValueChange = [this] { eng.fxDepth = (float) depth.getValue(); };
        addAndMakeVisible (xy); xy.onChange = [this] { syncFxLabels(); };
        // sampler / sequencer
        button (bankB, "PAD 1-8", orange); bankB.onClick = [this] { eng.samplerBank = (eng.samplerBank.load() + 1) % 3; syncControls(); };
        button (seqRecB, "REC", az::red, true); seqRecB.onClick = [this] { eng.seqRec = seqRecB.getToggleState(); };
        button (seqPlayB, String::fromUTF8 ("\xe2\x96\xb6 SEQ"), az::green, true); seqPlayB.onClick = [this] { eng.seqPlay = seqPlayB.getToggleState(); eng.everUsed = true; };
        button (seqClrB, "CLEAR", az::dim); seqClrB.onClick = [this] { eng.send (cSeqClear); };
    }

    static constexpr int knobTop = 50, knobS = 32, knobStep = 36, faderTop = 232, faderH = 74;
    Rectangle<int> chCol (int c, Rectangle<int> m) const { const int w = (m.getWidth() - 86) / 3; const int order[] = { 0, 1, 2 }; return { m.getX() + 6 + order[c] * w, m.getY(), w, m.getHeight() }; }

    void layoutMixer (Rectangle<int> m)
    {
        // tepa qator
        {
            auto row = Rectangle<int> (m.getX() + 8, m.getY() + 8, m.getWidth() - 16, 22);
            const int w = (row.getWidth() - 8) / 3;
            quantB.setBounds (row.removeFromLeft (w)); row.removeFromLeft (4);
            beatSyncB.setBounds (row.removeFromLeft (w)); row.removeFromLeft (4);
            beatPlayB.setBounds (row);
        }
        // kanallar: A · BEAT · B
        for (int c = 0; c < numCh; ++c)
        {
            auto col = chCol (c, m);
            const int cx = col.getCentreX();
            int y = m.getY() + knobTop;
            for (auto* s : { &trim[c], &hi[c], &mid[c], &lo[c], &color[c] }) { s->setBounds (cx - knobS / 2, y, knobS, knobS); y += knobStep; }
            fader[c].setBounds (cx - 14, m.getY() + faderTop, 28, faderH);
            const int bw = (col.getWidth() - 8) / 3, yb = m.getY() + faderTop + faderH + 4;
            xfA[c].setBounds (col.getX() + 2, yb, bw, 16); xfT[c].setBounds (col.getX() + 4 + bw, yb, bw, 16); xfB[c].setBounds (col.getX() + 6 + bw * 2, yb, bw, 16);
        }
        // master ustuni
        const int mx = m.getRight() - 80;
        master.setBounds (mx + 18, m.getY() + 50, 44, 44);
        xfCurveB.setBounds (mx + 4, m.getY() + 238, 72, 18);
        // crossfader
        xfader.setBounds (m.getX() + 40, m.getY() + 330, m.getWidth() - 80, 20);
        // color fx
        {
            auto row = Rectangle<int> (m.getX() + 8, m.getY() + 354, m.getWidth() - 16, 16);
            const int w = (row.getWidth() - 4 * 3) / 5;
            for (auto& b : colorB) { b.setBounds (row.removeFromLeft (w)); row.removeFromLeft (3); }
        }
        // BEAT FX (chap), XY (o'rta), SAMPLER/SEQ (o'ng)
        const int by = m.getY() + 376;
        const int fxW = 150, xyW = 104;
        auto fxr = Rectangle<int> (m.getX() + 8, by, fxW, 98);
        fxTypeB.setBounds (fxr.getX(), by, fxW, 20);
        fxBeatL.setBounds (fxr.getX(), by + 24, 26, 20); fxBeatR.setBounds (fxr.getX() + 70, by + 24, 26, 20);
        depth.setBounds (fxr.getX() + 104, by + 22, 44, 44);
        for (int k = 0; k < 4; ++k) fxChB[k].setBounds (fxr.getX() + k * 26, by + 48, 24, 18);
        fxOnB.setBounds (fxr.getX(), by + 72, 44, 24); fxRelB.setBounds (fxr.getX() + 48, by + 72, 102, 24);
        xy.setBounds (fxr.getRight() + 6, by, xyW, 98);
        const int sx = xy.getRight() + 6, sw = m.getRight() - 8 - sx;
        bankB.setBounds (sx, by + 14, sw, 20);
        seqRecB.setBounds (sx, by + 38, sw / 2 - 2, 22); seqPlayB.setBounds (sx + sw / 2 + 2, by + 38, sw / 2 - 2, 22);
        seqClrB.setBounds (sx, by + 64, sw, 18);
    }

    void paintMixer (Graphics& g, Rectangle<float> m)
    {
        auto mi = m.toNearestInt();
        const char* names[] = { "A", "BEAT", "B" };
        const char* rows[] = { "TRIM", "HI", "MID", "LOW", "COLOR" };
        for (int c = 0; c < numCh; ++c)
        {
            auto col = chCol (c, mi).toFloat();
            caps (g, names[c], { col.getX(), m.getY() + 36, col.getWidth(), 12 }, 9.5f, c == 1 ? az::yellow : Colours::white, Justification::centred);
            // VU
            const float lv = eng.ch[c].uiLevel.load();
            auto vu = Rectangle<float> (col.getCentreX() + 18, m.getY() + faderTop + 2, 5, (float) faderH - 4);
            paintVu (g, vu, lv);
        }
        for (int k = 0; k < 5; ++k)
        {
            auto col0 = chCol (0, mi).toFloat();
            caps (g, rows[k], { col0.getX() - 2, m.getY() + knobTop + k * knobStep, 26, 10 }, 6.5f, az::dim2, Justification::centredLeft);
        }
        // master
        const float mx = m.getRight() - 80;
        caps (g, "MASTER", { mx, m.getY() + 36, 80, 12 }, 9, Colours::white, Justification::centred);
        paintVu (g, { mx + 28, m.getY() + 100, 8, 132 }, eng.uiMaster.load());
        paintVu (g, { mx + 42, m.getY() + 100, 8, 132 }, eng.uiMasterR.load());
        // master BPM
        label (g, String (eng.uiMasterBpm.load(), 1), { mx, m.getY() + 262, 80, 18 }, 15, Colours::white, Justification::centred, 700);
        caps (g, "MASTER BPM", { mx, m.getY() + 280, 80, 10 }, 7, az::dim, Justification::centred);
        // beat fx sarlavha
        label (g, beatLabel (fxBeats[jlimit (0, numFxBeats - 1, eng.fxBeatIdx.load())]), { m.getX() + 34, m.getY() + 400, 44, 20 }, 13, Colours::white, Justification::centred, 700);
        caps (g, "SAMPLER", { (float) bankB.getX(), m.getY() + 376, 100, 10 }, 7.5f, orange);
        if (eng.seqPlay.load())
        {
            const double st = eng.uiSeqStep.load();
            auto r = Rectangle<float> ((float) seqClrB.getX(), (float) seqClrB.getBottom() + 3, (float) seqClrB.getWidth(), 5);
            for (int i = 0; i < 16; ++i)
            {
                const float w = r.getWidth() / 16;
                bool any = false; for (auto& gr : eng.seqGrid) any |= (gr.load() >> i) & 1u;
                g.setColour ((int) st == i ? Colours::white : any ? orange : Colours::white.withAlpha (0.12f));
                g.fillRect (r.getX() + i * w + 0.5f, r.getY(), w - 1, r.getHeight());
            }
        }
    }
    static void paintVu (Graphics& g, Rectangle<float> r, float lv)
    {
        g.setColour (Colour (0xff0a090b)); g.fillRoundedRectangle (r, 2);
        const int seg = 14; const float h = r.getHeight() / seg;
        const float db = Decibels::gainToDecibels (lv, -60.0f);
        const int on = jlimit (0, seg, (int) std::round ((db + 42.0f) / 42.0f * seg));
        for (int i = 0; i < seg; ++i)
        {
            const auto c = i >= seg - 2 ? az::red : i >= seg - 5 ? az::yellow : az::green;
            g.setColour (i < on ? c : c.withAlpha (0.08f));
            g.fillRect (r.getX(), r.getBottom() - (i + 1) * h + 1, r.getWidth(), h - 1.5f);
        }
    }

    void paintInfo (Graphics& g, int d, Rectangle<float> r)
    {
        auto& D = eng.deck[d];
        az::panel (g, r, 6, 0.03f, 0.08f);
        const auto acc = d == 0 ? az::red : az::blue;
        g.setColour (acc); g.fillRoundedRectangle (r.getX() + 4, r.getY() + 4, 18, r.getHeight() - 8, 4);
        label (g, d == 0 ? "A" : "B", { r.getX() + 4, r.getY() + 4, 18, r.getHeight() - 8 }, 13, Colours::white, Justification::centred, 700);
        auto* t = D.uiTrack.load();
        const double bpm = D.uiBpm.load();
        label (g, t ? String (bpm, 1) : String ("--.-"), { r.getX() + 28, r.getY() + 3, 66, 22 }, 19, Colours::white, Justification::centredLeft, 700);
        caps (g, "BPM", { r.getX() + 28, r.getY() + 24, 30, 9 }, 7, az::dim);
        const double pct = t ? (bpm / t->bpm - 1.0) * 100.0 : 0.0;
        label (g, (pct >= 0 ? "+" : "") + String (pct, 2) + "%", { r.getX() + 56, r.getY() + 21, 50, 12 }, 9.5f, std::abs (pct) < 0.01 ? az::dim : az::yellow, Justification::centredLeft, 600);
        if (t)
        {
            const double rem = (t->frames - D.uiPos.load()) / t->sr;
            label (g, "-" + fmtTime (rem), { r.getX() + 96, r.getY() + 5, 52, 14 }, 11, rem < 30 ? az::red : az::text, Justification::centredRight, 600);
            caps (g, fmtTime (D.uiPos.load() / t->sr), { r.getX() + 96, r.getY() + 20, 52, 10 }, 7.5f, az::dim, Justification::centredRight);
        }
        // holat nishonlari
        float bx = r.getX() + 28;
        auto badge = [&] (const String& s, Colour c, bool on)
        {
            if (! on) return;
            auto br = Rectangle<float> (bx, r.getBottom() - 13, az::textWidth (az::font (7, 600), s) + 8, 10);
            g.setColour (c.withAlpha (0.85f)); g.fillRoundedRectangle (br, 3);
            caps (g, s, br, 6.5f, Colours::black, Justification::centred); bx += br.getWidth() + 3;
        };
        badge ("MASTER", orange, D.uiMaster.load());
        badge ("SYNC", az::yellow, D.uiSync.load());
        badge ("LOOP", az::yellow, D.uiLoop.load());
        badge ("SLIP", az::blue, D.uiSlipActive.load());
        badge ("KEY", az::blue, D.keyLock.load() && t != nullptr);
        if (t != nullptr && t->key >= 0)
            label (g, keyLabel (t->key, t->minor), { r.getRight() - 40, r.getBottom() - 15, 36, 12 }, 10.5f, az::green, Justification::centredRight, 700);
    }

    void mouseDown (const MouseEvent& e) override   // BPM ustiga bosish: BPM ×2 / ÷2, grid siljitish
    {
        for (int d = 0; d < numDecks; ++d)
            if (Rectangle<float> (6.0f, 8.0f + d * 52, 150, 48).contains (e.position))
            {
                auto* t = eng.deck[d].uiTrack.load(); if (t == nullptr) return;
                PopupMenu m;
                m.addSectionHeader ("BPM " + String (t->bpm, 2));
                m.addItem (1, "BPM x2"); m.addItem (2, "BPM / 2"); m.addItem (5, "BPM +0.1"); m.addItem (6, "BPM -0.1");
                m.addSeparator(); m.addItem (3, String::fromUTF8 ("Grid \xe2\x97\x80 (1/16 beat)")); m.addItem (4, String::fromUTF8 ("Grid \xe2\x96\xb6 (1/16 beat)"));
                m.addItem (7, az::U ("Grid: 1-zarb shu yerda"));
                m.showMenuAsync (PopupMenu::Options(), [this, d] (int r)
                {
                    auto* tt = eng.deck[d].uiTrack.load(); if (tt == nullptr) return;
                    if (r == 1) eng.send (cBpmAdjust, d, 0, tt->bpm * 2);
                    if (r == 2) eng.send (cBpmAdjust, d, 0, tt->bpm / 2);
                    if (r == 5) eng.send (cBpmAdjust, d, 0, tt->bpm + 0.1);
                    if (r == 6) eng.send (cBpmAdjust, d, 0, tt->bpm - 0.1);
                    if (r == 3 || r == 4) eng.send (cGridShift, d, 0, (r == 3 ? -1 : 1) * 60.0 / tt->bpm / 16.0);
                    if (r == 7) { const double posSec = eng.deck[d].uiPos.load() / tt->sr, bs = 60.0 / tt->bpm;
                                  double target = std::fmod (posSec, bs * 4); eng.send (cGridShift, d, 0, target - tt->firstBeat); }
                });
                return;
            }
    }

    // ---------------------------------------------------------------- holat → tugmalar
    void syncControls()
    {
        for (int d = 0; d < numDecks; ++d)
        {
            auto& u = dk[d]; auto& D = eng.deck[d];
            u.key.setToggleState (D.keyLock.load(), dontSendNotification); u.slip.setToggleState (D.slip.load(), dontSendNotification);
            u.rev.setToggleState (D.reverse.load(), dontSendNotification); u.vinyl.setToggleState (D.vinyl.load(), dontSendNotification);
            u.range.setButtonText (String::fromUTF8 ("\xc2\xb1") + String (roundToInt (tempoRanges[jlimit (0, 3, D.tempoRange.load())] * 100)) + "%");
            u.tempo.setValue (-D.tempo.load(), dontSendNotification);
            for (int m = 0; m < numPadModes; ++m) u.mode[m].setToggleState (D.padMode.load() == m, dontSendNotification);
        }
        for (int c = 0; c < numCh; ++c)
        {
            auto& C = eng.ch[c];
            trim[c].setValue (C.trim.load(), dontSendNotification); hi[c].setValue (C.hi.load(), dontSendNotification);
            mid[c].setValue (C.mid.load(), dontSendNotification); lo[c].setValue (C.lo.load(), dontSendNotification);
            color[c].setValue (C.color.load(), dontSendNotification); fader[c].setValue (C.fader.load(), dontSendNotification);
            xfA[c].setToggleState (C.xf.load() == 0, dontSendNotification); xfT[c].setToggleState (C.xf.load() == 1, dontSendNotification); xfB[c].setToggleState (C.xf.load() == 2, dontSendNotification);
        }
        xfader.setValue (eng.xfader.load(), dontSendNotification); master.setValue (eng.masterLevel.load(), dontSendNotification);
        for (int t = 0; t < numColorFx; ++t) colorB[t].setToggleState (eng.colorType.load() == t, dontSendNotification);
        quantB.setToggleState (eng.quantizeOn.load(), dontSendNotification); beatSyncB.setToggleState (eng.beatSync.load(), dontSendNotification);
        adaptAutoB.setToggleState (eng.autoAdapt.load(), dontSendNotification);
        xfCurveB.setButtonText (eng.xfCurve.load() == 1 ? "XF: SCRATCH" : "XF: SMOOTH");
        for (int k = 0; k < 4; ++k) fxChB[k].setToggleState (eng.fxCh.load() == k, dontSendNotification);
        fxOnB.setToggleState (eng.fxOn.load(), dontSendNotification); depth.setValue (eng.fxDepth.load(), dontSendNotification);
        seqRecB.setToggleState (eng.seqRec.load(), dontSendNotification); seqPlayB.setToggleState (eng.seqPlay.load(), dontSendNotification);
        bankB.setButtonText (eng.samplerBank.load() == 0 ? "PAD 1-8" : eng.samplerBank.load() == 1 ? "PAD 9-16" : "PAD 17-20");
        syncFxLabels();
        repaint();
    }
    void syncFxLabels()
    {
        fxTypeB.setButtonText (String (beatFxName (eng.fxType.load())) + String::fromUTF8 (" \xe2\x96\xbe"));
        depth.setValue (eng.fxDepth.load(), dontSendNotification);
        repaint (getLocalBounds().withTrimmedTop (deckH - 240).withHeight (240));
    }

    // ---------------------------------------------------------------- yuklash
    void chooseFiles (int deckIdx)
    {
        chooser = std::make_unique<FileChooser> (deckIdx < 0 ? az::U ("Treklarni qo'shish") : az::U ("Dekaga trek yuklash"),
                                                 File::getSpecialLocation (File::userMusicDirectory), eng.wildcard());
        const int fl = FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | (deckIdx < 0 ? FileBrowserComponent::canSelectMultipleItems : 0);
        chooser->launchAsync (fl, [this, deckIdx] (const FileChooser& fc)
        {
            auto files = az::chooserFiles (fc);
            if (files.isEmpty()) return;
            if (deckIdx >= 0) load (deckIdx, files[0]);
            crate.addFiles (files); saveCrate();
        });
    }
    void load (int d, const File& f)
    {
        if (! f.existsAsFile()) return;
        azgate::track ("dj_load");
        eng.loadTrack (d, f, [this, safe = Component::SafePointer<DJView> (this)] (bool ok)
        {
            if (safe == nullptr) return;
            if (! ok) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "AZ DJ", az::U ("Faylni ochib bo'lmadi (format qo'llab-quvvatlanmaydi)."));
            repaint();
        });
        repaint();
    }
    void saveCrate()
    {
        if (! setCrate) return;
        ValueTree v ("CRATE"); v.setProperty ("list", crate.paths.joinIntoString ("\n"), nullptr); setCrate (v);
    }

    void timerCallback() override
    {
        for (int d = 0; d < numDecks; ++d)
        {
            auto& u = dk[d]; auto& D = eng.deck[d];
            u.zoom->repaint(); u.over->repaint(); u.jog->repaint(); u.pads->repaint();
            const bool playing = D.uiPlaying.load();
            u.play.setToggleState (playing, dontSendNotification);
            u.sync.setToggleState (D.uiSync.load(), dontSendNotification);
            u.master.setToggleState (D.uiMaster.load(), dontSendNotification);
            const bool loopOn = D.uiLoop.load();
            u.autoLoop.setToggleState (loopOn, dontSendNotification); u.reloop.setToggleState (loopOn, dontSendNotification);
            const String lb = beatLabel (D.uiLoopBeats.load()) + " BEAT LOOP";
            if (u.autoLoop.getButtonText() != lb) u.autoLoop.setButtonText (lb);
            // CUE yonib-o'chadi (to'xtagan, cue nuqtasida emas)
            const bool blink = ! playing && D.uiTrack.load() != nullptr && std::abs (D.uiPos.load() - D.uiCue.load()) > 100 && ((Time::getMillisecondCounter() / 400) & 1);
            u.cue.setToggleState (blink || cueDown[d], dontSendNotification);
        }
        if (beatIsPlaying) beatPlayB.setToggleState (beatIsPlaying(), dontSendNotification);
        fxOnB.setToggleState (eng.fxOn.load(), dontSendNotification);
        repaint (0, 0, 160, 112);                              // ma'lumot qutilari
        repaint (432, 118, getWidth() - 864, 478);             // mikser (VU)
        for (int d = 0; d < numDecks; ++d) repaint (d == 0 ? 6 : getWidth() - 426, 118, 420, 34);   // sarlavha (yuklanmoqda)
    }
    bool cueDown[numDecks] {};
};
} // namespace azdj
