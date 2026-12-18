// =============================================================================
//  AZ MUS — vizual uslub (splash va AZ VERB bilan bir xil brend)
// =============================================================================
#pragma once
#include <JuceHeader.h>
#include "Lang.h"

namespace te = tracktion;
using namespace std::literals;

namespace az
{
    // Mavzu (tema) ranglari: o'zgaruvchan — applyTheme() bilan almashtiriladi (0 = AZ Qizil, 1 = Indigo, 2 = Sariq)
    inline juce::Colour bg0 { 0xff07070a }, bg1 { 0xff0d0c0f }, bg2 { 0xff121116 }, bg3 { 0xff17151b };
    inline juce::Colour red { 0xffff3347 }, redHot { 0xffff2a3d }, redSoft { 0xffff8a95 }, redDeep { 0xff9a1020 };
    inline juce::Colour recRed { 0xffff3347 };            // yozish tugmasi (Sariq mavzuda — sariq, qolganlarida qizil)
    inline int themeId = 0;
    inline constexpr int numThemes = 3;
    inline const char* themeName (int t) { return t == 1 ? "Indigo" : t == 2 ? "Sariq" : "AZ Qizil"; }
    inline juce::Colour themeAccent (int t) { return juce::Colour (t == 1 ? 0xff5a62e8 : t == 2 ? 0xffffc21a : 0xffff3347); }
    inline bool flatTheme() { return themeId == 2; }      // Sariq: tekis (flat) uslub — qora fon, sariq kontur
    inline void applyTheme (int t)
    {
        themeId = juce::jlimit (0, numThemes - 1, t);
        recRed = juce::Colour (0xffff3347);
        if (themeId == 1)
        {   // Indigo (ko'k-binafsha): "Peace · Security · Reliability"
            bg0 = juce::Colour (0xff07080e); bg1 = juce::Colour (0xff0c0e17); bg2 = juce::Colour (0xff12141f); bg3 = juce::Colour (0xff181b2a);
            red = juce::Colour (0xff5a62e8); redHot = juce::Colour (0xff4c55e6); redSoft = juce::Colour (0xffaab0ff); redDeep = juce::Colour (0xff272b8c);
        }
        else if (themeId == 2)
        {   // Sariq (qora + oltin sariq): tekis, yuqori kontrast
            bg0 = juce::Colour (0xff050505); bg1 = juce::Colour (0xff0a0a0a); bg2 = juce::Colour (0xff101010); bg3 = juce::Colour (0xff171717);
            red = juce::Colour (0xffffc21a); redHot = juce::Colour (0xffffb300); redSoft = juce::Colour (0xffffd866); redDeep = juce::Colour (0xff7a5a00);
            recRed = red;
        }
        else
        {
            bg0 = juce::Colour (0xff07070a); bg1 = juce::Colour (0xff0d0c0f); bg2 = juce::Colour (0xff121116); bg3 = juce::Colour (0xff17151b);
            red = juce::Colour (0xffff3347); redHot = juce::Colour (0xffff2a3d); redSoft = juce::Colour (0xffff8a95); redDeep = juce::Colour (0xff9a1020);
        }
    }
    // bo'rtma (3D) panel: yuqorida yorug' qirra, pastda soya, ustida glyans
    inline void embossPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, float rad)
    {
        using namespace juce;
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (0, 3).expanded (1), rad + 1);
        g.setGradientFill (ColourGradient (base.brighter (0.35f), 0, r.getY(), base.darker (0.55f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.26f), 0, r.getY(), Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
        g.fillRoundedRectangle (r.reduced (2).withHeight (r.getHeight() * 0.48f), rad - 1);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.55f), 0, r.getY(), Colours::white.withAlpha (0.0f), 0, r.getY() + r.getHeight() * 0.4f, false));
        g.drawRoundedRectangle (r.reduced (1.0f), rad - 0.5f, 1.2f);
        g.setColour (base.darker (0.9f)); g.drawRoundedRectangle (r, rad, 1.0f);
    }
    // botiq (ichkariga kirgan) joy — panel ichidagi displey uchun
    inline void insetWell (juce::Graphics& g, juce::Rectangle<float> r, float rad)
    {
        using namespace juce;
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.expanded (2.5f), rad + 2.5f);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0, r.getCentreY(), Colours::white.withAlpha (0.35f), 0, r.getBottom() + 3, false));
        g.drawRoundedRectangle (r.expanded (2.5f), rad + 2.5f, 1.2f);
    }
    const juce::Colour text { 0xffe9e6e6 }, dim { 0xff8d8587 }, dim2 { 0xff5d5759 }, silver { 0xffcfc8c9 };
    const juce::Colour green { 0xff3ddc97 }, yellow { 0xffffc04a }, blue { 0xff8ab4ff }, violet { 0xffb98aff };
    const juce::Colour line = juce::Colours::white.withAlpha (0.06f);

    inline const juce::Colour trackColours[] = { red, yellow, blue, green, violet, redSoft, juce::Colour (0xff4ad6ff), juce::Colour (0xffff9a4a) };

    inline juce::Font font (float h, int weight = 400, float kern = 0.0f)
    {
        static juce::Typeface::Ptr reg  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf,  BinaryData::InterRegular_otfSize);
        static juce::Typeface::Ptr med  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,   BinaryData::InterMedium_otfSize);
        static juce::Typeface::Ptr semi = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
        static juce::Typeface::Ptr bold = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf,     BinaryData::InterBold_otfSize);
        auto tf = weight >= 700 ? bold : weight >= 600 ? semi : weight >= 500 ? med : reg;
        return juce::Font (juce::FontOptions().withTypeface (tf).withHeight (h)).withExtraKerningFactor (kern);
    }

    inline float textWidth (const juce::Font& f, const juce::String& s)
    {
        juce::GlyphArrangement ga; ga.addLineOfText (f, s, 0, 0);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }

    inline void label (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float h, juce::Colour c,
                       juce::Justification j = juce::Justification::centredLeft, int w = 500, float kern = 0.0f)
    {
        g.setColour (c); g.setFont (font (h, w, kern)); g.drawText (tr (s), r, j, true);
    }
    inline void caps (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float h = 9.0f, juce::Colour c = dim2,
                      juce::Justification j = juce::Justification::centredLeft)
    {
        label (g, s, r, h, c, j, 500, 0.22f);
    }

    inline juce::String U (const char* s) { return tr (juce::String::fromUTF8 (s)); }

    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float rad = 8.0f, float fillA = 0.025f, float strokeA = 0.07f)
    {
        g.setColour (juce::Colours::white.withAlpha (fillA)); g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha (strokeA)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    }

    inline void logoMark (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (redHot.withAlpha (0.22f)); g.fillRoundedRectangle (r.expanded (r.getWidth() * 0.12f), r.getWidth() * 0.34f);
        if (flatTheme())
        {   // Sariq: oltin kvadrat, qora "AZ"
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffd84a), r.getX(), r.getY(), juce::Colour (0xffe0a000), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, r.getWidth() * 0.27f);
            label (g, "AZ", r, r.getHeight() * 0.4f, juce::Colour (0xff0a0a0a), juce::Justification::centred, 700);
            return;
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff5a3a), r.getX(), r.getY(), redDeep, r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, r.getWidth() * 0.27f);
        label (g, "AZ", r, r.getHeight() * 0.4f, juce::Colours::white, juce::Justification::centred, 700);
    }

    // ---------------------------------------------------------------------------
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel() { applyColours(); }
        void applyColours()
        {
            using namespace juce;
            setColourScheme ({ bg1, bg0, bg2, Colour (0xff2a2629), text, red, Colours::white, bg2, text });
            setColour (ResizableWindow::backgroundColourId, bg0);
            setColour (PopupMenu::backgroundColourId, Colour (0xff141216));
            setColour (PopupMenu::textColourId, text);
            setColour (PopupMenu::highlightedBackgroundColourId, redHot.withAlpha (0.25f));
            setColour (PopupMenu::highlightedTextColourId, Colours::white);
            setColour (PopupMenu::headerTextColourId, redSoft);
            setColour (TextEditor::backgroundColourId, Colours::white.withAlpha (0.04f));
            setColour (TextEditor::outlineColourId, Colours::white.withAlpha (0.1f));
            setColour (TextEditor::focusedOutlineColourId, red.withAlpha (0.6f));
            setColour (TextEditor::textColourId, text);
            setColour (TextEditor::highlightColourId, red.withAlpha (0.3f));
            setColour (CaretComponent::caretColourId, red);
            setColour (Label::textColourId, text);
            setColour (ComboBox::backgroundColourId, Colours::white.withAlpha (0.04f));
            setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.1f));
            setColour (ComboBox::textColourId, text);
            setColour (ComboBox::arrowColourId, dim);
            setColour (ListBox::backgroundColourId, bg1);
            setColour (ListBox::textColourId, silver);
            setColour (TreeView::backgroundColourId, Colours::transparentBlack);
            setColour (TreeView::selectedItemBackgroundColourId, Colours::white.withAlpha (0.06f));
            setColour (DirectoryContentsDisplayComponent::highlightColourId, Colours::white.withAlpha (0.07f));
            setColour (DirectoryContentsDisplayComponent::textColourId, silver);
            setColour (DirectoryContentsDisplayComponent::highlightedTextColourId, Colours::white);
            setColour (ScrollBar::thumbColourId, Colours::white.withAlpha (0.14f));
            setColour (TextButton::buttonColourId, Colours::white.withAlpha (0.04f));
            setColour (TextButton::textColourOffId, silver);
            setColour (TextButton::buttonOnColourId, redHot.withAlpha (0.2f));
            setColour (TextButton::textColourOnId, redSoft);
            setColour (ToggleButton::textColourId, silver);
            setColour (ToggleButton::tickColourId, red);
            setColour (Slider::thumbColourId, Colours::white);
            setColour (Slider::trackColourId, red);
            setColour (AlertWindow::backgroundColourId, Colour (0xff121014));
            setColour (AlertWindow::textColourId, text);
            setColour (DocumentWindow::textColourId, text);
        }

        juce::Font getPopupMenuFont() override                              { return font (14.0f); }
        juce::Font getMenuBarFont (juce::MenuBarComponent&, int, const juce::String&) override { return font (13.0f, 400); }
        juce::Font getTextButtonFont (juce::TextButton&, int h) override    { return font (juce::jmin (13.0f, h * 0.55f), 500); }
        juce::Font getLabelFont (juce::Label& l) override                   { return font (l.getFont().getHeight(), 400); }
        juce::Font getComboBoxFont (juce::ComboBox&) override               { return font (13.0f); }
        juce::Font getAlertWindowMessageFont() override                     { return font (14.0f); }
        juce::Font getAlertWindowTitleFont() override                       { return font (17.0f, 700); }
        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
        {
            const bool b = f.isBold();
            return font (f.getHeight(), b ? 700 : 400).getTypefacePtr();
        }

        void drawMenuBarBackground (juce::Graphics&, int, int, bool, juce::MenuBarComponent&) override {}
        void drawMenuBarItem (juce::Graphics& g, int w, int h, int, const juce::String& t, bool over, bool open, bool, juce::MenuBarComponent&) override
        {
            if (over || open) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (1, 4, (float) w - 2, (float) h - 8, 6); }
            label (g, tr (t), { 0, 0, (float) w, (float) h }, 13.0f, (over || open) ? juce::Colours::white : juce::Colour (0xffa49c9e), juce::Justification::centred, 400);
        }
        int getMenuBarItemWidth (juce::MenuBarComponent&, int, const juce::String& t) override { return (int) textWidth (font (13.0f), tr (t)) + 18; }

        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (juce::Colour (0xff141216));
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRect (0, 0, w, h);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
        {
            using namespace juce;
            const auto accent = s.findColour (Slider::rotarySliderFillColourId);
            const float sz = (float) jmin (w, h), cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f;
            const float R = sz * 0.42f, th = jmax (2.5f, sz * 0.075f), ang = a0 + pos * (a1 - a0);
            Path tr; tr.addCentredArc (cx, cy, R, R, 0, a0, a1, true);
            g.setColour (Colours::white.withAlpha (0.08f)); g.strokePath (tr, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
            const bool bip = s.getProperties()["bipolar"];
            Path v; v.addCentredArc (cx, cy, R, R, 0, bip ? (a0 + a1) * 0.5f : a0, ang, true);
            g.setColour (accent); g.strokePath (v, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
            const float br = sz * 0.28f;
            g.setGradientFill (ColourGradient (Colour (0xff3a3335), cx - br * 0.3f, cy - br * 0.6f, Colour (0xff151213), cx + br * 0.4f, cy + br, true));
            g.fillEllipse (cx - br, cy - br, br * 2, br * 2);
            g.setColour (Colours::white);
            g.drawLine (cx + std::sin (ang) * br * 0.2f, cy - std::cos (ang) * br * 0.2f, cx + std::sin (ang) * br * 0.75f, cy - std::cos (ang) * br * 0.75f, jmax (1.5f, sz * 0.045f));
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle st, juce::Slider& s) override
        {
            using namespace juce;
            if (st != Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, st, s); return; }
            const float cx = (float) x + (float) w * 0.5f;
            g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (cx - 2, (float) y, 4, (float) h, 2);
            // 0 dB belgisi
            if (s.getMaximum() > 0.0 && s.getMinimum() < 0.0)
            {
                const float zy = (float) s.getPositionOfValue (0.0);
                g.setColour (Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) zy, cx - 9, cx + 9);
            }
            auto cap = Rectangle<float> (cx - 10, pos - 6, 20, 12);
            g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (cap.translated (0, 2), 3);
            if (flatTheme()) g.setGradientFill (ColourGradient (Colour (0xffffd84a), 0, cap.getY(), Colour (0xffd99a00), 0, cap.getBottom(), false));
            else g.setGradientFill (ColourGradient (Colour (0xffdcd6d7), 0, cap.getY(), Colour (0xff8d8587), 0, cap.getBottom(), false));
            g.fillRoundedRectangle (cap, 3);
            g.setColour (Colours::black.withAlpha (0.4f)); g.drawHorizontalLine ((int) cap.getCentreY(), cap.getX() + 3, cap.getRight() - 3);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            using namespace juce;
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            const bool on = b.getToggleState();
            const auto acc = b.getProperties().contains ("accent") ? Colour ((uint32) (int64) b.getProperties()["accent"])
                           : b.isColourSpecified (TextButton::buttonOnColourId) ? b.findColour (TextButton::buttonOnColourId).withAlpha (1.0f) : red;
            const float rad = b.getProperties().getWithDefault ("radius", 7.0f);
            if (b.getProperties()["emboss"] && flatTheme())
            {   // Sariq mavzu: tekis transport tugmasi
                const bool pressed = down || on;
                g.setColour (Colours::white.withAlpha (pressed ? 0.10f : over ? 0.06f : 0.0f)); g.fillRoundedRectangle (r, rad);
                if (on) { g.setColour (acc.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.2f); }
                return;
            }
            if (b.getProperties()["emboss"])
            {   // bo'rtma 3D tugma (transport paneli)
                const bool pressed = down || on;
                const auto base = red.darker (0.15f);
                g.setColour (Colours::black.withAlpha (pressed ? 0.25f : 0.45f)); g.fillRoundedRectangle (r.translated (0, pressed ? 0.5f : 1.5f), rad);
                g.setGradientFill (pressed ? ColourGradient (base.darker (0.6f), 0, r.getY(), base.darker (0.1f), 0, r.getBottom(), false)
                                           : ColourGradient (base.brighter (over ? 0.5f : 0.35f), 0, r.getY(), base.darker (0.45f), 0, r.getBottom(), false));
                g.fillRoundedRectangle (r, rad);
                if (! pressed)
                {
                    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.30f), 0, r.getY(), Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
                    g.fillRoundedRectangle (r.reduced (1.5f).withHeight (r.getHeight() * 0.45f), rad - 1);
                }
                g.setColour (pressed ? Colours::black.withAlpha (0.45f) : Colours::white.withAlpha (0.35f));
                g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + rad * 0.6f, r.getRight() - rad * 0.6f);
                g.setColour (base.darker (1.0f)); g.drawRoundedRectangle (r, rad, 1.0f);
                if (on) { g.setColour (acc.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (1.5f), rad - 1, 1.5f); }
                return;
            }
            if (flatTheme() && on && acc == red)
            {   // Sariq mavzu: faol tugma — to'liq sariq, qora yozuv
                g.setColour (over ? acc.brighter (0.15f) : acc); g.fillRoundedRectangle (r, rad);
                return;
            }
            g.setColour (on ? acc.withAlpha (0.16f) : Colours::white.withAlpha (down ? 0.09f : over ? 0.06f : flatTheme() ? 0.02f : 0.03f));
            g.fillRoundedRectangle (r, rad);
            g.setColour (on ? acc.withAlpha (0.55f) : Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (r, rad, 1.0f);
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            using namespace juce;
            const bool on = b.getToggleState();
            const auto acc = b.getProperties().contains ("accent") ? Colour ((uint32) (int64) b.getProperties()["accent"])
                           : b.isColourSpecified (TextButton::buttonOnColourId) ? b.findColour (TextButton::buttonOnColourId).withAlpha (1.0f) : redSoft;
            auto c = on ? acc.brighter (0.3f) : silver;
            if (b.getProperties()["emboss"]) c = on ? acc.brighter (0.6f) : Colours::white.withAlpha (0.94f);
            if (flatTheme())
            {
                const auto bgAcc = b.getProperties().contains ("accent") ? Colour ((uint32) (int64) b.getProperties()["accent"])
                                 : b.isColourSpecified (TextButton::buttonOnColourId) ? b.findColour (TextButton::buttonOnColourId).withAlpha (1.0f) : red;
                const bool themeAcc = bgAcc == red;
                if (b.getProperties()["emboss"]) c = b.getButtonText() == "#rec" ? recRed : on ? red : Colours::white.withAlpha (0.94f);
                else if (on && themeAcc) c = Colour (0xff0a0a0a);
            }
            if (! b.isEnabled()) c = c.withAlpha (0.35f);
            const auto t = b.getButtonText();
            if (auto icon = drawIcon (g, t, b.getLocalBounds().toFloat(), c)) return;
            label (g, tr (t), b.getLocalBounds().toFloat(), jmin (12.5f, (float) b.getHeight() * 0.48f), c, Justification::centred, 600);
        }

        // Transport va asboblar uchun vektor ikonkalar
        static bool drawIcon (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c)
        {
            using namespace juce;
            const float cx = r.getCentreX(), cy = r.getCentreY(), s = jmin (r.getWidth(), r.getHeight()) * 0.26f;
            Path p; bool fill = true;
            if (t == "#play")      { p.addTriangle (cx - s * 0.7f, cy - s, cx - s * 0.7f, cy + s, cx + s, cy); }
            else if (t == "#stop") { p.addRoundedRectangle (cx - s * 0.8f, cy - s * 0.8f, s * 1.6f, s * 1.6f, 1.5f); }
            else if (t == "#rec")  { p.addEllipse (cx - s * 0.85f, cy - s * 0.85f, s * 1.7f, s * 1.7f); }
            else if (t == "#rew")  { p.addTriangle (cx, cy - s * 0.8f, cx, cy + s * 0.8f, cx - s * 1.1f, cy); p.addTriangle (cx + s * 1.1f, cy - s * 0.8f, cx + s * 1.1f, cy + s * 0.8f, cx, cy); }
            else if (t == "#ff")   { p.addTriangle (cx, cy - s * 0.8f, cx, cy + s * 0.8f, cx + s * 1.1f, cy); p.addTriangle (cx - s * 1.1f, cy - s * 0.8f, cx - s * 1.1f, cy + s * 0.8f, cx, cy); }
            else if (t == "#start"){ p.addRectangle (cx - s * 1.0f, cy - s * 0.8f, s * 0.3f, s * 1.6f); p.addTriangle (cx + s * 0.9f, cy - s * 0.8f, cx + s * 0.9f, cy + s * 0.8f, cx - s * 0.6f, cy); }
            else if (t == "#loop")
            {
                fill = false;
                p.addCentredArc (cx, cy, s * 1.1f, s * 0.8f, 0, 0.6f, MathConstants<float>::twoPi - 0.2f, true);
                Path a; a.addTriangle (cx + s * 1.1f, cy - s * 0.55f, cx + s * 0.55f, cy - s * 1.0f, cx + s * 1.45f, cy - s * 1.15f);
                g.setColour (c); g.fillPath (a);
            }
            else if (t == "#click")
            {
                p.addTriangle (cx - s * 0.8f, cy + s, cx + s * 0.8f, cy + s, cx, cy - s * 1.1f);
                Path in; in.addTriangle (cx - s * 0.45f, cy + s * 0.65f, cx + s * 0.45f, cy + s * 0.65f, cx, cy - s * 0.5f);
                p.addPath (in); p.setUsingNonZeroWinding (false);
                Path arm; arm.startNewSubPath (cx, cy + s * 0.5f); arm.lineTo (cx + s * 0.8f, cy - s * 0.9f);
                g.setColour (c); g.strokePath (arm, PathStrokeType (1.4f));
            }
            else if (t == "#plus")  { fill = false; p.startNewSubPath (cx - s, cy); p.lineTo (cx + s, cy); p.startNewSubPath (cx, cy - s); p.lineTo (cx, cy + s); }
            else if (t == "#undo" || t == "#redo")
            {
                fill = false; const float d = t == "#undo" ? 1.0f : -1.0f;
                p.addCentredArc (cx, cy + 1, s * 1.1f, s, 0, d > 0 ? -2.2f : 2.2f, d > 0 ? 1.6f : -1.6f, true);
                p.startNewSubPath (cx - s * 1.0f * d - s * 0.6f * d, cy - s * 0.5f); p.lineTo (cx - s * 1.0f * d, cy - s * 0.1f); p.lineTo (cx - s * 0.85f * d, cy - s * 0.85f);
            }
            else if (t == "#pencil") { fill = false; p.startNewSubPath (cx - s, cy + s); p.lineTo (cx + s * 0.8f, cy - s * 0.8f); p.startNewSubPath (cx - s, cy + s); p.lineTo (cx - s * 0.6f, cy + s * 0.3f); }
            else if (t == "#scissors") { fill = false; p.addEllipse (cx - s, cy + s * 0.2f, s * 0.7f, s * 0.7f); p.addEllipse (cx + s * 0.3f, cy + s * 0.2f, s * 0.7f, s * 0.7f); p.startNewSubPath (cx - s * 0.5f, cy + s * 0.3f); p.lineTo (cx + s * 0.6f, cy - s); p.startNewSubPath (cx + s * 0.5f, cy + s * 0.3f); p.lineTo (cx - s * 0.6f, cy - s); }
            else if (t == "#grid") { fill = false; for (int i = -1; i <= 1; i += 2) { p.startNewSubPath (cx + i * s * 0.45f, cy - s); p.lineTo (cx + i * s * 0.45f, cy + s); p.startNewSubPath (cx - s, cy + i * s * 0.45f); p.lineTo (cx + s, cy + i * s * 0.45f); } }
            else if (t == "#gear") { fill = false; p.addEllipse (cx - s * 0.45f, cy - s * 0.45f, s * 0.9f, s * 0.9f); for (int i = 0; i < 8; ++i) { const float a = (float) i * MathConstants<float>::pi / 4; p.startNewSubPath (cx + std::cos (a) * s * 0.75f, cy + std::sin (a) * s * 0.75f); p.lineTo (cx + std::cos (a) * s * 1.1f, cy + std::sin (a) * s * 1.1f); } }
            else if (t == "#search") { fill = false; p.addEllipse (cx - s * 0.9f, cy - s * 0.9f, s * 1.4f, s * 1.4f); p.startNewSubPath (cx + s * 0.35f, cy + s * 0.35f); p.lineTo (cx + s * 1.0f, cy + s * 1.0f); }
            else if (t == "#minus")  { fill = false; p.startNewSubPath (cx - s, cy); p.lineTo (cx + s, cy); }
            else if (t == "#pinsp")  { fill = false; p.addRoundedRectangle (cx - s * 1.1f, cy - s, s * 2.2f, s * 2.0f, 2.0f); p.startNewSubPath (cx - s * 0.35f, cy - s); p.lineTo (cx - s * 0.35f, cy + s); }
            else if (t == "#pmedia") { fill = false; p.addRoundedRectangle (cx - s * 1.1f, cy - s, s * 2.2f, s * 2.0f, 2.0f); p.startNewSubPath (cx + s * 0.35f, cy - s); p.lineTo (cx + s * 0.35f, cy + s); }
            else if (t == "#pmix")   { fill = false; for (int i = -1; i <= 1; ++i) { p.startNewSubPath (cx + i * s * 0.75f, cy - s); p.lineTo (cx + i * s * 0.75f, cy + s); p.addRectangle (cx + i * s * 0.75f - s * 0.28f, cy + (i == 0 ? -s * 0.5f : i < 0 ? s * 0.2f : -s * 0.1f), s * 0.56f, s * 0.3f); } }
            else if (t == "#arrow")  { p.startNewSubPath (cx - s * 0.6f, cy - s); p.lineTo (cx - s * 0.6f, cy + s * 0.75f); p.lineTo (cx - s * 0.15f, cy + s * 0.3f); p.lineTo (cx + s * 0.25f, cy + s * 1.1f); p.lineTo (cx + s * 0.5f, cy + s * 0.95f); p.lineTo (cx + s * 0.1f, cy + s * 0.2f); p.lineTo (cx + s * 0.75f, cy + s * 0.2f); p.closeSubPath(); }
            else if (t == "#eraser") { fill = false; Path q; q.addRoundedRectangle (cx - s, cy - s * 0.45f, s * 2.0f, s * 0.9f, 2.0f); q.applyTransform (AffineTransform::rotation (-0.6f, cx, cy)); p.addPath (q); p.startNewSubPath (cx - s * 1.1f, cy + s * 1.1f); p.lineTo (cx + s * 0.4f, cy + s * 1.1f); }
            else if (t == "#mute")   { p.addRectangle (cx - s * 1.1f, cy - s * 0.4f, s * 0.6f, s * 0.8f); p.addTriangle (cx - s * 0.5f, cy - s * 0.4f, cx + s * 0.1f, cy - s, cx + s * 0.1f, cy + s); p.addTriangle (cx - s * 0.5f, cy + s * 0.4f, cx + s * 0.1f, cy - s, cx + s * 0.1f, cy + s);
                                        Path x; x.startNewSubPath (cx + s * 0.45f, cy - s * 0.45f); x.lineTo (cx + s * 1.15f, cy + s * 0.45f); x.startNewSubPath (cx + s * 1.15f, cy - s * 0.45f); x.lineTo (cx + s * 0.45f, cy + s * 0.45f);
                                        g.setColour (c); g.strokePath (x, PathStrokeType (1.5f)); }
            else if (t == "#bounce") { fill = false; p.startNewSubPath (cx, cy - s); p.lineTo (cx, cy + s * 0.5f); p.startNewSubPath (cx - s * 0.6f, cy - s * 0.1f); p.lineTo (cx, cy + s * 0.5f); p.lineTo (cx + s * 0.6f, cy - s * 0.1f); p.startNewSubPath (cx - s, cy + s); p.lineTo (cx + s, cy + s); }
            else return false;
            g.setColour (c);
            if (fill) g.fillPath (p); else g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
            return true;
        }

        void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vert, int tp, int ts, bool over, bool) override
        {
            auto r = vert ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - 2.5f, (float) tp, 5, (float) ts) : juce::Rectangle<float> ((float) tp, (float) y + (float) h * 0.5f - 2.5f, (float) ts, 5);
            g.setColour (juce::Colours::white.withAlpha (over ? 0.25f : 0.13f)); g.fillRoundedRectangle (r, 2.5f);
        }

        void drawDocumentWindowTitleBar (juce::DocumentWindow& w, juce::Graphics& g, int wd, int ht, int, int, const juce::Image*, bool) override
        {
            g.fillAll (bg1);
            label (g, w.getName(), { 0, 0, (float) wd, (float) ht }, 13.0f, text, juce::Justification::centred, 500);
        }

        void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            g.setColour (e.findColour (juce::TextEditor::backgroundColourId)); g.fillRoundedRectangle (0, 0, (float) w, (float) h, 7);
        }
        void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            g.setColour (e.hasKeyboardFocus (true) ? red.withAlpha (0.6f) : juce::Colours::white.withAlpha (0.1f));
            g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 7, 1);
        }

        void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) override
        {
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillPath (path, juce::AffineTransform::translation (0, 3));
            g.setColour (juce::Colour (0xff121014)); g.fillPath (path);
            g.setColour (red.withAlpha (0.35f)); g.strokePath (path, juce::PathStrokeType (1.0f));
        }
        int getCallOutBoxBorderSize (const juce::CallOutBox&) override { return 14; }

        void drawTreeviewPlusMinusBox (juce::Graphics& g, const juce::Rectangle<float>& a, juce::Colour, bool isOpen, bool over) override
        {
            juce::Path p; const float cx = a.getCentreX(), cy = a.getCentreY(), s = 3.5f;
            if (isOpen) { p.startNewSubPath (cx - s, cy - s * 0.5f); p.lineTo (cx, cy + s * 0.5f); p.lineTo (cx + s, cy - s * 0.5f); }
            else        { p.startNewSubPath (cx - s * 0.5f, cy - s); p.lineTo (cx + s * 0.5f, cy); p.lineTo (cx - s * 0.5f, cy + s); }
            g.setColour (over ? redSoft : dim); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        void drawFileBrowserRow (juce::Graphics& g, int w, int h, const juce::File& f, const juce::String& name, juce::Image*,
                                 const juce::String&, const juce::String&, bool isDir, bool sel, int, juce::DirectoryContentsDisplayComponent&) override
        {
            using namespace juce;
            if (sel) { g.setColour (Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (2, 1, (float) w - 4, (float) h - 2, 5); }
            auto ic = Rectangle<float> (6, (float) h * 0.5f - 9, 18, 18);
            g.setColour (Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (ic, 4);
            const bool midi = f.hasFileExtension ("mid;midi");
            if (isDir) { g.setColour (dim); g.fillRoundedRectangle (ic.reduced (4, 5), 1.5f); }
            else drawIcon (g, midi ? "#grid" : "#play", ic, midi ? yellow : redSoft);
            label (g, name, { 30, 0, (float) w - 34, (float) h }, 12.0f, sel ? Colours::white : silver, Justification::centredLeft, 400);
        }
    };
}

// =============================================================================
//  Fayl tanlash oynasi natijasi — Android'da tanlangan fayl "content://" manzil bo'ladi:
//  ochishda u vaqtinchalik faylga ko'chiriladi, saqlashda vaqtinchalik fayl yozilib, so'ng tanlangan joyga ko'chiriladi.
//  Kompyuterda (Windows / macOS / Linux) oddiy getResults() bilan bir xil.
// =============================================================================
namespace az
{
   #if JUCE_ANDROID || AZ_MOBILE_UI
    inline juce::File mobileImportDir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AZ BEAT").getChildFile ("import");
        d.createDirectory();
        return d;
    }
    inline juce::String mobileDocName (const juce::URL& u, const juce::String& fallback)
    {
        auto n = juce::AndroidDocument::fromDocument (u).getInfo().getName();
        if (n.isEmpty()) n = u.getFileName();
        n = juce::File::createLegalFileName (n);
        return n.isNotEmpty() ? n : fallback;
    }
   #endif

    inline juce::Array<juce::File> chooserFiles (const juce::FileChooser& fc)
    {
       #if JUCE_ANDROID || AZ_MOBILE_UI
        juce::Array<juce::File> out;
        for (auto& u : fc.getURLResults())
        {
            if (u.isLocalFile()) { out.add (u.getLocalFile()); continue; }
            auto doc = juce::AndroidDocument::fromDocument (u);
            auto f = mobileImportDir().getChildFile (mobileDocName (u, "sample.wav"));
            if (auto in = doc.createInputStream())
            {
                f.deleteFile();
                juce::FileOutputStream os (f);
                if (os.openedOk()) { os.writeFromInputStream (*in, -1); os.flush(); out.add (f); }
            }
        }
        return out;
       #else
        return fc.getResults();
       #endif
    }

    // saqlash: cb vaqtinchalik faylga yozadi, keyin u tanlangan joyga ko'chiriladi (Android)
    inline void chooserSave (const juce::FileChooser& fc, const std::function<void (juce::File)>& write)
    {
       #if JUCE_ANDROID || AZ_MOBILE_UI
        const auto u = fc.getURLResult();
        if (u.isEmpty()) return;
        if (u.isLocalFile()) { write (u.getLocalFile()); return; }
        auto tmp = mobileImportDir().getChildFile ("save_" + mobileDocName (u, "AZ BEAT.xml"));
        const auto stem = tmp.getFileNameWithoutExtension();
        for (auto& old : tmp.getParentDirectory().findChildFiles (juce::File::findFiles, false, stem + "*")) old.deleteFile();
        write (tmp);
        if (! tmp.existsAsFile())   // yozuvchi kengaytmani o'zgartirgan bo'lsa (.azkit, .mid)
        {
            auto found = tmp.getParentDirectory().findChildFiles (juce::File::findFiles, false, stem + "*");
            if (found.isEmpty()) return;
            tmp = found[0];
        }
        if (auto os = juce::AndroidDocument::fromDocument (u).createOutputStream())
            if (juce::FileInputStream in (tmp); in.openedOk()) { os->writeFromInputStream (in, -1); os->flush(); }
       #else
        if (fc.getResult() != juce::File()) write (fc.getResult());
       #endif
    }
}
