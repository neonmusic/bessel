#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// La pagina FX (dal disegno di prova approvato il 27/12, colonna di destra della vista SIMPLE): tutto quello che succede
// al suono dopo gli operatori. Fa parte del suono: si salva coi suoni e MORPH lo muove da A a B.
// In alto: CHARACTER (ERA grande, CARTRIDGE ROT, DAC GRIT, KEY CLICK), FILTER (i modi, la curva del filtro con quella
// aperta dall'inviluppo, CUTOFF / RESO / ENV / KEY), OUTPUT (l'oscilloscopio con le scie viola).
// In basso: CHORUS (OFF / I / II / I+II, MIX), DELAY (le eco disegnate, TIME col tempo della DAW, FEEDBACK, TONE, MIX,
// PING-PONG), SPACE (ROOM / PLATE / HALL / COSMOS, SIZE, MIX).
// Tasto destro su una manopola: rimetterla com'era; altrove: il menu di sempre.
class FxPage final : public juce::Component
{
public:
    explicit FxPage (BesselProcessor&);
    ~FxPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    // 30 volte al secondo: l'oscilloscopio e i tasti accesi
    void refresh();

    std::function<void (juce::PopupMenu&)> addCommonItems;

    // Dove stanno le sei cornici (le disegna il pannello), nella pagina intera
    static constexpr int left = 34, top = 92;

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

    BesselProcessor& processor;
    std::vector<Knob> specs;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    juce::OwnedArray<juce::TextButton> buttons;
    std::vector<Choice> choices;             // i tasti che scelgono un valore (modi, tipi)
    std::vector<std::pair<const char*, juce::TextButton*>> toggles; // quelli che si accendono e si spengono
    juce::Image scope;
    juce::String lastLook;

    juce::Rectangle<int> scopeArea() const { return { 968, 34, 308, 216 }; }
    juce::Rectangle<float> filterArea() const { return { 472.0f, 70.0f, 448.0f, 128.0f }; }
    juce::Rectangle<float> echoArea() const { return { 472.0f, 412.0f, 448.0f, 104.0f }; }

    void addKnob (const Knob&);
    juce::TextButton* addButton (const juce::String& label, juce::Rectangle<int>, const juce::String& tip);
    void drawScope();
    void drawFilter (juce::Graphics&);
    void drawEchoes (juce::Graphics&);
    float value (const char* id) const;
};
