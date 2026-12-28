#pragma once

#include "../engine/FmMorph.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Le manopole di BESSEL che la DAW vede (automazione, salvataggio):
// - per ognuno degli otto operatori: acceso, forma d'onda, rapporto o fisso, coarse, fine, detune, livello, velocity,
//   feedback, quanto l'LFO muove il volume, scaling delle velocità, scaling della tastiera (punto di rottura,
//   profondità e curve a sinistra e a destra), l'inviluppo (R1…R4, L1…L4);
// - l'algoritmo (CLASSIC 1…32, NEW 1…16, MATRIX) e la griglia MATRIX (chi modula chi, quanto va all'uscita);
// - le voci, mono, sync delle fasi, trasposizione, pitch bend, l'LFO, la rotella, l'inviluppo del pitch (pitch_r1…4,
//   pitch_l1…4), il volume, Safe Output;
// - la pagina FX: era, cartridge_rot, dac_grit, key_click, filter_*, chorus_*, delay_*, space_*;
// - GRAVITY: orbit_* (speed, sync, pull, chaos, spread, freeze), slingshot, collisions, debris, audio_planet,
//   audio_input, audio_follow;
// - LAB: tuning, tuning_root, drift, stretch, shift, fold, steps_target, steps_rate, steps_length, steps_depth,
//   steps_glide, step1…step16.
// Le scale sono quelle dei synth FM classici (0…99, 0…7).
namespace BesselParams
{
    // "op3_level": dal numero dell'operatore (0…7) e dal nome della manopola
    inline juce::String opId (int op, const char* name) { return "op" + juce::String (op + 1) + "_" + name; }

    // "m3_5": quanto l'operatore 5 modula il 3 nella griglia MATRIX (numeri da 1 a 8)
    inline juce::String matrixId (int target, int source) { return "m" + juce::String (target + 1) + "_" + juce::String (source + 1); }
    inline juce::String outId (int op) { return "out" + juce::String (op + 1); }

    const juce::StringArray& algorithmNames();
    const juce::StringArray& waveNames();
    const juce::StringArray& curveNames();
    const juce::StringArray& lfoWaveNames();
    const juce::StringArray& filterModeNames();
    const juce::StringArray& chorusModeNames();
    const juce::StringArray& delayTimeNames();
    const juce::StringArray& spaceTypeNames();
    const juce::StringArray& orbitSpeedNames();
    const juce::StringArray& collisionNames();
    const juce::StringArray& tuningNames();
    const juce::StringArray& stepsTargetNames();

    // Il nome della nota (0…99 del punto di rottura: 0 = A-1, 39 = C3)
    juce::String breakPointName (int value);

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Dalle manopole al suono per il motore
    void read (const juce::AudioProcessorValueTreeState&, Fm::Patch&);

    // E il contrario: un suono (di fabbrica, generato, importato) sulle manopole, con i gesti per la DAW
    void write (juce::AudioProcessorValueTreeState&, const Fm::Patch&);

    // Un operatore solo (copia e incolla, reset)
    void writeOperator (juce::AudioProcessorValueTreeState&, int op, const Fm::OperatorPatch&);

    // Una manopola sola, col gesto per la DAW (v nella scala della manopola: 0…99, 0…7...)
    void set (juce::AudioProcessorValueTreeState&, const juce::String& id, float v);
    float get (const juce::AudioProcessorValueTreeState&, const juce::String& id);

    // Un suono intero dentro lo stato salvato (i cassetti A e B di MORPH)
    juce::ValueTree toTree (const Fm::Patch&, const juce::Identifier& type);
    Fm::Patch fromTree (const juce::ValueTree&);

    // Le manopole SIMPLE e MORPH (non fanno parte del suono: stanno sopra)
    void readSimple (const juce::AudioProcessorValueTreeState&, Fm::Simple&);
    void readMorph (const juce::AudioProcessorValueTreeState&, Fm::MorphSettings&);
    const juce::StringArray& simpleIds();

    // I moltiplicatori musicali dei RATIO A, B, C (dove scattano le manopole SIMPLE)
    inline const std::vector<float>& ratioSteps()
    {
        static const std::vector<float> steps { 0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f };
        return steps;
    }
}
