#include "LabPage.h"

#include <cmath>

using namespace BesselColours;

namespace
{
    constexpr int partialsLeft = 636, stepsTop = 346;
    const char* noteNames[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // Quante note ha un'ottava della scala (12 per quelle "a tasti", di più o di meno per le altre)
    int notesPerOctave (Fm::Tuning t)
    {
        switch (t)
        {
            case Fm::Tuning::pelog:    return 7;
            case Fm::Tuning::slendro:  return 5;
            case Fm::Tuning::nineteen: return 19;
            case Fm::Tuning::quarter:  return 24;
            case Fm::Tuning::harmonic: return 8;
            default:                   return 12;
        }
    }
}

LabPage::LabPage (BesselProcessor& p) : processor (p)
{
    specs = {
        { "drift", "DRIFT", 548, 240, 64, magenta, "Every note slightly out of tune, and it wanders slowly (like an old analog synth)" },
        { "stretch", "STRETCH", partialsLeft + 110, 262, 64, violet, "Stretch or squeeze the ratios: 2 becomes a bit more or less than 2 (the crooked partials of a piano)" },
        { "shift", "SHIFT", partialsLeft + 328, 262, 64, violet, "Moves every operator by the same Hz: the partials stop being harmonic (bells, metal, sci-fi)" },
        { "fold", "FOLD", partialsLeft + 546, 262, 64, magenta, "Folds the wave over itself: the harder you push, the more it crumples" },
        { "steps_rate", "RATE", 560, stepsTop + 62, 52, violet, "How long a step lasts, at the tempo of the song" },
        { "steps_length", "LENGTH", 660, stepsTop + 62, 52, violet, "How many steps before it starts again" },
        { "steps_glide", "GLIDE", 760, stepsTop + 62, 52, violet, "The steps slide into each other instead of jumping" },
        { "steps_depth", "DEPTH", 870, stepsTop + 62, 60, magenta, "How much the steps move the sound (zero = the steps are off)" },
    };

    for (const auto& spec : specs)
        addKnob (spec);

    // Le scale
    for (int i = 0; i < (int) Fm::Tuning::count; ++i)
    {
        const auto r = juce::Rectangle<int> (16 + (i % 3) * 196, 34 + (i / 3) * 36, 188, 30);
        choices.push_back ({ "tuning", i, addButton (BesselParams::tuningNames()[i].toUpperCase(), r, "Tuning: " + BesselParams::tuningNames()[i]) });
    }

    // La nota da cui parte la scala
    for (int i = 0; i < 12; ++i)
        choices.push_back ({ "tuning_root", i, addButton (noteNames[i], { 16 + i * 38, 150, 34, 26 }, juce::String ("The scale starts from ") + noteNames[i]) });

    const char* targets[] { "MODULATION", "RATIO", "PITCH", "GATE" };
    const char* targetTips[] { "The steps move how much the modulators modulate (brighter / darker)",
                               "The steps make the modulators jump to other ratios (0.5 to 3 times)",
                               "The steps move the pitch (up to an octave up or down, in semitones)",
                               "The steps open and close the volume (a trance gate)" };

    for (int i = 0; i < 4; ++i)
        choices.push_back ({ "steps_target", i, addButton (targets[i], { 16 + i * 108, stepsTop + 34, 102, 28 }, targetTips[i]) });

    for (auto& c : choices)
        c.button->onClick = [this, id = c.id, v = c.value] { BesselParams::set (processor.state, id, (float) v); refresh(); repaint(); };
}

LabPage::~LabPage() = default;

void LabPage::addKnob (const Knob& spec)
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

juce::TextButton* LabPage::addButton (const juce::String& label, juce::Rectangle<int> bounds, const juce::String& tip)
{
    auto* b = buttons.add (new juce::TextButton (label));
    b->setBounds (bounds);
    b->setTooltip (tip);
    addAndMakeVisible (b);
    return b;
}

float LabPage::value (const juce::String& id) const
{
    return BesselParams::get (processor.state, id);
}

void LabPage::resized()
{
    for (size_t i = 0; i < specs.size(); ++i)
        knobs[(int) i]->setBounds (specs[i].x - specs[i].size / 2, specs[i].y - specs[i].size / 2, specs[i].size, specs[i].size);
}

juce::Rectangle<float> LabPage::bar (int i) const
{
    const auto area = barsArea();
    const auto width = area.getWidth() / (float) Fm::numSteps;
    return { area.getX() + width * (float) i + 3.0f, area.getY(), width - 6.0f, area.getHeight() };
}

void LabPage::refresh()
{
    juce::String look;

    for (auto& c : choices)
    {
        const auto on = (int) value (c.id) == c.value;
        c.button->setToggleState (on, juce::dontSendNotification);
        look << (on ? "1" : "0");
    }

    if (look != lastLook)
    {
        lastLook = look;
        repaint();
    }

    const auto step = processor.engine.stepPlaying.load();

    if (step != shownStep)
    {
        shownStep = step;
        repaint (barsArea().toNearestInt().expanded (4));
    }
}

// La tastiera: di quanti centesimi si sposta ogni tasto (le scale a 12 note), o i gradi della scala (le altre)
void LabPage::drawKeyboard (juce::Graphics& g)
{
    const auto area = keyboardArea();
    BesselDraw::display (g, area, magenta);
    Fm::Patch sound;
    BesselParams::read (processor.state, sound);
    const auto notes = notesPerOctave (sound.tuning);
    const auto root = juce::jlimit (0, 11, sound.tuningRoot);
    const auto columns = std::min (notes, 24);
    const auto width = (area.getWidth() - 16.0f) / (float) columns;
    const auto middle = area.getCentreY() + 4.0f;

    g.setColour (lineSoft);
    g.drawHorizontalLine ((int) middle, area.getX() + 4.0f, area.getRight() - 4.0f);

    for (int i = 0; i < columns; ++i)
    {
        const auto x = area.getX() + 8.0f + width * (float) i;
        const auto key = 60 + root + i;
        const auto pitch = Fm::tunedPitch (sound, key);

        // Le scale a 12 note: lo scarto dal temperato; le altre: i centesimi dalla radice
        const auto cents = notes == 12 ? (pitch - (float) key) * 100.0f : (pitch - (float) (60 + root)) * 100.0f;

        if (notes == 12)
        {
            const auto height = juce::jlimit (-36.0f, 36.0f, cents * 1.6f);
            g.setColour ((height >= 0.0f ? magenta : blue).withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (x + width * 0.2f, std::min (middle, middle - height), width * 0.6f, std::abs (height)));
            BesselDraw::text (g, noteNames[(root + i) % 12], x + width * 0.5f, area.getBottom() - 6.0f, 7.0f, textDim);

            if (std::abs (cents) >= 0.5f)
                BesselDraw::text (g, (cents > 0.0f ? "+" : "") + juce::String (juce::roundToInt (cents)), x + width * 0.5f, area.getY() + 12.0f, 6.5f, text);
        }
        else
        {
            const auto h = (area.getHeight() - 30.0f) * juce::jlimit (0.0f, 1.0f, cents / 1200.0f);
            g.setColour (magenta.withAlpha (0.75f));
            g.fillRect (juce::Rectangle<float> (x + width * 0.2f, area.getBottom() - 16.0f - h, width * 0.6f, std::max (1.0f, h)));

            if (columns <= 12)
                BesselDraw::text (g, juce::String (juce::roundToInt (cents)), x + width * 0.5f, area.getBottom() - 6.0f, 6.5f, textDim);
        }
    }

    const auto title = notes == 12 ? (sound.tuning == Fm::Tuning::equal ? juce::String ("equal: every key where it always is")
                                                                        : juce::String ("how far each key moves from the usual one (cents)"))
                                   : juce::String (notes) + " notes per octave: every key is the next note of the scale";
    BesselDraw::text (g, title, area.getX(), area.getY() - 8.0f, 7.0f, textDim, juce::Justification::left, 0.04f);
}

// Le frequenze degli operatori per il La: dove sarebbero (tenui) e dove sono con STRETCH e SHIFT
void LabPage::drawPartials (juce::Graphics& g)
{
    const auto area = partialsArea();
    BesselDraw::display (g, area, violet);
    Fm::Patch sound;
    BesselParams::read (processor.state, sound);

    auto xOf = [&area] (float hz) { return area.getX() + 8.0f + (area.getWidth() - 16.0f) * std::log (juce::jlimit (50.0f, 12000.0f, hz) / 50.0f) / std::log (240.0f); };

    for (const auto& [hz, label] : { std::pair { 100.0f, "100" }, std::pair { 440.0f, "440" }, std::pair { 1000.0f, "1k" }, std::pair { 4000.0f, "4k" } })
    {
        g.setColour (lineSoft);
        g.drawVerticalLine ((int) xOf (hz), area.getY() + 4.0f, area.getBottom() - 4.0f);
        BesselDraw::text (g, label, xOf (hz) + 3.0f, area.getBottom() - 6.0f, 6.5f, textDim, juce::Justification::left, 0.05f);
    }

    const auto carriers = sound.algorithm == Fm::matrixAlgorithm ? std::array<bool, 8> {} : Fm::algorithm (sound.algorithm).carrier;

    for (int k = 0; k < Fm::numOperators; ++k)
    {
        const auto& op = sound.op[k];

        if (! op.on || op.level <= 0.0f)
            continue;

        const auto carrier = sound.algorithm == Fm::matrixAlgorithm ? sound.out[k] > 0.0f : carriers[(size_t) k];
        auto before = op.fixed ? std::pow (10.0f, (float) (op.coarse & 3) + op.fine / 100.0f) : 440.0f * Fm::ratioOf (op);
        auto after = op.fixed ? before : std::max (1.0f, 440.0f * std::pow (Fm::ratioOf (op), 1.0f + 0.12f * sound.stretch) + sound.shift);
        const auto colour = carrier ? blue : operatorColours[k];
        const auto top = area.getY() + 18.0f + (float) k * 4.0f, height = area.getHeight() * (0.3f + 0.5f * op.level / 99.0f);

        g.setColour (colour.withAlpha (0.25f));
        g.drawVerticalLine ((int) xOf (before), area.getBottom() - 14.0f - height, area.getBottom() - 14.0f);
        juce::Path moved;
        moved.startNewSubPath (xOf (after), area.getBottom() - 14.0f - height);
        moved.lineTo (xOf (after), area.getBottom() - 14.0f);
        BesselDraw::glowStroke (g, moved, colour, 1.6f);
        BesselDraw::text (g, juce::String (k + 1), xOf (after), std::max (top, area.getBottom() - 20.0f - height), 7.5f, colour, juce::Justification::centred, 0.0f, true);
    }

    BesselDraw::text (g, "where the operators are for the note A (440 Hz): faint = without STRETCH and SHIFT", area.getX() + 10.0f, area.getY() + 14.0f, 7.0f,
                      textDim, juce::Justification::left, 0.03f);
}

void LabPage::drawSteps (juce::Graphics& g)
{
    const auto area = barsArea();
    BesselDraw::display (g, area, magenta);
    const auto middle = area.getCentreY();
    const auto length = juce::jlimit (1, Fm::numSteps, (int) value ("steps_length"));
    const auto on = value ("steps_depth") > 0.0f;

    g.setColour (lineSoft);
    g.drawHorizontalLine ((int) middle, area.getX() + 2.0f, area.getRight() - 2.0f);

    for (int i = 0; i < Fm::numSteps; ++i)
    {
        const auto r = bar (i).reduced (0.0f, 10.0f);
        const auto v = value ("step" + juce::String (i + 1));
        const auto playing = i == shownStep;
        const auto used = i < length;
        auto colour = v >= 0.0f ? magenta : blue;

        if (! used || ! on)
            colour = colour.withAlpha (0.35f);

        const auto h = r.getHeight() * 0.5f * std::abs (v);
        g.setColour (playing ? juce::Colours::white.withAlpha (0.08f) : juce::Colours::transparentBlack);
        g.fillRect (r);
        g.setColour (colour.withAlpha (playing ? 1.0f : 0.8f));
        g.fillRect (juce::Rectangle<float> (r.getX(), v >= 0.0f ? middle - h : middle, r.getWidth(), std::max (1.0f, h)));

        if (playing)
        {
            g.setColour (juce::Colours::white);
            g.drawRect (r, 1.0f);
        }

        BesselDraw::text (g, juce::String (i + 1), r.getCentreX(), area.getBottom() - 2.0f, 7.0f, used ? textDim : textDim.withAlpha (0.4f));
    }

    if (! on)
        BesselDraw::text (g, "turn DEPTH up to hear the steps", area.getCentreX(), area.getY() + 18.0f, 8.5f, magenta);
}

void LabPage::paint (juce::Graphics& g)
{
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

    BesselDraw::text (g, "ROOT", 474.0f, 167.0f, 7.0f, textDim, juce::Justification::left, 0.2f);
    drawKeyboard (g);
    drawPartials (g);
    drawSteps (g);

    BesselDraw::text (g, "drag the bars up and down (right-click: shapes, random, clear)", 1276.0f, (float) stepsTop + 52.0f, 7.5f, textDim,
                      juce::Justification::right, 0.03f);
    BesselDraw::text (g, "at the tempo of the song", 1276.0f, (float) stepsTop + 68.0f, 7.5f, textDim, juce::Justification::right, 0.03f);
}

void LabPage::setSteps (std::function<float (int)> shape)
{
    for (int i = 0; i < Fm::numSteps; ++i)
        BesselParams::set (processor.state, "step" + juce::String (i + 1), juce::jlimit (-1.0f, 1.0f, shape (i)));

    if (value ("steps_depth") <= 0.0f)
        BesselParams::set (processor.state, "steps_depth", 0.5f);

    repaint();
}

void LabPage::setStepFrom (juce::Point<float> p, bool gesture)
{
    const auto area = barsArea().reduced (0.0f, 10.0f);
    const auto i = juce::jlimit (0, Fm::numSteps - 1, (int) ((p.x - area.getX()) / (area.getWidth() / (float) Fm::numSteps)));
    const auto v = juce::jlimit (-1.0f, 1.0f, (area.getCentreY() - p.y) / (area.getHeight() * 0.5f));
    const auto id = "step" + juce::String (i + 1);

    if (auto* param = processor.state.getParameter (id))
    {
        if (gesture || i != draggingStep)
        {
            if (draggingStep >= 0 && i != draggingStep)
                if (auto* old = processor.state.getParameter ("step" + juce::String (draggingStep + 1)))
                    old->endChangeGesture();

            if (i != draggingStep)
                param->beginChangeGesture();

            draggingStep = i;
        }

        param->setValueNotifyingHost (param->convertTo0to1 (v));
    }

    repaint (barsArea().toNearestInt().expanded (4));
}

void LabPage::mouseDown (const juce::MouseEvent& e)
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
        else if (e.originalComponent == this && barsArea().contains (e.position))
        {
            menu.addSectionHeader ("STEPS");
            menu.addItem ("Ramp up", [this] { setSteps ([] (int i) { return -1.0f + 2.0f * (float) i / 15.0f; }); });
            menu.addItem ("Ramp down", [this] { setSteps ([] (int i) { return 1.0f - 2.0f * (float) i / 15.0f; }); });
            menu.addItem ("Up and down", [this] { setSteps ([] (int i) { return i % 2 == 0 ? 1.0f : -1.0f; }); });
            menu.addItem ("Every fourth (pumping)", [this] { setSteps ([] (int i) { return i % 4 == 0 ? 1.0f : -0.6f; }); });
            menu.addItem ("Triangle", [this] { setSteps ([] (int i) { return 1.0f - std::abs ((float) (i % 8) - 4.0f) / 2.0f; }); });
            menu.addItem ("Random", [this]
            {
                juce::Random random;
                setSteps ([&random] (int) { return random.nextFloat() * 2.0f - 1.0f; });
            });
            menu.addItem ("Clear (all to zero)", [this] { setSteps ([] (int) { return 0.0f; }); });
            menu.addSeparator();
        }

        menu.addItem ("Everything on this page off (normal tuning, no steps)", [this]
        {
            for (const auto* id : { "tuning", "drift", "stretch", "shift", "fold", "steps_depth" })
                if (auto* param = processor.state.getParameter (id))
                    BesselParams::set (processor.state, id, param->convertFrom0to1 (param->getDefaultValue()));

            refresh();
            repaint();
        });

        if (addCommonItems)
        {
            menu.addSeparator();
            addCommonItems (menu);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }

    if (e.originalComponent == this && barsArea().contains (e.position))
    {
        draggingStep = -1;
        setStepFrom (e.position, true);
    }
}

void LabPage::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingStep >= 0 && e.originalComponent == this)
        setStepFrom (e.position, false);
}

void LabPage::mouseUp (const juce::MouseEvent&)
{
    if (draggingStep >= 0)
        if (auto* param = processor.state.getParameter ("step" + juce::String (draggingStep + 1)))
            param->endChangeGesture();

    draggingStep = -1;
}
