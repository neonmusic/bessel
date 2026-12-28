#include "BesselLook.h"

using namespace BesselColours;

namespace BesselDraw
{
    juce::Font font (float size, bool bold)
    {
        return juce::Font (juce::FontOptions ("Noto Sans", size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font mono (float size)
    {
        return juce::Font (juce::FontOptions ("DejaVu Sans Mono", size, juce::Font::plain));
    }

    void text (juce::Graphics& g, const juce::String& s, float x, float y, float size, juce::Colour colour, juce::Justification justification,
               float spacing, bool bold)
    {
        size *= textScale;
        auto f = font (size, bold).withExtraKerningFactor (spacing);
        g.setFont (f);
        g.setColour (colour);
        const auto width = juce::GlyphArrangement::getStringWidth (f, s) + 4.0f;
        auto left = x;

        if (justification.testFlags (juce::Justification::horizontallyCentred))  left = x - width * 0.5f;
        else if (justification.testFlags (juce::Justification::right))          left = x - width;

        g.drawText (s, juce::Rectangle<float> (left, y - size, width, size * 1.4f), juce::Justification::centredLeft, false);
    }

    void hud (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour corners)
    {
        g.setColour (line);
        g.drawRect (r, 1.0f);
        constexpr float s = 12.0f;

        for (const auto& [corner, dx, dy] : { std::tuple { r.getTopLeft(), 1.0f, 1.0f }, std::tuple { r.getTopRight(), -1.0f, 1.0f },
                                             std::tuple { r.getBottomLeft(), 1.0f, -1.0f }, std::tuple { r.getBottomRight(), -1.0f, -1.0f } })
        {
            juce::Path p;
            p.startNewSubPath (corner.x, corner.y + dy * s);
            p.lineTo (corner);
            p.lineTo (corner.x + dx * s, corner.y);
            glowStroke (g, p, corners, 2.0f);
        }

        if (title.isNotEmpty())
            text (g, title, r.getX() + 14.0f, r.getY() + 22.0f, 11.5f, violetLight, juce::Justification::left, 0.28f);
    }

    void screw (juce::Graphics& g, float x, float y, float radius, float angle)
    {
        softShadow (g, { x - radius, y - radius + 1.0f, radius * 2.0f, radius * 2.0f }, radius * 0.5f, 0.6f);
        juce::ColourGradient metal (juce::Colour (0xff8a8496), x - radius * 0.4f, y - radius * 0.5f, juce::Colour (0xff1a1820), x + radius, y + radius, true);
        metal.addColour (0.6, juce::Colour (0xff3a3644));
        g.setGradientFill (metal);
        g.fillEllipse (x - radius, y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour (juce::Colour (0xff05040a));
        g.drawEllipse (x - radius, y - radius, radius * 2.0f, radius * 2.0f, 0.8f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawEllipse (x - radius + 0.5f, y - radius + 0.5f, radius * 2.0f - 1.0f, radius * 2.0f - 1.0f, 0.5f);

        const auto a = juce::degreesToRadians (angle), arm = radius * 0.6f;
        g.setColour (juce::Colour (0xff0a0810));

        for (const auto turn : { 0.0f, juce::MathConstants<float>::halfPi })
            g.drawLine (x - arm * std::cos (a + turn), y - arm * std::sin (a + turn), x + arm * std::cos (a + turn), y + arm * std::sin (a + turn),
                        radius * 0.23f);
    }

    void led (juce::Graphics& g, float x, float y, juce::Colour colour, float level)
    {
        level = juce::jlimit (0.0f, 1.0f, level);

        if (level > 0.02f)
        {
            juce::ColourGradient halo (colour.withAlpha (0.38f * level), x, y, colour.withAlpha (0.0f), x + 17.0f, y, true);
            g.setGradientFill (halo);
            g.fillEllipse (x - 17.0f, y - 17.0f, 34.0f, 34.0f);
        }

        softShadow (g, { x - 6.6f, y - 5.0f, 13.2f, 13.2f }, 3.0f, 0.7f);
        juce::ColourGradient bezel (juce::Colour (0xffe2dde9), x - 2.5f, y - 3.0f, juce::Colour (0xff2a2731), x + 6.0f, y + 6.0f, true);
        bezel.addColour (0.55, juce::Colour (0xff7a7486));
        g.setGradientFill (bezel);
        g.fillEllipse (x - 6.6f, y - 6.6f, 13.2f, 13.2f);

        const auto off = colour.interpolatedWith (juce::Colour (0xff0a0810), 0.8f);
        g.setColour (off.interpolatedWith (colour, level));
        g.fillEllipse (x - 4.6f, y - 4.6f, 9.2f, 9.2f);

        if (level > 0.02f)
        {
            juce::ColourGradient hot (juce::Colours::white.withAlpha (0.95f * level), x - 0.5f, y - 0.8f, juce::Colours::white.withAlpha (0.0f), x + 3.0f, y + 3.0f, true);
            g.setGradientFill (hot);
            g.fillEllipse (x - 4.6f, y - 4.6f, 9.2f, 9.2f);
        }

        g.setColour (juce::Colours::white.withAlpha (level > 0.02f ? 0.75f : 0.35f));
        g.fillEllipse (x - 3.2f, y - 2.9f, 3.6f, 2.2f);
    }

    void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour colour, float thickness)
    {
        for (const auto& [extra, alpha] : { std::pair { 5.0f, 0.10f }, std::pair { 3.0f, 0.18f }, std::pair { 1.5f, 0.3f } })
        {
            g.setColour (colour.withAlpha (alpha));
            g.strokePath (p, juce::PathStrokeType (thickness + extra, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void softShadow (juce::Graphics& g, juce::Rectangle<float> r, float spread, float alpha)
    {
        const auto c = r.getCentre();
        juce::ColourGradient shadow (juce::Colours::black.withAlpha (alpha), c.x, c.y, juce::Colours::black.withAlpha (0.0f),
                                     c.x + r.getWidth() * 0.5f + spread, c.y, true);
        shadow.addColour (r.getWidth() * 0.5f / (r.getWidth() * 0.5f + spread), juce::Colours::black.withAlpha (alpha * 0.7f));
        g.setGradientFill (shadow);
        g.fillEllipse (r.expanded (spread));
    }

    juce::Image brushedMetal (int width, int height)
    {
        // Righe orizzontali di grana, un po' più chiare e un po' più scure, lunghe e sottili
        juce::Image image (juce::Image::ARGB, std::max (1, width), std::max (1, height), true);
        juce::Graphics g (image);
        juce::Random random (7);

        for (int i = 0; i < width * height / 90; ++i)
        {
            const auto y = random.nextFloat() * (float) height;
            const auto x = random.nextFloat() * (float) width;
            const auto length = 20.0f + random.nextFloat() * 160.0f;
            const auto light = random.nextBool();
            g.setColour ((light ? juce::Colour (0xffc8bfe0) : juce::Colours::black).withAlpha ((light ? 0.035f : 0.10f) * brushedAmount));
            g.fillRect (x, y, length, 1.0f);
        }

        return image;
    }

    void display (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour tint)
    {
        g.setColour (BesselColours::display);
        g.fillRect (r);
        juce::ColourGradient veil (tint.withAlpha (0.16f), 0.0f, r.getY(), tint.withAlpha (0.03f), 0.0f, r.getBottom(), false);
        g.setGradientFill (veil);
        g.fillRect (r);
        g.setColour (juce::Colours::black);
        g.drawRect (r, 2.0f);
        g.setColour (lineSoft);
        g.drawRect (r.reduced (1.0f), 1.0f);
    }
}

BesselLook::BesselLook()
{
    using Scheme = juce::LookAndFeel_V4::ColourScheme;
    setColourScheme (Scheme { background, panel, panel, line, text, violet, juce::Colours::white, violetDark, text });
    setColour (juce::PopupMenu::backgroundColourId, background.interpolatedWith (raised, 0.6f));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, violetDark.withAlpha (0.55f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, background.interpolatedWith (raised, 0.6f));
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);

    // Le finestrelle (salvare un preset, le domande)
    setColour (juce::AlertWindow::backgroundColourId, background.interpolatedWith (raised, 0.7f));
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, violet);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0c0a14));
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, violet);
    setColour (juce::TextEditor::highlightColourId, violetDark.withAlpha (0.6f));
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0c0a14));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, violetLight);
    setColour (juce::TextButton::buttonColourId, raised);
    setColour (juce::TextButton::textColourOffId, text);
}

// La manopola: scala serigrafata, anello luminoso del valore, ombra, gonna, cappuccio zigrinato, indice chiaro
void BesselLook::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const auto r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f - (float) (int) slider.getProperties().getWithDefault ("margin", 14);
    const auto ringText = slider.getProperties().getWithDefault ("ring", {}).toString();
    const auto ring = ringText.isEmpty() ? violet : juce::Colour::fromString (ringText);
    const auto c = bounds.getCentre();
    const auto angle = startAngle + position * (endAngle - startAngle);
    auto at = [c] (float a, float radius) { return juce::Point<float> (c.x + radius * std::sin (a), c.y - radius * std::cos (a)); };

    for (int i = 0; i <= 10; ++i)
    {
        const auto a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        g.setColour (textDim.withAlpha (0.55f));
        g.drawLine ({ at (a, r + 9.0f), at (a, r + (i % 5 == 0 ? 13.0f : 11.0f)) }, 1.0f);
    }

    // L'anello parte dal valore "neutro" (origin, 0…1 della corsa): 0 di solito, il centro per le manopole bipolari
    const auto bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const auto origin = (float) (double) slider.getProperties().getWithDefault ("origin", bipolar ? 0.5 : 0.0);
    const auto from = startAngle + origin * (endAngle - startAngle);

    if (std::abs (position - origin) > 0.003f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r + 6.0f, r + 6.0f, 0.0f, std::min (from, angle), std::max (from, angle), true);
        BesselDraw::glowStroke (g, arc, slider.isEnabled() ? ring : textDim, 2.2f);
    }

    BesselDraw::softShadow (g, juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c.translated (2.0f, 4.0f)), 4.0f, 0.75f);

    juce::ColourGradient skirt (juce::Colour (0xff3a3448), c.x - r * 0.3f, c.y - r * 0.5f, juce::Colour (0xff0c0a12), c.x + r, c.y + r, true);
    g.setGradientFill (skirt);
    g.fillEllipse (juce::Rectangle<float> ((r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f).withCentre (c));

    juce::ColourGradient side (juce::Colour (0xff4a4458), c.x, c.y - r, juce::Colour (0xff0a090e), c.x, c.y + r, false);
    side.addColour (0.5, juce::Colour (0xff1d1a26));
    g.setGradientFill (side);
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));

    const auto ridges = std::max (18, (int) (r * 2.2f));
    g.setColour (juce::Colours::black.withAlpha (0.45f));

    for (int i = 0; i < ridges; ++i)
    {
        const auto a = juce::MathConstants<float>::twoPi * (float) i / (float) ridges;
        g.drawLine ({ at (a, r - 0.5f), at (a, r * 0.8f) }, 0.8f);
    }

    juce::ColourGradient top (juce::Colour (0xff3b3548), c.x - r * 0.25f, c.y - r * 0.35f, juce::Colour (0xff131119), c.x + r * 0.7f, c.y + r * 0.7f, true);
    top.addColour (0.7, juce::Colour (0xff1b1824));
    g.setGradientFill (top);
    g.fillEllipse (juce::Rectangle<float> (r * 1.48f, r * 1.48f).withCentre (c));
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillEllipse (juce::Rectangle<float> (r * 0.84f, r * 0.4f).withCentre (c.translated (-r * 0.22f, -r * 0.32f)));

    g.setColour (text);
    g.drawLine ({ at (angle, r * 0.18f), at (angle, r * 0.7f) }, r > 12.0f ? 2.0f : 1.6f);
}

// Il riquadro di un valore (LinearBarVertical): un piccolo display col numero, si trascina in su e in giù
void BesselLook::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float, float, float,
                                   juce::Slider::SliderStyle, juce::Slider& slider)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const auto hot = slider.isMouseOverOrDragging();
    g.setColour (BesselColours::display);
    g.fillRect (r);
    g.setColour (hot ? blue : line);
    g.drawRect (r, 1.0f);
    g.setColour (blue);
    g.setFont (BesselDraw::mono (13.0f));
    g.drawText (slider.getTextFromValue (slider.getValue()), r.reduced (4.0f, 0.0f), juce::Justification::centred, false);
}

void BesselLook::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool highlighted, bool down)
{
    const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    const auto on = button.getToggleState();
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRect (r.translated (1.0f, 2.5f));
    juce::ColourGradient face (raised.brighter (down ? 0.0f : 0.08f), 0.0f, r.getY(), juce::Colour (0xff151020), 0.0f, r.getBottom(), false);
    g.setGradientFill (face);
    g.fillRect (r);

    if (on)
    {
        g.setColour (blue.withAlpha (0.16f));
        g.fillRect (r);
    }

    g.setColour (on ? blue : (highlighted ? violet.withAlpha (0.7f) : line));
    g.drawRect (r, 1.0f);
    g.setColour (on ? blue : juce::Colour (0xff2a2340));
    g.fillEllipse (r.getRight() - 7.0f, r.getY() + 3.0f, 3.5f, 3.5f);
}

void BesselLook::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto on = button.getToggleState();
    g.setColour (on ? juce::Colours::white : textDim);
    g.setFont (BesselDraw::font (11.0f).withExtraKerningFactor (0.1f));
    g.drawText (button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, false);
}
