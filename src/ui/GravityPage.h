#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// La pagina GRAVITY (disegno di prova approvato il 27/12): gli operatori come un sistema solare.
// - A sinistra il cielo: i portanti sono i soli al centro; i modulatori girano intorno a chi modulano, con la scia; la
//   linea li lega al loro bersaglio; le ellissi sottili sono le orbite; gli anelli tratteggiati sono gli zeri di Bessel
//   (un pianeta sull'anello fa sparire chi modula). Le posizioni vengono dal motore (Fm::Gravity), quindi quello che si
//   vede è quello che si sente. Un pianeta si trascina: più vicino = livello più alto.
// - A destra: ORBITS (SPEED, PULL, CHAOS, SPREAD, SYNC, FREEZE, SLINGSHOT), COLLISIONS (NOTHING, SPARK, SWAP, GLITCH,
//   DEBRIS), AUDIO PLANET (l'operatore 8 è l'audio che entra: INPUT, FOLLOW e l'onda che arriva).
// Tasto destro: il menu di sempre (sulle manopole: rimetterle com'erano).
class GravityPage final : public juce::Component
{
public:
    explicit GravityPage (BesselProcessor&);
    ~GravityPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    // 30 volte al secondo: i pianeti, le scie, i lampi delle collisioni
    void refresh();

    std::function<void (juce::PopupMenu&)> addCommonItems;

private:
    struct Knob
    {
        const char* id;
        const char* label;
        int x, y, size;
        juce::Colour colour;
        const char* tip;
    };

    struct Choice
    {
        const char* id;
        int value;
        juce::TextButton* button;
    };

    static constexpr int trailLength = 36;

    BesselProcessor& processor;
    std::vector<Knob> specs;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    juce::OwnedArray<juce::TextButton> buttons;
    std::vector<Choice> choices;
    std::vector<std::pair<const char*, juce::TextButton*>> toggles;
    juce::Image stars;
    juce::String lastLook;

    // Dove stanno i pianeti (dal motore) e le scie
    std::array<juce::Point<float>, Fm::numOperators> where {};
    std::array<std::array<juce::Point<float>, trailLength>, Fm::numOperators> trails {};
    std::array<int, Fm::numOperators> trailCount {}, targets {};
    std::array<bool, Fm::numOperators> shown {}, suns {};
    int trailWrite = 0;

    // I lampi delle collisioni
    int seenCollisions = 0;
    float flash = 0.0f;
    juce::Point<float> flashAt;

    int dragging = -1;

    juce::Rectangle<float> sky() const { return { 16.0f, 28.0f, 848.0f, 654.0f }; }
    juce::Point<float> toScreen (float x, float y) const;
    float scale() const;
    void addKnob (const Knob&);
    juce::TextButton* addButton (const juce::String& label, juce::Rectangle<int>, const juce::String& tip);
    float value (const char* id) const;
    void drawSky (juce::Graphics&);
};
