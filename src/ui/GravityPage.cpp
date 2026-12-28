#include "GravityPage.h"

#include <cmath>

using namespace BesselColours;

namespace
{
    // Le tre cornici di destra, nelle coordinate della pagina GRAVITY
    constexpr int column = 896, orbitsTop = 0, collisionsTop = 346, planetTop = 538;
    constexpr float squash = 0.62f; // le orbite viste un po' di sbieco (come nel motore)

    juce::String ratioText (const Fm::OperatorPatch& op)
    {
        if (op.fixed)
        {
            const auto hz = std::pow (10.0f, (float) (op.coarse & 3) + op.fine / 100.0f);
            return hz < 1000.0f ? juce::String (juce::roundToInt (hz)) + " Hz" : juce::String (hz / 1000.0f, 1) + " kHz";
        }

        return juce::String::fromUTF8 ("×") + juce::String (Fm::ratioOf (op), 2);
    }
}

GravityPage::GravityPage (BesselProcessor& p) : processor (p)
{
    specs = {
        // ORBITS
        { "orbit_speed", "SPEED", column + 56, orbitsTop + 84, 60, violet, "How long one orbit takes (in bars; the outer planets go two, four, eight times slower)" },
        { "orbit_pull", "PULL", column + 150, orbitsTop + 84, 60, violet, "Gravity: to the right all the planets come closer (more modulation), to the left they drift away" },
        { "orbit_chaos", "CHAOS", column + 244, orbitsTop + 84, 60, magenta, "The orbits wobble: every planet drifts closer and farther on its own" },
        { "orbit_spread", "SPREAD", column + 338, orbitsTop + 84, 60, blue, "How stretched the orbits are: at zero they are circles (the sound stands still), up = the modulation breathes" },
        // COLLISIONS
        { "debris", "DEBRIS", column + 50, collisionsTop + 120, 56, magenta, "How strong a collision is (and how much debris flies)" },
        // AUDIO PLANET
        { "audio_input", "INPUT", column + 50, planetTop + 92, 48, blue, "How loud the audio coming in is (how much it modulates)" },
        { "audio_follow", "FOLLOW", column + 140, planetTop + 92, 48, blue, "To the left the audio itself modulates; to the right only its loudness moves operator 8" },
    };

    for (const auto& spec : specs)
        addKnob (spec);

    const char* collisionNames[] { "NOTHING", "SPARK", "SWAP", "GLITCH" };
    const char* collisionTips[] { "The planets pass through each other", "SPARK: a burst of feedback on the two planets",
                                  "SWAP: the two planets exchange their ratios (until they meet again)", "GLITCH: the note stutters" };

    for (int i = 0; i < 4; ++i)
        choices.push_back ({ "collisions", i, addButton (collisionNames[i], { column + 16 + i * 92, collisionsTop + 34, 86, 28 }, collisionTips[i]) });

    for (auto& c : choices)
        c.button->onClick = [this, id = c.id, v = c.value] { BesselParams::set (processor.state, id, (float) v); refresh(); };

    toggles = {
        { "orbit_sync", addButton ("SYNC", { column + 16, orbitsTop + 176, 116, 30 }, "The orbits follow the song: the same bar, the same sky") },
        { "orbit_freeze", addButton ("FREEZE", { column + 140, orbitsTop + 176, 116, 30 }, "The planets stop where they are") },
        { "slingshot", addButton ("SLINGSHOT", { column + 264, orbitsTop + 176, 116, 30 }, "Hit a key hard and the planets are thrown out, then fall back in") },
        { "audio_planet", addButton ("AUDIO PLANET", { column + 16, planetTop + 28, 150, 24 },
                                     "Operator 8 becomes the audio coming into BESSEL (send it a track in your DAW): FM with drums or a voice") },
    };

    for (auto& [id, button] : toggles)
        button->onClick = [this, id = id] { BesselParams::set (processor.state, id, value (id) > 0.5f ? 0.0f : 1.0f); refresh(); };

    // Il cielo: le stelle, una volta sola
    const auto area = sky().toNearestInt();
    stars = juce::Image (juce::Image::ARGB, area.getWidth(), area.getHeight(), true);
    juce::Graphics g (stars);
    juce::ColourGradient glow (juce::Colour (0xff1a1230), (float) area.getWidth() * 0.5f, (float) area.getHeight() * 0.5f,
                               juce::Colour (0xff050409), 0.0f, 0.0f, true);
    g.setGradientFill (glow);
    g.fillAll();
    juce::Random random (27122026);

    for (int i = 0; i < 260; ++i)
    {
        const auto size = random.nextFloat() < 0.9f ? 1.0f : 1.8f;
        g.setColour (juce::Colours::white.withAlpha (0.15f + 0.55f * random.nextFloat()));
        g.fillEllipse (random.nextFloat() * (float) area.getWidth(), random.nextFloat() * (float) area.getHeight(), size, size);
    }
}

GravityPage::~GravityPage() = default;

void GravityPage::addKnob (const Knob& spec)
{
    auto* k = knobs.add (new juce::Slider());
    k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k->setPopupMenuEnabled (false);
    k->getProperties().set ("margin", 12);
    k->getProperties().set ("ring", spec.colour.toString());
    k->setTooltip (spec.tip);

    if (auto* param = processor.state.getParameter (spec.id))
    {
        k->getProperties().set ("origin", (double) param->getDefaultValue());
        k->setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    }

    attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (processor.state, spec.id, *k));
    k->onValueChange = [this] { repaint(); };
    k->addMouseListener (this, false);
    addAndMakeVisible (k);
}

juce::TextButton* GravityPage::addButton (const juce::String& label, juce::Rectangle<int> bounds, const juce::String& tip)
{
    auto* b = buttons.add (new juce::TextButton (label));
    b->setBounds (bounds);
    b->setTooltip (tip);
    addAndMakeVisible (b);
    return b;
}

float GravityPage::value (const char* id) const
{
    return BesselParams::get (processor.state, id);
}

void GravityPage::resized()
{
    for (size_t i = 0; i < specs.size(); ++i)
        knobs[(int) i]->setBounds (specs[i].x - specs[i].size / 2, specs[i].y - specs[i].size / 2, specs[i].size, specs[i].size);
}

float GravityPage::scale() const
{
    return std::min (sky().getWidth(), sky().getHeight() / squash) / 1.9f;
}

juce::Point<float> GravityPage::toScreen (float x, float y) const
{
    return { sky().getCentreX() + x * scale(), sky().getCentreY() - 10.0f + y * scale() };
}

void GravityPage::refresh()
{
    juce::String look;

    for (auto& c : choices)
    {
        const auto on = (int) value (c.id) == c.value;
        c.button->setToggleState (on, juce::dontSendNotification);
        look << (on ? "1" : "0");
    }

    for (auto& [id, button] : toggles)
    {
        button->setToggleState (value (id) > 0.5f, juce::dontSendNotification);
        look << (value (id) > 0.5f ? "1" : "0");
    }

    if (look != lastLook)
    {
        lastLook = look;
        repaint();
    }

    // I pianeti dal motore, e le scie
    auto& gravity = processor.engine.gravity;
    trailWrite = (trailWrite + 1) % trailLength;

    for (int k = 0; k < Fm::numOperators; ++k)
    {
        shown[(size_t) k] = gravity.shown[(size_t) k].load();
        suns[(size_t) k] = gravity.sun[(size_t) k].load();
        targets[(size_t) k] = gravity.target[(size_t) k].load();
        where[(size_t) k] = toScreen (gravity.x[(size_t) k].load(), gravity.y[(size_t) k].load());
        trails[(size_t) k][(size_t) trailWrite] = where[(size_t) k];
        trailCount[(size_t) k] = shown[(size_t) k] && ! suns[(size_t) k] ? std::min (trailLength, trailCount[(size_t) k] + 1) : 0;
    }

    // Un urto nuovo: il lampo
    const auto collisions = gravity.collisions.load();

    if (collisions != seenCollisions)
    {
        seenCollisions = collisions;
        flash = 1.0f;
        flashAt = toScreen (gravity.collisionX.load(), gravity.collisionY.load());
    }

    flash = std::max (0.0f, flash - 0.05f);
    repaint (sky().toNearestInt().expanded (4));
}

void GravityPage::drawSky (juce::Graphics& g)
{
    const auto area = sky();
    g.drawImageAt (stars, (int) area.getX(), (int) area.getY());
    g.setColour (line);
    g.drawRect (area, 1.0f);

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (area.toNearestInt());

    Fm::Patch sound;
    BesselParams::read (processor.state, sound);
    const auto pull = std::exp2 ((0.5f - sound.orbitPull) * 2.0f);
    const auto spread = sound.orbitSpread;

    // Le orbite e gli anelli degli zeri di Bessel, intorno al bersaglio di ogni pianeta (le scritte "zero" una volta sola)
    auto zeroLabels = true;

    for (int k = 0; k < Fm::numOperators; ++k)
    {
        const auto t = targets[(size_t) k];

        if (! shown[(size_t) k] || suns[(size_t) k] || t < 0)
            continue;

        const auto colour = operatorColours[k];
        const auto centre = where[(size_t) t];
        const auto radius = Fm::Gravity::radiusForLevel (sound.op[k].level);
        juce::Path orbit;

        for (int i = 0; i <= 96; ++i)
        {
            const auto angle = (float) Fm::twoPi * (float) i / 96.0f;
            const auto d = radius * pull * (1.0f + spread * 0.7f * std::cos (angle)) * scale();
            const juce::Point<float> point (centre.x + d * std::cos (angle), centre.y + squash * d * std::sin (angle));

            if (i == 0)
                orbit.startNewSubPath (point);
            else
                orbit.lineTo (point);
        }

        g.setColour (colour.withAlpha (0.22f));
        g.strokePath (orbit, juce::PathStrokeType (0.8f));

        // Gli zeri: dove il pianeta fa sparire chi modula (solo per chi gira intorno a un sole)
        if (suns[(size_t) t])
        {
            int zero = 1;

            for (auto z : { Fm::besselZeros[0], Fm::besselZeros[1] })
            {
                const auto need = Fm::levelForIndex (z) - sound.op[k].level;
                const auto d = radius * std::exp2 (-need / 20.0f) * scale();

                if (d > 6.0f && d < area.getWidth())
                {
                    juce::Path ring;
                    ring.addEllipse (centre.x - d, centre.y - squash * d, 2.0f * d, 2.0f * squash * d);
                    juce::Path dotted;
                    const float dashes[] { 1.5f, 5.0f };
                    juce::PathStrokeType (1.0f).createDashedStroke (dotted, ring, dashes, 2);
                    g.setColour (violetLight.withAlpha (0.35f));
                    g.fillPath (dotted);
                    if (zeroLabels)
                        BesselDraw::text (g, "zero " + juce::String (zero), centre.x, centre.y - squash * d - 4.0f, 6.5f, violetLight.withAlpha (0.6f));
                }

                ++zero;
            }

            zeroLabels = false;
        }
    }

    // I legami pianeta → bersaglio
    for (int k = 0; k < Fm::numOperators; ++k)
    {
        const auto t = targets[(size_t) k];

        if (shown[(size_t) k] && ! suns[(size_t) k] && t >= 0)
        {
            g.setColour (operatorColours[k].withAlpha (0.35f));
            g.drawLine ({ where[(size_t) k], where[(size_t) t] }, 1.0f);
        }
    }

    // Le scie
    for (int k = 0; k < Fm::numOperators; ++k)
        for (int i = 1; i < trailCount[(size_t) k]; ++i)
        {
            const auto& p = trails[(size_t) k][(size_t) ((trailWrite - i + trailLength) % trailLength)];
            const auto fade = 1.0f - (float) i / (float) trailLength;
            g.setColour (operatorColours[k].withAlpha (0.45f * fade));
            const auto r = 1.0f + 3.0f * fade;
            g.fillEllipse (p.x - r, p.y - r, 2.0f * r, 2.0f * r);
        }

    // I soli
    juce::StringArray sunNames;

    for (int k = 0; k < Fm::numOperators; ++k)
    {
        if (! shown[(size_t) k] || ! suns[(size_t) k])
            continue;

        const auto c = where[(size_t) k];
        const auto level = processor.engine.operatorLevels[(size_t) k].load();
        juce::ColourGradient halo (blue.withAlpha (0.55f + 0.3f * level), c.x, c.y, blue.withAlpha (0.0f), c.x + 52.0f, c.y, true);
        g.setGradientFill (halo);
        g.fillEllipse (c.x - 52.0f, c.y - 52.0f, 104.0f, 104.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (c.x - 17.0f, c.y - 17.0f, 34.0f, 34.0f);
        BesselDraw::text (g, juce::String (k + 1), c.x, c.y + 5.0f, 13.0f, juce::Colour (0xff141020), juce::Justification::centred, 0.0f, true);
        sunNames.add (juce::String (k + 1));
    }

    if (! sunNames.isEmpty())
        BesselDraw::text (g, "CARRIERS " + sunNames.joinIntoString (juce::String::fromUTF8 (" · ")), area.getCentreX(), toScreen (0.0f, 0.0f).y + 70.0f, 8.0f, blue);

    // I pianeti
    for (int k = 0; k < Fm::numOperators; ++k)
    {
        if (! shown[(size_t) k] || suns[(size_t) k])
            continue;

        const auto c = where[(size_t) k];
        const auto colour = operatorColours[k];
        const auto r = 7.0f + 9.0f * sound.op[k].level / 99.0f;
        juce::ColourGradient halo (colour.withAlpha (0.5f), c.x, c.y, colour.withAlpha (0.0f), c.x + r * 2.2f, c.y, true);
        g.setGradientFill (halo);
        g.fillEllipse (c.x - r * 2.2f, c.y - r * 2.2f, r * 4.4f, r * 4.4f);
        juce::ColourGradient body (colour.brighter (0.6f), c.x - r * 0.4f, c.y - r * 0.4f, colour.darker (0.3f), c.x + r, c.y + r, true);
        g.setGradientFill (body);
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);

        if (k == dragging)
        {
            g.setColour (juce::Colours::white);
            g.drawEllipse (c.x - r - 3.0f, c.y - r - 3.0f, 2.0f * r + 6.0f, 2.0f * r + 6.0f, 1.2f);
        }

        const auto label = juce::String (k + 1) + juce::String::fromUTF8 (" · ") + (k == 7 && sound.audioPlanet ? juce::String ("AUDIO IN") : ratioText (sound.op[k]));
        BesselDraw::text (g, label, c.x + r + 6.0f, c.y + 4.0f, 8.0f, text, juce::Justification::left, 0.02f, true);
    }

    // Il lampo dell'ultima collisione, con i detriti
    if (flash > 0.0f)
    {
        const auto debris = value ("debris");
        juce::Random random (seenCollisions);

        for (int i = 0; i < 6 + (int) (debris * 18.0f); ++i)
        {
            const auto angle = random.nextFloat() * juce::MathConstants<float>::twoPi;
            const auto reach = (1.0f - flash) * (20.0f + 50.0f * debris) * (0.4f + random.nextFloat());
            g.setColour (juce::Colours::white.withAlpha (flash));
            g.drawLine (flashAt.x + std::cos (angle) * reach * 0.4f, flashAt.y + std::sin (angle) * reach * 0.4f,
                        flashAt.x + std::cos (angle) * reach, flashAt.y + std::sin (angle) * reach, 1.2f);
        }

        g.setColour (magenta.withAlpha (flash * 0.6f));
        g.fillEllipse (flashAt.x - 10.0f * flash, flashAt.y - 10.0f * flash, 20.0f * flash, 20.0f * flash);
    }

    BesselDraw::text (g, juce::String::fromUTF8 ("closer = stronger modulation · drag a planet · they really orbit, in time with the song"), area.getX() + 16.0f,
                      area.getY() + 22.0f, 8.0f, violetLight, juce::Justification::left, 0.04f);

    if (sound.orbitSpread <= 0.0f && sound.orbitChaos <= 0.0f)
        BesselDraw::text (g, "turn SPREAD up to set the planets in motion", area.getCentreX(), area.getBottom() - 36.0f, 8.5f, blue);

    BesselDraw::text (g, "the dotted rings are the Bessel zeros: a planet on a ring makes its target vanish", area.getX() + 16.0f, area.getBottom() - 12.0f,
                      7.5f, textDim, juce::Justification::left, 0.04f);
}

void GravityPage::paint (juce::Graphics& g)
{
    drawSky (g);

    for (size_t i = 0; i < specs.size(); ++i)
    {
        const auto& spec = specs[i];
        const auto bottom = (float) (spec.y + spec.size / 2);
        BesselDraw::text (g, spec.label, (float) spec.x, bottom + 12.0f, 7.5f, textDim);
        g.setColour (text);
        g.setFont (BesselDraw::mono (10.5f));
        g.drawText (knobs[(int) i]->getTextFromValue (knobs[(int) i]->getValue()), juce::Rectangle<float> ((float) spec.x - 50.0f, bottom + 16.0f, 100.0f, 14.0f),
                    juce::Justification::centred, false);
    }

    // ORBITS
    const auto cx = (float) column + 198.0f;
    BesselDraw::text (g, "SLINGSHOT: hit a key hard and the planets", cx, (float) orbitsTop + 236.0f, 7.5f, violetLight);
    BesselDraw::text (g, "are thrown out, then fall back in", cx, (float) orbitsTop + 250.0f, 7.5f, violetLight);
    BesselDraw::text (g, "every movement here is real modulation:", cx, (float) orbitsTop + 276.0f, 7.5f, textDim);
    BesselDraw::text (g, "what you see is what you hear", cx, (float) orbitsTop + 290.0f, 7.5f, textDim);

    // COLLISIONS
    const auto right = (float) column + 380.0f;
    BesselDraw::text (g, "SPARK: a burst of feedback", right, (float) collisionsTop + 96.0f, 7.0f, textDim, juce::Justification::right, 0.03f);
    BesselDraw::text (g, "SWAP: they exchange ratios", right, (float) collisionsTop + 112.0f, 7.0f, textDim, juce::Justification::right, 0.03f);
    BesselDraw::text (g, "GLITCH: the note stutters", right, (float) collisionsTop + 128.0f, 7.0f, textDim, juce::Justification::right, 0.03f);
    BesselDraw::text (g, juce::String (seenCollisions) + " collisions so far", right, (float) collisionsTop + 156.0f, 7.0f, magenta.withAlpha (0.8f),
                      juce::Justification::right, 0.03f);

    // AUDIO PLANET: l'onda che entra
    BesselDraw::text (g, "operator 8 is the audio coming in:", (float) column + 176.0f, (float) planetTop + 36.0f, 7.0f, textDim, juce::Justification::left, 0.03f);
    BesselDraw::text (g, "FM your sound with drums or a voice", (float) column + 176.0f, (float) planetTop + 48.0f, 7.0f, magenta, juce::Justification::left, 0.03f);
    const juce::Rectangle<float> wave ((float) column + 196.0f, (float) planetTop + 66.0f, 184.0f, 74.0f);
    BesselDraw::display (g, wave, blue);
    const auto write = processor.scopeWrite.load (std::memory_order_relaxed);
    juce::Path input;

    for (int i = 0; i < 184; ++i)
    {
        const auto index = (write - (184 - i) * 4 + BesselProcessor::scopeSize * 4) % BesselProcessor::scopeSize;
        const auto v = juce::jlimit (-1.0f, 1.0f, processor.scope[2][(size_t) index].load (std::memory_order_relaxed) * 2.0f);
        const juce::Point<float> point (wave.getX() + (float) i, wave.getCentreY() - v * wave.getHeight() * 0.45f);

        if (i == 0)
            input.startNewSubPath (point);
        else
            input.lineTo (point);
    }

    BesselDraw::glowStroke (g, input, value ("audio_planet") > 0.5f ? magenta : textDim, 1.2f);
}

void GravityPage::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;

        if (auto* knob = dynamic_cast<juce::Slider*> (e.originalComponent))
        {
            const auto index = knobs.indexOf (knob);

            if (index >= 0)
            {
                const auto id = juce::String (specs[(size_t) index].id);
                menu.addSectionHeader (specs[(size_t) index].label);
                menu.addItem ("Reset " + juce::String (specs[(size_t) index].label).toLowerCase(), [this, id]
                {
                    if (auto* param = processor.state.getParameter (id))
                        BesselParams::set (processor.state, id, param->convertFrom0to1 (param->getDefaultValue()));
                });
                menu.addSeparator();
            }
        }

        menu.addItem ("Gravity off (the planets stand still where the sound put them)", [this]
        {
            for (const auto* id : { "orbit_pull", "orbit_chaos", "orbit_spread", "slingshot", "collisions", "audio_planet" })
                if (auto* param = processor.state.getParameter (id))
                    BesselParams::set (processor.state, id, param->convertFrom0to1 (param->getDefaultValue()));

            refresh();
        });

        if (addCommonItems)
        {
            menu.addSeparator();
            addCommonItems (menu);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }

    if (e.originalComponent != this)
        return;

    // Un pianeta da trascinare
    dragging = -1;

    for (int k = 0; k < Fm::numOperators; ++k)
        if (shown[(size_t) k] && ! suns[(size_t) k] && where[(size_t) k].getDistanceFrom (e.position) < 18.0f)
            dragging = k;

    if (dragging >= 0)
        if (auto* param = processor.state.getParameter (BesselParams::opId (dragging, "level")))
            param->beginChangeGesture();
}

void GravityPage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;

    const auto t = targets[(size_t) dragging];

    if (t < 0)
        return;

    // La distanza dal bersaglio (togliendo lo sbieco e PULL) diventa il livello
    const auto centre = where[(size_t) t];
    const auto dx = (e.position.x - centre.x) / scale(), dy = (e.position.y - centre.y) / (scale() * squash);
    const auto pull = std::exp2 ((0.5f - value ("orbit_pull")) * 2.0f);
    const auto level = std::round (Fm::Gravity::levelForRadius (std::sqrt (dx * dx + dy * dy) / pull));

    if (auto* param = processor.state.getParameter (BesselParams::opId (dragging, "level")))
        param->setValueNotifyingHost (param->convertTo0to1 (level));

    repaint();
}

void GravityPage::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        if (auto* param = processor.state.getParameter (BesselParams::opId (dragging, "level")))
            param->endChangeGesture();

    dragging = -1;
}
