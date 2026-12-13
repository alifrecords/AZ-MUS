// =============================================================================
//  AZ BEAT — Akkaunt / PRO oynasi (plagin oynasi ustida ochiladi)
//  holat (DEMO / PRO), tariflar → to'lov sahifasi, kalit, Qurilma ID, fikr, statistika sozlamasi
// =============================================================================
#pragma once
#include "AzService.h"

namespace azplug
{
using namespace az;

class AzAccountOverlay : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onClose;

    explicit AzAccountOverlay (AzService& s) : svc (s)
    {
        setInterceptsMouseClicks (true, true);
        auto styleBtn = [this] (juce::TextButton& b, const juce::String& t, juce::Colour c = {}, bool dark = false)
        {
            addAndMakeVisible (b); b.setButtonText (t); b.getProperties().set ("radius", 6.0f); b.setWantsKeyboardFocus (false);
            if (! c.isTransparent()) { b.setToggleState (true, juce::dontSendNotification); b.setColour (juce::TextButton::buttonOnColourId, c);
                                       b.setColour (juce::TextButton::textColourOnId, dark ? juce::Colour (0xffffd88a) : juce::Colours::white); }
        };
        styleBtn (closeB, juce::String::fromUTF8 ("\xe2\x9c\x95"));
        styleBtn (copyB, U ("ID nusxa"));
        styleBtn (refreshB, U ("Yangilash"));
        styleBtn (activateB, U ("Faollashtirish"), yellow, true);
        styleBtn (logoutB, U ("Kalitni o'chirish"));
        styleBtn (sendB, U ("Yuborish"));
        styleBtn (buyB, U ("PRO olish"), yellow, true);
        for (int i = 0; i < 5; ++i)
        {
            auto* b = stars.add (new juce::TextButton (juce::String::fromUTF8 ("\xe2\x98\x85")));
            addAndMakeVisible (b); b->getProperties().set ("radius", 4.0f); b->setWantsKeyboardFocus (false);
            b->onClick = [this, i] { rating = i + 1; updateStars(); };
        }
        updateStars();
        addAndMakeVisible (keyEd); keyEd.setTextToShowWhenEmpty (U ("AZB1.xxxxx.xxxxx \xe2\x80\x94 admin bergan kalit (odatda shart emas)"), dim);
        addAndMakeVisible (fbEd); fbEd.setTextToShowWhenEmpty (U ("Nima yoqdi, nima noqulay, nima qo'shilsin?"), dim); fbEd.setInputRestrictions (1000);
        for (auto* e : { &keyEd, &fbEd }) { e->setFont (az::font (12.5f, 500)); e->setIndents (8, 6);
            e->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0b0e)); e->setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.12f)); }
        addAndMakeVisible (telemetryT); telemetryT.setButtonText (U ("Anonim foydalanish statistikasini yuborish (qaysi funksiya qancha ishlatilishi, DAW nomi)"));
        telemetryT.setToggleState (svc.telemetryEnabled(), juce::dontSendNotification);
        telemetryT.onClick = [this] { svc.setTelemetry (telemetryT.getToggleState()); };

        closeB.onClick = [this] { if (onClose) onClose(); };
        copyB.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (azsvc::deviceCode()); msg = U ("Qurilma ID nusxalandi: ") + azsvc::deviceCode(); repaint(); };
        refreshB.onClick = [this] { svc.refreshOnline (true); msg = U ("Tekshirilmoqda..."); repaint(); };
        activateB.onClick = [this]
        {
            auto i = svc.activate (keyEd.getText());
            msg = i.valid ? U ("Faollashtirildi: PRO, ") + i.expires + U (" gacha") : U ("Kalit qabul qilinmadi: ") + i.error;
            if (i.valid) keyEd.clear();
            refresh();
        };
        logoutB.onClick = [this] { svc.deactivate(); msg = U ("Kalit o'chirildi \xe2\x80\x94 DEMO rejim"); refresh(); };
        buyB.onClick = [this] { svc.openPayPage(); msg = U ("To'lov sahifasi brauzerda ochildi. Admin tasdiqlagach plagin o'zi PRO bo'ladi."); refresh(); };
        sendB.onClick = [this]
        {
            if (rating == 0 && fbEd.getText().trim().isEmpty()) { msg = U ("Baho qo'ying yoki fikr yozing"); repaint(); return; }
            sendB.setEnabled (false);
            svc.sendFeedback (rating, fbEd.getText().trim(), [safe = juce::Component::SafePointer<AzAccountOverlay> (this)] (bool ok)
            {
                if (auto* self = safe.getComponent())
                {
                    self->sendB.setEnabled (true);
                    self->msg = ok ? U ("Rahmat! Fikringiz yuborildi.") : U ("Yuborilmadi \xe2\x80\x94 internetni tekshiring");
                    if (ok) { self->fbEd.clear(); self->rating = 0; self->updateStars(); }
                    self->repaint();
                }
            });
        };
        startTimerHz (2);
        refresh();
    }

    void setFeature (const juce::String& f) { feature = f; repaint(); }

    void refresh()
    {
        const auto info = svc.current();
        logoutB.setVisible (info.isPro() || info.keyId.isNotEmpty());
        buildPlans();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        auto r = card.toFloat();
        g.setColour (juce::Colour (0xff111015)); g.fillRoundedRectangle (r, 14);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), 14, 1);
        logoMark (g, { r.getX() + 18, r.getY() + 16, 26, 26 });
        label (g, "AZ BEAT", { r.getX() + 52, r.getY() + 14, 200, 18 }, 15, text, juce::Justification::centredLeft, 800);
        caps (g, U ("AKKAUNT VA OBUNA"), { r.getX() + 52, r.getY() + 32, 200, 11 }, 8, dim);

        const auto info = svc.current();
        auto y = r.getY() + 58;
        if (feature.isNotEmpty() && ! info.isPro())
        {
            auto b = juce::Rectangle<float> (r.getX() + 18, y, r.getWidth() - 36, 34);
            g.setColour (yellow.withAlpha (0.14f)); g.fillRoundedRectangle (b, 8);
            g.setColour (yellow.withAlpha (0.5f)); g.drawRoundedRectangle (b, 8, 1);
            label (g, juce::String::fromUTF8 ("\xf0\x9f\x94\x92  ") + azgate::featureTitle (feature) + U (" \xe2\x80\x94 faqat PRO obunada"), b.reduced (12, 0), 12.5f, yellow, juce::Justification::centredLeft, 700);
            y += 44;
        }
        // holat
        auto st = juce::Rectangle<float> (r.getX() + 18, y, r.getWidth() - 36, 74);
        panel (g, st, 10, 0.035f, 0.08f);
        label (g, info.isPro() ? "PRO" : "DEMO", st.reduced (14, 8).withHeight (30), 24, info.isPro() ? green : yellow, juce::Justification::centredLeft, 800);
        juce::String l1, l2;
        if (info.isPro()) { l1 = info.user + U ("  \xc2\xb7  ") + info.expires + U (" gacha"); l2 = U ("Kalit: ") + info.keyId; }
        else
        {
            l1 = info.error.isNotEmpty() ? info.error : U ("8 ta pad, 2 ta pattern sloti, asosiy uslublar. Qolgani PRO'da.");
            l2 = svc.waitingForPayment() ? (svc.requestPending() ? U ("To'lov so'rovingiz admin tasdiqini kutmoqda \xe2\x80\x94 tasdiqlangach o'zi faollashadi")
                                                                 : U ("To'lov kutilmoqda \xe2\x80\x94 sahifada so'rov yuboring, keyin plagin o'zi PRO bo'ladi"))
                                         : U ("Quyidagi tarifni tanlang \xe2\x80\x94 to'lov sahifasi ochiladi");
        }
        label (g, l1, { st.getX() + 110, st.getY() + 12, st.getWidth() - 124, 18 }, 12.5f, silver, juce::Justification::centredLeft, 600);
        label (g, l2, { st.getX() + 110, st.getY() + 34, st.getWidth() - 124, 30 }, 11, dim, juce::Justification::topLeft, 500);

        caps (g, info.isPro() ? U ("OBUNANI UZAYTIRISH") : U ("TARIFLAR (OYLIK OBUNA)"), { plansArea.toFloat().getX(), plansArea.toFloat().getY() - 16, 300, 11 }, 8, dim);
        caps (g, U ("QURILMA ID"), { idArea.toFloat().getX(), idArea.toFloat().getY() - 14, 200, 11 }, 8, dim);
        auto idr = idArea.toFloat().withWidth (170);
        g.setColour (juce::Colour (0xff0b0b0e)); g.fillRoundedRectangle (idr, 6);
        g.setColour (yellow.withAlpha (0.4f)); g.drawRoundedRectangle (idr.reduced (0.5f), 6, 1);
        g.setColour (juce::Colour (0xffffd88a)); g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 15.0f, juce::Font::bold)));
        g.drawText (azsvc::deviceCode(), idr, juce::Justification::centred);
        auto os = svc.onlineStatus();
        if (os.isEmpty()) os = svc.lastOnline().isNotEmpty() ? U ("Oxirgi onlayn: ") + svc.lastOnline() : U ("Onlayn tekshiruv hali bo'lmagan");
        label (g, os, idArea.toFloat().withTrimmedLeft (430), 10.5f, dim, juce::Justification::centredLeft, 500);
        caps (g, U ("LITSENZIYA KALITI (QO'LDA)"), { keyEd.getBounds().toFloat().getX(), (float) keyEd.getY() - 14, 300, 11 }, 8, dim);
        caps (g, U ("FIKRINGIZ (ADMIN O'QIYDI)"), { fbArea.toFloat().getX(), fbArea.toFloat().getY() - 14, 300, 11 }, 8, dim);
        if (msg.isNotEmpty()) label (g, msg, { r.getX() + 18, r.getBottom() - 30, r.getWidth() - 36, 18 }, 11.5f, juce::Colour (0xff4ad6ff), juce::Justification::centredLeft, 600);
        label (g, "v" + juce::String (JucePlugin_VersionString) + U ("  \xc2\xb7  Azimxodjayev Music"), { r.getX() + 18, r.getBottom() - 30, r.getWidth() - 36, 18 }, 9.5f, dim2, juce::Justification::centredRight, 500);
    }

    void resized() override
    {
        const int w = juce::jmin (660, getWidth() - 24), h = juce::jmin (520, getHeight() - 24);
        card = getLocalBounds().withSizeKeepingCentre (w, h);
        auto r = card.reduced (18);
        closeB.setBounds (r.getRight() - 28, r.getY() - 2, 28, 26);
        int y = card.getY() + 58 + ((feature.isNotEmpty() && ! svc.current().isPro()) ? 44 : 0) + 74 + 30;
        plansArea = { r.getX(), y, r.getWidth(), 54 };
        layoutPlans();
        y += 54 + 30;
        idArea = { r.getX(), y, r.getWidth(), 30 };
        copyB.setBounds (r.getX() + 178, y, 84, 30); refreshB.setBounds (r.getX() + 268, y, 90, 30);
        y += 30 + 28;
        keyEd.setBounds (r.getX(), y, r.getWidth() - 250, 30);
        activateB.setBounds (r.getRight() - 244, y, 120, 30); logoutB.setBounds (r.getRight() - 118, y, 118, 30);
        y += 30 + 28;
        fbArea = { r.getX(), y, r.getWidth(), 30 };
        for (int i = 0; i < 5; ++i) stars[i]->setBounds (r.getX() + i * 30, y, 28, 30);
        fbEd.setBounds (r.getX() + 156, y, r.getWidth() - 156 - 100, 30);
        sendB.setBounds (r.getRight() - 94, y, 94, 30);
        y += 30 + 12;
        telemetryT.setBounds (r.getX(), y, r.getWidth(), 24);
    }
    void mouseDown (const juce::MouseEvent& e) override { if (! card.contains (e.getPosition()) && onClose) onClose(); }

private:
    void buildPlans()
    {
        const auto pl = svc.plans();
        juce::String sig = juce::JSON::toString (pl["plans"], true);
        if (sig == plansSig && (planBtns.size() > 0)) return;
        plansSig = sig;
        planBtns.clear();
        if (auto* a = pl["plans"].getArray())
            for (auto& p : *a)
            {
                auto* b = planBtns.add (new juce::TextButton());
                const auto price = juce::String ((int) p["price"]).replace (",", "");
                juce::String pr; for (int i = 0; i < price.length(); ++i) { if (i > 0 && (price.length() - i) % 3 == 0) pr << " "; pr << price[i]; }
                b->setButtonText (p["name"].toString() + "   " + pr + U (" so'm"));
                b->getProperties().set ("radius", 8.0f); b->setWantsKeyboardFocus (false);
                b->setToggleState (true, juce::dontSendNotification);
                b->setColour (juce::TextButton::buttonOnColourId, yellow);
                b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xffffd88a));
                const auto id = p["id"].toString();
                b->onClick = [this, id] { svc.openPayPage (id); msg = U ("To'lov sahifasi brauzerda ochildi. Admin tasdiqlagach plagin o'zi PRO bo'ladi."); refresh(); };
                addAndMakeVisible (b);
            }
        buyB.setVisible (planBtns.isEmpty());
        layoutPlans();
    }
    void layoutPlans()
    {
        if (planBtns.isEmpty()) { buyB.setBounds (plansArea.withWidth (220).withHeight (44)); return; }
        auto a = plansArea.withHeight (44);
        const int n = planBtns.size(), bw = (a.getWidth() - (n - 1) * 10) / n;
        for (auto* b : planBtns) { b->setBounds (a.removeFromLeft (bw)); a.removeFromLeft (10); }
    }
    void updateStars()
    {
        for (int i = 0; i < stars.size(); ++i)
            stars[i]->setColour (juce::TextButton::textColourOffId, i < rating ? yellow : juce::Colours::white.withAlpha (0.3f));
    }
    void timerCallback() override { buildPlans(); repaint(); }

    AzService& svc;
    juce::String feature, msg, plansSig;
    juce::Rectangle<int> card, plansArea, idArea, fbArea;
    juce::TextButton closeB, copyB, refreshB, activateB, logoutB, sendB, buyB;
    juce::OwnedArray<juce::TextButton> stars, planBtns;
    juce::TextEditor keyEd, fbEd;
    juce::ToggleButton telemetryT;
    int rating = 0;
};
} // namespace azplug
