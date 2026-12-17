// =============================================================================
//  AZ SYNTH oynasi — AZ BEAT ichida (Beat.h oxirida qo'shiladi, az nomlar fazosida)
//  Yuqori panel (tahlil, variant, generatsiya, MIDI) · janrlar · qatlamlar · qo'shiq tuzilmasi ·
//  akkordlar · notalar (kick bilan) · ovozni sozlash
// =============================================================================
#pragma once

class SynthMidiChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::File()> makeFile;
    SynthMidiChip() { setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                      setTooltip (juce::String::fromUTF8 ("Synth qatlamlarini MIDI sifatida DAW'ga sudrab tashlang (har qatlam alohida trek)")); }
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

class SynthEditor : public juce::Component, private juce::Timer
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
                refreshAll();
            };
        }
        // qatlamlar: M / S
        for (int l = 0; l < synth::numLayers; ++l)
        {
            auto* m = muteB.add (new juce::TextButton ("M")); auto* s = soloB.add (new juce::TextButton ("S"));
            for (auto* b : { m, s }) { addAndMakeVisible (b); b->getProperties().set ("radius", 4.0f); b->setClickingTogglesState (true); b->setWantsKeyboardFocus (false); }
            m->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe5484d)); s->setColour (juce::TextButton::buttonOnColourId, gold);
            m->onClick = [this, l, m] { plugin.synthLayer (l).setProperty ("mute", m->getToggleState(), plugin.um()); };
            s->onClick = [this, l, s] { plugin.synthLayer (l).setProperty ("solo", s->getToggleState(), plugin.um()); };
        }
        // tonallik, lad, kayfiyat
        for (auto* c : { &keyBox, &modeBox, &moodBox, &presetBox }) addAndMakeVisible (c);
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
        // ovoz
        for (int i = 0; i < synth::numPresets; ++i) presetBox.addItem (juce::String::fromUTF8 (synth::presets[i].name), i + 1);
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
        if (! tree().hasProperty ("n0_0")) plugin.synthGenerate (false);
        setSize (W, H);
        refreshAll();
        startTimerHz (24);
    }
    ~SynthEditor() override { stopTimer(); }

    void refreshAll()
    {
        auto t = tree();
        const int g = (int) t["genre"];
        for (int i = 0; i < genreB.size(); ++i) genreB[i]->setToggleState (i - 1 == g, juce::dontSendNotification);
        keyBox.setSelectedId ((int) t["key"] + 1, juce::dontSendNotification);
        modeBox.setSelectedId ((int) t["mode"] + 1, juce::dontSendNotification);
        moodBox.setSelectedId ((int) t["mood"] + 1, juce::dontSendNotification);
        autoKeyB.setToggleState ((bool) t.getProperty ("autoKey", true), juce::dontSendNotification);
        songB.setToggleState ((bool) t["songMode"], juce::dontSendNotification);
        onB.setToggleState ((bool) t.getProperty ("enabled", true), juce::dontSendNotification);
        for (int l = 0; l < synth::numLayers; ++l)
        {
            auto c = plugin.synthLayer (l);
            muteB[l]->setToggleState ((bool) c["mute"], juce::dontSendNotification);
            soloB[l]->setToggleState ((bool) c["solo"], juce::dontSendNotification);
        }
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
        refreshControls();
        resized(); repaint();
    }

    void resized() override
    {
        if (muteB.size() < synth::numLayers || altB.size() < 3) return;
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
        }
        leftR = { 12, bodyY, 280, H - bodyY - 12 };
        centerR = { 304, bodyY, 632, H - bodyY - 12 };
        rightR = { 948, bodyY, 280, H - bodyY - 12 };
        for (int l = 0; l < synth::numLayers; ++l)
        {
            auto r = rowRect (l);
            muteB[l]->setBounds (r.getRight() - 54, r.getY() + 10, 22, 20);
            soloB[l]->setBounds (r.getRight() - 28, r.getY() + 10, 22, 20);
        }
        structR = { centerR.getX(), bodyY, centerR.getWidth(), 112 };
        chordR = { centerR.getX(), structR.getBottom() + 12, centerR.getWidth(), 190 };
        rollR = { centerR.getX(), chordR.getBottom() + 12, centerR.getWidth(), centerR.getBottom() - chordR.getBottom() - 12 };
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
        {
            auto r = rightR.reduced (14); r.removeFromTop (28);
            presetBox.setBounds (r.removeFromTop (30)); r.removeFromTop (14);
            for (int i = 0; i < 8; ++i) knobs[i].setBounds (r.getX() + (i % 4) * (r.getWidth() / 4) + 4, r.getY() + (i / 4) * 92, r.getWidth() / 4 - 8, 54);
            r.removeFromTop (186);
            r.removeFromTop (14);
            levelS.setBounds (r.removeFromTop (40).withTrimmedLeft (60)); r.removeFromTop (16);
            for (auto& t : toggles) { t.setBounds (r.removeFromTop (28)); r.removeFromTop (4); }
            togglesBottom = r.getY();
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        g.fillAll (Colour (0xff0d0d11));
        auto box = [&] (Rectangle<int> r) { g.setColour (Colour (0xff121217)); g.fillRoundedRectangle (r.toFloat(), 10); g.setColour (Colour (0xff23232b)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10, 1); };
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
        // ---- qatlamlar
        box (leftR);
        cap (String::fromUTF8 ("SYNTH QATLAMLARI"), { leftR.getX() + 14, leftR.getY() + 12, 200, 12 });
        for (int l = 0; l < synth::numLayers; ++l)
        {
            auto r = rowRect (l).toFloat();
            auto c = plugin.synthLayer (l);
            const bool s = l == sel, locked = ! azgate::synthLayerAllowed (l);
            g.setColour (s ? Colour (0xff1c1a16) : Colour (0xff16161b)); g.fillRoundedRectangle (r, 8);
            g.setColour (s ? Colour (0xff5a4520) : Colour (0xff23232b)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
            const auto col = Colour (synth::layerColours[l]);
            g.setColour (col); g.fillRoundedRectangle (r.getX() + 8, r.getY() + 10, 6, r.getHeight() - 20, 3);
            label (g, String::fromUTF8 (synth::layerNames[l]), { r.getX() + 24, r.getY() + 8, 150, 18 }, 13, Colour (0xffe6e6ea), Justification::centredLeft, 700);
            label (g, String::fromUTF8 (synth::presets[jlimit (0, synth::numPresets - 1, (int) c["preset"])].name), { r.getX() + 24, r.getY() + 27, 170, 15 }, 11, Colour (0xff9a9aa5), Justification::centredLeft, 500);
            label (g, linkText (l, c), { r.getX() + 24, r.getY() + 44, 190, 14 }, 10, teal, Justification::centredLeft, 600);
            // metr
            const float pk = jlimit (0.0f, 1.0f, std::sqrt (plugin.synthLayerPeak (l)) * 1.6f);
            auto m = Rectangle<float> (r.getRight() - 60, r.getY() + 40, 54, 4);
            g.setColour (Colour (0xff22222a)); g.fillRoundedRectangle (m, 2);
            g.setColour (col); g.fillRoundedRectangle (m.withWidth (m.getWidth() * pk), 2);
            if (locked)
            {
                auto b = Rectangle<float> (r.getRight() - 46, r.getY() + 52, 40, 14);
                g.setColour (gold); g.fillRoundedRectangle (b, 3);
                label (g, "PRO", b, 8.5f, Colour (0xff141414), Justification::centred, 800);
            }
        }
        wrapText (g, String::fromUTF8 ("Har qatlam beat'dan ritm, groove va sidechain oladi. Qatlamni bosing \xe2\x80\x94 o'ngda ovozi, pastda notalari."),
                  { (float) leftR.getX() + 14, (float) leftR.getBottom() - 70, (float) leftR.getWidth() - 28, 56 }, 11, Colour (0xff8b8b96), 4);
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
        box (chordR);
        cap (String::fromUTF8 ("AKKORDLAR VA NOTALAR"), { chordR.getX() + 14, chordR.getY() + 22, 160, 12 });
        {
            auto pr = intList (t["prog"]); const int key = (int) t["key"], mode = jlimit (0, synth::numModes - 1, (int) t["mode"]);
            const int g0 = jlimit (0, synth::numGenres - 1, (int) t["genre"] < 0 ? 0 : (int) t["genre"]);
            const bool sev = synth::genres[g0].sevenths;
            for (int i = 0; i < 4; ++i)
            {
                auto r = chordRect (i).toFloat();
                const bool cur = playingBar() == i;
                g.setColour (cur ? Colour (0xff2b2418) : Colour (0xff16161b)); g.fillRoundedRectangle (r, 8);
                g.setColour (cur ? Colour (0xff5a4520) : Colour (0xff23232b)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
                label (g, synth::chordName (key, mode, pr[i], sev), r.reduced (12, 8).withHeight (28), 21, Colour (0xffe6e6ea), Justification::centredLeft, 800);
                auto tones = synth::chordTones (key, mode, pr[i], 4, sev); StringArray tn; for (auto x : tones) tn.add (synth::noteNames[x % 12]);
                label (g, synth::degreeName (mode, pr[i]) + String::fromUTF8 (" \xc2\xb7 ") + tn.joinIntoString (" "), r.reduced (12, 8).withTrimmedTop (32).withHeight (14), 10.5f, Colour (0xff9a9aa5), Justification::centredLeft, 600);
            }
            label (g, String::fromUTF8 ("Boshqa versiyalar:"), { (float) chordR.getX() + 14, (float) chordR.getBottom() - 40, 120, 26 }, 11, Colour (0xff8b8b96), Justification::centredLeft, 500);
        }
        // ---- notalar
        box (rollR);
        drawRoll (g);
        // ---- ovoz
        box (rightR);
        cap (String::fromUTF8 ("OVOZNI SOZLASH \xc2\xb7 ") + String::fromUTF8 (synth::layerNames[sel]).toUpperCase(), { rightR.getX() + 14, rightR.getY() + 12, 250, 12 });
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
        for (int l = 0; l < synth::numLayers; ++l)
            if (rowRect (l).contains (p) && ! muteB[l]->getBounds().contains (p) && ! soloB[l]->getBounds().contains (p))
            {
                sel = l; tree().setProperty ("sel", l, nullptr);
                if (! azgate::synthLayerAllowed (l)) azgate::allow ("synth_layers");
                refreshControls(); repaint(); return;
            }
        for (int si = 0; si < synth::numSections; ++si)
            if (sectionRect (si).contains (p)) { azgate::track ("synth_section"); tree().setProperty ("preview", si, plugin.um()); repaint(); return; }
        for (int i = 0; i < 4; ++i)
            if (chordRect (i).contains (p)) { chordMenu (i); return; }
        if (gridR.contains (p)) rollDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragIdx < 0) return;
        const double beats = loopBeats();
        const double x = juce::jlimit (0.0, 1.0, (e.position.x - gridR.getX()) / (double) gridR.getWidth()) * beats;
        auto& n = dragNotes[(size_t) dragIdx];
        n.len = (float) juce::jmax (0.25, std::round ((x - n.start) * 4.0) / 4.0);
        repaint (rollR);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragIdx >= 0) { plugin.setSynthNotes (curPart(), sel, dragNotes); dragIdx = -1; azgate::track ("synth_note_edit"); }
    }

private:
    AzBeatPlugin& plugin;
    const juce::Colour gold { 0xfff2a33a }, teal { 0xff3bc9b0 };
    int sel = 0, bodyY = 160, togglesBottom = 0, dragIdx = -1;
    synth::NoteList dragNotes;
    juce::Rectangle<int> infoR, variantR, leftR, centerR, rightR, structR, chordR, rollR, gridR, kickR;
    juce::TextButton genB, prevB, nextB, songB, onB, autoKeyB;
    juce::OwnedArray<juce::TextButton> genreB, muteB, soloB, altB;
    juce::ComboBox keyBox, modeBox, moodBox, presetBox;
    juce::Slider knobs[8], levelS;
    juce::ToggleButton toggles[4];
    SynthMidiChip midiChip;

    juce::ValueTree tree() { return plugin.synthTree(); }
    static juce::Array<int> intList (const juce::var& v)
    {
        juce::StringArray a; a.addTokens (v.toString(), ",", ""); juce::Array<int> r;
        for (int i = 0; i < 4; ++i) r.add (i < a.size() ? a[i].getIntValue() : 0);
        return r;
    }
    int curPart() { return synth::sections[juce::jlimit (0, synth::numSections - 1, (int) tree()["preview"])].part; }
    double loopBeats() { return synth::loopBars * juce::jmax (2, (int) tree().getProperty ("bpb", 4)); }
    int playingBar()
    {
        const double b = plugin.synthPlayBeat(); if (b < 0) return -1;
        const int bpb = juce::jmax (2, (int) tree().getProperty ("bpb", 4));
        return (int) (std::fmod (b, loopBeats()) / bpb) % 4;
    }
    juce::Rectangle<int> rowRect (int l) const { return { leftR.getX() + 12, leftR.getY() + 34 + l * 74, leftR.getWidth() - 24, 66 }; }
    juce::Rectangle<int> sectionRect (int si) const
    {
        const int x0 = structR.getX() + 14, w = structR.getWidth() - 28, total = synth::songBars();
        int acc = 0; for (int i = 0; i < si; ++i) acc += synth::sections[i].bars;
        // qisqa bo'limlar ham o'qiladigan bo'lsin: har biriga kamida 56 px
        const int n = synth::numSections, minW = 56, free = w - n * minW - (n - 1) * 4;
        const int x = x0 + si * (minW + 4) + free * acc / total;
        return { x, structR.getY() + 34, minW + free * synth::sections[si].bars / total, 44 };
    }
    juce::Rectangle<int> chordRect (int i) const
    {
        const int x0 = chordR.getX() + 14, w = (chordR.getWidth() - 28 - 18) / 4;
        return { x0 + i * (w + 6), chordR.getY() + 54, w, 76 };
    }
    juce::String linkText (int l, juce::ValueTree c)
    {
        if ((bool) c["mute"]) return juce::String::fromUTF8 ("O'chirilgan (M)");
        const bool lock = c.getProperty ("lock", true);
        switch (l)
        {
            case synth::lBass:  return lock ? juce::String::fromUTF8 ("Kick bilan qulflangan") : juce::String::fromUTF8 ("Erkin (zarblarda)");
            case synth::lPad:   return juce::String::fromUTF8 ("Sidechain \xc2\xb7 kick");
            case synth::lLead:  return juce::String::fromUTF8 ("Naqoratda \xc2\xb7 groove");
            case synth::lPluck: return lock ? juce::String::fromUTF8 ("Hi-hat ritmida") : juce::String::fromUTF8 ("1/8 ritmda");
            case synth::lArp:   return juce::String::fromUTF8 ("Beat tempida arpedjio");
            default:            return juce::String::fromUTF8 ("Akkord ritmi \xc2\xb7 janrdan");
        }
    }
    juce::String knobText (int i)
    {
        const double v = knobs[i].getValue();
        switch (i)
        {
            case 0: return v >= 1000 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String ((int) v) + " Hz";
            case 2: case 3: case 4: return juce::String ((int) v) + " ms";
            default: return juce::String (juce::roundToInt (v * 100)) + "%";
        }
    }
    juce::String tipText()
    {
        auto c = plugin.synthLayer (sel);
        const auto info = tree().getProperty ("beatInfo", "").toString();
        switch (sel)
        {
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

    void refreshControls()
    {
        auto c = plugin.synthLayer (sel);
        presetBox.clear (juce::dontSendNotification);
        for (int i = 0; i < synth::numPresets; ++i) if (synth::presets[i].layer == sel) presetBox.addItem (juce::String::fromUTF8 (synth::presets[i].name), i + 1);
        presetBox.setSelectedId ((int) c["preset"] + 1, juce::dontSendNotification);
        const char* ids[] = { "cutoff", "reso", "attack", "release", "glide", "drive", "width", "sidechain" };
        for (int i = 0; i < 8; ++i) knobs[i].setValue ((double) c[ids[i]], juce::dontSendNotification);
        levelS.setValue ((double) c["level"], juce::dontSendNotification);
        toggles[0].setToggleState ((bool) c.getProperty ("lock", true), juce::dontSendNotification);
        toggles[1].setToggleState ((bool) c.getProperty ("groove", true), juce::dontSendNotification);
        toggles[2].setToggleState ((double) c["sidechain"] > 0.001, juce::dontSendNotification);
        toggles[3].setToggleState ((bool) c.getProperty ("human", false), juce::dontSendNotification);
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
        juce::StringArray ps; for (int k = 0; k < 4; ++k) ps.add (juce::String (synth::genres[g].prog[m][k]));
        tree().setProperty ("prog", ps.joinIntoString (","), plugin.um());
        azgate::track ("synth_chord");
        regenKeep();
    }
    void chordMenu (int i)
    {
        auto t = tree(); const int key = (int) t["key"], mode = (int) t["mode"];
        auto pr = intList (t["prog"]);
        const int g = juce::jmax (0, (int) t["genre"]); const bool sev = synth::genres[g].sevenths;
        // eshittirish
        for (auto n : synth::chordTones (key, mode, pr[i], 4, sev)) plugin.auditionSynth (synth::lPad, n, 90);
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 ("Akkordni almashtirish"));
        for (int d = 0; d < 7; ++d)
            m.addItem (d + 1, synth::degreeName (mode, d) + "   " + synth::chordName (key, mode, d, sev), true, d == pr[i]);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (chordRect (i))), [this, i] (int r)
        {
            if (r <= 0) return;
            auto pr2 = intList (tree()["prog"]); pr2.set (i, r - 1);
            juce::StringArray ps; for (auto x : pr2) ps.add (juce::String (x));
            tree().setProperty ("prog", ps.joinIntoString (","), plugin.um());
            azgate::track ("synth_chord");
            regenKeep();
        });
    }

    // ---- notalar (piano roll)
    void rollRange (const synth::NoteList& v, int& lo, int& hi)
    {
        lo = 127; hi = 0;
        for (auto& n : v) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
        if (v.empty()) { lo = sel == synth::lBass ? 28 : 55; hi = lo + 24; }
        lo -= 2; hi += 2;
        if (hi - lo < 24) { const int c = (lo + hi) / 2; lo = c - 12; hi = c + 12; }
    }
    void drawRoll (juce::Graphics& g)
    {
        using namespace juce;
        auto t = tree();
        const int part = curPart();
        caps (g, String::fromUTF8 ("NOTALAR \xc2\xb7 ") + String::fromUTF8 (synth::layerNames[sel]).toUpperCase() + String::fromUTF8 (" \xc2\xb7 ") + String::fromUTF8 (synth::partNames[part]).toUpperCase()
                 + (sel == synth::lBass && (bool) plugin.synthLayer (sel).getProperty ("lock", true) ? String::fromUTF8 (" (KICK BILAN QULFLANGAN)") : String()),
              { (float) rollR.getX() + 14, (float) rollR.getY() + 12, 470, 12 }, 8.5f, Colour (0xff8b8b96));
        label (g, String::fromUTF8 ("Bosing \xe2\x80\x94 nota qo'shish (sudrab uzaytiring), notani bosing \xe2\x80\x94 o'chirish"),
               { (float) rollR.getRight() - 330, (float) rollR.getY() + 8, 316, 18 }, 10, Colour (0xff8b8b96), Justification::centredRight, 500);
        const int bpb = jmax (2, (int) t.getProperty ("bpb", 4));
        const double beats = loopBeats();
        kickR = { rollR.getX() + 58, rollR.getY() + 34, rollR.getWidth() - 72, 12 };
        gridR = { kickR.getX(), kickR.getBottom() + 8, kickR.getWidth(), rollR.getBottom() - kickR.getBottom() - 22 };
        // kick qatori (beat'dan)
        label (g, "KICK", { (float) rollR.getX() + 14, (float) kickR.getY() - 1, 40, 14 }, 9.5f, Colour (0xffe5484d), Justification::centredLeft, 800);
        const int cells = (int) (beats * 4);
        auto kicks = plugin.analyseBeatCached();
        for (int i = 0; i < cells; ++i)
        {
            const float x = (float) kickR.getX() + (float) i * kickR.getWidth() / cells;
            const double pos = std::fmod (i / 4.0, (double) bpb);
            bool k = false; for (auto kk : kicks) if (std::abs (kk - pos) < 0.01) k = true;
            g.setColour (k ? Colour (0xffe5484d) : Colour (0xff22222a));
            g.fillRoundedRectangle (x + 1, (float) kickR.getY(), (float) kickR.getWidth() / cells - 2, (float) kickR.getHeight(), 2);
        }
        // to'r
        g.setColour (Colour (0xff16161c)); g.fillRoundedRectangle (gridR.toFloat(), 6);
        auto notes = dragIdx >= 0 ? dragNotes : plugin.synthNotes (part, sel);
        int lo, hi; rollRange (notes, lo, hi);
        const float rowH = (float) gridR.getHeight() / (hi - lo + 1);
        for (int p = lo; p <= hi; ++p)
        {
            const float y = (float) gridR.getBottom() - (p - lo + 1) * rowH;
            const bool black = (p % 12 == 1 || p % 12 == 3 || p % 12 == 6 || p % 12 == 8 || p % 12 == 10);
            if (black) { g.setColour (Colour (0xff131318)); g.fillRect ((float) gridR.getX(), y, (float) gridR.getWidth(), rowH); }
            if (p % 12 == 0 || p == lo + 1 || p == hi - 1)
                label (g, synth::noteName (p), { (float) rollR.getX() + 14, y - 2, 40, rowH + 4 }, 9.5f, Colour (0xff8b8b96), Justification::centredLeft, 500);
        }
        for (int i = 0; i <= cells; ++i)
        {
            const float x = (float) gridR.getX() + (float) i * gridR.getWidth() / cells;
            g.setColour (i % (bpb * 4) == 0 ? Colour (0xff3a3a44) : i % 4 == 0 ? Colour (0xff26262e) : Colour (0xff1c1c22));
            g.drawVerticalLine ((int) x, (float) gridR.getY(), (float) gridR.getBottom());
        }
        const auto col = Colour (synth::layerColours[sel]);
        for (auto& n : notes)
        {
            if (n.pitch < lo || n.pitch > hi) continue;
            const float x = (float) gridR.getX() + (float) (n.start / beats) * gridR.getWidth();
            const float w = jmax (3.0f, (float) (n.len / beats) * gridR.getWidth());
            const float y = (float) gridR.getBottom() - (n.pitch - lo + 1) * rowH;
            g.setColour (col.withAlpha (0.45f + 0.55f * n.vel / 127.0f)); g.fillRoundedRectangle (x + 0.5f, y + 1, w - 1, jmax (3.0f, rowH - 2), 3);
            g.setColour (col.brighter (0.4f)); g.drawRoundedRectangle (x + 0.5f, y + 1, w - 1, jmax (3.0f, rowH - 2), 3, 1);
        }
        if (! azgate::synthLayerAllowed (sel))
        {
            g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (gridR.toFloat(), 6);
            label (g, String::fromUTF8 ("PRO \xe2\x80\x94 bu qatlam DEMO'da chalinmaydi"), gridR.toFloat(), 14, gold, Justification::centred, 800);
        }
        // o'ynash chizig'i
        if (const double pb = plugin.synthPlayBeat(); pb >= 0)
        {
            const float x = (float) gridR.getX() + (float) (std::fmod (pb, beats) / beats) * gridR.getWidth();
            g.setColour (Colours::white.withAlpha (0.75f)); g.fillRect (x - 0.5f, (float) kickR.getY(), 1.5f, (float) (gridR.getBottom() - kickR.getY()));
        }
    }
    void rollDown (const juce::MouseEvent& e)
    {
        const int part = curPart();
        auto notes = plugin.synthNotes (part, sel);
        int lo, hi; rollRange (notes, lo, hi);
        const double beats = loopBeats();
        const float rowH = (float) gridR.getHeight() / (hi - lo + 1);
        const int pitch = juce::jlimit (0, 127, lo + (int) ((gridR.getBottom() - e.position.y) / rowH));
        const double at = juce::jlimit (0.0, beats - 0.25, std::floor ((e.position.x - gridR.getX()) / gridR.getWidth() * beats * 4.0) / 4.0);
        for (size_t i = 0; i < notes.size(); ++i)
        {
            const auto& n = notes[i];
            if (n.pitch == pitch && at + 1e-6 >= n.start && at < n.start + n.len - 1e-6)
            {
                notes.erase (notes.begin() + (long) i);
                plugin.setSynthNotes (part, sel, notes);
                azgate::track ("synth_note_edit");
                repaint (rollR); return;
            }
        }
        synth::Note n; n.start = (float) at; n.len = 0.25f; n.pitch = pitch; n.vel = 100;
        notes.push_back (n);
        dragNotes = notes; dragIdx = (int) notes.size() - 1;
        plugin.auditionSynth (sel, pitch, 100);
        repaint (rollR);
    }
    void timerCallback() override
    {
        repaint (leftR); repaint (rollR); repaint (structR); repaint (chordR);
    }
};
