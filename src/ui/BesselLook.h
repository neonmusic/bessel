#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// L'aspetto di BESSEL (disegno di prova 1, approvato il 27/12): la famiglia di IMPLANT (metallo spazzolato, viti,
// manopole zigrinate con l'anello luminoso, LED) ma col metallo color prugna, più chiaro, e il blu elettrico per quello
// che si sente in uscita (portanti, OUT, scritte dei display). Gli otto operatori hanno ognuno il suo colore.
namespace BesselColours
{
    inline juce::Colour background  { 0xff08060c };
    inline juce::Colour panel       { 0xff1f1829 };
    inline juce::Colour raised      { 0xff241c30 };
    inline juce::Colour line        { 0xff3a3050 };
    inline juce::Colour lineSoft    { 0xff2a2238 };
    inline juce::Colour text        { 0xffece6f8 };
    inline juce::Colour textDim     { 0xffa39bb8 };
    inline juce::Colour violet      { 0xffb07cff }; // l'accento: anelli delle manopole, tasti accesi, angoli, LED
    inline juce::Colour violetLight { 0xffcfa8ff }; // l'accento chiaro: i titoli
    inline juce::Colour violetDark  { 0xff6b4bd6 };
    inline juce::Colour magenta     { 0xffe07cff }; // il secondo colore: cavi audio, il LED del chip
    inline juce::Colour red         { 0xffd8343c }; // solo per gli avvisi
    inline juce::Colour redLight    { 0xffff5a60 };
    inline juce::Colour lilac       { 0xffcbbfe0 }; // le etichette chiare delle uscite
    inline juce::Colour blue        { 0xff5a9cff }; // il blu elettrico: quello che si sente in uscita
    inline juce::Colour display     { 0xff07060c }; // il fondo dei display

    // I colori degli otto operatori (i portanti, quando si sentono, diventano blu)
    inline const juce::Colour operatorColours[8] { juce::Colour (0xffff5a60), juce::Colour (0xffff6f86), juce::Colour (0xfff681ad),
                                                    juce::Colour (0xffe07cff), juce::Colour (0xffc27cff), juce::Colour (0xffb07cff),
                                                    juce::Colour (0xff9d88ff), juce::Colour (0xffcfa8ff) };

    // Il metallo del pannello, dall'alto in basso; la grana; quanto si scuriscono le sezioni; il bagliore in basso
    inline juce::Colour faceTop     { 0xff2b2236 };
    inline juce::Colour faceMiddle  { 0xff221b2c };
    inline juce::Colour faceBottom  { 0xff1b1523 };
    inline juce::Colour veil        { 0xff2a1a4a }; // il velo dietro la barra in alto
    inline juce::Colour glow        { 0x00000000 }; // il bagliore che sale dal basso (Neon Dusk)
    inline float brushedAmount = 1.0f;
    inline float sectionShade = 0.0f;

    // I misuratori (basso, medio, alto) e lo scope (traccia, scie)
    inline juce::Colour meterLow    { 0xff6b4bd6 };
    inline juce::Colour meterMiddle { 0xffb07cff };
    inline juce::Colour meterHigh   { 0xffe07cff };
    inline juce::Colour scopeTrace  { 0xffcfa8ff };
    inline juce::Colour scopeTrail  { 0xffb07cff };
}

namespace BesselDraw
{
    juce::Font font (float size, bool bold = false);
    juce::Font mono (float size);

    // Quanto si ingrandiscono le scritte della serigrafia (text): la finestra si rimpicciolisce sugli schermi piccoli
    inline constexpr float textScale = 1.2f;

    // Testo spaziato (come la serigrafia): x è il punto di partenza, il centro o la fine secondo justification
    void text (juce::Graphics&, const juce::String&, float x, float y, float size, juce::Colour, juce::Justification = juce::Justification::centred,
               float spacing = 0.15f, bool bold = false);

    // Un pannello "HUD": filo sottile e angoli a squadra luminosi; il titolo in alto a sinistra
    void hud (juce::Graphics&, juce::Rectangle<float>, const juce::String& title = {}, juce::Colour corners = BesselColours::violet);

    // Una vite a croce (angle in gradi)
    void screw (juce::Graphics&, float x, float y, float radius, float angle);

    // Un LED da 5 mm: cornice cromata, cupola, alone quando è acceso (level 0…1)
    void led (juce::Graphics&, float x, float y, juce::Colour, float level);

    // Un bagliore: la stessa forma, più larga e trasparente, tre volte
    void glowStroke (juce::Graphics&, const juce::Path&, juce::Colour, float thickness);

    // Un'ombra morbida sotto un cerchio o un rettangolo
    void softShadow (juce::Graphics&, juce::Rectangle<float>, float spread, float alpha = 0.7f);

    // Il metallo spazzolato del pannello (una volta sola per misura)
    juce::Image brushedMetal (int width, int height);

    // Un display scuro incassato (con un velo del colore dato)
    void display (juce::Graphics&, juce::Rectangle<float>, juce::Colour tint = BesselColours::violet);
}

// Le manopole prendono il colore dell'anello dalla proprietà "ring" dello slider (un colore in esadecimale); con la
// proprietà "bipolar" l'anello parte dal centro (DETUNE). I riquadri dei valori (LinearBarVertical) sono piccoli display
// trascinabili. I tasti sono retroilluminati: acceso = bordo e velo blu, col LED in alto a destra
class BesselLook final : public juce::LookAndFeel_V4
{
public:
    BesselLook();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position, float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float position, float minPosition, float maxPosition,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getPopupMenuFont() override { return BesselDraw::font (16.0f); }
    int getSliderThumbRadius (juce::Slider&) override { return 8; }
};
