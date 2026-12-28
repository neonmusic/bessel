#pragma once

#include "../ui/EnvelopePanel.h"
#include "../ui/FxPage.h"
#include "../ui/GravityPage.h"
#include "../ui/LabPage.h"
#include "../ui/LibraryPage.h"
#include "../ui/OperatorRow.h"
#include "../ui/RoutingPanel.h"
#include "../ui/SimplePage.h"
#include "BesselProcessor.h"

// La finestra di BESSEL (disegno di prova 1, approvato il 27/12): le viste SIMPLE (con MORPH), CLASSIC, FX e LIBRARY.
// In alto la barra (logo, il suono con il dado, le frecce e il menu, le viste SIMPLE / CLASSIC / FX / LAB / GRAVITY / LIBRARY,
// POLY, MONO, Safe Output); sotto il pannello:
// - SIMPLE: l'algoritmo disegnato e le SIDEBANDS, le manopole FM e gli inviluppi dei gruppi, MORPH e MORPH BY;
// - CLASSIC: gli otto operatori, ROUTING (algoritmi e griglia MATRIX) e l'inviluppo grande dell'operatore scelto (o
//   quello del pitch);
// - FX: CHARACTER (ERA, CARTRIDGE ROT), FILTER, l'oscilloscopio, CHORUS, DELAY, SPACE;
// - LIBRARY: le raccolte (FACTORY, MINE, BANKS .syx), i suoni, il suono scelto;
// - LAB: TUNING (le scale), PARTIALS (STRETCH, SHIFT, FOLD), STEPS (16 passi a tempo);
// - GRAVITY: gli operatori come pianeti (il cielo), ORBITS, COLLISIONS, AUDIO PLANET;
// in basso l'LFO e le regolazioni generali, a riquadri da trascinare. I file .syx e .bessel si possono trascinare sopra
// la finestra: finiscono nella LIBRARY.
// Tutto è disegnato su una pagina di 1360 × 860 che si ingrandisce e si rimpicciolisce intera (come Aether e IMPLANT).
// Tasto destro ovunque: il menu di quello che c'è sotto, i suoni e la misura della finestra.
class BesselEditor final : public juce::AudioProcessorEditor,
                           public juce::FileDragAndDropTarget,
                           private juce::Timer
{
public:
    explicit BesselEditor (BesselProcessor&);
    ~BesselEditor() override;

    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    void refreshNow() { timerCallback(); }

    static constexpr int pageWidth = 1360, pageHeight = 860;

private:
    class Header;
    class Faceplate;
    class GlobalBar;

    BesselProcessor& processor;
    BesselLook look;
    juce::Component page;
    std::unique_ptr<Faceplate> faceplate;
    std::unique_ptr<Header> header;
    std::unique_ptr<GlobalBar> globalBar;
    juce::OwnedArray<OperatorRow> rows;
    RoutingPanel routing { processor };
    EnvelopePanel envelope { processor };
    SimpleUi::AlgorithmView algorithmView { processor };
    SimpleUi::SidebandsView sidebands { processor };
    SimpleUi::Controls simpleControls { processor };
    SimpleUi::MorphPanel morphPanel { processor };
    SimpleUi::MorphByPanel morphBy { processor };
    LibraryUi::LibraryPage library { processor };
    FxPage fxPage { processor };
    GravityPage gravityPage { processor };
    LabPage labPage { processor };
    juce::TooltipWindow tooltips { this, 600 };

    void timerCallback() override;
    void select (int op);
    using Page = BesselProcessor::Page;
    void showPage (Page);
    void refreshAll();
    void addCommonItems (juce::PopupMenu&);
    void addSoundItems (juce::PopupMenu&);
    void loadSound (const BesselLibrary::Entry&, const juce::String& collectionId);
    void stepSound (int direction);
    juce::Point<int> fitToScreen() const;
};
