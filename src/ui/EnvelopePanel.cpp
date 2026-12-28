#include "EnvelopePanel.h"

using namespace BesselColours;

namespace
{
    // Quanto è largo un tratto: più lenta la fase, più lungo il tratto
    float segmentWidth (float rate) { return 0.06f + 0.94f * std::pow (1.0f - rate / 99.0f, 1.6f); }
}

EnvelopePanel::EnvelopePanel (BesselProcessor& p) : processor (p)
{
    for (int i = 0; i < 8; ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        k.getProperties().set ("margin", 9);
        k.setPopupMenuEnabled (false);
        k.onValueChange = [this] { repaint(); };
        addAndMakeVisible (k);
    }

    pitchButton.setClickingTogglesState (false);
    pitchButton.setTooltip ("Show the pitch envelope: it bends the pitch of the whole sound (the operators that follow the note)");
    pitchButton.onClick = [this]
    {
        processor.showsPitchEnvelope = ! pitch;
        showPitch (! pitch);
    };
    addAndMakeVisible (pitchButton);

    pitch = processor.showsPitchEnvelope;
    showOperator (processor.selectedOperator);
}

juce::String EnvelopePanel::rateId (int i) const
{
    return pitch ? "pitch_r" + juce::String (i + 1) : BesselParams::opId (op, ("r" + std::to_string (i + 1)).c_str());
}

juce::String EnvelopePanel::levelId (int i) const
{
    return pitch ? "pitch_l" + juce::String (i + 1) : BesselParams::opId (op, ("l" + std::to_string (i + 1)).c_str());
}

void EnvelopePanel::attach()
{
    for (int i = 0; i < 8; ++i)
    {
        attachments[i].reset();
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, i < 4 ? rateId (i) : levelId (i - 4), knobs[i]);

        if (pitch)
            knobs[i].setTooltip (i < 4 ? "R" + juce::String (i + 1) + ": how fast the pitch moves in stage " + juce::String (i + 1) + " (99 = at once)"
                                       : "L" + juce::String (i - 3) + (i == 7 ? ": where the pitch starts and where it goes after the key is up (50 = the right note)"
                                                                     : i == 6 ? ": the pitch held while the key is down (50 = the right note)"
                                                                              : ": the pitch stage " + juce::String (i - 3) + " goes to (50 = the right note)"));
        else
            knobs[i].setTooltip (i < 4 ? "R" + juce::String (i + 1) + ": how fast stage " + juce::String (i + 1) + " moves (99 = at once)"
                                       : "L" + juce::String (i - 3) + (i == 6 ? ": the level held while the key is down (sustain)" : i == 7 ? ": where the sound ends after the key is up" : ": the level stage " + juce::String (i - 3) + " goes to"));
    }

    pitchButton.setToggleState (pitch, juce::dontSendNotification);
    lastLook.clear();
    refresh();
    repaint();
}

void EnvelopePanel::showOperator (int newOp)
{
    if (newOp == op && pitch == processor.showsPitchEnvelope)
        return;

    op = newOp;
    pitch = processor.showsPitchEnvelope;
    attach();
}

void EnvelopePanel::showPitch (bool show)
{
    if (show == pitch)
        return;

    pitch = show;
    attach();
}

juce::Colour EnvelopePanel::colour() const
{
    if (pitch)
        return magenta;

    const auto algorithm = (int) BesselParams::get (processor.state, "algorithm");
    const auto carrier = algorithm == Fm::matrixAlgorithm ? BesselParams::get (processor.state, BesselParams::outId (op)) > 0.0f
                                                          : Fm::algorithm (algorithm).carrier[(size_t) op];
    return carrier ? blue : operatorColours[op];
}

void EnvelopePanel::refresh()
{
    const auto c = colour().toString();
    juce::String look = c;

    for (int i = 0; i < 8; ++i)
    {
        knobs[i].getProperties().set ("ring", i < 4 ? c : violet.toString());
        look << "," << knobs[i].getValue();
    }

    if (look != lastLook)
    {
        lastLook = look;

        for (auto& k : knobs)
            k.repaint();

        repaint();
    }
}

void EnvelopePanel::resized()
{
    for (int i = 0; i < 8; ++i)
        knobs[i].setBounds (34 + i * 44 - 20, 190, 40, 40);

    pitchButton.setBounds (getWidth() - 72, 8, 58, 18);
}

void EnvelopePanel::values (float* rates, float* levels) const
{
    for (int i = 0; i < 4; ++i)
    {
        rates[i] = BesselParams::get (processor.state, rateId (i));
        levels[i] = BesselParams::get (processor.state, levelId (i));
    }
}

std::array<juce::Point<float>, 6> EnvelopePanel::points() const
{
    float rates[4], levels[4];
    values (rates, levels);
    const auto inner = displayArea().reduced (14.0f, 14.0f);
    const float widths[5] { segmentWidth (rates[0]), segmentWidth (rates[1]), segmentWidth (rates[2]), 0.45f, segmentWidth (rates[3]) };
    const auto total = 3.0f + 0.45f + 1.0f; // la scala resta fissa: trascinando un punto non si muovono gli altri
    auto y = [&inner] (float level) { return inner.getBottom() - inner.getHeight() * level / 99.0f; };

    std::array<juce::Point<float>, 6> p;
    auto x = inner.getX();
    p[0] = { x, y (levels[3]) };
    const float targets[5] { levels[0], levels[1], levels[2], levels[2], levels[3] };

    for (int i = 0; i < 5; ++i)
    {
        x += inner.getWidth() * widths[i] / total;
        p[(size_t) i + 1] = { x, y (targets[i]) };
    }

    return p;
}

void EnvelopePanel::paint (juce::Graphics& g)
{
    const auto c = colour();
    const auto area = displayArea();
    const auto inner = area.reduced (14.0f, 14.0f);
    auto y = [&inner] (float level) { return inner.getBottom() - inner.getHeight() * level / 99.0f; };

    if (pitch)
    {
        BesselDraw::text (g, juce::String::fromUTF8 ("PITCH · ENVELOPE"), 14.0f, 22.0f, 9.5f, violetLight, juce::Justification::left, 0.28f);
        BesselDraw::text (g, "the whole sound", (float) getWidth() - 80.0f, 22.0f, 7.5f, c, juce::Justification::right, 0.1f);
    }
    else
    {
        const auto wave = (Fm::Wave) (int) BesselParams::get (processor.state, BesselParams::opId (op, "wave"));
        const auto coarse = (int) BesselParams::get (processor.state, BesselParams::opId (op, "coarse"));
        const auto fine = BesselParams::get (processor.state, BesselParams::opId (op, "fine"));
        BesselDraw::text (g, "OP " + juce::String (op + 1) + juce::String::fromUTF8 (" · ENVELOPE"), 14.0f, 22.0f, 9.5f, violetLight, juce::Justification::left, 0.28f);
        BesselDraw::text (g, juce::String (Fm::waveName (wave)).toUpperCase() + juce::String::fromUTF8 (" · RATIO ")
                             + juce::String ((coarse == 0 ? 0.5f : (float) coarse) * (1.0f + fine / 100.0f), 2),
                          (float) getWidth() - 80.0f, 22.0f, 7.5f, c, juce::Justification::right, 0.1f);
    }

    BesselDraw::display (g, area, c);
    const float dashes[] { 2.0f, 4.0f };

    if (pitch)
    {
        // La nota giusta in mezzo; un'ottava sopra e sotto (livelli 82 e 18)
        for (const auto& [level, label] : { std::pair { 82.0f, "+1 oct" }, std::pair { 18.0f, "-1 oct" } })
        {
            g.setColour (lineSoft);
            g.drawDashedLine ({ area.getX(), y (level), area.getRight(), y (level) }, dashes, 2, 1.0f);
            BesselDraw::text (g, label, area.getRight() - 6.0f, y (level) - 3.0f, 6.5f, textDim, juce::Justification::right, 0.05f);
        }

        g.setColour (c.withAlpha (0.35f));
        g.drawHorizontalLine ((int) y (50.0f), area.getX() + 2.0f, area.getRight() - 2.0f);
        BesselDraw::text (g, "note", area.getRight() - 6.0f, y (50.0f) - 3.0f, 6.5f, c.withAlpha (0.8f), juce::Justification::right, 0.05f);
    }
    else
    {
        for (int i = 1; i < 4; ++i)
        {
            const auto lineY = area.getY() + area.getHeight() * (float) i / 4.0f;
            g.setColour (lineSoft);
            g.drawDashedLine ({ area.getX(), lineY, area.getRight(), lineY }, dashes, 2, 1.0f);
        }
    }

    const auto p = points();
    juce::Path path;
    path.startNewSubPath (p[0]);

    for (size_t i = 1; i < p.size(); ++i)
        path.lineTo (p[i]);

    juce::Path fill (path);
    const auto floor = pitch ? y (50.0f) : area.getBottom() - 14.0f; // il pitch si colora dalla nota giusta
    fill.lineTo (p[5].x, floor);
    fill.lineTo (p[0].x, floor);
    fill.closeSubPath();
    g.setColour (c.withAlpha (0.14f));
    g.fillPath (fill);
    BesselDraw::glowStroke (g, path, c, 2.0f);

    // I punti: 1, 2, 3 e la fine
    const size_t handles[] { 1, 2, 3, 5 };

    for (int i = 0; i < 4; ++i)
    {
        const auto& q = p[handles[i]];
        const auto hot = draggingPoint == i;
        g.setColour (juce::Colour (0xff120e1c));
        g.fillEllipse (q.x - 4.5f, q.y - 4.5f, 9.0f, 9.0f);
        g.setColour (hot ? juce::Colours::white : c);
        g.drawEllipse (q.x - 4.5f, q.y - 4.5f, 9.0f, 9.0f, 1.5f);

        if (i < 3)
            BesselDraw::text (g, juce::String (i + 1), q.x, q.y - 9.0f, 7.5f, violetLight, juce::Justification::centred, 0.0f, true);
    }

    BesselDraw::text (g, "key up", p[4].x + 2.0f, p[4].y - 8.0f, 7.0f, textDim, juce::Justification::left, 0.1f);

    const char* names[] { "R1", "R2", "R3", "R4", "L1", "L2", "L3", "L4" };

    for (int i = 0; i < 8; ++i)
    {
        BesselDraw::text (g, names[i], (float) (34 + i * 44), 243.0f, 7.5f, textDim);
        g.setColour (text);
        g.setFont (BesselDraw::mono (10.5f));
        g.drawText (juce::String ((int) std::round (knobs[i].getValue())), 34 + i * 44 - 20, 247, 40, 14, juce::Justification::centred, false);
    }
}

void EnvelopePanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (pitch ? juce::String ("PITCH ENVELOPE") : "ENVELOPE OF OPERATOR " + juce::String (op + 1));

        auto shape = [this] (std::array<float, 4> r, std::array<float, 4> l)
        {
            return [this, r, l]
            {
                for (int i = 0; i < 4; ++i)
                {
                    BesselParams::set (processor.state, rateId (i), r[(size_t) i]);
                    BesselParams::set (processor.state, levelId (i), l[(size_t) i]);
                }

                repaint();
            };
        };

        if (pitch)
        {
            menu.addItem ("Flat (the pitch does not move)", shape ({ 99, 99, 99, 99 }, { 50, 50, 50, 50 }));
            menu.addItem ("Drop into the note (toms, kicks, zaps)", shape ({ 99, 55, 99, 99 }, { 72, 50, 50, 50 }));
            menu.addItem ("Scoop up into the note (brass)", shape ({ 99, 72, 99, 99 }, { 45, 50, 50, 50 }));
            menu.addItem ("Fall after the key is up", shape ({ 99, 99, 99, 45 }, { 50, 50, 50, 32 }));
            menu.addItem ("Slow rise of one octave", shape ({ 32, 99, 99, 99 }, { 82, 82, 82, 50 }));
            menu.addItem ("Wobble in and settle", shape ({ 80, 70, 60, 99 }, { 54, 47, 50, 50 }));
        }
        else
        {
            menu.addItem ("Organ (on while the key is down)", shape ({ 99, 99, 99, 90 }, { 99, 99, 99, 0 }));
            menu.addItem ("Piano (hit, then fades)", shape ({ 96, 30, 25, 60 }, { 99, 80, 0, 0 }));
            menu.addItem ("Pluck (short)", shape ({ 99, 60, 40, 60 }, { 99, 0, 0, 0 }));
            menu.addItem ("Swell (slow attack)", shape ({ 45, 30, 25, 40 }, { 99, 95, 90, 0 }));
            menu.addItem ("Bell (long ring)", shape ({ 99, 30, 20, 30 }, { 99, 60, 0, 0 }));
        }

        menu.addSeparator();
        menu.addItem (pitch ? "Show the envelope of operator " + juce::String (op + 1) : juce::String ("Show the pitch envelope"), [this]
        {
            processor.showsPitchEnvelope = ! pitch;
            showPitch (! pitch);
        });

        if (addCommonItems)
        {
            menu.addSeparator();
            addCommonItems (menu);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }

    const auto p = points();
    const size_t handles[] { 1, 2, 3, 5 };
    draggingPoint = -1;

    for (int i = 0; i < 4; ++i)
        if (p[handles[i]].getDistanceFrom (e.position) < 10.0f)
            draggingPoint = i;

    if (draggingPoint >= 0)
    {
        startRate = BesselParams::get (processor.state, rateId (draggingPoint));
        startLevel = BesselParams::get (processor.state, levelId (draggingPoint));

        for (const auto& id : { rateId (draggingPoint), levelId (draggingPoint) })
            if (auto* param = processor.state.getParameter (id))
                param->beginChangeGesture();
    }
}

void EnvelopePanel::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingPoint < 0)
        return;

    const auto inner = displayArea().reduced (14.0f, 14.0f);
    const auto level = juce::jlimit (0.0f, 99.0f, startLevel - (float) e.getDistanceFromDragStartY() * 99.0f / inner.getHeight());
    const auto rate = juce::jlimit (0.0f, 99.0f, startRate - (float) e.getDistanceFromDragStartX() * 0.5f);

    if (auto* param = processor.state.getParameter (levelId (draggingPoint)))
        param->setValueNotifyingHost (param->convertTo0to1 (level));

    if (auto* param = processor.state.getParameter (rateId (draggingPoint)))
        param->setValueNotifyingHost (param->convertTo0to1 (rate));

    repaint();
}

void EnvelopePanel::mouseUp (const juce::MouseEvent&)
{
    if (draggingPoint >= 0)
        for (const auto& id : { rateId (draggingPoint), levelId (draggingPoint) })
            if (auto* param = processor.state.getParameter (id))
                param->endChangeGesture();

    draggingPoint = -1;
    repaint();
}
