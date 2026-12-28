#pragma once

#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// Gli stessi comandi per la pagina SIMPLE e per ROUTING
namespace RoutingTools
{
    int algorithm (BesselProcessor&);

    // L'algoritmo di adesso copiato nella griglia: stessi collegamenti, poi si è liberi
    void convertToMatrix (BesselProcessor&);
    void setAlgorithm (BesselProcessor&, int);

    // Tutti gli algoritmi in un menu (CLASSIC, NEW, MATRIX)
    void showAlgorithmMenu (BesselProcessor&, juce::Component& target, juce::Rectangle<int> area, std::function<void()> changed);
}

// ROUTING: chi modula chi.
// In alto i tre gruppi (CLASSIC 32, NEW 16, MATRIX) e il nome dell'algoritmo con le frecce (clic sul nome: tutti gli
// algoritmi in un menu). Sotto la griglia 8 × 8: una riga riceve, una colonna modula, la diagonale (↺) è il feedback;
// a destra la colonna OUT, quanto si sente ogni operatore.
// Con un algoritmo scelto la griglia si riempie da sola; trascinando una casella l'algoritmo diventa una MATRIX con gli
// stessi collegamenti, e da lì si cambia liberamente. Doppio clic: la casella si spegne (o si accende al massimo).
class RoutingPanel final : public juce::Component
{
public:
    explicit RoutingPanel (BesselProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void refresh();

    std::function<void (juce::PopupMenu&)> addCommonItems;

private:
    BesselProcessor& processor;
    juce::String lastLook;

    static constexpr int gridX = 64, gridY = 112, cell = 32;

    struct Cell { int row = -1, column = -1; }; // column 8 = OUT
    Cell dragging;
    float dragStartValue = 0.0f;
    bool gestureOpen = false;

    int algorithm() const;
    Cell cellAt (juce::Point<int>) const;
    juce::Rectangle<float> cellBounds (int row, int column) const;
    juce::String idFor (Cell) const;
    float valueOf (int row, int column) const;   // 0…1 (la diagonale: il feedback 0…7 diviso 7)
    void convertToMatrix() { RoutingTools::convertToMatrix (processor); }
    void setAlgorithm (int a) { RoutingTools::setAlgorithm (processor, a); repaint(); }
    void showAlgorithmMenu() { RoutingTools::showAlgorithmMenu (processor, *this, nameArea(), [this] { repaint(); }); }
    juce::Rectangle<int> groupButton (int group) const { return { 16 + group * 122, 26, group == 2 ? 120 : 114, 26 }; }
    juce::Rectangle<int> nameArea() const { return { 52, 60, 292, 26 }; }
    juce::Rectangle<int> previousArea() const { return { 16, 60, 30, 26 }; }
    juce::Rectangle<int> nextArea() const { return { 350, 60, 30, 26 }; }
};
