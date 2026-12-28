// =============================================================================
//  AZ BEAT — telefon uchun ko'chma transport paneli (Cubase transport namunasida)
//  AQ · L / R lokatorlar · cycle · stop / play / rec · pozitsiya · tempo · metr · Tap · metronom · sync · daraja
//  BEAT, SYNTH va DJ — hammasida bir xil ishlaydi (ichki transport, AZ BEAT tempi).
// =============================================================================
#pragma once

struct TransportHost
{
    // processor bilan bog'lanish (PluginProcessor.cpp to'ldiradi)
    std::function<bool()> isPlaying, isRecording, isCycle, isClick, isAQ, isSync;
    std::function<void (bool)> setPlaying, setRecording, setCycle, setClick, setAQ, setSync;
    std::function<double()> positionBeats, leftBeats, rightBeats, bpm, beatsPerBar;
    std::function<void (double)> seekBeats, setLeft, setRight, setBpm;
    std::function<float()> outPeak;
    std::function<juce::String()> meterName;
    std::function<void (juce::Component*)> meterMenu;
    std::function<void (juce::Point<float>, bool)> moved;   // yangi joy (ota koordinatalarida), ochiq/yopiq
};

class TransportBar : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1270, H = 44;
    explicit TransportBar (TransportHost& h) : host (h)
    {
        auto tb = [this] (juce::TextButton& b, const juce::String& t, bool toggle = false)
        {
            addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", 5.0f); b.setWantsKeyboardFocus (false);
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff24242c));
            if (toggle) { b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff7c6cf0)); b.setColour (juce::TextButton::textColourOnId, juce::Colours::white); }
        };
        tb (aqB, "AQ", true); aqB.onClick = [this] { if (host.setAQ) host.setAQ (! host.isAQ()); azgate::track ("tp_aq"); sync(); };
        tb (lB, ""); lB.onClick = [this] { locMenu (true); };
        tb (rB, ""); rB.onClick = [this] { locMenu (false); };
        tb (lockB, "LOCK", true);
        lockB.onClick = [this] { locked = lockB.getToggleState(); };
        lockB.setTooltip (juce::String::fromUTF8 ("Panelni joyida qulflash (surilmaydi)"));
        tb (goLB, juce::String::fromUTF8 ("|\xe2\x97\x80")); goLB.onClick = [this] { host.seekBeats (host.leftBeats()); };
        tb (goRB, juce::String::fromUTF8 ("\xe2\x96\xb6|")); goRB.onClick = [this] { host.seekBeats (host.rightBeats()); };
        tb (cycB, "LOOP", true); cycB.onClick = [this] { host.setCycle (! host.isCycle()); azgate::track ("tp_cycle"); sync(); };
        tb (stopB, juce::String::fromUTF8 ("\xe2\x96\xa0"));
        stopB.onClick = [this]
        {   // birinchi bosish — to'xtatadi (joy saqlanadi), ikkinchisi — boshiga (yoki L lokatorga)
            if (host.isPlaying()) { host.setRecording (false); host.setPlaying (false); }
            else host.seekBeats (host.isCycle() ? host.leftBeats() : 0.0);
            sync();
        };
        tb (playB, juce::String::fromUTF8 ("\xe2\x96\xb6"), true); playB.onClick = [this] { host.setPlaying (! host.isPlaying()); azgate::track ("tp_play"); sync(); };
        playB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2fae6a));
        tb (recB, juce::String::fromUTF8 ("\xe2\x97\x8f"), true); recB.onClick = [this] { const bool r = ! host.isRecording(); host.setRecording (r); if (r) host.setPlaying (true); azgate::track ("tp_rec"); sync(); };
        recB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe5484d));
        recB.setTooltip (juce::String::fromUTF8 ("Yozish: padlarni bosganingiz patternga yoziladi"));
        tb (posB, ""); posB.onClick = [this] { timeFmt = ! timeFmt; repaint(); };
        posB.setTooltip (juce::String::fromUTF8 ("Bosing: vaqt / takt ko'rinishi"));
        tb (tDnB, "-"); tb (tUpB, "+");
        for (auto* b : { &tDnB, &tUpB }) b->setRepeatSpeed (400, 70);
        tDnB.onClick = [this] { host.setBpm (juce::jmax (30.0, std::round (host.bpm()) - 1)); };
        tUpB.onClick = [this] { host.setBpm (juce::jmin (300.0, std::round (host.bpm()) + 1)); };
        tb (bpmB, ""); bpmB.onClick = [this] { bpmMenu(); };
        tb (sigB, ""); sigB.onClick = [this] { if (host.meterMenu) host.meterMenu (&sigB); };
        tb (tapB, "Tap"); tapB.onClick = [this] { tap(); };
        tb (clickB, "CLICK", true); clickB.onClick = [this] { host.setClick (! host.isClick()); azgate::track ("tp_click"); sync(); };
        clickB.setTooltip (juce::String::fromUTF8 ("Metronom (klik)"));
        tb (syncB, "SYNC", true); syncB.onClick = [this] { host.setSync (! host.isSync()); sync(); };
        syncB.setTooltip (juce::String::fromUTF8 ("BEAT SYNC: AZ BEAT tempi DJ master dekasiga ergashadi"));
        tb (hideB, juce::String::fromUTF8 ("\xe2\x9c\x95")); hideB.onClick = [this] { setOpen (false); };
        setSize (W, H);
        startTimerHz (15);
        sync();
    }
    ~TransportBar() override { stopTimer(); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4, 6);
        r.removeFromLeft (18);   // ushlagich
        hideB.setBounds (r.removeFromRight (26)); r.removeFromRight (6);
        auto put = [&] (juce::Component& c, int w, int gap = 3) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (gap); };
        put (aqB, 44, 8);
        put (lB, 118); put (rB, 118, 4);
        put (lockB, 58, 2); put (goLB, 34, 2); put (goRB, 34, 8);
        put (cycB, 60, 2); put (stopB, 44, 2); put (playB, 44, 2); put (recB, 44, 8);
        put (posB, 124, 8);
        put (bpmB, 82, 1); put (tDnB, 28, 1); put (tUpB, 28, 4); put (sigB, 52, 3); put (tapB, 46, 8);
        put (clickB, 64, 2); put (syncB, 60, 8);
        meterR = r.withSizeKeepingCentre (r.getWidth(), 12);
    }
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        if (! open)
        {   // yopiq: dumaloq tugma (bosilsa ochiladi, surish mumkin)
            auto c = Rectangle<float> (2, 2, (float) H - 4, (float) H - 4);
            g.setColour (Colour (0xff7c6cf0)); g.fillEllipse (c);
            g.setColour (Colours::white.withAlpha (0.25f)); g.drawEllipse (c, 1.5f);
            Path p; p.addTriangle (c.getX() + 15, c.getY() + 11, c.getX() + 15, c.getBottom() - 11, c.getRight() - 11, c.getCentreY());
            g.setColour (Colours::white); g.fillPath (p);
            return;
        }
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colour (0xf0141418)); g.fillRoundedRectangle (b, 9);
        g.setColour (Colour (0xff3a3a46)); g.drawRoundedRectangle (b, 9, 1.2f);
        // ushlagich
        g.setColour (Colour (0xff6b6b76));
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 2; ++k) g.fillEllipse (7.0f + k * 5.0f, (float) H / 2 - 7 + i * 6.0f, 2.6f, 2.6f);
        // daraja
        const float pk = jlimit (0.0f, 1.2f, host.outPeak ? host.outPeak() : 0.0f);
        auto m = meterR.toFloat();
        g.setColour (Colour (0xff22222a)); g.fillRoundedRectangle (m, 3);
        g.setColour (pk > 1.0f ? Colour (0xffe5484d) : pk > 0.7f ? Colour (0xfff2a33a) : Colour (0xff3bc9b0));
        g.fillRoundedRectangle (m.withWidth (m.getWidth() * jmin (1.0f, pk)), 3);
    }
    // ochiq / yopiq: yopiq holatda kichik doira tugma qoladi (u ham suriladi)
    bool isOpen() const { return open; }
    void setOpen (bool o)
    {
        open = o;
        for (auto* c : getChildren()) c->setVisible (o);
        if (host.moved) host.moved (pos, open);
        repaint();
    }
    juce::Point<float> pos;   // ota koordinatalarida chap-yuqori burchak
    float scale = 1.0f;
    void applyTransform() { setTransform (juce::AffineTransform::scale (scale).translated (pos.x, pos.y)); }

    void mouseDown (const juce::MouseEvent& e) override { dragStart = e.getEventRelativeTo (getParentComponent()).position; posStart = pos; dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (locked || getParentComponent() == nullptr) return;
        const auto d = e.getEventRelativeTo (getParentComponent()).position - dragStart;
        if (d.getDistanceFromOrigin() > 4) dragged = true;
        auto p = posStart + d;
        const auto pb = getParentComponent()->getLocalBounds().toFloat();
        const float w = (open ? (float) W : (float) H) * scale, hh = (float) H * scale;
        p.x = juce::jlimit (pb.getX() - w * 0.6f, pb.getRight() - w * 0.4f, p.x);
        p.y = juce::jlimit (pb.getY(), pb.getBottom() - hh, p.y);
        pos = p; applyTransform();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! open && ! dragged) { setOpen (true); return; }
        if (dragged && host.moved) host.moved (pos, open);
    }
    bool hitTest (int x, int y) override { return open || (x < H && y < H); }
private:
    TransportHost& host;
    juce::TextButton aqB, lB, rB, lockB, goLB, goRB, cycB, stopB, playB, recB, posB, bpmB, tDnB, tUpB, sigB, tapB, clickB, syncB, hideB;
    juce::Rectangle<int> meterR;
    bool locked = false, open = true, timeFmt = true, dragged = false;
    juce::Point<float> dragStart, posStart;
    std::vector<double> taps;

    juce::String fmtTime (double beats) const
    {
        const double bp = host.bpm(); const double sec = juce::jmax (0.0, beats) * 60.0 / juce::jmax (1.0, bp);
        const int ms = (int) std::fmod (sec * 1000.0, 1000.0), s = (int) sec % 60, mnt = (int) (sec / 60) % 60, hr = (int) (sec / 3600);
        return juce::String (hr) + ":" + juce::String (mnt).paddedLeft ('0', 2) + ":" + juce::String (s).paddedLeft ('0', 2) + "." + juce::String (ms).paddedLeft ('0', 3);
    }
    juce::String fmtBars (double beats) const
    {
        const double bpb = juce::jmax (1.0, host.beatsPerBar()); const double b = juce::jmax (0.0, beats);
        const int bar = (int) (b / bpb) + 1, bt = (int) std::fmod (b, bpb) + 1, tick = (int) (std::fmod (b, 1.0) * 4) + 1;
        return juce::String (bar) + "." + juce::String (bt) + "." + juce::String (tick);
    }
    juce::String fmt (double beats) const { return timeFmt ? fmtTime (beats) : fmtBars (beats); }
    void sync()
    {
        aqB.setToggleState (host.isAQ(), juce::dontSendNotification);
        cycB.setToggleState (host.isCycle(), juce::dontSendNotification);
        playB.setToggleState (host.isPlaying(), juce::dontSendNotification);
        recB.setToggleState (host.isRecording(), juce::dontSendNotification);
        clickB.setToggleState (host.isClick(), juce::dontSendNotification);
        syncB.setToggleState (host.isSync(), juce::dontSendNotification);
        lB.setButtonText ("L  " + fmt (host.leftBeats()));
        rB.setButtonText ("R  " + fmt (host.rightBeats()));
        posB.setButtonText (fmt (host.positionBeats()));
        bpmB.setButtonText (juce::String (host.bpm(), 3));
        sigB.setButtonText (host.meterName ? host.meterName() : juce::String ("4/4"));
    }
    void timerCallback() override { if (open) { sync(); repaint (meterR); } }
    void locMenu (bool left)
    {
        const double bpb = juce::jmax (1.0, host.beatsPerBar());
        const double cur = left ? host.leftBeats() : host.rightBeats();
        juce::PopupMenu m;
        m.addSectionHeader (left ? juce::String::fromUTF8 ("Chap lokator (L)") : juce::String::fromUTF8 ("O'ng lokator (R)"));
        m.addItem (1, juce::String::fromUTF8 ("Hozirgi joyni qo'yish"));
        m.addItem (2, juce::String::fromUTF8 ("+1 takt")); m.addItem (3, juce::String::fromUTF8 ("\xe2\x88\x92" "1 takt"));
        m.addItem (4, juce::String::fromUTF8 ("+4 takt")); m.addItem (5, juce::String::fromUTF8 ("\xe2\x88\x92" "4 takt"));
        if (left) m.addItem (6, juce::String::fromUTF8 ("Boshiga (0)"));
        m.addItem (7, juce::String::fromUTF8 ("Shu joyga o'tish"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (left ? &lB : &rB), [this, left, bpb, cur] (int r)
        {
            if (r <= 0) return;
            if (r == 7) { host.seekBeats (cur); return; }
            double v = cur;
            if (r == 1) v = std::round (host.positionBeats() / bpb) * bpb;   // taktga tekislanadi
            else if (r == 2) v += bpb; else if (r == 3) v -= bpb; else if (r == 4) v += 4 * bpb; else if (r == 5) v -= 4 * bpb; else if (r == 6) v = 0;
            v = juce::jmax (0.0, v);
            if (left) host.setLeft (juce::jmin (v, host.rightBeats() - bpb)); else host.setRight (juce::jmax (v, host.leftBeats() + bpb));
            sync();
        });
    }
    void bpmMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Tempo (BPM)");
        for (int b : { 70, 80, 85, 90, 95, 100, 105, 110, 115, 118, 120, 122, 124, 128, 130, 135, 140, 145, 150, 160, 170, 174 })
            m.addItem (b, juce::String (b), true, std::abs (host.bpm() - b) < 0.01);
        m.addSeparator();
        m.addItem (1, juce::String::fromUTF8 ("Aniq kiritish\xe2\x80\xa6"));
        m.addItem (2, juce::String::fromUTF8 ("\xc2\xbd (yarim)")); m.addItem (3, juce::String::fromUTF8 ("2\xc3\x97 (ikki barobar)"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&bpmB), [this] (int r)
        {
            if (r >= 30) host.setBpm (r);
            else if (r == 2) host.setBpm (juce::jmax (30.0, host.bpm() / 2));
            else if (r == 3) host.setBpm (juce::jmin (300.0, host.bpm() * 2));
            else if (r == 1)
            {
                auto* aw = new juce::AlertWindow ("Tempo", "BPM (30 - 300)", juce::MessageBoxIconType::NoIcon, this);
                aw->addTextEditor ("bpm", juce::String (host.bpm(), 2));
                aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey)); aw->addButton (juce::String::fromUTF8 ("Bekor"), 0);
                aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int res)
                {
                    if (res == 1) if (const double v = aw->getTextEditorContents ("bpm").getDoubleValue(); v >= 30 && v <= 300) host.setBpm (v);
                }), true);
            }
            sync();
        });
    }
    void tap()
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (! taps.empty() && now - taps.back() > 2.0) taps.clear();
        taps.push_back (now);
        if (taps.size() > 6) taps.erase (taps.begin());
        if (taps.size() >= 3)
        {
            const double avg = (taps.back() - taps.front()) / (double) (taps.size() - 1);
            if (avg > 0.15) host.setBpm (juce::jlimit (30.0, 300.0, std::round (600.0 / avg) / 10.0));
        }
        azgate::trackT ("tp_tap");
        sync();
    }
};
