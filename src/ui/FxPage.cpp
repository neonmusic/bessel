#include "FxPage.h"

#include <cmath>
#include <complex>

using namespace BesselColours;

namespace
{
    constexpr int row2 = 346; // dove comincia la seconda fila di cornici

    // Quanto lascia passare il filtro alla frequenza f (il filtro di stato analogico: K = 2 - 1,94 × RESO)
    float filterGain (Fm::FilterMode mode, float f, float cutoff, float resonance)
    {
        const std::complex<float> s (0.0f, f / cutoff);
        const auto k = 2.0f - 1.94f * resonance;
        auto stage = [&s] (float damping) { return s * s + damping * s + 1.0f; };

        switch (mode)
        {
            case Fm::FilterMode::lowpass12: return std::abs (1.0f / stage (k));
            case Fm::FilterMode::lowpass24: return std::abs (1.0f / (stage (1.414f) * stage (k)));
            case Fm::FilterMode::bandpass:  return std::abs (k * s / stage (k));
            case Fm::FilterMode::highpass:  return std::abs (s * s / stage (k));
            case Fm::FilterMode::off:       break;
        }

        return 1.0f;
    }
}

FxPage::FxPage (BesselProcessor& p) : processor (p)
{
    specs = {
        // CHARACTER
        { "era", "ERA", 120, 136, 132, blue, "ERA: from the clean digital sound to the 12-bit converter of the first FM synths (1983): grain, warmth, a little aliasing" },
        { "cartridge_rot", "CARTRIDGE ROT", 330, 118, 76, magenta, "A worn-out cartridge: every note comes out a bit different (levels, envelopes, tuning)" },
        // FILTER
        { "filter_cutoff", "CUTOFF", 520, 262, 64, violet, "Where the filter cuts" },
        { "filter_reso", "RESO", 632, 262, 64, violet, "Resonance: a peak at the cutoff" },
        { "filter_env", "ENV", 744, 262, 64, violet, "How much the filter opens with the volume of the note (to the left: it closes)" },
        { "filter_key", "KEY", 856, 262, 64, violet, "Key tracking: the filter opens on the high notes" },
        // CHORUS
        { "chorus_mix", "MIX", 120, row2 + 168, 104, magenta, "How much chorus" },
        // DELAY
        { "delay_time", "TIME", 520, row2 + 254, 64, violet, "The echo time, in notes at the tempo of the DAW" },
        { "delay_feedback", "FEEDBACK", 632, row2 + 254, 64, violet, "How many echoes (how much comes back)" },
        { "delay_tone", "TONE", 744, row2 + 254, 64, violet, "To the left the echoes get darker" },
        { "delay_mix", "MIX", 856, row2 + 254, 64, magenta, "How loud the echoes are" },
        // SPACE
        { "space_size", "SIZE", 1050, row2 + 176, 84, violet, "How big the space is and how long the tail" },
        { "space_mix", "MIX", 1196, row2 + 176, 84, magenta, "How much space" },
    };

    for (const auto& spec : specs)
        addKnob (spec);

    // I tasti che scelgono: i modi del filtro, del chorus, i tipi di spazio
    const char* filterModes[] { "OFF", "LP 12", "LP 24", "BP", "HP" };

    for (int i = 0; i < 5; ++i)
        choices.push_back ({ "filter_mode", i, addButton (filterModes[i], { 472 + i * 90, 30, 86, 28 }, "Filter: " + BesselParams::filterModeNames()[i]) });

    const char* chorusModes[] { "OFF", "I", "II", "I + II" };
    const char* chorusTips[] { "No chorus", "I: slow and wide", "II: faster, brighter", "I + II: both, deep shimmer" };

    for (int i = 0; i < 4; ++i)
        choices.push_back ({ "chorus_mode", i, addButton (chorusModes[i], { 16 + i * 104, row2 + 30, 98, 28 }, chorusTips[i]) });

    const char* spaces[] { "ROOM", "PLATE", "HALL", "COSMOS" };
    const char* spaceTips[] { "A room: short and close", "A plate: bright and dense", "A hall: big and soft", "Cosmos: a tail that never seems to end" };

    for (int i = 0; i < 4; ++i)
        choices.push_back ({ "space_type", i, addButton (spaces[i], { 968 + i * 78, row2 + 30, 74, 28 }, spaceTips[i]) });

    for (auto& c : choices)
        c.button->onClick = [this, id = c.id, v = c.value] { BesselParams::set (processor.state, id, (float) v); refresh(); };

    // Quelli che si accendono e si spengono
    toggles = {
        { "dac_grit", addButton ("DAC GRIT", { 24, 238, 190, 30 }, "A poorer converter: 8 bits, half the sample rate, more aliasing (with ERA up)") },
        { "key_click", addButton ("KEY CLICK", { 226, 238, 190, 30 }, "The little click at the start of every note") },
        { "delay_pingpong", addButton ("PING-PONG", { 472, row2 + 30, 130, 28 }, "The echoes jump from left to right") },
    };

    for (auto& [id, button] : toggles)
        button->onClick = [this, id = id] { BesselParams::set (processor.state, id, value (id) > 0.5f ? 0.0f : 1.0f); refresh(); };

    scope = juce::Image (juce::Image::ARGB, scopeArea().getWidth(), scopeArea().getHeight(), true);
}

FxPage::~FxPage() = default;

void FxPage::addKnob (const Knob& spec)
{
    auto* k = knobs.add (new juce::Slider());
    k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k->setPopupMenuEnabled (false);
    k->getProperties().set ("margin", spec.size > 100 ? 16 : 12);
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

juce::TextButton* FxPage::addButton (const juce::String& label, juce::Rectangle<int> bounds, const juce::String& tip)
{
    auto* b = buttons.add (new juce::TextButton (label));
    b->setBounds (bounds);
    b->setTooltip (tip);
    addAndMakeVisible (b);
    return b;
}

float FxPage::value (const char* id) const
{
    return BesselParams::get (processor.state, id);
}

void FxPage::resized()
{
    for (size_t i = 0; i < specs.size(); ++i)
        knobs[(int) i]->setBounds (specs[i].x - specs[i].size / 2, specs[i].y - specs[i].size / 2, specs[i].size, specs[i].size);
}

void FxPage::refresh()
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

    drawScope();
    repaint (scopeArea());
}

// L'oscilloscopio: la traccia nuova sopra le vecchie che sbiadiscono (le scie viola); parte da uno zero che sale, così
// la forma resta ferma
void FxPage::drawScope()
{
    juce::Graphics g (scope);
    g.setColour (display.withAlpha (0.28f));
    g.fillAll();

    constexpr int shown = 512;
    const auto write = processor.scopeWrite.load (std::memory_order_relaxed);
    auto sample = [this, write] (int channel, int age)
    {
        const auto index = (write - age + BesselProcessor::scopeSize * 4) % BesselProcessor::scopeSize;
        return processor.scope[channel][(size_t) index].load (std::memory_order_relaxed);
    };

    int start = shown;

    for (int age = shown + 400; age > shown; --age)
        if (sample (0, age) <= 0.0f && sample (0, age - 1) > 0.0f)
        {
            start = age;
            break;
        }

    const auto w = (float) scope.getWidth(), h = (float) scope.getHeight();

    for (int channel = 1; channel >= 0; --channel)
    {
        juce::Path trace;

        for (int i = 0; i < shown; ++i)
        {
            const auto x = w * (float) i / (float) (shown - 1);
            const auto y = h * 0.5f - juce::jlimit (-1.0f, 1.0f, sample (channel, start - i) * 1.6f) * h * 0.45f;

            if (i == 0)
                trace.startNewSubPath (x, y);
            else
                trace.lineTo (x, y);
        }

        BesselDraw::glowStroke (g, trace, channel == 0 ? violetLight : blue, 1.4f);
    }
}

void FxPage::drawFilter (juce::Graphics& g)
{
    const auto area = filterArea();
    const auto mode = (Fm::FilterMode) (int) value ("filter_mode");
    BesselDraw::display (g, area, violet);

    // Le linee di 100 Hz, 1 kHz, 10 kHz
    auto xOf = [&area] (float hz) { return area.getX() + area.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };
    auto yOf = [&area] (float gain) { return area.getY() + 10.0f + (area.getHeight() - 20.0f) * (1.0f - (juce::jlimit (-36.0f, 18.0f, 20.0f * std::log10 (std::max (gain, 1.0e-6f))) + 36.0f) / 54.0f); };

    for (const auto& [hz, label] : { std::pair { 100.0f, "100" }, std::pair { 1000.0f, "1k" }, std::pair { 10000.0f, "10k" } })
    {
        g.setColour (lineSoft);
        g.drawVerticalLine ((int) xOf (hz), area.getY() + 4.0f, area.getBottom() - 4.0f);
        BesselDraw::text (g, label, xOf (hz) + 3.0f, area.getBottom() - 6.0f, 6.5f, textDim, juce::Justification::left, 0.05f);
    }

    g.setColour (lineSoft);
    g.drawHorizontalLine ((int) yOf (1.0f), area.getX() + 2.0f, area.getRight() - 2.0f);

    if (mode == Fm::FilterMode::off)
    {
        BesselDraw::text (g, "the filter is off: everything passes", area.getCentreX(), area.getCentreY() + 3.0f, 8.0f, textDim);
        return;
    }

    const auto cutoff = value ("filter_cutoff"), resonance = value ("filter_reso"), envelope = value ("filter_env");

    // La curva com'è, e (tratteggiata) dove arriva con l'inviluppo al massimo
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass == 1 && std::abs (envelope) < 0.01f)
            continue;

        const auto at = pass == 0 ? cutoff : juce::jlimit (20.0f, 20000.0f, cutoff * std::exp2 (envelope * 6.0f));
        juce::Path curve;

        for (int i = 0; i <= 200; ++i)
        {
            const auto hz = 20.0f * std::pow (1000.0f, (float) i / 200.0f);
            const juce::Point<float> point (xOf (hz), yOf (filterGain (mode, hz, at, resonance)));

            if (i == 0)
                curve.startNewSubPath (point);
            else
                curve.lineTo (point);
        }

        if (pass == 0)
        {
            juce::Path fill (curve);
            fill.lineTo (area.getRight(), area.getBottom());
            fill.lineTo (area.getX(), area.getBottom());
            fill.closeSubPath();
            g.setColour (violet.withAlpha (0.12f));
            g.fillPath (fill);
            BesselDraw::glowStroke (g, curve, violetLight, 1.8f);
        }
        else
        {
            juce::Path dashed;
            const float dashes[] { 4.0f, 4.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, curve, dashes, 2);
            g.setColour (magenta.withAlpha (0.8f));
            g.fillPath (dashed);
            BesselDraw::text (g, "with ENV", xOf (at) + 4.0f, area.getY() + 14.0f, 6.5f, magenta, juce::Justification::left, 0.05f);
        }
    }
}

// Le eco: una barra per ogni ripetizione, alta quanto suona; col ping-pong una a sinistra (su) e una a destra (giù)
void FxPage::drawEchoes (juce::Graphics& g)
{
    const auto area = echoArea();
    BesselDraw::display (g, area, violet);
    const auto mix = value ("delay_mix"), feedback = value ("delay_feedback");
    const auto pingPong = value ("delay_pingpong") > 0.5f;
    const auto middle = area.getCentreY();

    g.setColour (lineSoft);
    g.drawHorizontalLine ((int) middle, area.getX() + 2.0f, area.getRight() - 2.0f);
    BesselDraw::text (g, "L", area.getX() + 8.0f, area.getY() + 14.0f, 7.0f, violetLight, juce::Justification::left, 0.0f);
    BesselDraw::text (g, "R", area.getX() + 8.0f, area.getBottom() - 6.0f, 7.0f, blue, juce::Justification::left, 0.0f);

    if (mix <= 0.0f)
    {
        BesselDraw::text (g, "turn MIX up to hear the echoes", area.getCentreX(), middle - 8.0f, 8.0f, textDim);
        return;
    }

    auto level = 0.3f + 0.7f * mix; // la prima eco: più alta col MIX, le altre scendono col FEEDBACK

    for (int n = 1; n <= 12 && level > 0.02f; ++n)
    {
        const auto x = area.getX() + 24.0f + (area.getWidth() - 40.0f) * (float) n / 12.0f;
        const auto height = (area.getHeight() * 0.5f - 8.0f) * std::min (1.0f, level);
        const auto right = pingPong && n % 2 == 0;
        const juce::Rectangle<float> bar (x - 3.0f, right ? middle : middle - height, 6.0f, height);

        if (! pingPong)
        {
            g.setColour (violetLight.withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (x - 3.0f, middle - height, 6.0f, height));
            g.setColour (blue.withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (x - 3.0f, middle, 6.0f, height));
        }
        else
        {
            g.setColour ((right ? blue : violetLight).withAlpha (0.85f));
            g.fillRect (bar);
        }

        level *= feedback;
    }
}

void FxPage::paint (juce::Graphics& g)
{
    // I valori sotto le manopole
    for (size_t i = 0; i < specs.size(); ++i)
    {
        const auto& spec = specs[i];
        const auto bottom = (float) (spec.y + spec.size / 2);
        BesselDraw::text (g, spec.label, (float) spec.x, bottom + 14.0f, spec.size > 100 ? 9.0f : 7.5f, textDim);
        g.setColour (text);
        g.setFont (BesselDraw::mono (11.0f));
        g.drawText (knobs[(int) i]->getTextFromValue (knobs[(int) i]->getValue()), juce::Rectangle<float> ((float) spec.x - 50.0f, bottom + 18.0f, 100.0f, 16.0f),
                    juce::Justification::centred, false);
    }

    // CHARACTER
    BesselDraw::text (g, "CLEAN", 44.0f, 214.0f, 7.0f, textDim);
    BesselDraw::text (g, "1983", 196.0f, 214.0f, 7.0f, blue);
    BesselDraw::text (g, "a worn-out cartridge:", 330.0f, 204.0f, 7.0f, textDim);
    BesselDraw::text (g, "every note a bit different", 330.0f, 216.0f, 7.0f, textDim);
    BesselDraw::text (g, "ERA turns the clean digital sound into the warm,", 220.0f, 296.0f, 7.5f, textDim);
    BesselDraw::text (g, "grainy converter of the first FM synths", 220.0f, 310.0f, 7.5f, textDim);

    // FILTER
    drawFilter (g);
    BesselDraw::text (g, "one filter for every voice", 920.0f, 20.0f, 7.0f, textDim, juce::Justification::right, 0.05f);

    // OUTPUT
    BesselDraw::display (g, scopeArea().toFloat(), blue);
    g.drawImageAt (scope, scopeArea().getX(), scopeArea().getY());
    BesselDraw::text (g, "L", (float) scopeArea().getX() + 8.0f, (float) scopeArea().getY() + 14.0f, 7.0f, violetLight, juce::Justification::left, 0.0f);
    BesselDraw::text (g, "R", (float) scopeArea().getX() + 20.0f, (float) scopeArea().getY() + 14.0f, 7.0f, blue, juce::Justification::left, 0.0f);
    BesselDraw::text (g, "what comes out of BESSEL, after the effects", 1122.0f, 274.0f, 7.0f, textDim);
    BesselDraw::text (g, "MORPH moves the whole page from A to B", 1122.0f, 290.0f, 7.0f, textDim);

    // CHORUS
    const auto chorusMode = (int) value ("chorus_mode");
    const char* chorusText[] { "no chorus", "slow and wide (0.5 Hz)", "faster and brighter (0.9 Hz)", "both: deep shimmer" };
    BesselDraw::text (g, chorusText[juce::jlimit (0, 3, chorusMode)], 330.0f, (float) row2 + 150.0f, 8.0f, chorusMode > 0 ? magenta : textDim);
    BesselDraw::text (g, "left and right move", 330.0f, (float) row2 + 168.0f, 7.0f, textDim);
    BesselDraw::text (g, "against each other", 330.0f, (float) row2 + 180.0f, 7.0f, textDim);

    // DELAY
    drawEchoes (g);
    BesselDraw::text (g, "at the tempo of the DAW", 896.0f, (float) row2 + 48.0f, 7.0f, textDim, juce::Justification::right, 0.05f);

    // SPACE: quanto dura la coda
    {
        const float low[] { 0.4f, 1.0f, 1.5f, 5.0f }, high[] { 1.6f, 4.0f, 6.0f, 20.0f };
        const auto type = juce::jlimit (0, 3, (int) value ("space_type"));
        const auto seconds = low[type] + (high[type] - low[type]) * value ("space_size");
        BesselDraw::text (g, "the tail lasts about " + juce::String (seconds, seconds < 10.0f ? 1 : 0) + " s", 1122.0f, (float) row2 + 286.0f, 8.0f,
                          value ("space_mix") > 0.0f ? blue : textDim);
    }
}

void FxPage::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;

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

    menu.addItem ("Everything on this page off (the dry sound)", [this]
    {
        for (const auto* id : { "era", "cartridge_rot", "dac_grit", "key_click", "filter_mode", "chorus_mode", "delay_mix", "space_mix" })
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
}
