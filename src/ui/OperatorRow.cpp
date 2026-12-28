#include "OperatorRow.h"

using namespace BesselColours;

namespace
{
    const char* knobIds[OperatorRow::knobCount] { "coarse", "fine", "detune", "level", "vel", "rdepth", "fb" };
    const char* knobTips[OperatorRow::knobCount] {
        "COARSE: the ratio to the played note (0 = 0.5). With FIXED: 1, 10, 100 or 1000 Hz",
        "FINE: adds to the ratio (1.00 to 1.99). With FIXED: multiplies the frequency",
        "DETUNE: a few cents up or down, for a slow beating",
        "LEVEL: how loud this operator is. On a modulator: how much it changes the sound",
        "VEL: how much hitting the key harder makes it louder (or brighter, on a modulator)",
        "KEY: how much quieter it gets going up the keyboard (right-click for the curves and the break point)",
        "FB: feedback, the operator modulates itself: from pure to buzzy to noise"
    };

    // Il disegno di una forma d'onda in un rettangolo
    juce::Path wavePath (Fm::Wave wave, juce::Rectangle<float> r)
    {
        juce::Path p;

        for (int i = 0; i <= 48; ++i)
        {
            const auto phase = (float) i / 48.0f;
            const auto v = Fm::waveAt (wave, phase * 0.9999f);
            const auto x = r.getX() + r.getWidth() * phase;
            const auto y = r.getCentreY() - v * r.getHeight() * 0.5f;

            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }

        return p;
    }
}

OperatorRow::OperatorRow (BesselProcessor& p, int index) : processor (p), op (index)
{
    for (int i = 0; i < knobCount; ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        k.getProperties().set ("margin", 12);
        k.getProperties().set ("bipolar", i == 2);
        k.setTooltip (knobTips[i]);
        k.setPopupMenuEnabled (false);
        k.setDoubleClickReturnValue (false, 0.0);
        addAndMakeVisible (k);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, BesselParams::opId (op, knobIds[i]), k);
        k.onValueChange = [this] { repaint(); };
        k.addMouseListener (this, false);
    }

    for (auto* b : { &ratioButton, &fixedButton })
    {
        b->setClickingTogglesState (false);
        b->setTooltip (b == &ratioButton ? "RATIO: the frequency follows the keys (a multiple of the note)"
                                         : "FIXED: the frequency stays the same on every key (good for noises and drums)");
        addAndMakeVisible (*b);
    }

    ratioButton.onClick = [this] { BesselParams::set (processor.state, BesselParams::opId (op, "fixed"), 0.0f); refresh(); };
    fixedButton.onClick = [this] { BesselParams::set (processor.state, BesselParams::opId (op, "fixed"), 1.0f); refresh(); };
    refresh();
}

juce::Colour OperatorRow::colour() const
{
    return carrier ? blue : operatorColours[op];
}

void OperatorRow::resized()
{
    for (int i = 0; i < knobCount; ++i)
        knobs[i].setBounds (218 + i * 60 - 25, 5, 50, 50);

    ratioButton.setBounds (128, 14, 52, 22);
    fixedButton.setBounds (128, 40, 52, 22);
}

void OperatorRow::refresh()
{
    const auto& state = processor.state;
    const auto fixed = BesselParams::get (state, BesselParams::opId (op, "fixed")) > 0.5f;
    const auto wasOn = on, wasCarrier = carrier, wasSelected = selected;
    on = BesselParams::get (state, BesselParams::opId (op, "on")) > 0.5f;
    selected = processor.selectedOperator == op;

    const auto algorithm = (int) BesselParams::get (state, "algorithm");
    carrier = algorithm == Fm::matrixAlgorithm ? BesselParams::get (state, BesselParams::outId (op)) > 0.0f
                                               : Fm::algorithm (algorithm).carrier[(size_t) op];

    ratioButton.setToggleState (! fixed, juce::dontSendNotification);
    fixedButton.setToggleState (fixed, juce::dontSendNotification);

    const auto ring = colour().toString();

    for (int i = 0; i < knobCount; ++i)
    {
        if (knobs[i].getProperties()["ring"].toString() != ring)
        {
            knobs[i].getProperties().set ("ring", ring);
            knobs[i].repaint();
        }

        knobs[i].setAlpha (on ? 1.0f : 0.45f);
    }

    const auto newMeter = processor.engine.operatorLevels[(size_t) op].load (std::memory_order_relaxed);

    if (std::abs (newMeter - meter) > 0.004f || wasOn != on || wasCarrier != carrier || wasSelected != selected)
    {
        meter = newMeter;
        repaint();
    }
}

void OperatorRow::paint (juce::Graphics& g)
{
    const auto c = colour();
    const auto& state = processor.state;

    if (selected)
    {
        g.setColour (violet.withAlpha (0.08f));
        g.fillRect (getLocalBounds().toFloat());
        g.setColour (violet);
        g.fillRect (0.0f, 0.0f, 3.0f, (float) getHeight());
    }

    // La targhetta: numero, CAR (si sente) o MOD (modula), il LED che segue il volume
    const auto badge = badgeArea().toFloat();
    g.setColour (juce::Colour (0xff120e1c));
    g.fillRect (badge);
    g.setColour (c.withAlpha (on ? 0.18f : 0.06f));
    g.fillRect (badge);
    g.setColour (on ? c : textDim);
    g.drawRect (badge, 1.4f);
    BesselDraw::text (g, juce::String (op + 1), badge.getCentreX(), badge.getY() + 36.0f, 18.0f, on ? juce::Colours::white : textDim, juce::Justification::centred, 0.0f, true);
    BesselDraw::text (g, on ? (carrier ? "CAR" : "MOD") : "OFF", badge.getCentreX(), badge.getBottom() - 6.0f, 6.5f, on ? c : textDim, juce::Justification::centred, 0.15f, true);
    g.setColour (c.withAlpha (0.25f + 0.75f * std::sqrt (meter)));
    g.fillEllipse (badge.getRight() - 9.0f, badge.getY() + 3.5f, 5.0f, 5.0f);

    // La forma d'onda
    const auto wave = (Fm::Wave) (int) BesselParams::get (state, BesselParams::opId (op, "wave"));
    const auto wr = waveArea().toFloat();
    g.setColour (display);
    g.fillRect (wr);
    g.setColour (line);
    g.drawRect (wr, 1.0f);
    BesselDraw::glowStroke (g, wavePath (wave, wr.reduced (5.0f, 6.0f)), violetLight, 1.3f);
    BesselDraw::text (g, juce::String (Fm::waveName (wave)).toUpperCase(), wr.getCentreX(), wr.getBottom() + 13.0f, 6.5f, textDim, juce::Justification::centred, 0.15f);

    // I valori sotto le manopole
    for (int i = 0; i < knobCount; ++i)
    {
        auto valueText = knobs[i].getTextFromValue (knobs[i].getValue());

        if (i == 0 && BesselParams::get (state, BesselParams::opId (op, "fixed")) > 0.5f)
        {
            const auto coarse = (int) BesselParams::get (state, BesselParams::opId (op, "coarse"));
            const auto fine = BesselParams::get (state, BesselParams::opId (op, "fine"));
            const auto hz = std::pow (10.0f, (float) (coarse & 3) + fine / 100.0f);
            valueText = hz < 1000.0f ? juce::String (hz, hz < 10.0f ? 2 : 1) + " Hz" : juce::String (hz / 1000.0f, 2) + " kHz";
        }
        else if (i == 0)
        {
            const auto coarse = (int) knobs[0].getValue();
            const auto fine = BesselParams::get (state, BesselParams::opId (op, "fine"));
            valueText = juce::String ((coarse == 0 ? 0.5f : (float) coarse) * (1.0f + fine / 100.0f), 2);
        }

        g.setColour (text.withAlpha (on ? 0.92f : 0.5f));
        g.setFont (BesselDraw::mono (11.5f));
        g.drawText (valueText, 218 + i * 60 - 30, 58, 60, 16, juce::Justification::centred, false);
    }

    // Il piccolo inviluppo: quattro fasi e la tenuta
    const auto er = envelopeArea().toFloat();
    g.setColour (display);
    g.fillRect (er);
    g.setColour (line);
    g.drawRect (er, 1.0f);
    {
        float rates[4], levels[4];

        for (int i = 0; i < 4; ++i)
        {
            rates[i] = BesselParams::get (state, BesselParams::opId (op, ("r" + std::to_string (i + 1)).c_str()));
            levels[i] = BesselParams::get (state, BesselParams::opId (op, ("l" + std::to_string (i + 1)).c_str()));
        }

        const auto inner = er.reduced (8.0f, 6.0f);
        auto width = [] (float rate) { return 0.06f + 0.94f * std::pow (1.0f - rate / 99.0f, 1.6f); };
        const float widths[5] { width (rates[0]), width (rates[1]), width (rates[2]), 0.5f, width (rates[3]) };
        const auto total = widths[0] + widths[1] + widths[2] + widths[3] + widths[4];
        auto y = [&inner] (float level) { return inner.getBottom() - inner.getHeight() * level / 99.0f; };

        juce::Path p;
        auto x = inner.getX();
        p.startNewSubPath (x, y (levels[3]));
        const float targets[5] { levels[0], levels[1], levels[2], levels[2], levels[3] };

        for (int i = 0; i < 5; ++i)
        {
            x += inner.getWidth() * widths[i] / total;
            p.lineTo (x, y (targets[i]));
        }

        juce::Path fill (p);
        fill.lineTo (x, inner.getBottom());
        fill.lineTo (inner.getX(), inner.getBottom());
        fill.closeSubPath();
        g.setColour (c.withAlpha (0.13f));
        g.fillPath (fill);
        BesselDraw::glowStroke (g, p, on ? c : textDim, 1.4f);
    }

    // Il misuratore d'uscita
    const auto mr = meterArea().toFloat();
    g.setColour (display);
    g.fillRect (mr);
    g.setColour (line);
    g.drawRect (mr, 1.0f);
    const auto h = (mr.getHeight() - 4.0f) * std::sqrt (juce::jlimit (0.0f, 1.0f, meter));
    g.setColour (c.withAlpha (0.85f));
    g.fillRect (mr.getX() + 2.0f, mr.getBottom() - 2.0f - h, mr.getWidth() - 4.0f, h);
}

void OperatorRow::mouseDown (const juce::MouseEvent& e)
{
    const auto local = e.getEventRelativeTo (this).getPosition();

    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    if (e.originalComponent != this)
    {
        if (onSelect)
            onSelect (op);

        return;
    }

    if (waveArea().contains (local))
        showWaveMenu();

    if (onSelect)
        onSelect (op);
}

void OperatorRow::showWaveMenu()
{
    juce::PopupMenu menu;
    const auto current = (int) BesselParams::get (processor.state, BesselParams::opId (op, "wave"));

    for (int w = 0; w < (int) Fm::Wave::count; ++w)
        menu.addItem (Fm::waveName ((Fm::Wave) w), true, w == current,
                      [this, w] { BesselParams::set (processor.state, BesselParams::opId (op, "wave"), (float) w); repaint(); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (waveArea())));
}

void OperatorRow::addOperatorItems (juce::PopupMenu& menu)
{
    auto& state = processor.state;
    auto setter = [this] (const char* name, float v) { return [this, name, v] { BesselParams::set (processor.state, BesselParams::opId (op, name), v); refresh(); repaint(); }; };

    menu.addItem (on ? "Turn operator " + juce::String (op + 1) + " off" : "Turn operator " + juce::String (op + 1) + " on", setter ("on", on ? 0.0f : 1.0f));

    juce::PopupMenu waves;
    const auto wave = (int) BesselParams::get (state, BesselParams::opId (op, "wave"));

    for (int w = 0; w < (int) Fm::Wave::count; ++w)
        waves.addItem (Fm::waveName ((Fm::Wave) w), true, w == wave, setter ("wave", (float) w));

    menu.addSubMenu ("Wave", waves);

    const auto fixed = BesselParams::get (state, BesselParams::opId (op, "fixed")) > 0.5f;
    menu.addItem ("Ratio (follows the keys)", true, ! fixed, setter ("fixed", 0.0f));
    menu.addItem ("Fixed frequency", true, fixed, setter ("fixed", 1.0f));
    menu.addSeparator();

    // Lo scaling della tastiera: punto di rottura, profondità e curve dei due lati
    juce::PopupMenu keys;
    juce::PopupMenu breaks;
    const auto breakPoint = (int) BesselParams::get (state, BesselParams::opId (op, "break"));

    for (int octave = 0; octave <= 7; ++octave)
    {
        const auto v = 3 + octave * 12; // C0, C1...
        breaks.addItem (BesselParams::breakPointName (v), true, v == breakPoint, setter ("break", (float) v));
    }

    keys.addSubMenu ("Break point (now " + BesselParams::breakPointName (breakPoint) + ")", breaks);

    for (const auto& [side, depthId, curveId] : { std::tuple { juce::String ("Left (below the break point)"), "ldepth", "lcurve" },
                                                  std::tuple { juce::String ("Right (above the break point)"), "rdepth", "rcurve" } })
    {
        juce::PopupMenu sideMenu;
        const auto depth = BesselParams::get (state, BesselParams::opId (op, depthId));
        const auto curve = (int) BesselParams::get (state, BesselParams::opId (op, curveId));

        for (int c = 0; c < 4; ++c)
            sideMenu.addItem ("Curve " + BesselParams::curveNames()[c], true, c == curve, setter (curveId, (float) c));

        sideMenu.addSeparator();

        for (int d : { 0, 20, 40, 60, 80, 99 })
            sideMenu.addItem ("Depth " + juce::String (d), true, std::abs (depth - (float) d) < 0.5f, setter (depthId, (float) d));

        keys.addSubMenu (side + "  (depth " + juce::String ((int) depth) + ")", sideMenu);
    }

    menu.addSubMenu ("Keyboard scaling", keys);

    juce::PopupMenu rates;
    const auto rs = (int) BesselParams::get (state, BesselParams::opId (op, "rs"));

    for (int i = 0; i <= 7; ++i)
        rates.addItem (juce::String (i) + (i == 0 ? "  (same speed on every key)" : i == 7 ? "  (high notes much faster)" : ""), true, i == rs, setter ("rs", (float) i));

    menu.addSubMenu ("Rate scaling (high notes, faster envelope)", rates);

    juce::PopupMenu ams;
    const auto am = (int) BesselParams::get (state, BesselParams::opId (op, "ams"));

    for (int i = 0; i <= 3; ++i)
        ams.addItem (juce::String (i) + (i == 0 ? "  (off)" : ""), true, i == am, setter ("ams", (float) i));

    menu.addSubMenu ("LFO on the volume (amp mod sensitivity)", ams);
    menu.addSeparator();

    menu.addItem ("Copy operator " + juce::String (op + 1), [this]
    {
        Fm::Patch patch;
        BesselParams::read (processor.state, patch);
        OperatorClipboard::copied = patch.op[op];
        OperatorClipboard::hasCopy = true;
    });

    menu.addItem ("Paste on operator " + juce::String (op + 1), OperatorClipboard::hasCopy, false, [this]
    {
        BesselParams::writeOperator (processor.state, op, OperatorClipboard::copied);
        refresh();
        repaint();
    });

    menu.addItem ("Reset operator " + juce::String (op + 1), [this]
    {
        Fm::OperatorPatch fresh;
        fresh.level = 0.0f;
        BesselParams::writeOperator (processor.state, op, fresh);
        refresh();
        repaint();
    });
}

void OperatorRow::showMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("OPERATOR " + juce::String (op + 1));
    addOperatorItems (menu);

    if (addCommonItems)
    {
        menu.addSeparator();
        addCommonItems (menu);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}
