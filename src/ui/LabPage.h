#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// La pagina LAB: dove si fa roba strana con l'FM (fa parte del suono, MORPH la muove).
// - TUNING: le scale (Equal, Just, Pythagorean, Meantone, Pelog, Slendro, 19 notes, Quarter tones, Harmonic), la nota da
//   cui parte la scala, la tastiera che mostra di quanto si sposta ogni tasto, DRIFT.
// - PARTIALS: dove finiscono le frequenze degli operatori (per il La) con STRETCH e SHIFT, e FOLD.
// - STEPS: 16 passi a tempo con la canzone (le barre si trascinano; il passo che suona si accende) che muovono la
//   modulazione, il rapporto dei modulatori, l'altezza o il volume; RATE, LENGTH, DEPTH, GLIDE.
// Tasto destro sulle barre: forme pronte, a caso, azzera; altrove il menu di sempre.
class LabPage final : public juce::Component
{
public:
    explicit LabPage (BesselProcessor&);
    ~LabPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    // 30 volte al secondo: il passo che suona, i tasti accesi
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
        juce::String id;
        int value;
        juce::TextButton* button;
    };

    BesselProcessor& processor;
    std::vector<Knob> specs;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    juce::OwnedArray<juce::TextButton> buttons;
    std::vector<Choice> choices;
    juce::String lastLook;
    int shownStep = -2, draggingStep = -1;

    juce::Rectangle<float> keyboardArea() const { return { 16.0f, 194.0f, 456.0f, 96.0f }; }
    juce::Rectangle<float> partialsArea() const { return { 652.0f, 34.0f, 624.0f, 168.0f }; }
    juce::Rectangle<float> barsArea() const { return { 16.0f, 466.0f, 1260.0f, 212.0f }; }
    juce::Rectangle<float> bar (int i) const;

    void addKnob (const Knob&);
    juce::TextButton* addButton (const juce::String& label, juce::Rectangle<int>, const juce::String& tip);
    float value (const juce::String& id) const;
    void setStepFrom (juce::Point<float>, bool gesture);
    void drawKeyboard (juce::Graphics&);
    void drawPartials (juce::Graphics&);
    void drawSteps (juce::Graphics&);
    void setSteps (std::function<float (int)>);
};
