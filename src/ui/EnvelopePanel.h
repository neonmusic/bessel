#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// L'inviluppo grande dell'operatore scelto: il disegno con i quattro punti da trascinare (in su e in giù il livello,
// a destra e a sinistra la velocità: più a destra = più lento) e sotto le manopole R1…R4, L1…L4.
// Il tratto piatto prima della fine è la tenuta (il tasto giù); "key up" segna dove parte il rilascio.
// Il tasto PITCH lo fa diventare l'inviluppo del pitch (uno per tutto il suono): la linea in mezzo è la nota giusta.
class EnvelopePanel final : public juce::Component
{
public:
    explicit EnvelopePanel (BesselProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    // L'operatore scelto (cambia le manopole e il disegno)
    void showOperator (int op);
    void refresh();

    // L'inviluppo del pitch invece di quello dell'operatore
    void showPitch (bool);

    std::function<void (juce::PopupMenu&)> addCommonItems;

private:
    BesselProcessor& processor;
    int op = -1;
    bool pitch = false;
    juce::TextButton pitchButton { "PITCH" };
    juce::Slider knobs[8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[8];
    juce::String lastLook;

    int draggingPoint = -1;
    float startRate = 0.0f, startLevel = 0.0f;

    juce::Rectangle<float> displayArea() const { return { 16.0f, 30.0f, 364.0f, 150.0f }; }
    juce::String rateId (int i) const;
    juce::String levelId (int i) const;
    void attach();
    void values (float* rates, float* levels) const;
    std::array<juce::Point<float>, 6> points() const; // partenza, L1, L2, L3, fine della tenuta, L4
    juce::Colour colour() const;
};
