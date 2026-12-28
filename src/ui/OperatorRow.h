#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// Una riga della vista CLASSIC: un operatore intero.
// Da sinistra: la targhetta (numero, CAR o MOD, il LED che si accende quando suona: un clic lo sceglie), la forma
// d'onda (clic: il menu delle forme), RATIO o FIXED, le manopole COARSE, FINE, DETUNE, LEVEL, VEL, KEY (quanto si
// abbassa salendo sulla tastiera), FB, il piccolo inviluppo, il misuratore d'uscita.
// Tasto destro ovunque: forma, scaling della tastiera, velocità, LFO, acceso/spento, copia/incolla, reset.
class OperatorRow final : public juce::Component
{
public:
    OperatorRow (BesselProcessor&, int op);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    // Il misuratore, il LED, CAR/MOD, la scelta (dal timer della finestra)
    void refresh();

    std::function<void (int)> onSelect;
    std::function<void (juce::PopupMenu&)> addCommonItems;

    static constexpr int knobCount = 7;

private:
    BesselProcessor& processor;
    const int op;
    juce::Slider knobs[knobCount];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[knobCount];
    juce::TextButton ratioButton { "RATIO" }, fixedButton { "FIXED" };
    float meter = 0.0f;
    bool carrier = false, selected = false, on = true;

    juce::Rectangle<int> badgeArea() const { return { 6, 8, 40, 58 }; }
    juce::Rectangle<int> waveArea() const { return { 60, 18, 52, 30 }; }
    juce::Rectangle<int> envelopeArea() const { return { 616, 10, 186, 56 }; }
    juce::Rectangle<int> meterArea() const { return { 822, 10, 14, 56 }; }

    juce::Colour colour() const;
    void showMenu();
    void showWaveMenu();
    void addOperatorItems (juce::PopupMenu&);
};

// Copia e incolla di un operatore (fra le righe, anche fra due finestre di BESSEL)
namespace OperatorClipboard
{
    inline Fm::OperatorPatch copied;
    inline bool hasCopy = false;
}
