#pragma once

#include "FmPatch.h"

// MORPH e SIMPLE: le due cose che trasformano un suono intero invece di un operatore alla volta.
// - morph: il suono a metà strada fra A e B. Si muove tutto: i rapporti sulla scala delle note (passando per i valori non
//   armonici, dove nascono i suoni metallici) o, con harmonic, saltando solo sugli armonici; livelli, inviluppi,
//   feedback, LFO in linea retta; le forme d'onda sfumano; due algoritmi diversi diventano due griglie MATRIX e i
//   collegamenti si accendono e si spengono piano piano.
// - applySimple: le manopole SIMPLE sopra un suono (vedi Fm::Simple).
namespace Fm
{
    // A che gruppo appartiene ogni operatore: 0 = portante (A), 1 = modula un portante (B), 2 = più in alto (C),
    // -1 = spento o scollegato
    void operatorGroups (const Patch&, int groups[numOperators]);

    // Il rapporto di un operatore (coarse e fine) e il contrario, sempre dentro le scale delle manopole
    float ratioOf (const OperatorPatch&);
    void setRatio (OperatorPatch&, float ratio);

    // Lo stesso suono con l'algoritmo scritto nella griglia MATRIX (il feedback a giro dei classici 4 e 6 diventa un
    // collegamento all'indietro)
    Patch toMatrix (const Patch&);

    Patch morph (const Patch& a, const Patch& b, float t, bool harmonic);

    // Solo CHARACTER, FILTER, FX, GRAVITY e LAB: r (che parte come A) va verso b (gli effetti di tutto lo strumento seguono la manopola
    // MORPH; il filtro di ogni voce segue la sua nota)
    void morphEffects (Patch& r, const Patch& b, float t);
    void applySimple (Patch&, const Simple&);

    // Gli zeri della funzione di Bessel J0: con questi indici di modulazione il portante sparisce
    constexpr float besselZeros[] { 2.4048f, 5.5201f, 8.6537f, 11.7915f };

    // L'indice di modulazione (in radianti) di un modulatore al livello level, con l'inviluppo al massimo
    float modulationIndex (float level);
    float levelForIndex (float index);
}
