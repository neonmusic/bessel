#pragma once

#include "../engine/FmEffects.h"
#include "../engine/FmEngine.h"
#include "../engine/SafeOutput.h"
#include "BesselLibrary.h"
#include "BesselParams.h"
#include "FactorySounds.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Il plugin BESSEL: le manopole (BesselParams) diventano il suono del motore FM a ogni blocco; le note MIDI dividono il
// blocco dove arrivano (pitch bend, rotella, pedale compresi). In uscita: volume, un condensatore a 10 Hz (le forme
// d'onda Half, Abs... portano una continua), gli effetti della pagina FX (diventa stereo) e Safe Output.
// MORPH ha due cassetti, A e B: le manopole degli operatori mostrano quello che si sta modificando (EDIT A o EDIT B),
// l'altro resta da parte. Le manopole SIMPLE e MORPH stanno sopra e valgono per tutti e due.
class BesselProcessor final : public juce::AudioProcessor,
                              private juce::AudioProcessorParameter::Listener
{
public:
    BesselProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BESSEL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return Fm::Effects::longestTail; }

    // I suoni di fabbrica come "programmi" della DAW
    int getNumPrograms() override { return (int) FactorySounds::all().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Mette un suono sulle manopole (con i gesti per la DAW) e ne ricorda il nome: va nel cassetto che si sta modificando
    void applySound (const Fm::Patch&, const juce::String& name);

    // I cassetti di MORPH (dal thread della finestra)
    void setEditingB (bool);
    bool isEditingB() const { return editingB.load(); }
    bool hasSoundB() const { return hasB.load(); }
    void loadInto (bool intoB, const Fm::Patch&, const juce::String& name);
    void copyAToB();
    void swapAB();
    void clearB();
    Fm::Patch soundOf (bool b);           // A o B, com'è adesso
    juce::String nameOf (bool b) const { return b ? soundNameB : soundName; }

    // Il suono che si sente con MORPH dove sta la manopola e SIMPLE sopra (per i disegni della pagina SIMPLE)
    Fm::Patch effectiveSound();

    // GENERATE: un suono nuovo dello stile (vuoto = uno a caso) in A o in B. MUTATE: il suono di un cassetto cambiato un
    // po' (amount 0…1), scritto nello stesso cassetto o nell'altro ("B = una mutazione di A"). Dal thread della finestra.
    // Tutti finiscono in generated (la raccolta "generated" della LIBRARY): ◀ torna indietro, ▶ in fondo ne fa uno nuovo
    void generateSound (const juce::String& style, bool intoB);
    void mutateSound (float amount, bool fromB, bool intoB);
    std::vector<BesselLibrary::Entry> generated;
    juce::String generateStyle;   // l'ultimo stile scelto per GENERATE (vuoto = a caso)

    juce::AudioProcessorValueTreeState state;
    Fm::Engine engine;
    Fm::Effects effects;

    // L'uscita (sinistra, destra) e l'audio che entra (AUDIO PLANET), per gli oscilloscopi delle pagine FX e GRAVITY
    // (scritto dal thread audio, letto dalla finestra)
    static constexpr int scopeSize = 2048;
    std::array<std::atomic<float>, scopeSize> scope[3] {};
    std::atomic<int> scopeWrite { 0 };
    SafeOutput safeOutput;

    // Il nome del suono A e di B (cambia quando se ne carica uno; un asterisco se si è toccata una manopola)
    juce::String soundName { "Init" }, soundNameB;
    std::atomic<bool> edited { false };

    // Per la finestra: la misura, l'operatore scelto, la pagina
    enum class Page { simple, classic, fx, lab, gravity, library }; // nell'ordine delle schede in alto
    juce::Point<int> editorSize;
    int selectedOperator = 0;
    Page page = Page::simple;
    bool showsPitchEnvelope = false; // CLASSIC: il pannello in basso a destra mostra l'inviluppo del pitch

    // La raccolta della LIBRARY da cui viene il suono (◀ ▶ si muovono lì dentro): "factory", "mine", "bank:..."
    juce::String collection { "factory" };

    // La tastiera sullo schermo (e quella del computer) suonano da qui
    juce::MidiKeyboardState keyboard;

    // "Silence everything now": lo chiede la finestra, lo fa il thread audio al blocco dopo
    std::atomic<bool> panicRequested { false };

private:
    Fm::Patch patch, slotA, slotB, playA, playB, effectSettings;
    Fm::Simple simple;
    Fm::MorphSettings morphSettings;
    juce::SpinLock slotLock;
    std::atomic<bool> hasB { false }, editingB { false };
    int currentProgram = 0;
    juce::Random random;
    float dcIn = 0.0f, dcOut = 0.0f, dcCoefficient = 0.9986f;
    juce::SmoothedValue<float> volume { 1.0f };
    std::atomic<bool> applying { false };

    std::vector<float> monoRight;     // per l'uscita mono: il motore scrive sempre due canali
    std::vector<float> sidechainMono; // AUDIO PLANET: l'ingresso del blocco, mono

    void handleMidi (const juce::MidiMessage&);
    void remember (const BesselLibrary::Entry&);
    void parameterValueChanged (int, float) override;
    void parameterGestureChanged (int, bool) override {}

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BesselProcessor)
};
