#include "RoutingPanel.h"

using namespace BesselColours;

namespace RoutingTools
{
    int algorithm (BesselProcessor& processor)
    {
        return (int) BesselParams::get (processor.state, "algorithm");
    }

    void convertToMatrix (BesselProcessor& processor)
    {
        const auto a = algorithm (processor);

        if (a == Fm::matrixAlgorithm)
            return;

        const auto& algo = Fm::algorithm (a);
        auto& state = processor.state;

        for (int t = 0; t < Fm::numOperators; ++t)
        {
            for (int s = 0; s < Fm::numOperators; ++s)
                if (s != t)
                    BesselParams::set (state, BesselParams::matrixId (t, s), algo.links[(size_t) t][(size_t) s] ? 1.0f : 0.0f);

            BesselParams::set (state, BesselParams::outId (t), algo.carrier[(size_t) t] ? 1.0f : 0.0f);
        }

        BesselParams::set (state, "algorithm", (float) Fm::matrixAlgorithm);
    }

    void setAlgorithm (BesselProcessor& processor, int a)
    {
        // Tornando a MATRIX dal menu, la griglia riparte dall'algoritmo di adesso
        if (a == Fm::matrixAlgorithm)
            convertToMatrix (processor);
        else
            BesselParams::set (processor.state, "algorithm", (float) juce::jlimit (0, Fm::matrixAlgorithm, a));
    }

    void showAlgorithmMenu (BesselProcessor& processor, juce::Component& target, juce::Rectangle<int> area, std::function<void()> changed)
    {
        juce::PopupMenu menu, classic, fresh;
        const auto a = algorithm (processor);
        auto pick = [&processor, changed] (int i) { return [&processor, changed, i] { setAlgorithm (processor, i); if (changed) changed(); }; };

        for (int i = 0; i < Fm::numClassic; ++i)
            classic.addItem (juce::String::fromUTF8 (Fm::algorithmName (i).c_str()), true, i == a, pick (i));

        for (int i = Fm::numClassic; i < Fm::numAlgorithms; ++i)
            fresh.addItem (juce::String::fromUTF8 (Fm::algorithmName (i).c_str()), true, i == a, pick (i));

        menu.addSubMenu ("CLASSIC (the 32 six-operator algorithms)", classic, true, nullptr, a < Fm::numClassic);
        menu.addSubMenu ("NEW (made for eight operators)", fresh, true, nullptr, a >= Fm::numClassic && a < Fm::numAlgorithms);
        menu.addItem ("MATRIX (free routing, starting from this algorithm)", true, a == Fm::matrixAlgorithm, pick (Fm::matrixAlgorithm));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target).withTargetScreenArea (target.localAreaToGlobal (area)));
    }
}

RoutingPanel::RoutingPanel (BesselProcessor& p) : processor (p)
{
    setRepaintsOnMouseActivity (false);
}

int RoutingPanel::algorithm() const
{
    return (int) BesselParams::get (processor.state, "algorithm");
}

juce::Rectangle<float> RoutingPanel::cellBounds (int row, int column) const
{
    const auto x = column == Fm::numOperators ? gridX + Fm::numOperators * cell + 12 : gridX + column * cell;
    return { (float) x, (float) (gridY + row * cell), (float) cell, (float) cell };
}

RoutingPanel::Cell RoutingPanel::cellAt (juce::Point<int> p) const
{
    for (int r = 0; r < Fm::numOperators; ++r)
        for (int c = 0; c <= Fm::numOperators; ++c)
            if (cellBounds (r, c).contains (p.toFloat()))
                return { r, c };

    return {};
}

juce::String RoutingPanel::idFor (Cell c) const
{
    if (c.column == Fm::numOperators)
        return BesselParams::outId (c.row);

    if (c.column == c.row)
        return BesselParams::opId (c.row, "fb");

    return BesselParams::matrixId (c.row, c.column);
}

float RoutingPanel::valueOf (int row, int column) const
{
    const auto& state = processor.state;
    const auto a = algorithm();

    if (column == row)
        return BesselParams::get (state, BesselParams::opId (row, "fb")) / 7.0f;

    if (a == Fm::matrixAlgorithm)
        return BesselParams::get (state, column == Fm::numOperators ? BesselParams::outId (row) : BesselParams::matrixId (row, column));

    const auto& algo = Fm::algorithm (a);

    if (column == Fm::numOperators)
        return algo.carrier[(size_t) row] ? 1.0f : 0.0f;

    return algo.links[(size_t) row][(size_t) column] ? 1.0f : 0.0f;
}

void RoutingPanel::refresh()
{
    // Si ridisegna solo se qualcosa è cambiato: l'algoritmo o un valore della griglia
    juce::String look (algorithm());

    for (int r = 0; r < Fm::numOperators; ++r)
        for (int c = 0; c <= Fm::numOperators; ++c)
            look << "," << juce::String (valueOf (r, c), 2);

    if (look != lastLook)
    {
        lastLook = look;
        repaint();
    }
}

void RoutingPanel::paint (juce::Graphics& g)
{
    const auto a = algorithm();
    const auto group = a < Fm::numClassic ? 0 : (a < Fm::numAlgorithms ? 1 : 2);

    // I tre gruppi
    const char* groups[] { "CLASSIC 32", "NEW 16", "MATRIX" };

    for (int i = 0; i < 3; ++i)
    {
        const auto r = groupButton (i).toFloat();
        const auto on = i == group;
        const auto accent = i == 2 ? magenta : blue;
        g.setColour (raised);
        g.fillRect (r);
        g.setColour (on ? accent : line);
        g.drawRect (r, 1.0f);

        if (on)
        {
            g.setColour (accent.withAlpha (0.14f));
            g.fillRect (r);
        }

        BesselDraw::text (g, groups[i], r.getCentreX(), r.getCentreY() + 4.0f, 8.0f, on ? juce::Colours::white : textDim, juce::Justification::centred, 0.12f, on);
    }

    // Il nome con le frecce
    BesselDraw::display (g, nameArea().toFloat(), blue);
    BesselDraw::text (g, juce::String::fromUTF8 (Fm::algorithmName (a).c_str()), (float) nameArea().getCentreX(), (float) nameArea().getCentreY() + 4.0f,
                      9.5f, blue, juce::Justification::centred, 0.1f, true);

    for (const auto& [area, arrow] : { std::pair { previousArea(), juce::String::fromUTF8 ("◀") }, std::pair { nextArea(), juce::String::fromUTF8 ("▶") } })
    {
        g.setColour (raised);
        g.fillRect (area.toFloat());
        g.setColour (line);
        g.drawRect (area.toFloat(), 1.0f);
        BesselDraw::text (g, arrow, (float) area.getCentreX(), (float) area.getCentreY() + 4.0f, 9.0f, violetLight);
    }

    // La griglia
    BesselDraw::text (g, "FROM  (modulator)", (float) (gridX + 4 * cell), (float) gridY - 20.0f, 7.5f, textDim, juce::Justification::centred, 0.15f);
    BesselDraw::text (g, "TO", (float) gridX - 40.0f, (float) (gridY + 4 * cell + 4), 7.5f, textDim, juce::Justification::centred, 0.15f);

    for (int i = 0; i < Fm::numOperators; ++i)
    {
        BesselDraw::text (g, juce::String (i + 1), (float) (gridX + i * cell + cell / 2), (float) gridY - 5.0f, 8.5f, operatorColours[i], juce::Justification::centred, 0.0f, true);
        BesselDraw::text (g, juce::String (i + 1), (float) gridX - 14.0f, (float) (gridY + i * cell + cell / 2 + 4), 8.5f, operatorColours[i], juce::Justification::centred, 0.0f, true);
    }

    BesselDraw::text (g, "OUT", cellBounds (0, Fm::numOperators).getCentreX(), (float) gridY - 5.0f, 7.5f, blue, juce::Justification::centred, 0.1f, true);

    for (int r = 0; r < Fm::numOperators; ++r)
    {
        for (int c = 0; c <= Fm::numOperators; ++c)
        {
            const auto box = cellBounds (r, c);
            const auto v = valueOf (r, c);
            g.setColour (juce::Colour (0xff0a0812));
            g.fillRect (box.reduced (1.0f));
            g.setColour (lineSoft);
            g.drawRect (box.reduced (1.0f), 1.0f);

            const auto diagonal = r == c;
            const auto out = c == Fm::numOperators;

            if (v > 0.001f)
            {
                const auto colour = out ? blue : (diagonal ? magenta : operatorColours[c]);
                g.setColour (colour.withAlpha (0.2f + 0.7f * v));
                g.fillRect (box.reduced (3.0f));

                if (! out)
                {
                    const auto label = diagonal ? juce::String::fromUTF8 ("↺") + juce::String (v * 7.0f, 1)
                                                : juce::String (juce::roundToInt (v * 99.0f));
                    g.setColour (juce::Colours::white);
                    g.setFont (BesselDraw::mono (diagonal ? 9.5f : 11.0f));
                    g.drawText (label, box, juce::Justification::centred, false);
                }
            }
            else if (diagonal)
            {
                g.setColour (line);
                g.setFont (BesselDraw::mono (13.0f));
                g.drawText (juce::String::fromUTF8 ("↺"), box, juce::Justification::centred, false);
            }
        }
    }

    const auto helpY = (float) (gridY + Fm::numOperators * cell + 20);
    BesselDraw::text (g, juce::String::fromUTF8 ("a row receives · a column modulates · ↺ feedback"), (float) getWidth() * 0.5f, helpY, 7.5f, textDim);
    BesselDraw::text (g, "drag a cell up or down, double-click to switch it", (float) getWidth() * 0.5f, helpY + 15.0f, 7.5f, textDim);
    BesselDraw::text (g, a == Fm::matrixAlgorithm ? "free routing: any operator, any direction" : "touch the grid and it becomes a MATRIX",
                      (float) getWidth() * 0.5f, helpY + 31.0f, 7.5f, a == Fm::matrixAlgorithm ? magenta : violetLight);
}

void RoutingPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();

    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addSectionHeader ("ROUTING");
        menu.addItem ("Choose an algorithm...", [this] { showAlgorithmMenu(); });
        menu.addItem ("Make this a MATRIX (keep the connections)", algorithm() != Fm::matrixAlgorithm, false, [this] { convertToMatrix(); repaint(); });
        menu.addItem ("Clear the matrix (only operator 1 is heard)", [this]
        {
            convertToMatrix();

            for (int t = 0; t < Fm::numOperators; ++t)
            {
                for (int s = 0; s < Fm::numOperators; ++s)
                    if (s != t)
                        BesselParams::set (processor.state, BesselParams::matrixId (t, s), 0.0f);

                BesselParams::set (processor.state, BesselParams::outId (t), t == 0 ? 1.0f : 0.0f);
            }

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

    for (int i = 0; i < 3; ++i)
    {
        if (groupButton (i).contains (p))
        {
            const auto a = algorithm();

            if (i == 0 && a >= Fm::numClassic)       setAlgorithm (0);
            else if (i == 1 && (a < Fm::numClassic || a == Fm::matrixAlgorithm)) setAlgorithm (Fm::numClassic);
            else if (i == 2)                         setAlgorithm (Fm::matrixAlgorithm);
            return;
        }
    }

    if (nameArea().contains (p))     { showAlgorithmMenu(); return; }
    if (previousArea().contains (p)) { setAlgorithm ((algorithm() + Fm::matrixAlgorithm) % (Fm::matrixAlgorithm + 1)); return; }
    if (nextArea().contains (p))     { setAlgorithm ((algorithm() + 1) % (Fm::matrixAlgorithm + 1)); return; }

    dragging = cellAt (p);

    if (dragging.row >= 0)
    {
        if (dragging.row != dragging.column)
            convertToMatrix();

        dragStartValue = valueOf (dragging.row, dragging.column);

        if (auto* param = processor.state.getParameter (idFor (dragging)))
        {
            param->beginChangeGesture();
            gestureOpen = true;
        }
    }
}

void RoutingPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging.row < 0 || ! gestureOpen)
        return;

    const auto v = juce::jlimit (0.0f, 1.0f, dragStartValue - (float) e.getDistanceFromDragStartY() / 150.0f);

    if (auto* param = processor.state.getParameter (idFor (dragging)))
    {
        const auto scaled = dragging.row == dragging.column ? v * 7.0f : v;
        param->setValueNotifyingHost (param->convertTo0to1 (scaled));
    }

    repaint();
}

void RoutingPanel::mouseUp (const juce::MouseEvent&)
{
    if (gestureOpen)
        if (auto* param = processor.state.getParameter (idFor (dragging)))
            param->endChangeGesture();

    gestureOpen = false;
    dragging = {};
}

void RoutingPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto c = cellAt (e.getPosition());

    if (c.row < 0)
        return;

    if (c.row != c.column)
        convertToMatrix();

    const auto v = valueOf (c.row, c.column);
    const auto diagonal = c.row == c.column;
    BesselParams::set (processor.state, idFor (c), v > 0.001f ? 0.0f : (diagonal ? 7.0f : 1.0f));
    repaint();
}
