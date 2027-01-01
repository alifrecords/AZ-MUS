// =============================================================================
//  AZ-LOOPS — interfeys (LOOPS tab). Dizayn o'lchami: 1240 × 1070
//  tepada: qidiruv, Metr va Ritm kutubxonasi (DRUM-SEQ bilan bir xil), moslash tugmalari
//  chapda: kutubxona bo'limlari, paketlar, kategoriyalar, janr
//  o'rtada: ro'yxat (BPM asl → joriy, tonallik, uslubga moslik %), pastda: pleyer (BELGILASH) va 8 loop treki
//  BELGILASH: to'lqin ustida kerakli bo'laklarni sichqoncha bilan belgilang — faqat ular chaladi, qolgani jim
//  ro'yxatdan loopni trek kartasiga sudrab tashlash mumkin
// =============================================================================
#pragma once
#include "AzLoops.h"

namespace azloops
{
using az::label; using az::caps; using az::U;

class LoopsView : public Component, public DragAndDropContainer, public DragAndDropTarget, private Timer, private ListBoxModel
{
public:
    static constexpr int designW = 1240, designH = 1070;
    std::function<void()> onBeatChanged;       // Metr / uslub o'zgardi — BEAT oynasi yangilansin
    std::function<String()> usageText;         // "DEMO: 3 / 10 ..." (protsessor beradi)

    LoopsView (Engine& e, az::AzBeatPlugin& p) : eng (e), plugin (p)
    {
        auto tb = [this] (TextButton& b, const String& t, bool toggle = false)
        {
            addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", 5.0f); b.setWantsKeyboardFocus (false);
            if (toggle) { b.setClickingTogglesState (true); b.setColour (TextButton::buttonOnColourId, Colour (0xff3ddcc8)); b.setColour (TextButton::textColourOnId, Colour (0xff101012)); }
        };
        addAndMakeVisible (search);
        search.setTextToShowWhenEmpty (U ("Qidiruv: nom, janr, teg..."), az::dim);
        search.setFont (az::font (13.0f)); search.setIndents (10, 7);
        search.onTextChange = [this] { refreshList(); };
        tb (refreshB, U ("Yangilash")); refreshB.onClick = [this] { eng.catalog->refresh(); };

        addAndMakeVisible (meterBox);
        for (int i = 0; i < az::beat::numMeters; ++i) meterBox.addItem (String (U ("Metr: ")) + az::beat::meters[i].name, i + 1);
        meterBox.setTooltip (U ("BEAT bilan bir xil metr: kataklar, sanoq va loop moslik bahosi shunga qarab o'zgaradi"));
        meterBox.onChange = [this]
        {
            azgate::track ("meter");
            plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT metr");
            plugin.setMeter (meterBox.getSelectedId() - 1, plugin.bars(), plugin.um());
            if (onBeatChanged) onBeatChanged();
            refreshList();
        };
        tb (styleB, U ("Ritm kutubxonasi \xe2\x96\xbe"));
        styleB.setColour (TextButton::buttonColourId, Colour (0xffffc04a).withAlpha (0.18f));
        styleB.setTooltip (U ("DRUM-SEQ uslubi: beat shu ritmga o'tadi, looplar ro'yxati unga moslab saralanadi"));
        styleB.onClick = [this] { showStyleMenu(); };

        tb (matchB, U ("USLUBGA MOS"), true); tb (halfB, U ("\xc2\xbd / 2\xc3\x97 AVTO"), true); tb (keyB, U ("TONALLIK \xe2\x86\x92 SYNTH"), true); tb (syncB, "SYNC", true);
        matchB.setTooltip (U ("Ro'yxat joriy uslub, tempo va metrga eng mos looplardan boshlanadi"));
        halfB.setTooltip (U ("Loop tempi beatdan ikki barobar farq qilsa — half / double-time qilib qo'yiladi (kam cho'ziladi, toza eshitiladi)"));
        keyB.setTooltip (U ("Tonalligi bor looplar AZ SYNTH tonalligiga o'tkaziladi"));
        syncB.setTooltip (U ("Tinglash ham BEAT tempi va takt boshiga sinxron"));
        matchB.onClick = [this] { eng.matchStyle = matchB.getToggleState(); refreshList(); };
        halfB.onClick  = [this] { eng.autoHalf = halfB.getToggleState(); refreshList(); };
        keyB.onClick   = [this] { eng.autoKey = keyB.getToggleState(); azgate::track ("loops_key"); refreshList(); };
        syncB.onClick  = [this] { eng.sync = syncB.getToggleState(); };

        addAndMakeVisible (genreBox); genreBox.onChange = [this] { refreshList(); };
        tb (freeB, U ("Faqat bepullar"), true); freeB.onClick = [this] { refreshList(); };

        list.setModel (this); list.setRowHeight (40);
        list.setColour (ListBox::backgroundColourId, Colour (0xff0b0a0d));
        list.setOutlineThickness (0);
        addAndMakeVisible (list);

        // pleyer
        tb (playB, U ("\xe2\x96\xb6  Tinglash")); playB.onClick = [this] { togglePlay(); };
        tb (addB, U ("+ TREKKA QO'SHISH")); addB.setColour (TextButton::buttonColourId, az::red.withAlpha (0.35f));
        addB.onClick = [this] { String err; if (! eng.addSelectedToLane (-1, err)) msg = err; else { msg = {}; stopPreview(); } repaint(); };
        for (auto* s : { &volS, &pitchS })
        {
            addAndMakeVisible (s); s->setSliderStyle (Slider::LinearHorizontal); s->setTextBoxStyle (Slider::TextBoxRight, false, 54, 18);
        }
        volS.setRange (-30, 6, 0.1); volS.setTextValueSuffix (" dB"); volS.setDoubleClickReturnValue (true, 0);
        volS.onValueChange = [this] { eng.previewDb = (float) volS.getValue(); };
        pitchS.setRange (-12, 12, 1); pitchS.setTextValueSuffix (" st"); pitchS.setDoubleClickReturnValue (true, 0);
        pitchS.onValueChange = [this] { eng.preview.semis = (int) pitchS.getValue(); };
        addAndMakeVisible (dragChip);
       #if AZ_MOBILE
        dragChip.setVisible (false);
       #endif
        dragChip.make = [this] (String& err) { return eng.exportPreview (err); };
        dragChip.onMsg = [this] (const String& m) { msg = m; repaint(); };
        // BELGILASH asboblari
        tb (maskB, U ("BELGI: ON"), true); maskB.setColour (TextButton::buttonOnColourId, Colours::white); maskB.setColour (TextButton::textColourOnId, Colour (0xff101012));
        maskB.setTooltip (U ("Belgilangan bo'laklar chaladi, belgilanmaganlari jim. O'chirsangiz \xe2\x80\x94 butun loop chaladi (belgilar saqlanadi)"));
        maskB.onClick = [this] { target().maskOn = maskB.getToggleState(); syncControls(); repaint(); };
        tb (clearMaskB, U ("Tozalash")); clearMaskB.onClick = [this] { target().clearMask(); repaint(); };
        tb (allMaskB, U ("Teskari")); allMaskB.setTooltip (U ("Belgilarni teskari qilish"));
        allMaskB.onClick = [this] { auto& t = target(); const int n = t.segCount(); for (int i = 0; i < n; ++i) t.mask[(size_t) i].store (t.mask[(size_t) i].load() ? 0 : 1); repaint(); };
        addAndMakeVisible (gridBox);
        gridBox.addItem ("Grid 1/4", 1); gridBox.addItem ("Grid 1/8", 2); gridBox.addItem ("Grid 1/16", 4); gridBox.addItem ("Grid 1/32", 8);
        gridBox.setTooltip (U ("Belgilash bo'laklari o'lchami (o'zgartirilsa belgilar tozalanadi)"));
        gridBox.onChange = [this] { auto& t = target(); if (t.segPerBeat.load() != gridBox.getSelectedId()) { t.segPerBeat = gridBox.getSelectedId(); t.clearMask(); } repaint(); };
        tb (repB, U ("\xe2\x9f\xb2 TAKROR"), true);
        repB.setColour (TextButton::buttonOnColourId, az::yellow); repB.setColour (TextButton::textColourOnId, Colour (0xff101012));
        repB.setTooltip (U ("TAKRORLASH: faqat belgilangan oraliq (birinchi va oxirgi belgi orasi) aylanib chaladi. Trekka qo'shilganda ham faqat shu oraliq qo'shiladi, DAW'ga sudralgan fayl ham shu uzunlikda"));
        repB.onClick = [this]
        {
            auto& t = target();
            if (repB.getToggleState() && ! t.hasMask()) { msg = U ("Avval to'lqin ustida takrorlanadigan joyni oq belgi bilan belgilang"); repB.setToggleState (false, dontSendNotification); repaint(); return; }
            t.repeat = repB.getToggleState(); if (t.repeat.load()) { t.maskOn = true; t.pos = 0; }
            azgate::trackT ("loops_repeat"); syncControls(); repaint();
        };
        tb (moveB, U ("\xe2\x87\x86 SURISH"), true);
        moveB.setTooltip (U ("SURISH: belgilangan bo'lakni sichqoncha bilan boshqa katakka sudrang (grid bo'yicha, takt va tempo sinxroni saqlanadi). "
                             "Bo'sh joydan sudrasangiz \xe2\x80\x94 barcha belgilanganlar birga suriladi. \xe2\x97\x80 \xe2\x96\xb6 \xe2\x80\x94 bir katakka"));
        moveB.onClick = [this] { azgate::trackT ("loops_move_mode"); repaint(); };
        tb (leftB, U ("\xe2\x97\x80")); tb (rightB, U ("\xe2\x96\xb6"));
        leftB.setTooltip (U ("Belgilangan bo'laklarni bir katak chapga")); rightB.setTooltip (U ("Belgilangan bo'laklarni bir katak o'ngga"));
        leftB.onClick = [this] { nudge (-1); }; rightB.onClick = [this] { nudge (1); };
        tb (resetMoveB, U ("Asl joyi")); resetMoveB.setTooltip (U ("Surilgan bo'laklarni asl joyiga qaytarish"));
        resetMoveB.onClick = [this] { restoreOriginal(); };
        tb (editPrevB, U ("\xe2\x86\xa9 Tinglash")); editPrevB.setTooltip (U ("Belgilashni tanlangan (tinglanayotgan) loopga qaytarish"));
        editPrevB.onClick = [this] { editTarget = -1; syncControls(); repaint(); };

        // treklar
        for (int i = 0; i < Engine::numLanes; ++i)
        {
            auto& L = lane[i];
            tb (L.m, "M", true); tb (L.s, "S", true); tb (L.x, String::fromUTF8 ("\xe2\x9c\x95")); tb (L.dn, "-"); tb (L.up, "+");
            tb (L.mk, U ("BELGI"), true); L.mk.setColour (TextButton::buttonOnColourId, Colours::white); L.mk.setColour (TextButton::textColourOnId, Colour (0xff101012));
            L.mk.setTooltip (U ("Shu trekdagi belgilar: yoniq \xe2\x80\x94 faqat belgilangan joylar chaladi. Kartani bossangiz belgilarni tahrirlaysiz"));
            L.mk.onClick = [this, i] { eng.lanes[i].maskOn = lane[i].mk.getToggleState(); repaint(); };
            tb (L.fx, "FX"); L.fx.setTooltip (U ("Effect: Saturation, Doubler, Chorus, Phaser, Delay, Reverb (AZ SYNTH bilan bir xil, tayyor sozlamalar)"));
            L.fx.onClick = [this, i] { showFx (fxLane == i ? -1 : i); };
            L.m.setColour (TextButton::buttonOnColourId, az::yellow); L.s.setColour (TextButton::buttonOnColourId, az::green);
            L.m.onClick = [this, i] { eng.lanes[i].mute = lane[i].m.getToggleState(); };
            L.s.onClick = [this, i] { eng.lanes[i].solo = lane[i].s.getToggleState(); };
            L.x.onClick = [this, i] { if (editTarget == i) editTarget = -1; if (fxLane == i) showFx (-1); eng.clearLane (i); };
            L.dn.onClick = [this, i] { eng.lanes[i].semis = jmax (-12, eng.lanes[i].semis - 1); repaint(); };
            L.up.onClick = [this, i] { eng.lanes[i].semis = jmin (12, eng.lanes[i].semis + 1); repaint(); };
            addAndMakeVisible (L.g); L.g.setSliderStyle (Slider::LinearHorizontal); L.g.setTextBoxStyle (Slider::TextBoxRight, false, 50, 18);
            L.g.setRange (-30, 6, 0.1); L.g.setTextValueSuffix (" dB"); L.g.setDoubleClickReturnValue (true, 0);
            L.g.onValueChange = [this, i] { eng.lanes[i].gainDb = (float) lane[i].g.getValue(); };
        }
        // EFFECT oynasi (loop trekida)
        addChildComponent (fxPanel);
        fxPanel.get = [this] { return fxLane >= 0 ? eng.lanes[fxLane].getFx() : az::synth::FxParams(); };
        fxPanel.set = [this] (const az::synth::FxParams& p, const String& pn) { if (fxLane >= 0) { eng.lanes[fxLane].setFx (p, pn); azgate::trackT ("loops_fx"); syncControls(); } };
        fxPanel.presetName = [this] { return fxLane >= 0 ? eng.lanes[fxLane].fxPreset : String(); };
        fxPanel.trackName = [this] { return fxLane >= 0 ? "LOOP " + String (fxLane + 1) + String::fromUTF8 (" \xc2\xb7 ") + eng.lanes[fxLane].item.name : String(); };
        fxPanel.onClose = [this] { showFx (-1); };
        fxPanel.setAlwaysOnTop (true);
        eng.changed = [safe = Component::SafePointer<LoopsView> (this)] { if (auto* v = safe.getComponent()) { v->syncControls(); v->refreshList(); } };
        setSize (designW, designH);
        if (eng.catalog->getItems().isEmpty() || ! eng.catalog->isLoading()) eng.catalog->refresh();
        syncControls(); refreshList();
        startTimerHz (12);
    }
    ~LoopsView() override { eng.changed = nullptr; list.setModel (nullptr); }

    void refreshAll() { syncControls(); refreshList(); }

    void resized() override
    {
        search.setBounds (232, 14, 420, 30);
        refreshB.setBounds (660, 14, 96, 30);
        int x = 232; const int y = 56;
        meterBox.setBounds (x, y, 180, 28); x += 186;
        styleB.setBounds (x, y, 170, 28);
        x = designW - 16 - (108 + 100 + 138 + 58 + 18);
        for (auto* b : { &matchB, &halfB, &keyB, &syncB }) { const int w = b == &syncB ? 58 : b == &keyB ? 138 : b == &halfB ? 100 : 108; b->setBounds (x, y, w, 28); x += w + 6; }
        // chap panel
        layoutSide();
        list.setBounds (232, 124, designW - 248, 432);
        // pleyer
        playB.setBounds (232, 668, 120, 30);
        addB.setBounds (360, 668, 160, 30);
        volS.setBounds (600, 670, 210, 26);
        pitchS.setBounds (870, 670, 190, 26);
        dragChip.setBounds (1076, 664, 148, 38);
        fxPanel.setBounds (232, 96, designW - 248, 640);
        {
            auto w = waveRect().toNearestInt();
            int bx = w.getRight() - 6;
            for (Component* c : { (Component*) &clearMaskB, (Component*) &allMaskB, (Component*) &gridBox, (Component*) &maskB, (Component*) &resetMoveB, (Component*) &rightB, (Component*) &leftB, (Component*) &moveB, (Component*) &repB, (Component*) &editPrevB })
            {
                const int cw = c == &repB ? 76 : c == &clearMaskB ? 76 : c == &allMaskB ? 58 : c == &gridBox ? 86 : c == &maskB ? 78 : c == &moveB ? 74 : c == &leftB || c == &rightB ? 22 : c == &resetMoveB ? 62 : 86;
                bx -= cw; c->setBounds (bx, w.getY() + 4, cw, 18); bx -= 4;
            }
        }
        // treklar
        const int lw = (int) laneRect (0).getWidth();
        for (int i = 0; i < Engine::numLanes; ++i)
        {
            auto r = laneRect (i).toNearestInt();
            auto& L = lane[i];
            L.x.setBounds (r.getRight() - 30, r.getY() + 8, 22, 20);
            L.mk.setBounds (r.getRight() - 140, r.getY() + 8, 50, 20);
            L.fx.setBounds (r.getRight() - 176, r.getY() + 8, 32, 20);
            L.s.setBounds (r.getRight() - 58, r.getY() + 8, 24, 20);
            L.m.setBounds (r.getRight() - 86, r.getY() + 8, 24, 20);
            L.g.setBounds (r.getX() + 10, r.getBottom() - 34, lw - 96, 24);
            L.dn.setBounds (r.getRight() - 78, r.getBottom() - 32, 22, 20);
            L.up.setBounds (r.getRight() - 30, r.getBottom() - 32, 22, 20);
        }
    }
    void paint (Graphics& g) override
    {
        g.fillAll (az::bg0);
        // sarlavha
        g.setColour (Colour (0xff3ddcc8)); g.fillRoundedRectangle (16, 14, 30, 30, 8);
        label (g, "AZ", { 16, 14, 30, 30 }, 12, Colour (0xff101012), Justification::centred, 800);
        label (g, "AZ-LOOPS", { 54, 12, 170, 18 }, 15, az::text, Justification::centredLeft, 800);
        label (g, (eng.catalog->isScanning() ? U ("Papka skanerlanmoqda\xe2\x80\xa6") : eng.catalog->getStatus()), { 54, 30, 170, 14 }, 9, az::dim, Justification::centredLeft, 500);
        label (g, usageText ? usageText() : String(), { 770, 14, (float) designW - 786, 30 }, 10.5f, Colour (0xff8ab4ff), Justification::centredRight, 600);
        // moslash qatori
        const auto ctx = context();
        const auto sn = plugin.state["styleName"].toString();
        label (g, (sn.isNotEmpty() ? sn : U ("Uslub tanlanmagan")) + String::fromUTF8 ("  \xc2\xb7  ") + String (ctx.bpm, 1) + " BPM" + (ctx.triplet ? U ("  \xc2\xb7  triol his") : String()),
               { 594, 56, (float) matchB.getX() - 600, 28 }, 10, az::yellow, Justification::centredLeft, 600);
        // chap panel fon
        az::panel (g, { 12, 56, 208, (float) designH - 68 });
        caps (g, U ("KUTUBXONA"), { 24, 64, 180, 12 }, 8.5f);
        caps (g, U ("JANR"), { 24, (float) genreBox.getY() - 16, 180, 12 }, 8.5f);
        for (auto* l : sideLabels) caps (g, l->title, l->r, 8.5f);
        // ro'yxat sarlavhasi
        auto hdr = Rectangle<float> (232, 100, (float) designW - 248, 20);
        caps (g, U ("NOMI"), hdr.withTrimmedLeft (52).withWidth (300), 8, az::dim2);
        caps (g, "BPM", { hdr.getX() + colBpm, hdr.getY(), 150, 20 }, 8, az::dim2);
        caps (g, U ("TON"), { hdr.getX() + colKey, hdr.getY(), 90, 20 }, 8, az::dim2);
        caps (g, U ("USLUBGA MOS"), { hdr.getX() + colMatch, hdr.getY(), 120, 20 }, 8, az::dim2);
        caps (g, String (filtered.size()) + " ta", hdr.withTrimmedRight (8), 8, az::dim2, Justification::centredRight);
        paintPlayer (g);
        paintLanes (g);
    }

private:
    // ---------------------------------------------------------------- holat
    StyleCtx context() const
    {
        StyleCtx c;
        c.bpm = eng.curBpm.load();
        const int m = jlimit (0, az::beat::numMeters - 1, (int) plugin.state.getProperty ("meter", 0));
        c.triplet = az::beat::meters[m].sub == 3 || m == 2 || m == 6 || (int) plugin.state.getProperty ("grooveType", 0) == 1;
        c.styleName = plugin.state["styleName"].toString();
        if (eng.synthKey) eng.synthKey (c.synthKey, c.synthMinor);
        return c;
    }
    void syncControls()
    {
        meterBox.setSelectedId ((int) plugin.state.getProperty ("meter", 0) + 1, dontSendNotification);
        matchB.setToggleState (eng.matchStyle.load(), dontSendNotification); halfB.setToggleState (eng.autoHalf.load(), dontSendNotification);
        keyB.setToggleState (eng.autoKey.load(), dontSendNotification); syncB.setToggleState (eng.sync.load(), dontSendNotification);
        volS.setValue (eng.previewDb.load(), dontSendNotification); pitchS.setValue (eng.preview.semis, dontSendNotification);
        for (int i = 0; i < Engine::numLanes; ++i)
        {
            auto& l = eng.lanes[i]; auto& L = lane[i];
            L.m.setToggleState (l.mute.load(), dontSendNotification); L.s.setToggleState (l.solo.load(), dontSendNotification);
            L.g.setValue (l.gainDb.load(), dontSendNotification);
            L.mk.setToggleState (l.maskOn.load(), dontSendNotification);
            {
                const bool on = eng.lanes[i].getFx().any();
                L.fx.setColour (TextButton::buttonColourId, on ? Colour (0xff3bc9b0).withAlpha (0.55f) : Colours::white.withAlpha (0.06f));
            }
            for (Component* c : { (Component*) &L.m, (Component*) &L.s, (Component*) &L.x, (Component*) &L.g, (Component*) &L.dn, (Component*) &L.up, (Component*) &L.mk, (Component*) &L.fx }) c->setEnabled (l.has);
        }
        playB.setButtonText (eng.previewPlaying.load() ? U ("\xe2\x96\xa0  To'xtatish") : U ("\xe2\x96\xb6  Tinglash"));
        if (editTarget >= 0 && ! eng.lanes[editTarget].has) editTarget = -1;
        auto& t = target();
        maskB.setToggleState (t.maskOn.load(), dontSendNotification); maskB.setButtonText (t.maskOn.load() ? U ("BELGI: ON") : U ("BELGI: OFF"));
        gridBox.setSelectedId (t.segPerBeat.load(), dontSendNotification);
        editPrevB.setVisible (editTarget >= 0);
        repB.setToggleState (t.repeat.load(), dontSendNotification);
    }
    // trekka qo'shilganda ro'yxatdagi tinglash to'xtaydi (trekdagi loop bilan ustma-ust chalinmasin)
    void stopPreview() { if (eng.previewPlaying.load()) { eng.previewPlaying = false; syncControls(); } }
    void togglePlay()
    {
        if (! eng.preview.has) return;
        eng.previewPlaying = ! eng.previewPlaying.load();
        if (eng.previewPlaying.load()) { eng.preview.pos = 0; azgate::trackT ("loops_play"); }
        syncControls();
    }

    // ---------------------------------------------------------------- chap panel
    struct Entry { int kind; String value, label; };   // 0 — doimiy, 1 — paket, 2 — kategoriya, 3 — o'z papkam, 4 — papka qo'shish
    struct SideLabel { String title; Rectangle<float> r; };
    std::vector<Entry> entries; OwnedArray<TextButton> sideB; OwnedArray<SideLabel> sideLabels; String sideSig; int catIdx = 0;
    void rebuildSide()
    {
        std::vector<Entry> e;
        const char* fixed[] = { "Hammasi", "Yangi", "Bepul namunalar", "Eng yaxshilar" };
        for (int i = 0; i < 4; ++i) e.push_back ({ 0, String (i), U (fixed[i]) });
        for (auto& pk : eng.catalog->getPacks()) e.push_back ({ 1, pk.id, pk.name });
        for (auto& c : eng.catalog->categories()) e.push_back ({ 2, c, c });
        for (auto& d : eng.catalog->getUserDirs()) e.push_back ({ 3, d, File (d).getFileName() });
        e.push_back ({ 4, {}, U ("+ Papka qo'shish\xe2\x80\xa6") });
        String sig; for (auto& x : e) sig << x.kind << ":" << x.value << "|";
        if (sig == sideSig) return;
        const auto prev = isPositiveAndBelow (catIdx, (int) entries.size()) ? entries[(size_t) catIdx] : Entry { 0, "0", {} };
        sideSig = sig; entries = e; sideB.clear(); catIdx = 0;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].kind == prev.kind && entries[i].value == prev.value) catIdx = (int) i;
            auto* b = sideB.add (new TextButton (entries[i].label));
            b->getProperties().set ("radius", 4.0f); b->setWantsKeyboardFocus (false);
            b->setColour (TextButton::buttonOnColourId, Colour (0xff3ddcc8).withAlpha (0.35f));
            if (entries[i].kind == 4) { b->onClick = [this] { chooseUserFolder(); }; b->setTooltip (U ("Kompyuter yoki telefondagi ovozlar / samplelar papkasini tanlang \xe2\x80\x94 ichidagi looplar shu ro'yxatda ko'rinadi va BEAT tempi, uslubi va tonalligiga moslashadi")); addAndMakeVisible (b); continue; }
            if (entries[i].kind == 3) b->setTooltip (entries[i].value + U ("\n(o'ng tugma \xe2\x80\x94 yangilash / olib tashlash)"));
            b->onClick = [this, i]
            {
                if (entries[i].kind == 3 && ModifierKeys::currentModifiers.isPopupMenu()) { userFolderMenu (entries[i].value); return; }
                catIdx = (int) i; for (int k = 0; k < sideB.size(); ++k) sideB[k]->setToggleState (k == catIdx, dontSendNotification); refreshList();
            };
            addAndMakeVisible (b);
        }
        for (int k = 0; k < sideB.size(); ++k) sideB[k]->setToggleState (k == catIdx, dontSendNotification);
        layoutSide();
    }
    void layoutSide()
    {
        sideLabels.clear();
        float y = 80; int lastKind = 0;
        for (int i = 0; i < sideB.size(); ++i)
        {
            const int kind = entries[(size_t) i].kind;
            if (kind != lastKind)
            {
                y += 8;
                if (kind != 4 || lastKind != 3)
                    sideLabels.add (new SideLabel { kind == 1 ? U ("SAMPLE PACK'LAR") : kind == 2 ? U ("KATEGORIYALAR") : U ("MENING PAPKALARIM"), { 24, y, 180, 12 } });
                y += 16; lastKind = kind;
            }
            sideB[i]->setBounds (20, (int) y, 192, 24); y += 27;
        }
        y += 22;
        genreBox.setBounds (20, (int) y, 192, 26); y += 32;
        freeB.setBounds (20, (int) y, 192, 26);
        repaint();
    }

    // ---- o'z papkam: tanlash, yangilash, olib tashlash
    std::unique_ptr<FileChooser> folderChooser;
    void chooseUserFolder()
    {
        if (! azgate::allow ("loops_user")) { msg = U ("O'z papkangiz bilan ishlash \xe2\x80\x94 faqat PRO tarifda"); repaint(); return; }
        azgate::track ("loops_user_folder");
       #if JUCE_ANDROID || JUCE_IOS
        // telefonda: fayllar tanlanadi va ilova ichidagi "Mening fayllarim" papkasiga nusxalanadi
        folderChooser = std::make_unique<FileChooser> (U ("Loop va samplelarni tanlang"), File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        folderChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems,
                                    [this] (const FileChooser& fc)
        {
            auto dir = azloops::baseDir().getChildFile ("Mening fayllarim"); dir.createDirectory();
            int n = 0;
            for (auto& u : fc.getURLResults())
            {
                auto nm = File::createLegalFileName (URL::removeEscapeChars (u.toString (false).fromLastOccurrenceOf ("/", false, false)));
                if (nm.isEmpty()) nm = "sample" + String (n) + ".wav";
                if (auto in = u.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress)))
                {
                    auto f = dir.getNonexistentChildFile (nm.upToLastOccurrenceOf (".", false, false), nm.fromLastOccurrenceOf (".", true, false), false);
                    FileOutputStream out (f); if (out.openedOk()) { out.writeFromInputStream (*in, -1); ++n; }
                }
            }
            if (n > 0) { if (eng.catalog->getUserDirs().contains (dir.getFullPathName())) eng.catalog->scanDir (dir); else eng.catalog->addUserDir (dir); }
        });
       #else
        folderChooser = std::make_unique<FileChooser> (U ("Ovozlar / samplelar papkasini tanlang"), File::getSpecialLocation (File::userMusicDirectory));
        folderChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                                    [this] (const FileChooser& fc) { const auto d = fc.getResult(); if (d.isDirectory()) eng.catalog->addUserDir (d); });
       #endif
    }
    void userFolderMenu (const String& path)
    {
        PopupMenu m; m.addSectionHeader (File (path).getFileName());
        m.addItem (1, U ("Qayta skanerlash (yangi fayllar)"));
        m.addItem (2, U ("Ro'yxatdan olib tashlash (fayllar o'chmaydi)"));
        m.showMenuAsync ({}, [this, path] (int r)
        {
            if (r == 1) eng.catalog->scanDir (File (path));
            if (r == 2) { eng.catalog->removeUserDir (path); catIdx = 0; }
        });
    }
    // ---------------------------------------------------------------- ro'yxat
    struct Row { Item it; float score = 0, feel = -1; double mul = 1; bool cached = false; };
    std::vector<Row> filtered;
    static constexpr float colBpm = 470, colKey = 640, colMatch = 760;
    void refreshList()
    {
        rebuildSide();
        auto items = eng.catalog->getItems();
        // janrlar
        {
            auto gs = eng.catalog->genres(); const auto curG = genreBox.getText();
            genreBox.clear (dontSendNotification); genreBox.addItem (U ("Barcha janrlar"), 1);
            for (int i = 0; i < gs.size(); ++i) genreBox.addItem (gs[i], i + 2);
            const int gi = gs.indexOf (curG); genreBox.setSelectedId (gi >= 0 ? gi + 2 : 1, dontSendNotification);
        }
        const Entry cur = isPositiveAndBelow (catIdx, (int) entries.size()) ? entries[(size_t) catIdx] : Entry { 0, "0", {} };
        const int fixedIdx = cur.kind == 0 ? cur.value.getIntValue() : -1;
        const auto q = search.getText().trim().toLowerCase();
        const auto ctx = context();
        std::vector<Row> rows;
        for (auto& it : items)
        {
            if (fixedIdx == 1 && ! it.isNew) continue;
            if (fixedIdx == 2 && ! it.isFree) continue;
            if (fixedIdx == 3 && ! it.isDemo) continue;
            if (cur.kind == 1 && it.pack != cur.value) continue;
            if (cur.kind == 2 && it.category != cur.value) continue;
            if (cur.kind == 3 && it.pack != "user:" + cur.value) continue;
            if (genreBox.getSelectedId() > 1 && it.genre != genreBox.getText()) continue;
            if (freeB.getToggleState() && ! it.isFree) continue;
            if (q.isNotEmpty() && ! (it.name + " " + it.genre + " " + it.category + " " + it.key + " " + it.tags.joinIntoString (" ")).toLowerCase().contains (q)) continue;
            Row r; r.it = it; r.feel = eng.catalog->feel (it.id);
            r.score = matchScore (it, r.feel, ctx, eng.autoHalf.load());
            r.mul = bestMul (it.bpm, ctx.bpm, eng.autoHalf.load());
            r.cached = eng.catalog->isCached (it);
            rows.push_back (r);
        }
        if (eng.matchStyle.load()) std::stable_sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.score > b.score + 1e-4f; });
        filtered = rows;
        list.updateContent(); list.repaint();
        lastCtx = ctx.bpm * 1000 + (ctx.triplet ? 1 : 0) + ctx.styleName.hashCode() % 997 + (ctx.synthKey + 1) * 7;
        repaint();
    }
    int getNumRows() override { return (int) filtered.size(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, (int) filtered.size())) return;
        const auto& r = filtered[(size_t) row]; const auto& it = r.it;
        const bool isSel = eng.preview.has && eng.preview.item.id == it.id;
        g.setColour (isSel ? Colour (0xff3ddcc8).withAlpha (0.12f) : row % 2 ? Colours::white.withAlpha (0.015f) : Colours::transparentBlack);
        g.fillRect (0, 0, w, h);
        if (isSel || selected) { g.setColour (Colour (0xff3ddcc8)); g.fillRect (0, 0, 3, h); }
        // ▶
        auto pb = Rectangle<float> (12, (h - 26) * 0.5f, 26, 26);
        g.setColour (Colours::white.withAlpha (0.08f)); g.fillEllipse (pb);
        const bool playing = isSel && eng.previewPlaying.load();
        label (g, playing ? String::fromUTF8 ("\xe2\x96\xa0") : String::fromUTF8 ("\xe2\x96\xb6"), pb, 10, az::text, Justification::centred, 700);
        label (g, it.name, { 52, 4, 400, 18 }, 12, az::text, Justification::centredLeft, 600);
        String sub = it.category;
        if (it.bars > 0) sub << String::fromUTF8 ("  \xc2\xb7  ") << it.bars << U (" takt");
        if (it.genre.isNotEmpty()) sub << String::fromUTF8 ("  \xc2\xb7  ") << it.genre;
        if (r.feel >= 0) sub << String::fromUTF8 ("  \xc2\xb7  ") << (r.feel > 0.55f ? U ("triol his") : U ("to'g'ri his"));
        sub << String::fromUTF8 ("  \xc2\xb7  ") << (r.cached ? U ("yuklangan") : U ("onlayn"));
        label (g, sub, { 52, 21, 410, 14 }, 9, az::dim, Justification::centredLeft, 500);
        // BPM: asl -> joriy
        if (it.isLoop())
        {
            String b = String (roundToInt (it.bpm));
            const double tgt = eng.curBpm.load();
            b << String::fromUTF8 (" \xe2\x86\x92 ") << String (tgt, tgt == std::floor (tgt) ? 0 : 1);
            if (r.mul != 1.0) b << (r.mul > 1 ? String::fromUTF8 ("  (2\xc3\x97)") : String::fromUTF8 ("  (\xc2\xbd)"));
            label (g, b, { colBpm, 0, 160, (float) h }, 10.5f, az::silver, Justification::centredLeft, 600);
        }
        else label (g, "one-shot", { colBpm, 0, 160, (float) h }, 10, az::dim2, Justification::centredLeft, 500);
        // tonallik
        if (it.key.isNotEmpty())
        {
            int k = -1; bool mi = true; if (eng.synthKey) eng.synthKey (k, mi);
            const int sh = eng.autoKey.load() ? keyShiftTo (it.key, k, mi) : 0;
            label (g, sh != 0 ? it.key + String::fromUTF8 (" \xe2\x86\x92 ") + transposeKey (it.key, sh) : it.key, { colKey, 0, 110, (float) h }, 10.5f, az::silver, Justification::centredLeft, 600);
        }
        else label (g, String::fromUTF8 ("\xe2\x80\x94"), { colKey, 0, 110, (float) h }, 10.5f, az::dim2, Justification::centredLeft, 500);
        // moslik
        auto mb = Rectangle<float> (colMatch, h * 0.5f - 4, 90, 8);
        g.setColour (Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (mb, 4);
        const auto mc = r.score > 0.75f ? az::green : r.score > 0.45f ? az::yellow : az::red;
        g.setColour (mc.withAlpha (0.85f)); g.fillRoundedRectangle (mb.withWidth (mb.getWidth() * r.score), 4);
        label (g, String (roundToInt (r.score * 100)) + "%", { colMatch + 96, 0, 40, (float) h }, 10, mc, Justification::centredLeft, 700);
        // belgilar
        float bx = (float) w - 12;
        auto badge = [&] (const String& t, Colour c)
        {
            const float bw = 12 + t.length() * 6.2f; bx -= bw;
            auto rr = Rectangle<float> (bx, h * 0.5f - 9, bw, 18);
            g.setColour (c.withAlpha (0.18f)); g.fillRoundedRectangle (rr, 4);
            label (g, t, rr, 8.5f, c, Justification::centred, 800); bx -= 6;
        };
        if (it.id.startsWith ("user:")) badge (azgate::pro.load() ? "MENIKI" : "PRO", azgate::pro.load() ? Colour (0xff8ab4ff) : az::yellow);
        else if (it.isFree) badge ("BEPUL", az::green);
        else if (it.isEarly) badge ("PRO", az::yellow);
        if (it.isNew) badge ("YANGI", Colour (0xff3ddcc8));
        if (eng.lanes[0].item.id == it.id || eng.lanes[1].item.id == it.id || eng.lanes[2].item.id == it.id || eng.lanes[3].item.id == it.id) badge ("TREKDA", Colour (0xff8ab4ff));
    }
    void listBoxItemClicked (int row, const MouseEvent& e) override
    {
        if (! isPositiveAndBelow (row, (int) filtered.size())) return;
        const auto& it = filtered[(size_t) row].it;
        if (eng.preview.has && eng.preview.item.id == it.id && e.x < 44) { togglePlay(); return; }
        if (! (eng.preview.has && eng.preview.item.id == it.id)) { eng.previewPlaying = false; eng.select (it, true); pitchS.setValue (0, dontSendNotification); }
        azgate::trackT ("loops_select");
        msg = {};
        syncControls(); list.repaint();
    }
    void listBoxItemDoubleClicked (int row, const MouseEvent&) override
    {
        if (! isPositiveAndBelow (row, (int) filtered.size())) return;
        String err; if (! eng.addSelectedToLane (-1, err)) msg = err; else stopPreview();
        repaint();
    }

    // ---------------------------------------------------------------- pleyer va treklar
    Rectangle<float> waveRect() const { return { 232, 566, (float) designW - 248, 92 }; }
    Rectangle<float> laneRect (int i) const
    {
        const float lw = (designW - 248 - 3 * 10) / 4.0f;
        return { 232 + (i % 4) * (lw + 10), 726.0f + (i / 4) * 170.0f, lw, 160 };
    }
    Slot& target() { return eng.slot (editTarget); }
    int segAt (Point<float> p)
    {
        auto& t = target(); const int n = t.segCount(); if (n <= 0) return -1;
        const auto inner = waveInner();
        ignoreUnused (inner);
        return jlimit (0, n - 1, (int) (fracAt (p.x) * n));
    }
    Rectangle<float> waveInner() const { return waveRect().reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (8); }
    void mouseDown (const MouseEvent& e) override
    {
        const auto p = e.position;
        if (wZoom > 1.0 && overviewRect().expanded (0, 4).contains (p))
        {   // sariq oyna: bosib / sudrab ko'rinadigan joyni tanlash, ikki marta — to'liq ko'rinish
            if (e.getNumberOfClicks() >= 2) { wZoom = 1.0; wStart = 0; repaint(); return; }
            ovDrag = true; const auto ov = overviewRect();
            wStart = (p.x - ov.getX()) / ov.getWidth() - 0.5 / wZoom; clampView(); repaint(); return;
        }
        if (waveInner().contains (p) && target().has && target().beats > 0)
        {   // bo'lakni belgilash / belgini olib tashlash (sudrab bir nechtasini)
            const int sg = segAt (p); if (sg < 0) return;
            if (moveB.getToggleState())
            {   // SURISH: belgilangan blokni (yoki bo'sh joydan — hammasini) sudrash
                auto& t = target(); if (! t.hasMask()) return;
                snapshotMove(); moving = true; mvStart = sg; mvDelta = 0;
                if (t.mask[(size_t) sg].load())
                {
                    mvA = sg; mvB = sg; const int n = t.segCount();
                    while (mvA > 0 && t.mask[(size_t) mvA - 1].load()) --mvA;
                    while (mvB + 1 < n && t.mask[(size_t) mvB + 1].load()) ++mvB;
                }
                else { mvA = 1; mvB = 0; }   // hammasi
                if (! t.maskOn.load()) { t.maskOn = true; syncControls(); }
                return;
            }
            paintVal = target().mask[(size_t) sg].load() ? 0 : 1;
            target().mask[(size_t) sg].store ((uint8_t) paintVal); lastSeg = sg;
            if (! target().maskOn.load()) { target().maskOn = true; syncControls(); }
            azgate::trackT ("loops_mask");
            repaint(); return;
        }
        for (int i = 0; i < Engine::numLanes; ++i)
            if (laneRect (i).contains (p) && eng.lanes[i].has) { editTarget = i; syncControls(); repaint(); return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (ovDrag) { const auto ov = overviewRect(); wStart = (e.position.x - ov.getX()) / ov.getWidth() - 0.5 / wZoom; clampView(); repaint(); return; }
        if (moving)
        {
            const int sg = segAt (e.position); if (sg < 0) return;
            const int d = sg - mvStart;
            if (d != mvDelta) { mvDelta = d; target().moveMarked (mvMask, mvSrc, mvA, mvB, d); repaint(); }
            return;
        }
        if (paintVal < 0) return;
        const int sg = segAt (e.position); if (sg < 0) return;
        for (int k = jmin (sg, lastSeg); k <= jmax (sg, lastSeg); ++k) target().mask[(size_t) k].store ((uint8_t) paintVal);
        lastSeg = sg; repaint();
    }
    void mouseUp (const MouseEvent&) override { ovDrag = false; paintVal = -1; if (moving && mvDelta != 0) azgate::trackT ("loops_move"); moving = false; }
    // ro'yxatdan sudrab tashlash
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("azloop:"); }
    void itemDragMove (const SourceDetails& d) override { dropLane = -1; for (int i = 0; i < Engine::numLanes; ++i) if (laneRect (i).contains (d.localPosition.toFloat())) dropLane = i; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropLane = -1; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        const auto id = d.description.toString().fromFirstOccurrenceOf ("azloop:", false, false);
        int ln = -1; for (int i = 0; i < Engine::numLanes; ++i) if (laneRect (i).contains (d.localPosition.toFloat())) ln = i;
        dropLane = -1;
        Item it; if (! eng.catalog->find (id, it)) return;
        String err; if (! eng.addItemToLane (it, ln, err)) msg = err; else { msg = {}; stopPreview(); }
        syncControls(); repaint();
    }
    var getDragSourceDescription (const SparseSet<int>& rows) override
    {
        if (rows.isEmpty() || ! isPositiveAndBelow (rows[0], (int) filtered.size())) return {};
        return "azloop:" + filtered[(size_t) rows[0]].it.id;
    }
    void paintPlayer (Graphics& g)
    {
        auto wr = waveRect();
        g.setColour (Colour (0xff09080b)); g.fillRoundedRectangle (wr, 6);
        g.setColour (Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (wr.reduced (0.5f), 6, 1.0f);
        auto& T = target();
        if (! T.has) { caps (g, U ("LOOP TANLANG \xe2\x80\x94 RO'YXATDAN BOSING (IKKI MARTA YOKI SUDRAB: TREKKA)"), wr, 9.5f, az::dim2, Justification::centred); }
        else
        {
            const int pts = jmin (16000, 600 * (int) std::ceil (wZoom));
            const String wid = String (editTarget) + T.item.id + String (T.renderedBpm) + String (T.renderedSemis) + "|" + String (pts);
            if (wavePeaks.empty() || waveId != wid) { wavePeaks = eng.peaks (T, pts); waveId = wid; }
            const auto inner = waveInner();
            g.saveState(); g.reduceClipRegion (inner.toNearestInt().expanded (0, 3));
            const int n = (int) wavePeaks.size() / 2;
            const float pos = editTarget < 0 ? (eng.previewPlaying.load() ? eng.previewPos.load() : -1.0f) : lanePos (editTarget);
            const int i0 = jmax (0, (int) (wStart * n) - 1), i1 = jmin (n, (int) ((wStart + 1.0 / wZoom) * n) + 2);
            const float colW = inner.getWidth() * (float) wZoom / (float) jmax (1, n);
            for (int i = i0; i < i1; ++i)
            {
                const float x = xOfFrac ((double) i / jmax (1, n));
                int ii = i;
                if (const int ns = T.segCount(); ns > 0 && T.maskOn.load() && T.remapped())
                {   // surilgan bo'laklar to'lqinda ham yangi joyida ko'rinadi
                    const double cw = (double) n / ns; const int seg = jlimit (0, ns - 1, (int) (i / cw)), s2 = T.srcOf (seg);
                    ii = jlimit (0, n - 1, (int) (s2 * cw + (i - seg * cw)));
                }
                const float lo = wavePeaks[(size_t) ii * 2], hi = wavePeaks[(size_t) ii * 2 + 1];
                const bool played = pos >= 0 && (float) i / n < pos;
                g.setColour ((played ? Colour (0xff3ddcc8) : Colour (0xff3ddcc8).withAlpha (0.45f)));
                g.fillRect (x, inner.getCentreY() - hi * inner.getHeight() * 0.5f, jmax (1.0f, colW - 0.4f), jmax (1.0f, (hi - lo) * inner.getHeight() * 0.5f));
            }
            // BELGILASH: bo'laklar
            if (const int ns = T.segCount(); ns > 0)
            {
                const bool any = T.hasMask(), on = T.maskOn.load();
                const float sw = inner.getWidth() * (float) wZoom / ns;
                int ra = -1, rb = -1; const bool rep2 = T.repeating (ra, rb);
                for (int k = 0; k < ns; ++k)
                {
                    auto sr = Rectangle<float> (xOfFrac ((double) k / ns), inner.getY(), sw, inner.getHeight());
                    if (sr.getRight() < inner.getX() - 2 || sr.getX() > inner.getRight() + 2) continue;
                    if (rep2 && k >= ra && k <= rb) { g.setColour (az::yellow.withAlpha (0.10f)); g.fillRect (sr); }   // takrorlanadigan oraliq
                    const bool m = T.mask[(size_t) k].load();
                    if (m)
                    {
                        g.setColour (Colours::white.withAlpha (on ? 0.10f : 0.04f)); g.fillRect (sr);
                        // qo'shni belgilangan bo'laklar bitta ramka bo'lib ko'rinadi
                        const bool lm = k > 0 && T.mask[(size_t) k - 1].load(), rm = k + 1 < ns && T.mask[(size_t) k + 1].load();
                        g.setColour (Colours::white.withAlpha (on ? 0.95f : 0.35f));
                        g.fillRect (sr.getX(), sr.getY(), sr.getWidth(), 2.0f); g.fillRect (sr.getX(), sr.getBottom() - 2, sr.getWidth(), 2.0f);
                        if (! lm) g.fillRect (sr.getX(), sr.getY(), 2.0f, sr.getHeight());
                        if (! rm) g.fillRect (sr.getRight() - 2, sr.getY(), 2.0f, sr.getHeight());
                    }
                    else if (any && on) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (sr); }
                    if (k > 0) { g.setColour (Colours::white.withAlpha (k % (T.segPerBeat.load() * 4) == 0 ? 0.16f : k % T.segPerBeat.load() == 0 ? 0.07f : 0.025f)); g.drawVerticalLine ((int) sr.getX(), inner.getY(), inner.getBottom()); }
                }
            }
            if (int ra, rb; T.repeating (ra, rb) && T.segCount() > 0)
            {   // takrorlash chegaralari — sariq
                const int ns = T.segCount(); g.setColour (az::yellow);
                g.fillRect (xOfFrac ((double) ra / ns) - 1, inner.getY() - 3, 2.0f, inner.getHeight() + 6);
                g.fillRect (xOfFrac ((double) (rb + 1) / ns) - 1, inner.getY() - 3, 2.0f, inner.getHeight() + 6);
            }
            if (pos >= 0) { g.setColour (Colours::white); g.fillRect (xOfFrac (pos) - 1, inner.getY() - 2, 2.0f, inner.getHeight() + 4); }
            g.restoreState();
            if (wZoom > 1.0)
            {   // sariq oyna: butun loop ichida hozir ko'rinayotgan joy
                const auto ov = overviewRect();
                g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (ov, 2);
                if (const int ns = T.segCount(); ns > 0)
                    for (int k = 0; k < ns; ++k) if (T.mask[(size_t) k].load()) { g.setColour (Colours::white.withAlpha (0.5f)); g.fillRect (ov.getX() + ov.getWidth() * k / ns, ov.getY() + 1, jmax (1.0f, ov.getWidth() / ns), ov.getHeight() - 2); }
                auto yw = Rectangle<float> (ov.getX() + ov.getWidth() * (float) wStart, ov.getY() - 1, ov.getWidth() / (float) wZoom, ov.getHeight() + 2);
                g.setColour (az::yellow.withAlpha (0.25f)); g.fillRoundedRectangle (yw, 2);
                g.setColour (az::yellow); g.drawRoundedRectangle (yw, 2, 1.2f);
                label (g, String (wZoom, 1) + String::fromUTF8 ("\xc3\x97"), { inner.getRight() - 40, inner.getY() + 2, 36, 12 }, 9, az::yellow, Justification::centredRight, 800);
            }
            const auto& it = T.item;
            String info = (editTarget >= 0 ? U ("TAHRIR: LOOP ") + String (editTarget + 1) + String::fromUTF8 ("  \xc2\xb7  ") : String()) + it.name;
            if (it.isLoop()) info << String::fromUTF8 ("  \xc2\xb7  ") << roundToInt (it.bpm) << String::fromUTF8 (" \xe2\x86\x92 ") << String (eng.curBpm.load(), 1) << " BPM";
            if (const auto k = eng.keyNow (T); k.isNotEmpty()) info << String::fromUTF8 ("  \xc2\xb7  ") << k;
            if (T.clip == nullptr) info << U ("  \xc2\xb7  yuklanmoqda...");
            else if (T.busy) info << U ("  \xc2\xb7  tempoga moslanmoqda...");
            else if (it.isLoop()) info << U ("  \xc2\xb7  belgilash: to'lqin ustida bosing / sudrang");
            label (g, info, wr.reduced (10, 4).withHeight (16), 9.5f, editTarget >= 0 ? Colour (0xff8ab4ff) : az::silver, Justification::centredLeft, 600);
        }
        caps (g, U ("HAJM"), { 560, 670, 40, 26 }, 8, az::dim);
        caps (g, "PITCH", { 826, 670, 44, 26 }, 8, az::dim);
        if (msg.isNotEmpty()) label (g, msg, { 232, 702, (float) designW - 248, 18 }, 10.5f, az::yellow, Justification::centredLeft, 600);
        else caps (g, U ("LOOP TREKLARI \xc2\xb7 BEAT BILAN BIRGA CHALINADI (TEMPO VA TAKT BOSHIGA SINXRON)"), { 232, 704, 700, 14 }, 8.5f);
    }
    void paintLanes (Graphics& g)
    {
        for (int i = 0; i < Engine::numLanes; ++i)
        {
            auto r = laneRect (i); auto& l = eng.lanes[i];
            const auto col = az::trackColours[(size_t) (i + 3) % 8];
            g.setColour (Colours::white.withAlpha (l.has ? 0.035f : 0.015f)); g.fillRoundedRectangle (r, 8);
            g.setColour (col.withAlpha (l.has ? 0.5f : 0.12f)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.0f);
            g.setColour (col.withAlpha (0.85f)); g.fillRoundedRectangle (r.getX() + 8, r.getY() + 10, 4, 16, 2);
            label (g, "LOOP " + String (i + 1), { r.getX() + 18, r.getY() + 8, 100, 20 }, 9, col, Justification::centredLeft, 800);
            if (dropLane == i) { g.setColour (Colour (0xff3ddcc8).withAlpha (0.2f)); g.fillRoundedRectangle (r, 8); g.setColour (Colour (0xff3ddcc8)); g.drawRoundedRectangle (r.reduced (1), 8, 2.0f); }
            if (editTarget == i) { g.setColour (Colour (0xff8ab4ff)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.8f); }
            if (! l.has) { caps (g, U ("BO'SH \xe2\x80\x94 LOOPNI SHU YERGA SUDRANG"), r, 8.5f, az::dim2, Justification::centred); continue; }
            label (g, l.item.name, { r.getX() + 10, r.getY() + 32, r.getWidth() - 20, 18 }, 11.5f, az::text, Justification::centredLeft, 600);
            String info;
            if (l.item.isLoop()) info << roundToInt (l.item.bpm) << String::fromUTF8 (" \xe2\x86\x92 ") << String (eng.curBpm.load(), 1) << " BPM";
            else info << "one-shot";
            if (const double m = eng.mulFor (l); l.item.isLoop() && m != 1.0) info << (m > 1 ? String::fromUTF8 ("  2\xc3\x97") : String::fromUTF8 ("  \xc2\xbd"));
            if (const auto k = eng.keyNow (l); k.isNotEmpty()) info << String::fromUTF8 ("  \xc2\xb7  ") << k;
            if (l.clip == nullptr) info << U ("  \xc2\xb7  yuklanmoqda...");
            else if (l.busy) info << U ("  \xc2\xb7  moslanmoqda...");
            label (g, info, { r.getX() + 10, r.getY() + 50, r.getWidth() - 20, 14 }, 9, az::dim, Justification::centredLeft, 500);
            // metr
            auto m = Rectangle<float> (r.getX() + 10, r.getY() + 74, r.getWidth() - 20, 8);
            g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (m, 3);
            const float db = Decibels::gainToDecibels (l.peak.load(), -60.0f);
            const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
            g.setColour (db > -0.3f ? az::red : db > -6.0f ? az::yellow : az::green); g.fillRoundedRectangle (m.withWidth (m.getWidth() * f), 3);
            // belgilar mini-ko'rinishi
            if (const int ns = l.segCount(); ns > 0 && l.hasMask())
            {
                auto mr = Rectangle<float> (r.getX() + 10, r.getY() + 88, r.getWidth() - 20, 8);
                const float sw = mr.getWidth() / ns;
                for (int k = 0; k < ns; ++k)
                {
                    g.setColour (l.mask[(size_t) k].load() ? Colours::white.withAlpha (l.maskOn.load() ? 0.85f : 0.3f) : Colours::white.withAlpha (0.06f));
                    g.fillRect (mr.getX() + k * sw, mr.getY(), jmax (1.0f, sw - 0.5f), mr.getHeight());
                }
                const float lp = lanePos (i);
                if (lp >= 0) { g.setColour (Colour (0xff3ddcc8)); g.fillRect (mr.getX() + mr.getWidth() * lp - 1, mr.getY() - 2, 2.0f, mr.getHeight() + 4); }
            }
            // pitch
            label (g, (l.semis > 0 ? "+" : "") + String (l.semis) + " st", { r.getRight() - 56, r.getBottom() - 32, 26, 20 }, 9, az::silver, Justification::centred, 700);
            caps (g, U ("HAJM"), { r.getX() + 10, r.getBottom() - 50, 60, 12 }, 7.5f, az::dim2);
        }
    }
    void timerCallback() override
    {
        const auto ctx = context();
        const double sig = ctx.bpm * 1000 + (ctx.triplet ? 1 : 0) + ctx.styleName.hashCode() % 997 + (ctx.synthKey + 1) * 7;
        if (std::abs (sig - lastCtx) > 0.5) { meterBox.setSelectedId ((int) plugin.state.getProperty ("meter", 0) + 1, dontSendNotification); refreshList(); }
        if (playB.getButtonText().startsWith (String::fromUTF8 ("\xe2\x96\xa0")) != eng.previewPlaying.load()) syncControls();
        repaint (waveRect().toNearestInt().expanded (2));
        for (int i = 0; i < Engine::numLanes; ++i) repaint (laneRect (i).toNearestInt());
        repaint (0, 0, designW, 50);
    }
    void showStyleMenu()
    {
        PopupMenu m; std::map<String, PopupMenu> cats; StringArray order;
        const auto ctx = context();
        for (int i = 0; i < az::beat::numStyles; ++i)
        {
            const String c (U (az::beat::styles[i].cat));
            if (! order.contains (c)) order.add (c);
            cats[c].addItem (i + 1, String (az::beat::styles[i].name) + (azgate::styleAllowed (i) ? "" : "  [PRO]") + "   (" + az::beat::meters[az::beat::styles[i].meter].name + String::fromUTF8 (" \xc2\xb7 ") + String (az::beat::styles[i].bpm) + " BPM)");
        }
        for (auto& c : order) m.addSubMenu (c, cats[c]);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&styleB), [this] (int r)
        {
            if (r <= 0) return;
            const int i = r - 1;
            if (! azgate::styleAllowed (i)) { azgate::allow ("style"); return; }
            azgate::track ("style");
            plugin.edit.getUndoManager().beginNewTransaction ("AZ BEAT ritm");
            plugin.applyStyle (i, plugin.um());
            if (onBeatChanged) onBeatChanged();
            syncControls(); refreshList();
        });
    }

    // DAW'ga sudrash belgisi
    struct DragChip : public Component, public SettableTooltipClient
    {
        std::function<File (String&)> make; std::function<void (const String&)> onMsg;
        DragChip() { setTooltip (U ("Loopni joriy tempo va tonallikda WAV qilib DAW trekiga sudrang")); setMouseCursor (MouseCursor::DraggingHandCursor); }
        void paint (Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1);
            g.setColour (Colour (0xffff9a4a).withAlpha (0.18f)); g.fillRoundedRectangle (r, 6);
            g.setColour (Colour (0xffff9a4a).withAlpha (0.7f)); g.drawRoundedRectangle (r, 6, 1.0f);
            label (g, U ("\xe2\x87\xa9  DAW'ga sudrash"), r.withTrimmedBottom (14), 11, Colour (0xffffc08a), Justification::centred, 700);
            caps (g, U ("trekka tashlang"), r.withTrimmedTop (20), 7.5f, az::dim, Justification::centred);
        }
        void mouseDrag (const MouseEvent& e) override
        {
            if (dragging || e.getDistanceFromDragStart() < 6 || ! make) return;
            String err; auto f = make (err);
            if (! f.existsAsFile()) { if (onMsg) onMsg (err); return; }
            dragging = true;
            DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
        }
        void mouseUp (const MouseEvent&) override { dragging = false; }
        bool dragging = false;
    };

    struct LaneCtl { TextButton m, s, x, dn, up, mk, fx; Slider g; };
    az::FxPanel fxPanel;
    int fxLane = -1;
    void showFx (int ln)
    {
        fxLane = ln >= 0 && eng.lanes[ln].has ? ln : -1;
        if (fxLane >= 0) { fxPanel.refresh(); fxPanel.toFront (false); azgate::track ("loops_fx_open"); }
        fxPanel.setVisible (fxLane >= 0);
    }
    float lanePos (int i) const
    {   // trekning joriy pozitsiyasi (0..1) — transport bo'yicha
        auto& l = eng.lanes[i];
        if (! l.has || l.beats <= 0 || ! eng.playingNow.load()) return -1;
        const double b = l.beats * eng.mulFor (l);
        if (int ra, rb; l.repeating (ra, rb))
        {
            const int ns = l.segCount(); const double rB = b * (rb - ra + 1) / ns;
            return (float) ((ra + std::fmod (jmax (0.0, eng.ppqNow.load()), rB) / rB * (rb - ra + 1)) / ns);
        }
        return (float) (std::fmod (jmax (0.0, eng.ppqNow.load()), b) / b);
    }
    int editTarget = -1, paintVal = -1, lastSeg = -1, dropLane = -1;
    TextButton maskB, clearMaskB, allMaskB, editPrevB, moveB, leftB, rightB, resetMoveB, repB;
    // to'lqin ko'rinishi: kattalashtirish (Ctrl + g'ildirak) va sariq oyna
    double wZoom = 1.0, wStart = 0.0; bool ovDrag = false;
    double fracAt (float x) const { const auto in = waveInner(); return wStart + (x - in.getX()) / in.getWidth() / wZoom; }
    float xOfFrac (double f) const { const auto in = waveInner(); return in.getX() + (float) ((f - wStart) * wZoom) * in.getWidth(); }
    Rectangle<float> overviewRect() const { const auto in = waveInner(); return { in.getX(), in.getBottom() + 1.5f, in.getWidth(), 5.0f }; }
    void clampView() { wZoom = jlimit (1.0, 32.0, wZoom); wStart = jlimit (0.0, 1.0 - 1.0 / wZoom, wStart); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto in = waveInner();
        if (! in.contains (e.position) || ! target().has) { Component::mouseWheelMove (e, w); return; }
        const float dy = w.deltaY != 0 ? w.deltaY : w.deltaX;
        if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        {   // sichqoncha turgan joy atrofida kattalashtirish / kichraytirish
            const double f = fracAt (e.position.x);
            wZoom *= dy > 0 ? 1.25 : 0.8; clampView();
            wStart = f - (e.position.x - in.getX()) / in.getWidth() / wZoom; clampView();
            azgate::trackT ("loops_zoom"); repaint(); return;
        }
        if (wZoom > 1.0) { wStart -= (double) dy * 0.25 / wZoom; clampView(); repaint(); return; }   // kattalashtirilganda — surish
        Component::mouseWheelMove (e, w);
    }
    // SURISH holati: sudrash boshidagi maska va manbalar
    std::vector<uint8_t> mvMask; std::vector<int16_t> mvSrc; int mvA = -1, mvB = -1, mvStart = -1, mvDelta = 0; bool moving = false;
    void snapshotMove()
    {
        auto& t = target(); mvMask.assign (Slot::maxSeg, 0); mvSrc.assign (Slot::maxSeg, -1);
        for (int i = 0; i < Slot::maxSeg; ++i) { mvMask[(size_t) i] = t.mask[(size_t) i].load(); mvSrc[(size_t) i] = t.src[(size_t) i].load(); }
    }
    void nudge (int d)
    {
        auto& t = target(); if (! t.has || ! t.hasMask()) { msg = U ("Avval to'lqin ustida bo'laklarni belgilang"); repaint(); return; }
        snapshotMove(); t.moveMarked (mvMask, mvSrc, 1, 0, d);
        if (! t.maskOn.load()) { t.maskOn = true; syncControls(); }
        azgate::trackT ("loops_move"); repaint();
    }
    void restoreOriginal()
    {
        auto& t = target(); const int n = t.segCount();
        std::vector<uint8_t> nm ((size_t) Slot::maxSeg, 0);
        for (int i = 0; i < n; ++i) if (t.mask[(size_t) i].load()) nm[(size_t) t.srcOf (i)] = 1;   // har bo'lak o'z asl katagiga
        for (int i = 0; i < n; ++i) t.mask[(size_t) i].store (nm[(size_t) i]);
        t.resetSrc(); repaint();
    }
    ComboBox gridBox;

    Engine& eng;
    az::AzBeatPlugin& plugin;
    TextEditor search;
    TextButton refreshB, styleB, matchB, halfB, keyB, syncB, freeB, playB, addB;
    ComboBox meterBox, genreBox;
    ListBox list;
    Slider volS, pitchS;
    DragChip dragChip;
    LaneCtl lane[Engine::numLanes];
    String msg, waveId;
    std::vector<float> wavePeaks;
    double lastCtx = 0;
};
} // namespace azloops
