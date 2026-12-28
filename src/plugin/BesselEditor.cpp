#include "BesselEditor.h"

using namespace BesselColours;

namespace
{
    constexpr float smallestScale = 0.5f, largestScale = 2.0f;

    const std::pair<const char*, float> windowSizes[] { { "Small", 0.75f }, { "Normal", 1.0f }, { "Large", 1.25f }, { "Huge", 1.5f } };

    // Un tasto della barra in alto
    void topButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, bool on, juce::Colour accent, float size = 9.5f, bool big = false)
    {
        g.setColour (raised);
        g.fillRect (r);
        g.setColour (on ? accent : line);
        g.drawRect (r, 1.0f);

        if (on)
        {
            g.setColour (accent.withAlpha (0.14f));
            g.fillRect (r);
        }

        BesselDraw::text (g, label, r.getCentreX(), r.getCentreY() + 4.5f, size, on ? juce::Colour (0xfff4ecff) : textDim, juce::Justification::centred, big ? 0.22f : 0.05f, big);
    }
}

// ============================== la barra in alto ==============================
class BesselEditor::Header final : public juce::Component
{
public:
    explicit Header (BesselEditor& e) : editor (e) {}

    juce::Rectangle<float> soundBox() const   { return { 216, 14, 330, 28 }; }
    juce::Rectangle<float> dice() const       { return { 452, 14, 24, 28 }; }
    juce::Rectangle<float> previous() const   { return { 478, 14, 22, 28 }; }
    juce::Rectangle<float> next() const       { return { 500, 14, 22, 28 }; }
    juce::Rectangle<float> tab (int i) const  { return { 566.0f + (float) i * 66.0f, 14, 62, 28 }; }
    juce::Rectangle<float> poly() const       { return { 972, 14, 76, 28 }; }
    juce::Rectangle<float> mono() const       { return { 1054, 14, 56, 28 }; }
    juce::Rectangle<float> safe() const       { return { 1116, 14, 104, 28 }; }
    juce::Rectangle<float> gear() const       { return { 1228, 14, 40, 28 }; }

    void refresh()
    {
        const auto name = editor.processor.nameOf (editor.processor.isEditingB()) + (editor.processor.edited ? " *" : "");
        const auto voices = (int) BesselParams::get (editor.processor.state, "voices");
        const auto look = name + juce::String (voices) + juce::String (BesselParams::get (editor.processor.state, "mono")) + juce::String ((int) editor.processor.page)
                          + juce::String ((int) editor.processor.isEditingB()) + juce::String ((int) editor.processor.hasSoundB())
                          + juce::String (BesselParams::get (editor.processor.state, "safe_output"));

        if (look != lastLook)
        {
            lastLook = look;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto& state = editor.processor.state;

        // Il velo viola dietro la barra e il filo sotto
        juce::ColourGradient veilGradient (veil, (float) getWidth() * 0.5f, -120.0f, background.withAlpha (0.0f), (float) getWidth() * 0.5f, 220.0f, true);
        g.setGradientFill (veilGradient);
        g.fillRect (getLocalBounds());
        g.setColour (line);
        g.drawHorizontalLine (56, 0.0f, (float) getWidth());

        // Le barre del sole (il marchio di Sol DAW) e il nome
        const float heights[] { 18.7f, 41.3f, 39.3f, 55.6f, 50.2f, 58.4f, 56.7f, 54.3f, 57.8f, 45.5f, 50.2f, 31.4f, 25.0f };

        for (int i = 0; i < 13; ++i)
        {
            const auto k = (float) i / 12.0f;
            const auto c = juce::Colour::fromFloatRGBA ((255.0f + (176.0f - 255.0f) * k) / 255.0f, (90.0f + 34.0f * k) / 255.0f, (96.0f + 159.0f * k) / 255.0f, 1.0f);
            const auto h = heights[i] * 0.38f;
            g.setColour (c.withAlpha (0.35f));
            g.fillRect (17.0f + (float) i * 3.4f, 39.0f - h, 4.2f, h + 2.0f);
            g.setColour (c);
            g.fillRect (18.0f + (float) i * 3.4f, 40.0f - h, 2.2f, h);
        }

        {
            const juce::String word ("BESSEL");
            auto f = BesselDraw::font (23.0f).withExtraKerningFactor (0.42f);
            g.setFont (f);
            juce::ColourGradient wordmark (juce::Colour (0xffff8a8f), 74.0f, 0.0f, juce::Colour (0xffe07cff), 200.0f, 0.0f, false);
            wordmark.addColour (0.45, violetLight);
            g.setGradientFill (wordmark);
            g.drawText (word, 74, 14, 140, 30, juce::Justification::centredLeft, false);
        }

        // Il suono di adesso
        const auto box = soundBox();
        g.setColour (juce::Colour (0xff0c0a14));
        g.fillRect (box);
        g.setColour (line);
        g.drawRect (box, 1.0f);
        const auto editingB = editor.processor.isEditingB();
        BesselDraw::text (g, editingB ? "SOUND B  (editing B)" : (editor.processor.hasSoundB() ? "SOUND A  (B is ready for MORPH)" : "SOUND"),
                          box.getX() + 12.0f, box.getY() + 11.0f, 6.5f, editingB ? magenta : violet, juce::Justification::left, 0.3f);
        BesselDraw::text (g, editor.processor.nameOf (editingB) + (editor.processor.edited ? " *" : ""), box.getX() + 12.0f, box.getY() + 24.0f, 9.5f, text,
                          juce::Justification::left, 0.02f);
        // Il dado: GENERATE (lo stile dell'ultima volta)
        {
            const auto d = dice().withSizeKeepingCentre (14.0f, 14.0f);
            g.setColour (magenta.withAlpha (0.9f));
            g.drawRoundedRectangle (d, 2.5f, 1.2f);

            for (const auto& [px, py] : { std::pair { 0.28f, 0.28f }, std::pair { 0.72f, 0.72f }, std::pair { 0.5f, 0.5f }, std::pair { 0.72f, 0.28f }, std::pair { 0.28f, 0.72f } })
                g.fillEllipse (d.getX() + d.getWidth() * px - 1.3f, d.getY() + d.getHeight() * py - 1.3f, 2.6f, 2.6f);
        }

        BesselDraw::text (g, juce::String::fromUTF8 ("◀"), previous().getCentreX(), 33.0f, 9.0f, violetLight);
        BesselDraw::text (g, juce::String::fromUTF8 ("▶"), next().getCentreX(), 33.0f, 9.0f, violetLight);
        BesselDraw::text (g, juce::String::fromUTF8 ("☰"), box.getRight() - 12.0f, 33.0f, 10.0f, violetLight);

        // Le viste
        const char* tabs[] { "SIMPLE", "CLASSIC", "FX", "LAB", "GRAVITY", "LIBRARY" };
        const auto shown = (int) editor.processor.page;

        for (int i = 0; i < 6; ++i)
        {
            topButton (g, tab (i), tabs[i], i == shown, i == 5 ? blue : i >= 3 ? magenta : violet, 8.5f, true);
        }

        const auto monoOn = BesselParams::get (state, "mono") > 0.5f;
        topButton (g, poly(), "POLY " + juce::String::fromUTF8 ("· ") + juce::String ((int) BesselParams::get (state, "voices")), ! monoOn, violet);
        topButton (g, mono(), "MONO", monoOn, violet);
        topButton (g, safe(), "Safe Output", BesselParams::get (state, "safe_output") > 0.5f, magenta);
        topButton (g, gear(), juce::String::fromUTF8 ("⚙"), false, violet, 11.0f);
        BesselDraw::text (g, "8 OP", (float) getWidth() - 16.0f, 33.0f, 8.5f, textDim, juce::Justification::right, 0.1f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        auto& state = editor.processor.state;

        if (dice().contains (p))
        {
            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu menu;
                LibraryUi::addGenerateMenus (menu, editor.processor, LibraryUi::Target::editing, [this] { editor.library.soundsGenerated(); });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            }
            else
            {
                editor.processor.generateSound (editor.processor.generateStyle, editor.processor.isEditingB());
                editor.library.soundsGenerated();
            }
        }
        else if (e.mods.isPopupMenu() || gear().contains (p))
        {
            juce::PopupMenu menu;
            editor.addCommonItems (menu);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        }
        else if (previous().contains (p))
        {
            editor.stepSound (-1);
        }
        else if (next().contains (p))
        {
            editor.stepSound (1);
        }
        else if (soundBox().contains (p))
        {
            juce::PopupMenu menu;
            editor.addSoundItems (menu);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        }
        else if (p.y >= tab (0).getY() && p.y <= tab (0).getBottom() && p.x >= tab (0).getX() && p.x <= tab (5).getRight())
        {
            const Page pages[] { Page::simple, Page::classic, Page::fx, Page::lab, Page::gravity, Page::library };

            for (int i = 0; i < 6; ++i)
                if (tab (i).contains (p))
                    editor.showPage (pages[i]);
        }
        else if (poly().contains (p))
        {
            juce::PopupMenu menu;
            const auto voices = (int) BesselParams::get (state, "voices");

            for (int v : { 1, 2, 4, 6, 8, 10, 12, 16 })
                menu.addItem (juce::String (v) + (v == 1 ? " voice" : " voices"), true, v == voices, [&state, v]
                {
                    BesselParams::set (state, "voices", (float) v);
                    BesselParams::set (state, "mono", 0.0f);
                });

            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        }
        else if (mono().contains (p))
        {
            BesselParams::set (state, "mono", BesselParams::get (state, "mono") > 0.5f ? 0.0f : 1.0f);
        }
        else if (safe().contains (p))
        {
            BesselParams::set (state, "safe_output", BesselParams::get (state, "safe_output") > 0.5f ? 0.0f : 1.0f);
        }

        refresh();
    }

private:
    BesselEditor& editor;
    juce::String lastLook;
};

// ============================== il pannello ==============================
class BesselEditor::Faceplate final : public juce::Component
{
public:
    Page page = Page::simple;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (background);
        const juce::Rectangle<float> face (12.0f, 68.0f, (float) pageWidth - 24.0f, 736.0f);

        BesselDraw::softShadow (g, face.translated (0.0f, 4.0f), 6.0f, 0.4f);
        juce::ColourGradient metal (faceTop, 0.0f, face.getY(), faceBottom, 0.0f, face.getBottom(), false);
        metal.addColour (0.5, faceMiddle);
        g.setGradientFill (metal);
        g.fillRoundedRectangle (face, 4.0f);

        if (brushed.isNull())
            brushed = BesselDraw::brushedMetal ((int) face.getWidth(), (int) face.getHeight());

        g.drawImageAt (brushed, (int) face.getX(), (int) face.getY());
        g.setColour (line);
        g.drawRoundedRectangle (face, 4.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (face.getX() + 1.0f, face.getY() + 1.0f, face.getWidth() - 2.0f, 1.5f);

        // Le curve di Bessel incise nel metallo, appena visibili
        for (const auto& [order, alpha] : { std::pair { 0, 0.10f }, std::pair { 1, 0.08f }, std::pair { 2, 0.06f }, std::pair { 3, 0.05f } })
        {
            juce::Path curve;

            for (int i = 0; i < 600; ++i)
            {
                const auto x = (double) i * 0.04;
                const auto y = std::cyl_bessel_j ((double) order, x);
                const juce::Point<float> point (face.getX() + 20.0f + (float) i * 2.2f, face.getBottom() - 70.0f - (float) y * 48.0f);

                if (i == 0)
                    curve.startNewSubPath (point);
                else
                    curve.lineTo (point);
            }

            g.setColour (violetLight.withAlpha (alpha));
            g.strokePath (curve, juce::PathStrokeType (0.8f));
        }

        for (const auto x : { face.getX() + 14.0f, face.getCentreX(), face.getRight() - 14.0f })
        {
            BesselDraw::screw (g, x, face.getY() + 13.0f, 6.5f, x * 0.7f);
            BesselDraw::screw (g, x, face.getBottom() - 13.0f, 6.5f, x * 1.3f);
        }

        if (page == Page::lab)
        {
            BesselDraw::hud (g, { 34.0f, 92.0f, 620.0f, 330.0f }, "TUNING", magenta);
            BesselDraw::hud (g, { 670.0f, 92.0f, 656.0f, 330.0f }, "PARTIALS", magenta);
            BesselDraw::hud (g, { 34.0f, 438.0f, 1292.0f, 352.0f }, "STEPS", magenta);
            return;
        }

        if (page == Page::gravity)
        {
            BesselDraw::hud (g, { 34.0f, 92.0f, 880.0f, 698.0f }, "GRAVITY", magenta);
            BesselDraw::hud (g, { 930.0f, 92.0f, 396.0f, 330.0f }, "ORBITS", magenta);
            BesselDraw::hud (g, { 930.0f, 438.0f, 396.0f, 176.0f }, "COLLISIONS", magenta);
            BesselDraw::hud (g, { 930.0f, 630.0f, 396.0f, 160.0f }, "AUDIO PLANET", blue);
            return;
        }

        if (page == Page::fx)
        {
            BesselDraw::hud (g, { 34.0f, 92.0f, 440.0f, 330.0f }, "CHARACTER", blue);
            BesselDraw::hud (g, { 490.0f, 92.0f, 480.0f, 330.0f }, "FILTER");
            BesselDraw::hud (g, { 986.0f, 92.0f, 340.0f, 330.0f }, "OUTPUT", blue);
            BesselDraw::hud (g, { 34.0f, 438.0f, 440.0f, 352.0f }, "CHORUS", magenta);
            BesselDraw::hud (g, { 490.0f, 438.0f, 480.0f, 352.0f }, "DELAY", magenta);
            BesselDraw::hud (g, { 986.0f, 438.0f, 340.0f, 352.0f }, "SPACE", magenta);
            return;
        }

        if (page == Page::library)
        {
            BesselDraw::hud (g, { 34.0f, 92.0f, 280.0f, 698.0f }, "COLLECTIONS");
            BesselDraw::hud (g, { 330.0f, 92.0f, 650.0f, 698.0f }, "SOUNDS");
            BesselDraw::hud (g, { 996.0f, 92.0f, 330.0f, 698.0f }, "SOUND", blue);
            return;
        }

        if (page == Page::simple)
        {
            BesselDraw::hud (g, { 34.0f, 92.0f, 440.0f, 448.0f }, "ALGORITHM");
            BesselDraw::hud (g, { 34.0f, 556.0f, 440.0f, 234.0f }, "SIDEBANDS");
            BesselDraw::hud (g, { 490.0f, 92.0f, 480.0f, 698.0f }, "FM");
            BesselDraw::hud (g, { 986.0f, 92.0f, 340.0f, 468.0f }, "MORPH", blue);
            BesselDraw::hud (g, { 986.0f, 576.0f, 340.0f, 214.0f }, "MORPH BY", magenta);
            return;
        }

        BesselDraw::hud (g, { 34.0f, 92.0f, 880.0f, 698.0f }, "OPERATORS");
        BesselDraw::hud (g, { 930.0f, 92.0f, 396.0f, 420.0f }, "ROUTING");
        BesselDraw::hud (g, { 930.0f, 528.0f, 396.0f, 262.0f });

        const std::pair<float, const char*> columns[] { { 70, "OP" }, { 130, "WAVE" }, { 198, "MODE" }, { 262, "COARSE" }, { 322, "FINE" },
                                                         { 382, "DETUNE" }, { 442, "LEVEL" }, { 502, "VEL" }, { 562, "KEY" }, { 622, "FB" },
                                                         { 752, "ENVELOPE" }, { 874, "OUT" } };

        for (const auto& [x, label] : columns)
            BesselDraw::text (g, label, x, 134.0f, 7.5f, violetLight, juce::Justification::centred, 0.2f);

        for (int i = 1; i < Fm::numOperators; ++i)
        {
            g.setColour (lineSoft);
            g.drawHorizontalLine (140 + i * 80 - 2, 48.0f, 900.0f);
        }
    }

private:
    juce::Image brushed;
};

// ============================== la barra in basso ==============================
// L'LFO e le regolazioni generali: riquadri col numero, si trascinano in su e in giù (doppio clic: il valore di serie)
class BesselEditor::GlobalBar final : public juce::Component
{
public:
    explicit GlobalBar (BesselEditor& e) : editor (e)
    {
        const std::tuple<const char*, const char*, int, int, const char*> boxes[] {
            { "lfo_speed", "SPEED", 196, 70, "LFO speed (0.06 Hz to 50 Hz)" },
            { "lfo_delay", "DELAY", 274, 70, "LFO delay: it comes in after the note starts" },
            { "lfo_pmd", "PITCH", 352, 70, "LFO on the pitch (vibrato)" },
            { "lfo_amd", "AMP", 430, 70, "LFO on the volume of the operators that allow it (right-click an operator: LFO on the volume)" },
            { "lfo_pms", "SENS", 508, 60, "Pitch sensitivity: how deep the vibrato can go" },
            { "wheel_pmd", "WHEEL", 690, 70, "How much vibrato the mod wheel adds" },
            { "transpose", "TRANSPOSE", 800, 84, "Transpose in semitones" },
            { "bend_range", "BEND", 892, 70, "Pitch bend range" },
            { "volume", "VOLUME", 970, 96, "Volume of BESSEL" },
        };

        for (const auto& [id, label, x, width, tip] : boxes)
        {
            auto* s = sliders.add (new juce::Slider());
            s->setSliderStyle (juce::Slider::LinearBarVertical);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s->setMouseDragSensitivity (180);
            s->setVelocityBasedMode (false);
            s->setPopupMenuEnabled (false);
            s->setTooltip (tip);
            s->setBounds (x, 18, width, 24);
            addAndMakeVisible (s);
            attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (editor.processor.state, id, *s));
            labels.push_back ({ label, x + width / 2 });
            s->addMouseListener (this, false);
        }
    }

    juce::Rectangle<float> waveBox() const { return { 60, 18, 118, 24 }; }
    juce::Rectangle<float> syncBox() const { return { 580, 18, 64, 24 }; }

    void refresh()
    {
        const auto look = juce::String (BesselParams::get (editor.processor.state, "lfo_wave")) + juce::String (BesselParams::get (editor.processor.state, "lfo_sync"))
                          + (editor.processor.engine.lfoValue.load() > 0.0f ? "+" : "-");

        if (look != lastLook)
        {
            lastLook = look;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto& state = editor.processor.state;
        BesselDraw::text (g, "LFO", 24.0f, 35.0f, 9.0f, violetLight, juce::Justification::left, 0.3f, true);
        const auto lit = editor.processor.engine.lfoValue.load() > 0.0f;
        g.setColour (violet.withAlpha (lit ? 0.9f : 0.2f));
        g.fillEllipse (48.0f, 26.0f, 5.0f, 5.0f);

        const auto wave = waveBox();
        BesselDraw::display (g, wave, blue);
        BesselDraw::text (g, BesselParams::lfoWaveNames()[(int) BesselParams::get (state, "lfo_wave")], wave.getCentreX(), wave.getCentreY() + 4.0f, 8.5f, blue);
        BesselDraw::text (g, "WAVE", wave.getCentreX(), 13.0f, 6.5f, textDim);

        const auto sync = syncBox();
        topButton (g, sync, "SYNC", BesselParams::get (state, "lfo_sync") > 0.5f, violet, 8.0f);
        BesselDraw::text (g, "KEY", sync.getCentreX(), 13.0f, 6.5f, textDim);

        for (const auto& [label, x] : labels)
            BesselDraw::text (g, label, (float) x, 13.0f, 6.5f, textDim);

        g.setColour (lineSoft);
        g.drawVerticalLine (668, 10.0f, 46.0f);
        g.drawVerticalLine (780, 10.0f, 46.0f);
        BesselDraw::text (g, "right-click anything for its menu", (float) getWidth() - 12.0f, 35.0f, 7.5f, textDim, juce::Justification::right, 0.08f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto& state = editor.processor.state;

        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            editor.addCommonItems (menu);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }

        if (e.originalComponent != this)
            return;

        if (waveBox().contains (e.position))
        {
            juce::PopupMenu menu;
            const auto current = (int) BesselParams::get (state, "lfo_wave");

            for (int i = 0; i < BesselParams::lfoWaveNames().size(); ++i)
                menu.addItem (BesselParams::lfoWaveNames()[i], true, i == current, [this, &state, i] { BesselParams::set (state, "lfo_wave", (float) i); repaint(); });

            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        }
        else if (syncBox().contains (e.position))
        {
            BesselParams::set (state, "lfo_sync", BesselParams::get (state, "lfo_sync") > 0.5f ? 0.0f : 1.0f);
            repaint();
        }
    }

private:
    BesselEditor& editor;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    std::vector<std::pair<const char*, int>> labels;
    juce::String lastLook;
};

// ============================== la finestra ==============================
BesselEditor::BesselEditor (BesselProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&look);
    page.setSize (pageWidth, pageHeight);
    faceplate = std::make_unique<Faceplate>();
    faceplate->setBounds (page.getLocalBounds());
    faceplate->setInterceptsMouseClicks (false, false);
    page.addAndMakeVisible (*faceplate);

    header = std::make_unique<Header> (*this);
    header->setBounds (0, 0, pageWidth, 60);
    page.addAndMakeVisible (*header);

    auto common = [this] (juce::PopupMenu& menu) { addCommonItems (menu); };

    for (int k = 0; k < Fm::numOperators; ++k)
    {
        auto* row = rows.add (new OperatorRow (processor, k));
        row->setBounds (44, 140 + k * 80, 860, 78);
        row->onSelect = [this] (int op) { select (op); };
        row->addCommonItems = common;
        page.addAndMakeVisible (row);
    }

    routing.setBounds (930, 92, 396, 420);
    routing.addCommonItems = common;
    page.addAndMakeVisible (routing);

    envelope.setBounds (930, 528, 396, 262);
    envelope.addCommonItems = common;
    page.addAndMakeVisible (envelope);

    algorithmView.setBounds (34, 92, 440, 448);
    algorithmView.onOpenOperator = [this] (int op) { select (op); showPage (Page::classic); };
    algorithmView.addCommonItems = common;
    sidebands.setBounds (34, 556, 440, 234);
    simpleControls.setBounds (490, 92, 480, 698);
    simpleControls.addCommonItems = common;
    morphPanel.setBounds (986, 92, 340, 468);
    morphPanel.addCommonItems = common;
    morphPanel.onSlotsChanged = [this] { refreshAll(); };
    morphBy.setBounds (986, 576, 340, 214);

    for (auto* c : std::initializer_list<juce::Component*> { &algorithmView, &sidebands, &simpleControls, &morphPanel, &morphBy })
        page.addAndMakeVisible (c);

    labPage.setBounds (34, 92, 1292, 698);
    labPage.addCommonItems = common;
    page.addAndMakeVisible (labPage);

    gravityPage.setBounds (34, 92, 1292, 698);
    gravityPage.addCommonItems = common;
    page.addAndMakeVisible (gravityPage);

    fxPage.setBounds (FxPage::left, FxPage::top, 1292, 698);
    fxPage.addCommonItems = common;
    page.addAndMakeVisible (fxPage);

    library.setBounds (34, 92, 1292, 698);
    library.addCommonItems = common;
    library.onSoundLoaded = [this] { refreshAll(); };
    page.addAndMakeVisible (library);

    globalBar = std::make_unique<GlobalBar> (*this);
    globalBar->setBounds (12, 806, pageWidth - 24, 52);
    page.addAndMakeVisible (*globalBar);

    addAndMakeVisible (page);

    setResizable (true, true);
    setResizeLimits ((int) (pageWidth * smallestScale), (int) (pageHeight * smallestScale), (int) (pageWidth * largestScale), (int) (pageHeight * largestScale));

    if (auto* limits = getConstrainer())
        limits->setFixedAspectRatio ((double) pageWidth / (double) pageHeight);

    const auto saved = processor.editorSize;
    const auto size = saved.x > 0 ? saved : fitToScreen();
    setSize (size.x, size.y);
    showPage (processor.page);
    startTimerHz (30);
}

BesselEditor::~BesselEditor()
{
    setLookAndFeel (nullptr);
}

juce::Point<int> BesselEditor::fitToScreen() const
{
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();

    if (display == nullptr)
        return { pageWidth, pageHeight };

    const auto room = display->userBounds;
    const auto scale = juce::jlimit (smallestScale, 1.0f, std::min ((float) room.getWidth() * 0.92f / (float) pageWidth,
                                                                    ((float) room.getHeight() - 90.0f) / (float) pageHeight));
    return { (int) ((float) pageWidth * scale), (int) ((float) pageHeight * scale) };
}

void BesselEditor::resized()
{
    const auto scale = (float) getWidth() / (float) pageWidth;
    page.setTransform (juce::AffineTransform::scale (scale));
    processor.editorSize = { getWidth(), getHeight() };
}

void BesselEditor::showPage (Page shown)
{
    processor.page = shown;
    faceplate->page = shown;
    faceplate->repaint();
    const auto simple = shown == Page::simple, classic = shown == Page::classic;

    for (auto* row : rows)
        row->setVisible (classic);

    routing.setVisible (classic);
    envelope.setVisible (classic);

    for (auto* c : std::initializer_list<juce::Component*> { &algorithmView, &sidebands, &simpleControls, &morphPanel, &morphBy })
        c->setVisible (simple);

    if (shown == Page::library && ! library.isVisible())
    {
        library.rescan();
        library.showCollection (processor.collection);
    }

    library.setVisible (shown == Page::library);
    fxPage.setVisible (shown == Page::fx);
    gravityPage.setVisible (shown == Page::gravity);
    labPage.setVisible (shown == Page::lab);
    refreshAll();
}

void BesselEditor::refreshAll()
{
    header->refresh();
    timerCallback();
}

void BesselEditor::timerCallback()
{
    header->refresh();
    globalBar->refresh();

    if (processor.page == Page::library)
    {
        library.refresh();
        return;
    }

    if (processor.page == Page::fx)
    {
        fxPage.refresh();
        return;
    }

    if (processor.page == Page::gravity)
    {
        gravityPage.refresh();
        return;
    }

    if (processor.page == Page::lab)
    {
        labPage.refresh();
        return;
    }

    if (processor.page == Page::simple)
    {
        // Il suono come si sente adesso (MORPH alla posizione della manopola, SIMPLE sopra)
        const auto effective = processor.effectiveSound();
        algorithmView.refresh (effective);
        sidebands.refresh (effective);
        simpleControls.refresh (effective);
        morphPanel.refresh();
        morphBy.refresh();
        return;
    }

    for (auto* row : rows)
        row->refresh();

    routing.refresh();
    envelope.showOperator (processor.selectedOperator);
    envelope.refresh();
}

void BesselEditor::select (int op)
{
    processor.selectedOperator = op;
    envelope.showOperator (op);

    for (auto* row : rows)
        row->refresh();
}

void BesselEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        addCommonItems (menu);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }
}

void BesselEditor::addSoundItems (juce::PopupMenu& menu)
{
    LibraryUi::addSoundMenus (menu, processor.nameOf (processor.isEditingB()),
                              [this] (const BesselLibrary::Entry& entry, const juce::String& id) { loadSound (entry, id); });
    menu.addSeparator();
    menu.addItem ("Open the LIBRARY (all the sounds, banks, saving)", [this] { showPage (Page::library); });
    menu.addItem ("Save the sound in MINE...", [this] { library.saveCurrent(); });
}

void BesselEditor::loadSound (const BesselLibrary::Entry& entry, const juce::String& collectionId)
{
    processor.applySound (entry.patch, entry.name);
    processor.collection = collectionId;

    if (library.isVisible())
        library.showCollection (collectionId);

    refreshAll();
}

// ◀ ▶: il suono prima o dopo nella raccolta da cui viene quello di adesso
void BesselEditor::stepSound (int direction)
{
    // Fra i generati: ◀ torna indietro, ▶ va avanti e in fondo ne genera uno nuovo
    if (processor.collection == "generated" && ! processor.generated.empty())
    {
        const auto& list = processor.generated;
        const auto name = processor.nameOf (processor.isEditingB());
        auto index = (int) list.size();

        for (int i = (int) list.size() - 1; i >= 0; --i)
            if (list[(size_t) i].name == name)
            {
                index = i;
                break;
            }

        const auto target = index + direction;

        if (target >= (int) list.size())
        {
            processor.generateSound (processor.generateStyle, processor.isEditingB());
            library.soundsGenerated();
            return;
        }

        if (target >= 0)
            loadSound (list[(size_t) target], "generated");

        return;
    }

    auto found = BesselLibrary::find (processor.collection);

    if (! found || found->sounds.empty())
        found = BesselLibrary::factory();

    const auto& sounds = found->sounds;
    const auto count = (int) sounds.size();
    const auto name = processor.nameOf (processor.isEditingB());
    auto index = direction > 0 ? -1 : 0;

    for (int i = 0; i < count; ++i)
        if (sounds[(size_t) i].name == name)
            index = i;

    loadSound (sounds[(size_t) ((index + direction + count) % count)], found->id);
}

bool BesselEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".syx") || f.endsWithIgnoreCase (BesselLibrary::extension()))
            return true;

    return false;
}

void BesselEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::Array<juce::File> list;

    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".syx") || f.endsWithIgnoreCase (BesselLibrary::extension()))
            list.add (juce::File (f));

    showPage (Page::library);
    library.importFiles (list);
}

void BesselEditor::addCommonItems (juce::PopupMenu& menu)
{
    juce::PopupMenu sounds;
    addSoundItems (sounds);
    menu.addSubMenu ("Sounds", sounds);
    menu.addItem ("Previous sound", [this] { stepSound (-1); });
    menu.addItem ("Next sound", [this] { stepSound (1); });
    LibraryUi::addGenerateMenus (menu, processor, LibraryUi::Target::editing, [this] { library.soundsGenerated(); });
    menu.addItem ("Save the sound in MINE...", [this] { library.saveCurrent(); });
    menu.addItem ("Reset everything to Init", [this]
    {
        for (auto* param : processor.getParameters())
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->getDefaultValue());
            param->endChangeGesture();
        }

        processor.applySound (FactorySounds::init(), "Init");
        processor.collection = "factory";
    });

    menu.addSeparator();

    // MORPH: i cassetti A e B
    juce::PopupMenu morph, intoB;
    LibraryUi::addSoundMenus (intoB, processor.hasSoundB() ? processor.nameOf (true) : juce::String(),
                              [this] (const BesselLibrary::Entry& entry, const juce::String&) { processor.loadInto (true, entry.patch, entry.name); refreshAll(); });

    morph.addItem ("Edit A with the knobs", true, ! processor.isEditingB(), [this] { processor.setEditingB (false); refreshAll(); });
    morph.addItem ("Edit B with the knobs", true, processor.isEditingB(), [this] { processor.setEditingB (true); refreshAll(); });
    morph.addSeparator();
    morph.addSubMenu ("Load a sound into B", intoB);
    morph.addItem (juce::String::fromUTF8 ("Copy A → B"), [this] { processor.copyAToB(); refreshAll(); });
    morph.addItem (juce::String::fromUTF8 ("Swap A ⇄ B"), processor.hasSoundB(), false, [this] { processor.swapAB(); refreshAll(); });
    morph.addItem ("Empty B (MORPH off)", processor.hasSoundB(), false, [this] { processor.clearB(); refreshAll(); });
    morph.addSeparator();
    LibraryUi::addGenerateMenus (morph, processor, LibraryUi::Target::morphB, [this] { library.soundsGenerated(); });
    menu.addSubMenu ("MORPH (sounds A and B)", morph);

    // SIMPLE: rimettere le manopole al centro, o scriverle negli operatori
    juce::PopupMenu simple;
    simple.addItem ("Reset all SIMPLE knobs (the sound as the operators make it)", [this]
    {
        for (const auto& id : BesselParams::simpleIds())
            if (auto* p = processor.state.getParameter (id))
                BesselParams::set (processor.state, id, p->convertFrom0to1 (p->getDefaultValue()));
    });
    simple.addItem ("Write the SIMPLE knobs into the operators (then reset them)", [this]
    {
        Fm::Simple s;
        BesselParams::readSimple (processor.state, s);
        auto sound = processor.soundOf (processor.isEditingB());
        Fm::applySimple (sound, s);
        BesselParams::write (processor.state, sound);

        for (const auto& id : BesselParams::simpleIds())
            if (auto* p = processor.state.getParameter (id))
                BesselParams::set (processor.state, id, p->convertFrom0to1 (p->getDefaultValue()));
    });
    menu.addSubMenu ("SIMPLE knobs", simple);
    juce::PopupMenu pages;
    pages.addItem ("SIMPLE (few knobs, MORPH)", true, processor.page == Page::simple, [this] { showPage (Page::simple); });
    pages.addItem ("CLASSIC (all the operators)", true, processor.page == Page::classic, [this] { showPage (Page::classic); });
    pages.addItem ("FX (character, filter, chorus, delay, space)", true, processor.page == Page::fx, [this] { showPage (Page::fx); });
    pages.addItem ("LAB (tunings, partials, steps)", true, processor.page == Page::lab, [this] { showPage (Page::lab); });
    pages.addItem ("GRAVITY (the operators as planets)", true, processor.page == Page::gravity, [this] { showPage (Page::gravity); });
    pages.addItem ("LIBRARY (sounds, banks, saving)", true, processor.page == Page::library, [this] { showPage (Page::library); });
    menu.addSubMenu ("Page", pages);
    menu.addSeparator();
    auto& state = processor.state;
    const auto oscSync = BesselParams::get (state, "osc_sync") > 0.5f;
    menu.addItem ("Oscillators restart on every note (key sync)", true, oscSync,
                  [&state, oscSync] { BesselParams::set (state, "osc_sync", oscSync ? 0.0f : 1.0f); });
    menu.addItem ("Silence everything now (panic)", [this] { processor.panicRequested = true; });
    menu.addSeparator();

    juce::PopupMenu sizes;
    sizes.addItem ("Fit the screen", [this] { const auto size = fitToScreen(); setSize (size.x, size.y); });
    sizes.addSeparator();

    for (const auto& [name, scale] : windowSizes)
    {
        const auto width = (int) ((float) pageWidth * scale), height = (int) ((float) pageHeight * scale);
        sizes.addItem (juce::String (name) + "  (" + juce::String (width) + " x " + juce::String (height) + ")", true,
                       getWidth() == width, [this, width, height] { setSize (width, height); });
    }

    sizes.addSeparator();
    sizes.addItem ("Or drag the window's corner", false, false, nullptr);
    menu.addSubMenu ("Window size", sizes);
}
