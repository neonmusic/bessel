#pragma once

#include "../engine/FmPatch.h"

#include <juce_core/juce_core.h>
#include <vector>

// I suoni di fabbrica di BESSEL: scritti nel codice, così ogni DAW li ha (anche senza file accanto al plugin).
// Ogni suono ha un nome, uno stile (E-PIANO, KEYS, BELL, PLUCK, BASS, BRASS, LEAD, PAD, METAL, LAB) e il suono vero.
// Dieci sono fatti a mano; gli altri vengono da GENERATE, scelti e congelati da tools/FreezeSounds (FactoryGenerated.inc).
namespace FactorySounds
{
    struct Sound
    {
        juce::String name;
        juce::String style;
        Fm::Patch patch;
    };

    // Il suono vuoto: solo l'operatore 1, un seno puro col volume pieno finché il tasto è giù
    Fm::Patch init();

    const std::vector<Sound>& all();

    // Un suono per nome (nullptr se non c'è)
    const Sound* find (const juce::String& name);
}
