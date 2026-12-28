#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// La pagina SIMPLE (disegno di prova 1, approvato il 27/12): l'FM con poche manopole musicali.
// A sinistra l'algoritmo disegnato (le linee si accendono con la modulazione vera) e le SIDEBANDS (le bande laterali che
// l'FM crea, con ZERO SNAP); al centro le manopole FM (RATIO A/B/C, HARMONICS, DETUNE, FEEDBACK, BLEND), i due inviluppi
// dei modulatori e quello del volume; a destra MORPH (i cassetti A e B, la manopola grande) e MORPH BY (chi la muove).
// Le manopole SIMPLE si appoggiano sopra il suono: al centro il suono è quello degli operatori (vedi Fm::Simple).
namespace SimpleUi
{
    // L'algoritmo del suono che si sente (con MORPH e SIMPLE), disegnato a piani: i portanti in basso, sopra chi li
    // modula. Clic su un operatore: si apre nella pagina CLASSIC
    class AlgorithmView final : public juce::Component
    {
    public:
        explicit AlgorithmView (BesselProcessor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void refresh (const Fm::Patch& effective);

        std::function<void (int)> onOpenOperator;
        std::function<void (juce::PopupMenu&)> addCommonItems;

    private:
        BesselProcessor& processor;
        Fm::Patch sound;
        std::array<juce::Point<float>, Fm::numOperators> positions {};
        std::array<bool, Fm::numOperators> shown {};
        std::array<float, Fm::numOperators> levels {};

        juce::Rectangle<float> screen() const { return { 16.0f, 28.0f, 408.0f, 304.0f }; }
        juce::Rectangle<int> button (int i) const;
        void layout();
    };

    // Le bande laterali del primo portante: quanto vale ogni armonica (le funzioni di Bessel J_n dell'indice), dal vivo
    class SidebandsView final : public juce::Component
    {
    public:
        explicit SidebandsView (BesselProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh (const Fm::Patch& effective);

    private:
        BesselProcessor& processor;
        juce::TextButton zeroSnap { "ZERO SNAP" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> zeroSnapAttachment;
        float index = 0.0f;
        int carrier = -1, modulator = -1;
        std::array<float, 19> trails {};
    };

    // Le manopole FM, i due inviluppi dei modulatori e quello del volume
    class Controls final : public juce::Component
    {
    public:
        explicit Controls (BesselProcessor&);
        ~Controls() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh (const Fm::Patch& effective);

        std::function<void (juce::PopupMenu&)> addCommonItems;

    private:
        BesselProcessor& processor;
        juce::OwnedArray<juce::Slider> knobs;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
        Fm::Patch sound;
        juce::String lastLook;

        void mouseDown (const juce::MouseEvent&) override;
    };

    // MORPH: i cassetti A e B e la manopola grande
    class MorphPanel final : public juce::Component
    {
    public:
        explicit MorphPanel (BesselProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void refresh();

        std::function<void()> onSlotsChanged;
        std::function<void (juce::PopupMenu&)> addCommonItems;

    private:
        BesselProcessor& processor;
        juce::Slider morph;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
        juce::TextButton copyButton, swapButton, harmonicButton { "HARMONIC" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> harmonicAttachment;
        juce::String lastLook;
        float livePosition = -1.0f;

        juce::Rectangle<int> card (bool b) const { return b ? juce::Rectangle<int> { 176, 34, 148, 92 } : juce::Rectangle<int> { 16, 34, 148, 92 }; }
        juce::Rectangle<int> loadButton (bool b) const { return card (b).withY (132).withHeight (24); }
        void showLoadMenu (bool intoB);
        void addSlotItems (juce::PopupMenu&);
        void changed();
    };

    // MORPH BY: la ruota, la forza del tasto, l'LFO e il tempo (ogni nota viaggia da A a B)
    class MorphByPanel final : public juce::Component
    {
    public:
        explicit MorphByPanel (BesselProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();

    private:
        BesselProcessor& processor;
        juce::Slider knobs[4];
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[4];
        juce::String lastLook;
    };
}
