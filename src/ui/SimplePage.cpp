#include "SimplePage.h"
#include "LibraryPage.h"
#include "RoutingPanel.h"

#include <cmath>

using namespace BesselColours;

namespace SimpleUi
{
    namespace
    {
        // Una manopola attaccata a un parametro: l'anello parte dal valore neutro, doppio clic = valore neutro
        void setupKnob (juce::Slider& k, BesselProcessor& processor, const juce::String& id, int margin, juce::Colour ring, const juce::String& tip)
        {
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
            k.setPopupMenuEnabled (false);
            k.getProperties().set ("margin", margin);
            k.getProperties().set ("ring", ring.toString());
            k.setTooltip (tip);

            if (auto* p = processor.state.getParameter (id))
            {
                k.getProperties().set ("origin", (double) p->getDefaultValue());
                k.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
            }
        }

        // I RATIO di SIMPLE scattano sui valori musicali (× 0,5, 1, 1,5, 2...); col tasto Shift si muovono liberi
        struct RatioSlider final : juce::Slider
        {
            double snapValue (double attempt, DragMode) override
            {
                if (juce::ModifierKeys::currentModifiers.isShiftDown())
                    return attempt;

                auto best = (double) BesselParams::ratioSteps().front();

                for (auto step : BesselParams::ratioSteps())
                    if (std::abs (std::log ((double) step / attempt)) < std::abs (std::log (best / attempt)))
                        best = step;

                return best;
            }
        };

        float linkAmount (const Fm::Patch& p, int target, int source)
        {
            if (p.algorithm == Fm::matrixAlgorithm)
                return p.matrix[target][source];

            return Fm::algorithm (p.algorithm).links[(size_t) target][(size_t) source] ? 1.0f : 0.0f;
        }

        float carrierGain (const Fm::Patch& p, int k)
        {
            if (p.algorithm == Fm::matrixAlgorithm)
                return p.out[k];

            return Fm::algorithm (p.algorithm).carrier[(size_t) k] ? 1.0f : 0.0f;
        }

        juce::Colour colourOf (const Fm::Patch& p, int k)
        {
            return carrierGain (p, k) > 0.0f ? blue : operatorColours[k];
        }

        // Un inviluppo disegnato (quattro fasi, la tenuta, il rilascio) dentro area
        void drawEnvelope (juce::Graphics& g, juce::Rectangle<float> area, const Fm::OperatorPatch& op, juce::Colour colour)
        {
            auto width = [] (float rate) { return 0.06f + 0.94f * std::pow (1.0f - juce::jlimit (0.0f, 99.0f, rate) / 99.0f, 1.6f); };
            const float widths[5] { width (op.rates[0]), width (op.rates[1]), width (op.rates[2]), 0.45f, width (op.rates[3]) };
            const auto total = 3.0f + 0.45f + 1.0f;
            auto y = [&area] (float level) { return area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 99.0f, level) / 99.0f; };

            juce::Path p;
            auto x = area.getX();
            p.startNewSubPath (x, y (op.levels[3]));
            const float targets[5] { op.levels[0], op.levels[1], op.levels[2], op.levels[2], op.levels[3] };
            juce::Point<float> points[5];

            for (int i = 0; i < 5; ++i)
            {
                x += area.getWidth() * widths[i] / total;
                points[i] = { x, y (targets[i]) };
                p.lineTo (points[i]);
            }

            juce::Path fill (p);
            fill.lineTo (x, area.getBottom());
            fill.lineTo (area.getX(), area.getBottom());
            fill.closeSubPath();
            g.setColour (colour.withAlpha (0.14f));
            g.fillPath (fill);
            BesselDraw::glowStroke (g, p, colour, 1.8f);

            for (int i : { 0, 1, 2, 4 })
            {
                g.setColour (juce::Colour (0xff120e1c));
                g.fillEllipse (points[i].x - 3.0f, points[i].y - 3.0f, 6.0f, 6.0f);
                g.setColour (colour);
                g.drawEllipse (points[i].x - 3.0f, points[i].y - 3.0f, 6.0f, 6.0f, 1.3f);
            }
        }

        void drawButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, bool on, juce::Colour accent)
        {
            g.setColour (raised);
            g.fillRect (r);
            g.setColour (on ? accent : line);
            g.drawRect (r, 1.0f);

            if (on)
            {
                g.setColour (accent.withAlpha (0.15f));
                g.fillRect (r);
            }

            BesselDraw::text (g, label, r.getCentreX(), r.getCentreY() + 4.0f, 8.0f, on ? juce::Colours::white : textDim, juce::Justification::centred, 0.1f, on);
        }

        juce::String ratioText (const Fm::OperatorPatch& op)
        {
            if (op.fixed)
            {
                const auto hz = std::pow (10.0f, (float) (op.coarse & 3) + op.fine / 100.0f);
                return hz < 1000.0f ? juce::String (hz, 0) + "Hz" : juce::String (hz / 1000.0f, 1) + "k";
            }

            return juce::String (Fm::ratioOf (op), 2);
        }
    }

    // ============================== ALGORITHM ==============================
    AlgorithmView::AlgorithmView (BesselProcessor& p) : processor (p)
    {
        sound = processor.effectiveSound();
        layout();
    }

    juce::Rectangle<int> AlgorithmView::button (int i) const
    {
        switch (i)
        {
            case 0: return { 16, 344, 34, 28 };
            case 1: return { 56, 344, 34, 28 };
            case 2: return { 102, 344, 100, 28 };
            case 3: return { 208, 344, 100, 28 };
            default: return { 314, 344, 110, 28 };
        }
    }

    void AlgorithmView::refresh (const Fm::Patch& effective)
    {
        bool changed = std::memcmp (&effective.matrix, &sound.matrix, sizeof (sound.matrix)) != 0 || effective.algorithm != sound.algorithm;
        std::array<float, Fm::numOperators> newLevels {};

        for (int k = 0; k < Fm::numOperators; ++k)
        {
            newLevels[(size_t) k] = processor.engine.operatorLevels[(size_t) k].load (std::memory_order_relaxed);
            changed = changed || std::abs (newLevels[(size_t) k] - levels[(size_t) k]) > 0.004f || effective.op[k].on != sound.op[k].on
                   || effective.out[k] != sound.out[k] || effective.op[k].feedback != sound.op[k].feedback
                   || Fm::ratioOf (effective.op[k]) != Fm::ratioOf (sound.op[k]) || effective.op[k].fixed != sound.op[k].fixed;
        }

        if (changed)
        {
            sound = effective;
            levels = newLevels;
            layout();
            repaint();
        }
    }

    // I piani: i portanti in basso; sopra, ogni modulatore un piano più su di chi modula (al massimo quattro)
    void AlgorithmView::layout()
    {
        std::array<int, Fm::numOperators> depth {};
        depth.fill (-1);

        for (int k = 0; k < Fm::numOperators; ++k)
            if (sound.op[k].on && carrierGain (sound, k) > 0.0f)
                depth[(size_t) k] = 0;

        for (int pass = 0; pass < Fm::numOperators; ++pass)
            for (int t = 0; t < Fm::numOperators; ++t)
                for (int s = 0; s < Fm::numOperators; ++s)
                    if (s != t && depth[(size_t) t] >= 0 && depth[(size_t) s] != 0 && sound.op[s].on && linkAmount (sound, t, s) > 0.001f)
                        depth[(size_t) s] = std::min (4, std::max (depth[(size_t) s], depth[(size_t) t] + 1));

        int rows = 0;

        for (int k = 0; k < Fm::numOperators; ++k)
        {
            shown[(size_t) k] = depth[(size_t) k] >= 0;
            rows = std::max (rows, depth[(size_t) k]);
        }

        const auto area = screen().reduced (40.0f, 0.0f);
        const auto bottom = screen().getBottom() - 62.0f;
        const auto spacing = rows == 0 ? 0.0f : std::min (66.0f, (bottom - (screen().getY() + 50.0f)) / (float) rows);

        for (int row = 0; row <= rows; ++row)
        {
            // In ogni piano: in ordine sotto chi modulano (la media delle x dei bersagli), poi a distanze uguali
            std::vector<std::pair<float, int>> members;

            for (int k = 0; k < Fm::numOperators; ++k)
            {
                if (depth[(size_t) k] != row)
                    continue;

                float sum = 0.0f;
                int count = 0;

                for (int t = 0; t < Fm::numOperators; ++t)
                    if (t != k && depth[(size_t) t] >= 0 && depth[(size_t) t] < row && linkAmount (sound, t, k) > 0.001f)
                    {
                        sum += positions[(size_t) t].x;
                        ++count;
                    }

                members.push_back ({ count > 0 ? sum / (float) count + (float) k * 0.01f : (float) k, k });
            }

            std::sort (members.begin(), members.end());

            for (size_t i = 0; i < members.size(); ++i)
            {
                const auto x = area.getX() + area.getWidth() * ((float) i + 0.5f) / (float) members.size();
                positions[(size_t) members[i].second] = { x, bottom - spacing * (float) row };
            }
        }
    }

    void AlgorithmView::paint (juce::Graphics& g)
    {
        const auto lcd = screen();
        BesselDraw::display (g, lcd, violet);

        const auto& algo = Fm::algorithm (sound.algorithm);
        const auto morphing = processor.hasSoundB() && sound.algorithm == Fm::matrixAlgorithm
                              && (int) BesselParams::get (processor.state, "algorithm") != Fm::matrixAlgorithm;
        BesselDraw::text (g, morphing ? "MORPHING" : juce::String (algo.name), lcd.getX() + 16.0f, lcd.getY() + 22.0f, 10.0f, blue, juce::Justification::left, 0.12f, true);
        BesselDraw::text (g, morphing ? "the routing is between A and B" : juce::String (algo.shortName), lcd.getX() + 16.0f, lcd.getY() + 36.0f, 7.5f, textDim,
                          juce::Justification::left, 0.15f);

        int carriers = 0;
        juce::StringArray feedbacks;

        for (int k = 0; k < Fm::numOperators; ++k)
        {
            if (shown[(size_t) k] && carrierGain (sound, k) > 0.0f && sound.op[k].level > 0.0f)
                ++carriers;

            if (shown[(size_t) k] && sound.op[k].feedback > 0.05f)
                feedbacks.add (juce::String (k + 1));
        }

        BesselDraw::text (g, juce::String (carriers) + (carriers == 1 ? " carrier" : " carriers") + (feedbacks.isEmpty() ? juce::String() : juce::String::fromUTF8 (" · FB ") + feedbacks.joinIntoString (", ")),
                          lcd.getRight() - 14.0f, lcd.getY() + 22.0f, 7.5f, textDim, juce::Justification::right, 0.08f);

        const auto boxW = 46.0f, boxH = 30.0f;
        auto box = [&] (int k) { return juce::Rectangle<float> (boxW, boxH).withCentre (positions[(size_t) k]); };
        auto glow = [this] (int k) { return std::sqrt (juce::jlimit (0.0f, 1.0f, levels[(size_t) k])); };

        // L'uscita: la linea blu in basso, i portanti ci scendono dentro
        const auto outY = lcd.getBottom() - 28.0f;
        float left = lcd.getRight(), right = lcd.getX();

        for (int k = 0; k < Fm::numOperators; ++k)
        {
            const auto out = carrierGain (sound, k);

            if (! shown[(size_t) k] || out <= 0.0f)
                continue;

            const auto b = box (k);
            left = std::min (left, b.getCentreX());
            right = std::max (right, b.getCentreX());
            juce::Path down;
            down.startNewSubPath (b.getCentreX(), b.getBottom());
            down.lineTo (b.getCentreX(), outY);
            BesselDraw::glowStroke (g, down, blue.withAlpha (0.35f + 0.65f * out * (0.4f + 0.6f * glow (k))), 1.8f);
        }

        if (left <= right)
        {
            juce::Path bus;
            bus.startNewSubPath (left - 30.0f, outY);
            bus.lineTo (right + 30.0f, outY);
            BesselDraw::glowStroke (g, bus, blue, 2.0f);
            BesselDraw::text (g, "OUT", (left + right) * 0.5f, outY + 16.0f, 7.5f, blue, juce::Justification::centred, 0.4f);
        }

        // I collegamenti: più forti quando il modulatore suona
        for (int t = 0; t < Fm::numOperators; ++t)
        {
            for (int s = 0; s < Fm::numOperators; ++s)
            {
                const auto amount = s == t ? 0.0f : linkAmount (sound, t, s);

                if (amount < 0.001f || ! shown[(size_t) s] || ! shown[(size_t) t])
                    continue;

                const auto from = box (s), to = box (t);
                juce::Path link;

                if (from.getCentreY() < to.getCentreY() - 1.0f)
                {
                    link.startNewSubPath (from.getCentreX(), from.getBottom());
                    const auto mid = (from.getBottom() + to.getY()) * 0.5f;
                    link.cubicTo (from.getCentreX(), mid, to.getCentreX(), mid, to.getCentreX(), to.getY() - 3.0f);
                }
                else
                {
                    // All'indietro o sullo stesso piano: un arco di lato
                    link.startNewSubPath (from.getX(), from.getCentreY());
                    link.cubicTo (from.getX() - 40.0f, from.getCentreY() - 50.0f, to.getX() - 40.0f, to.getY() - 30.0f, to.getCentreX() - 8.0f, to.getY() - 3.0f);
                }

                const auto alpha = juce::jlimit (0.15f, 1.0f, amount * (0.35f + 0.65f * glow (s)));
                BesselDraw::glowStroke (g, link, violetLight.withAlpha (alpha), 1.0f + 2.0f * amount * (0.5f + 0.5f * glow (s)));

                juce::Path arrow;
                const auto tip = link.getCurrentPosition();
                arrow.addTriangle (tip.x - 4.5f, tip.y - 6.0f, tip.x + 4.5f, tip.y - 6.0f, tip.x, tip.y + 1.0f);
                g.setColour (violetLight.withAlpha (alpha));
                g.fillPath (arrow);
            }
        }

        // Il feedback: un anello magenta a destra della scatola
        for (int k = 0; k < Fm::numOperators; ++k)
        {
            if (! shown[(size_t) k] || sound.op[k].feedback <= 0.05f)
                continue;

            const auto b = box (k);
            juce::Path loop;
            loop.startNewSubPath (b.getRight(), b.getCentreY());
            loop.lineTo (b.getRight() + 12.0f, b.getCentreY());
            loop.lineTo (b.getRight() + 12.0f, b.getY() - 11.0f);
            loop.lineTo (b.getCentreX(), b.getY() - 11.0f);
            loop.lineTo (b.getCentreX(), b.getY() - 3.0f);
            BesselDraw::glowStroke (g, loop, magenta.withAlpha (0.4f + 0.6f * juce::jmin (1.0f, sound.op[k].feedback / 7.0f)), 1.5f);
        }

        // Gli operatori
        for (int k = 0; k < Fm::numOperators; ++k)
        {
            if (! shown[(size_t) k])
                continue;

            const auto b = box (k);
            const auto c = colourOf (sound, k);
            BesselDraw::softShadow (g, b.translated (0.0f, 3.0f), 3.0f, 0.6f);
            g.setColour (juce::Colour (0xff120e1c));
            g.fillRect (b);
            g.setColour (c.withAlpha (0.1f + 0.45f * glow (k)));
            g.fillRect (b);
            g.setColour (c);
            g.drawRect (b, 1.4f);
            BesselDraw::text (g, juce::String (k + 1), b.getCentreX(), b.getCentreY() + 6.0f, 12.0f, juce::Colours::white, juce::Justification::centred, 0.0f, true);
            g.setColour (textDim);
            g.setFont (BesselDraw::mono (10.5f));
            g.drawText (ratioText (sound.op[k]), juce::Rectangle<float> (b.getX() - 52.0f, b.getY(), 48.0f, b.getHeight()), juce::Justification::centredRight, false);
        }

        // I tasti sotto lo schermo
        const auto a = (int) BesselParams::get (processor.state, "algorithm");
        const auto group = a < Fm::numClassic ? 2 : (a < Fm::numAlgorithms ? 3 : 4);
        const char* labels[] { "", "", "CLASSIC 32", "NEW 16", "MATRIX" };

        for (int i = 0; i < 5; ++i)
        {
            const auto r = button (i).toFloat();

            if (i < 2)
                drawButton (g, r, juce::String::fromUTF8 (i == 0 ? "◀" : "▶"), false, violet);
            else
                drawButton (g, r, labels[i], i == group, i == 4 ? magenta : blue);
        }

        BesselDraw::text (g, "the lines glow with the real modulation while you play", (float) getWidth() * 0.5f, 398.0f, 7.5f, textDim);
        BesselDraw::text (g, "click an operator to open it in CLASSIC", (float) getWidth() * 0.5f, 414.0f, 7.5f, textDim);
    }

    void AlgorithmView::mouseDown (const juce::MouseEvent& e)
    {
        auto& p = processor;
        const auto a = RoutingTools::algorithm (p);

        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            menu.addSectionHeader ("ALGORITHM");
            menu.addItem ("Choose an algorithm...", [this] { RoutingTools::showAlgorithmMenu (processor, *this, button (2), [this] { repaint(); }); });

            if (addCommonItems)
            {
                menu.addSeparator();
                addCommonItems (menu);
            }

            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }

        if (button (0).contains (e.getPosition())) { RoutingTools::setAlgorithm (p, (a + Fm::matrixAlgorithm) % (Fm::matrixAlgorithm + 1)); return; }
        if (button (1).contains (e.getPosition())) { RoutingTools::setAlgorithm (p, (a + 1) % (Fm::matrixAlgorithm + 1)); return; }
        if (button (2).contains (e.getPosition())) { RoutingTools::showAlgorithmMenu (p, *this, button (2), {}); return; }
        if (button (3).contains (e.getPosition())) { if (a < Fm::numClassic || a == Fm::matrixAlgorithm) RoutingTools::setAlgorithm (p, Fm::numClassic); else RoutingTools::showAlgorithmMenu (p, *this, button (3), {}); return; }
        if (button (4).contains (e.getPosition())) { RoutingTools::setAlgorithm (p, Fm::matrixAlgorithm); return; }

        if (juce::Rectangle<float> (16.0f, 28.0f, 220.0f, 40.0f).contains (e.position))
        {
            RoutingTools::showAlgorithmMenu (p, *this, { 16, 28, 220, 40 }, {});
            return;
        }

        for (int k = 0; k < Fm::numOperators; ++k)
            if (shown[(size_t) k] && juce::Rectangle<float> (46.0f, 30.0f).withCentre (positions[(size_t) k]).expanded (4.0f).contains (e.position))
                if (onOpenOperator)
                    onOpenOperator (k);
    }

    // ============================== SIDEBANDS ==============================
    SidebandsView::SidebandsView (BesselProcessor& p) : processor (p)
    {
        zeroSnap.setClickingTogglesState (true);
        zeroSnap.setTooltip ("ZERO SNAP: HARMONICS stops where the carrier disappears (the zeros of the Bessel function)");
        zeroSnapAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, "simple_zero_snap", zeroSnap);
        addAndMakeVisible (zeroSnap);
    }

    void SidebandsView::resized()
    {
        zeroSnap.setBounds (16, 198, 130, 26);
    }

    void SidebandsView::refresh (const Fm::Patch& sound)
    {
        // Il primo portante e il suo modulatore più forte
        carrier = modulator = -1;

        for (int k = 0; k < Fm::numOperators && carrier < 0; ++k)
            if (sound.op[k].on && sound.op[k].level > 0.0f && carrierGain (sound, k) > 0.0f)
                carrier = k;

        float best = 0.0f;

        for (int s = 0; s < Fm::numOperators && carrier >= 0; ++s)
        {
            const auto amount = s == carrier ? 0.0f : linkAmount (sound, carrier, s);
            const auto strength = amount * (sound.op[s].on ? Fm::modulationIndex (sound.op[s].level) : 0.0f);

            if (strength > best && sound.op[s].level > 0.0f)
            {
                best = strength;
                modulator = s;
            }
        }

        // Mentre si suona: l'indice vero (il volume del modulatore adesso); da fermo: quello del suono al massimo
        auto newIndex = 0.0f;

        if (modulator >= 0)
        {
            const auto live = processor.engine.operatorLevels[(size_t) modulator].load (std::memory_order_relaxed);
            const auto amount = linkAmount (sound, carrier, modulator);
            newIndex = live > 0.0005f ? live * (float) Fm::twoPi * Fm::modulationTurns * amount : best;
        }

        for (int n = -9; n <= 9; ++n)
        {
            auto& t = trails[(size_t) (n + 9)];
            t = std::max (t * 0.9f, (float) std::abs (std::cyl_bessel_j ((double) std::abs (n), (double) newIndex)));
        }

        if (std::abs (newIndex - index) > 0.002f || newIndex > 0.0f)
        {
            index = newIndex;
            repaint();
        }
    }

    void SidebandsView::paint (juce::Graphics& g)
    {
        const juce::Rectangle<float> lcd (16.0f, 28.0f, 408.0f, 160.0f);
        BesselDraw::display (g, lcd, violet);
        const auto base = lcd.getBottom() - 22.0f, height = 112.0f, centre = lcd.getCentreX();

        for (int n = -9; n <= 9; ++n)
        {
            const auto x = centre + (float) n * 20.0f;
            const auto amplitude = (float) std::abs (std::cyl_bessel_j ((double) std::abs (n), (double) index));
            const auto trail = trails[(size_t) (n + 9)];
            g.setColour (violet.withAlpha (0.16f));
            g.fillRect (x - 6.0f, base - trail * height, 12.0f, trail * height);

            if (amplitude > 0.004f)
            {
                juce::ColourGradient bar (violetDark, x, base, juce::Colour (0xffffd0ff), x, base - height, false);
                bar.addColour (0.7, violet);
                g.setGradientFill (bar);
                g.fillRect (x - 6.0f, base - amplitude * height, 12.0f, amplitude * height);
            }

            g.setColour (line);
            g.fillRect (x - 6.0f, base, 12.0f, 2.0f);
        }

        const float dashes[] { 3.0f, 3.0f };
        g.setColour (magenta.withAlpha (0.8f));
        g.drawDashedLine ({ centre, lcd.getY() + 16.0f, centre, base }, dashes, 2, 1.0f);
        BesselDraw::text (g, "C", centre, base + 14.0f, 7.5f, magenta, juce::Justification::centred, 0.0f, true);

        if (modulator < 0)
        {
            BesselDraw::text (g, "no modulator on the carrier: a pure tone", centre, lcd.getY() + 22.0f, 8.0f, textDim);
        }
        else
        {
            g.setColour (blue);
            g.setFont (BesselDraw::mono (13.0f));
            g.drawText ("INDEX " + juce::String (index, 3), juce::Rectangle<float> (lcd.getX() + 12.0f, lcd.getY() + 6.0f, 200.0f, 20.0f), juce::Justification::centredLeft, false);
            const auto gone = index > 1.0f && std::abs (std::cyl_bessel_j (0.0, (double) index)) < 0.06;
            BesselDraw::text (g, gone ? "carrier gone" : "OP " + juce::String (modulator + 1) + juce::String::fromUTF8 (" → OP ") + juce::String (carrier + 1),
                              lcd.getRight() - 12.0f, lcd.getY() + 20.0f, 8.5f, gone ? magenta : textDim, juce::Justification::right, 0.08f);
        }

        BesselDraw::text (g, "HARMONICS stops where a band disappears", 158.0f, 215.0f, 7.5f, textDim, juce::Justification::left, 0.05f);
    }

    // ============================== FM ==============================
    namespace
    {
        struct KnobSpec
        {
            const char* id;
            const char* label;
            int x, y, radius;
            bool ratio;
            const char* tip;
        };

        const KnobSpec specs[] {
            { "simple_ratio_a", "RATIO A", 85, 78, 28, true, "RATIO A: the carriers (what you hear). Steps: x0.5, x1, x2... hold Shift for free values" },
            { "simple_ratio_b", "RATIO B", 240, 78, 28, true, "RATIO B: the modulators on the carriers, the main colour of the sound. Hold Shift for free values" },
            { "simple_ratio_c", "RATIO C", 395, 78, 28, true, "RATIO C: the modulators on top, the shimmer on the colour. Hold Shift for free values" },
            { "simple_harmonics", "HARMONICS", 62, 208, 20, false, "HARMONICS: how hard all the modulators push: darker to the left, brighter to the right" },
            { "simple_detune", "DETUNE", 186, 208, 20, false, "DETUNE: the carriers open like a fan, up to 25 cents apart (chorus, fatness)" },
            { "simple_feedback", "FEEDBACK", 310, 208, 20, false, "FEEDBACK: more or less feedback on the operator that has it (buzz, noise)" },
            { "simple_blend", "BLEND", 434, 208, 20, false, "BLEND: the first half of the carriers against the second half" },
            { "moda_attack", "ATTACK", 52, 456, 13, false, "MOD ENV A: attack of the modulators on the carriers (x0.1 faster ... x10 slower)" },
            { "moda_decay", "DECAY", 124, 456, 13, false, "MOD ENV A: decay of the modulators on the carriers" },
            { "moda_end", "END", 196, 456, 13, false, "MOD ENV A: where the modulation stays while the key is down" },
            { "modb_attack", "ATTACK", 284, 456, 13, false, "MOD ENV B: attack of the modulators on top" },
            { "modb_decay", "DECAY", 356, 456, 13, false, "MOD ENV B: decay of the modulators on top" },
            { "modb_end", "END", 428, 456, 13, false, "MOD ENV B: where the top modulation stays while the key is down" },
            { "amp_attack", "ATTACK", 42, 654, 12, false, "AMP: attack of the carriers (x0.1 faster ... x10 slower)" },
            { "amp_decay", "DECAY", 138, 654, 12, false, "AMP: decay of the carriers" },
            { "amp_sustain", "SUSTAIN", 234, 654, 12, false, "AMP: the level held while the key is down" },
            { "amp_release", "RELEASE", 330, 654, 12, false, "AMP: how long the sound rings after the key is up" },
            { "amp_velocity", "VELOCITY", 426, 654, 12, false, "AMP: more or less velocity on the carriers" },
        };
    }

    Controls::Controls (BesselProcessor& p) : processor (p)
    {
        for (const auto& spec : specs)
        {
            auto* k = knobs.add (spec.ratio ? static_cast<juce::Slider*> (new RatioSlider()) : new juce::Slider());
            const auto group = juce::String (spec.id);
            const auto ring = group.startsWith ("amp") ? red : (group.startsWith ("modb") ? magenta : (group.startsWith ("simple_ratio_a") ? blue : violet));
            setupKnob (*k, processor, spec.id, 14, ring, spec.tip);
            addAndMakeVisible (k);
            attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (processor.state, spec.id, *k));
            k->onValueChange = [this] { repaint(); };
            k->addMouseListener (this, false);
        }
    }

    Controls::~Controls() = default;

    void Controls::resized()
    {
        for (int i = 0; i < knobs.size(); ++i)
        {
            const auto& spec = specs[i];
            const auto size = (spec.radius + 14) * 2;
            knobs[i]->setBounds (spec.x - size / 2, spec.y - size / 2, size, size);
        }
    }

    void Controls::refresh (const Fm::Patch& effective)
    {
        juce::String look;

        for (int k = 0; k < Fm::numOperators; ++k)
            for (int i = 0; i < 4; ++i)
                look << effective.op[k].rates[i] << "," << effective.op[k].levels[i] << ",";

        look << effective.algorithm;

        if (look != lastLook)
        {
            lastLook = look;
            sound = effective;
            repaint();
        }
    }

    void Controls::paint (juce::Graphics& g)
    {
        // Le scritte delle manopole
        for (int i = 0; i < knobs.size(); ++i)
        {
            const auto& spec = specs[i];
            const auto value = knobs[i]->getTextFromValue (knobs[i]->getValue());
            const auto small = spec.radius <= 12;

            if (small)
            {
                BesselDraw::text (g, spec.label, (float) spec.x, (float) (spec.y + spec.radius + 22), 7.0f, textDim);
                g.setColour (text);
                g.setFont (BesselDraw::mono (10.5f));
                g.drawText (value, spec.x + spec.radius + 10, spec.y - 7, 50, 14, juce::Justification::centredLeft, false);
            }
            else
            {
                BesselDraw::text (g, spec.label, (float) spec.x, (float) (spec.y + spec.radius + 24), spec.radius > 20 ? 8.5f : 7.5f, textDim);
                g.setColour (text);
                g.setFont (BesselDraw::mono (11.5f));
                g.drawText (value, spec.x - 60, spec.y + spec.radius + 28, 120, 16, juce::Justification::centred, false);
            }
        }

        const char* notes[] { "carriers", "modulators", "top" };

        for (int i = 0; i < 3; ++i)
            BesselDraw::text (g, notes[i], (float) specs[i].x, (float) (specs[i].y + specs[i].radius + 56), 7.0f, textDim.withAlpha (0.7f));

        // Gli inviluppi dei gruppi: il primo operatore di ognuno, come suona adesso
        int groups[Fm::numOperators];
        Fm::operatorGroups (sound, groups);
        auto firstOf = [&groups] (int group) { for (int k = 0; k < Fm::numOperators; ++k) if (groups[k] == group) return k; return -1; };

        BesselDraw::text (g, juce::String::fromUTF8 ("MOD ENVELOPES  ·  how much the modulators bite over time"), 16.0f, 292.0f, 8.0f, violetLight, juce::Justification::left, 0.15f);

        for (const auto& [e, area, colour, label] : { std::tuple { 1, juce::Rectangle<float> (16.0f, 304.0f, 216.0f, 112.0f), violet, "A" },
                                                      std::tuple { 2, juce::Rectangle<float> (248.0f, 304.0f, 216.0f, 112.0f), magenta, "B" } })
        {
            BesselDraw::display (g, area, colour);
            const auto k = firstOf (e);
            BesselDraw::text (g, label, area.getX() + 10.0f, area.getY() + 16.0f, 10.0f, colour, juce::Justification::left, 0.0f, true);

            if (k >= 0)
            {
                drawEnvelope (g, area.reduced (12.0f, 16.0f).withTrimmedRight (40.0f).withTrimmedTop (6.0f), sound.op[k], colour);
                BesselDraw::text (g, "OP " + juce::String (k + 1), area.getRight() - 8.0f, area.getY() + 16.0f, 7.0f, textDim, juce::Justification::right);
            }
            else
            {
                BesselDraw::text (g, e == 1 ? "no modulator on the carriers" : "no modulator on top", area.getCentreX(), area.getCentreY() + 4.0f, 7.5f, textDim);
            }
        }

        BesselDraw::text (g, "AMP", 16.0f, 526.0f, 8.0f, violetLight, juce::Justification::left, 0.3f);
        const juce::Rectangle<float> amp (16.0f, 536.0f, 448.0f, 86.0f);
        BesselDraw::display (g, amp, red);
        const auto carrier = firstOf (0);

        if (carrier >= 0)
            drawEnvelope (g, amp.reduced (14.0f, 12.0f).withTrimmedRight (54.0f), sound.op[carrier], red);
    }

    void Controls::mouseDown (const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu())
            return;

        juce::PopupMenu menu;
        menu.addSectionHeader ("SIMPLE");

        if (auto* knob = dynamic_cast<juce::Slider*> (e.originalComponent))
        {
            const auto index = knobs.indexOf (knob);

            if (index >= 0)
                menu.addItem ("Reset " + juce::String (specs[index].label).toLowerCase(), [this, index]
                {
                    if (auto* p = processor.state.getParameter (specs[index].id))
                        BesselParams::set (processor.state, specs[index].id, p->convertFrom0to1 (p->getDefaultValue()));
                });
        }

        if (addCommonItems)
        {
            menu.addSeparator();
            addCommonItems (menu);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    // ============================== MORPH ==============================
    MorphPanel::MorphPanel (BesselProcessor& p) : processor (p)
    {
        setupKnob (morph, processor, "morph", 14, blue, "MORPH: from sound A to sound B. Everything moves: ratios, levels, envelopes, even the routing");
        morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, "morph", morph);
        morph.onValueChange = [this] { repaint(); };
        addAndMakeVisible (morph);

        copyButton.setButtonText (juce::String::fromUTF8 ("COPY A → B"));
        swapButton.setButtonText (juce::String::fromUTF8 ("SWAP A ⇄ B"));
        copyButton.setTooltip ("Put a copy of A in B: then change B a little, and MORPH between the two");
        swapButton.setTooltip ("Exchange A and B");
        harmonicButton.setTooltip ("HARMONIC: on the way from A to B the ratios jump only on harmonic values (musical). Off: they glide through the metallic ones");
        harmonicButton.setClickingTogglesState (true);
        harmonicAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, "morph_harmonic", harmonicButton);
        copyButton.onClick = [this] { processor.copyAToB(); changed(); };
        swapButton.onClick = [this] { processor.swapAB(); changed(); };

        for (auto* b : { &copyButton, &swapButton, &harmonicButton })
            addAndMakeVisible (*b);
    }

    void MorphPanel::resized()
    {
        morph.setBounds (170 - 64, 246 - 64, 128, 128);
        copyButton.setBounds (16, 346, 96, 26);
        swapButton.setBounds (122, 346, 96, 26);
        harmonicButton.setBounds (228, 346, 96, 26);
    }

    void MorphPanel::changed()
    {
        lastLook.clear();
        refresh();

        if (onSlotsChanged)
            onSlotsChanged();
    }

    void MorphPanel::refresh()
    {
        livePosition = processor.engine.morphPosition.load (std::memory_order_relaxed);
        const auto look = processor.nameOf (false) + "|" + processor.nameOf (true) + juce::String ((int) processor.isEditingB()) + juce::String ((int) processor.hasSoundB())
                          + juce::String (livePosition, 2) + juce::String ((int) processor.edited.load());

        if (look != lastLook)
        {
            lastLook = look;
            morph.setEnabled (processor.hasSoundB());
            morph.setAlpha (processor.hasSoundB() ? 1.0f : 0.45f);
            swapButton.setEnabled (processor.hasSoundB());
            repaint();
        }
    }

    void MorphPanel::paint (juce::Graphics& g)
    {
        const auto hasB = processor.hasSoundB();
        const auto editingB = processor.isEditingB();

        for (const auto b : { false, true })
        {
            const auto r = card (b).toFloat();
            const auto editing = b == editingB;
            const auto empty = b && ! hasB;
            g.setColour (juce::Colour (0xff0c0a14));
            g.fillRect (r);
            g.setColour (editing ? blue : line);
            g.drawRect (r, editing ? 1.6f : 1.0f);

            if (editing)
            {
                g.setColour (blue.withAlpha (0.1f));
                g.fillRect (r);
            }

            BesselDraw::text (g, b ? "B" : "A", r.getX() + 12.0f, r.getY() + 26.0f, 18.0f, empty ? textDim : (b ? magenta : blue), juce::Justification::left, 0.0f, true);
            BesselDraw::text (g, editing ? "EDITING" : "click to edit", r.getRight() - 10.0f, r.getY() + 16.0f, 6.5f, editing ? blue : textDim, juce::Justification::right, 0.15f, editing);

            const auto name = empty ? juce::String ("empty") : processor.nameOf (b) + (editing && processor.edited ? " *" : "");
            g.setColour (empty ? textDim : text);
            g.setFont (BesselDraw::font (12.5f));
            g.drawFittedText (name, r.reduced (10.0f, 0.0f).withTrimmedTop (40.0f).toNearestInt(), juce::Justification::topLeft, 2);

            drawButton (g, loadButton (b).toFloat(), juce::String::fromUTF8 (b ? "LOAD INTO B ▾" : "LOAD INTO A ▾"), false, violet);
        }

        // La manopola grande: A a sinistra, B a destra, il punto blu dove sta la nota più recente
        const juce::Point<float> c (170.0f, 246.0f);
        BesselDraw::text (g, "A", c.x - 62.0f, c.y + 56.0f, 10.0f, blue, juce::Justification::centred, 0.0f, true);
        BesselDraw::text (g, "B", c.x + 62.0f, c.y + 56.0f, 10.0f, hasB ? magenta : textDim, juce::Justification::centred, 0.0f, true);
        BesselDraw::text (g, "MORPH", c.x, c.y + 76.0f, 9.0f, textDim, juce::Justification::centred, 0.3f);

        if (livePosition >= 0.0f && hasB)
        {
            const auto angle = juce::degreesToRadians (225.0f + 270.0f * livePosition);
            const auto radius = 64.0f - 14.0f + 13.0f;
            const juce::Point<float> dot (c.x + radius * std::sin (angle), c.y - radius * std::cos (angle));
            g.setColour (blue.withAlpha (0.35f));
            g.fillEllipse (dot.x - 7.0f, dot.y - 7.0f, 14.0f, 14.0f);
            g.setColour (juce::Colours::white);
            g.fillEllipse (dot.x - 3.0f, dot.y - 3.0f, 6.0f, 6.0f);
        }

        g.setColour (text);
        g.setFont (BesselDraw::mono (12.0f));
        g.drawText (juce::String (juce::roundToInt (morph.getValue() * 100.0)) + "%", juce::Rectangle<float> (c.x - 40.0f, c.y + 80.0f, 80.0f, 16.0f), juce::Justification::centred, false);

        if (! hasB)
        {
            BesselDraw::text (g, "B is empty: LOAD a sound into B", (float) getWidth() * 0.5f, 400.0f, 8.0f, magenta);
            BesselDraw::text (g, juce::String::fromUTF8 ("or COPY A → B and change it"), (float) getWidth() * 0.5f, 416.0f, 8.0f, magenta);
        }
        else
        {
            BesselDraw::text (g, "everything moves: ratios, levels, envelopes, routing", (float) getWidth() * 0.5f, 400.0f, 7.5f, textDim);
            BesselDraw::text (g, "click A or B to change it with the knobs", (float) getWidth() * 0.5f, 416.0f, 7.5f, textDim);
        }

        BesselDraw::text (g, "the white dot: where the last note is now", (float) getWidth() * 0.5f, 440.0f, 7.0f, textDim.withAlpha (0.7f));
    }

    void MorphPanel::showLoadMenu (bool intoB)
    {
        juce::PopupMenu menu;
        LibraryUi::addSoundMenus (menu, intoB && ! processor.hasSoundB() ? juce::String() : processor.nameOf (intoB),
                                  [this, intoB] (const BesselLibrary::Entry& entry, const juce::String& id)
                                  {
                                      processor.loadInto (intoB, entry.patch, entry.name);

                                      if (intoB == processor.isEditingB())
                                          processor.collection = id;

                                      changed();
                                  });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (loadButton (intoB))));
    }

    void MorphPanel::addSlotItems (juce::PopupMenu& menu)
    {
        menu.addItem ("Edit A with the knobs", true, ! processor.isEditingB(), [this] { processor.setEditingB (false); changed(); });
        menu.addItem ("Edit B with the knobs", true, processor.isEditingB(), [this] { processor.setEditingB (true); changed(); });
        menu.addSeparator();
        menu.addItem ("Load a sound into A...", [this] { showLoadMenu (false); });
        menu.addItem ("Load a sound into B...", [this] { showLoadMenu (true); });
        menu.addItem (juce::String::fromUTF8 ("Copy A → B"), [this] { processor.copyAToB(); changed(); });
        menu.addItem (juce::String::fromUTF8 ("Swap A ⇄ B"), processor.hasSoundB(), false, [this] { processor.swapAB(); changed(); });
        menu.addItem ("Empty B (MORPH off)", processor.hasSoundB(), false, [this] { processor.clearB(); changed(); });
        menu.addSeparator();
        LibraryUi::addGenerateMenus (menu, processor, LibraryUi::Target::morphB, [this] { changed(); });
    }

    void MorphPanel::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            menu.addSectionHeader ("MORPH");
            addSlotItems (menu);

            if (addCommonItems)
            {
                menu.addSeparator();
                addCommonItems (menu);
            }

            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }

        for (const auto b : { false, true })
        {
            if (loadButton (b).contains (e.getPosition()))
            {
                showLoadMenu (b);
                return;
            }

            if (card (b).contains (e.getPosition()))
            {
                processor.setEditingB (b);
                changed();
                return;
            }
        }
    }

    // ============================== MORPH BY ==============================
    namespace
    {
        const char* morphByIds[] { "morph_wheel", "morph_velocity", "morph_lfo", "morph_time" };
        const char* morphByLabels[] { "WHEEL", "VELOCITY", "LFO", "TIME" };
        const char* morphByTips[] {
            "How much the mod wheel moves MORPH (to the right: towards B; to the left: back to A)",
            "How much hitting the key harder moves MORPH: every note has its own place between A and B",
            "How much the LFO moves MORPH back and forth (the LFO settings are in the bottom bar)",
            "TIME: every note travels from where MORPH is towards B in this time (off = it stays put)"
        };
    }

    MorphByPanel::MorphByPanel (BesselProcessor& p) : processor (p)
    {
        for (int i = 0; i < 4; ++i)
        {
            setupKnob (knobs[i], processor, morphByIds[i], 14, i == 3 ? blue : magenta, morphByTips[i]);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, morphByIds[i], knobs[i]);
            knobs[i].onValueChange = [this] { repaint(); };
            addAndMakeVisible (knobs[i]);
        }
    }

    void MorphByPanel::resized()
    {
        for (int i = 0; i < 4; ++i)
            knobs[i].setBounds (52 + i * 78 - 32, 84 - 32, 64, 64);
    }

    void MorphByPanel::refresh()
    {
        const auto look = juce::String ((int) processor.hasSoundB());

        if (look != lastLook)
        {
            lastLook = look;

            for (auto& k : knobs)
                k.setAlpha (processor.hasSoundB() ? 1.0f : 0.45f);

            repaint();
        }
    }

    void MorphByPanel::paint (juce::Graphics& g)
    {
        for (int i = 0; i < 4; ++i)
        {
            const auto x = (float) (52 + i * 78);
            BesselDraw::text (g, morphByLabels[i], x, 140.0f, 7.5f, textDim);
            g.setColour (text);
            g.setFont (BesselDraw::mono (11.0f));
            g.drawText (knobs[i].getTextFromValue (knobs[i].getValue()), juce::Rectangle<float> (x - 40.0f, 144.0f, 80.0f, 16.0f), juce::Justification::centred, false);
        }

        BesselDraw::text (g, "TIME: every note travels from A to B by itself", (float) getWidth() * 0.5f, 186.0f, 7.5f, textDim);
        BesselDraw::text (g, "VELOCITY: soft notes stay on A, hard ones go to B", (float) getWidth() * 0.5f, 202.0f, 7.5f, textDim);
    }
}
