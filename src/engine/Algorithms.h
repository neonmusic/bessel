#pragma once

#include "FmTables.h"

#include <array>
#include <string>

// Gli algoritmi: chi modula chi. Un algoritmo è una lista di collegamenti "modulatore > bersaglio", i portanti (quelli
// che si sentono) e l'operatore col feedback.
// - CLASSIC 1…32: i 32 schemi classici dei synth FM a sei operatori (operatori 1…6). Gli operatori 7 e 8 diventano una
//   coppia in più, 8 > 7, col 7 portante: con il livello del 7 a zero il suono è quello originale.
// - NEW 1…16: schemi nuovi, pensati per otto operatori.
// - MATRIX: nessuno schema fisso, decide la griglia 8 × 8 (Patch::matrix e Patch::out).
// I numeri degli operatori nei testi vanno da 1 a 8; negli array da 0 a 7.
namespace Fm
{
    constexpr int numClassic = 32, numNew = 16;
    constexpr int numAlgorithms = numClassic + numNew; // poi viene MATRIX
    constexpr int matrixAlgorithm = numAlgorithms;

    struct Algorithm
    {
        std::string name;                       // "CLASSIC 05" o "NEW 07 · TWIN TOWERS"
        std::string shortName;                  // "TWIN TOWERS" (vuoto per i classici)
        std::array<std::array<bool, numOperators>, numOperators> links {}; // links[bersaglio][modulatore]
        std::array<bool, numOperators> carrier {};
        int feedbackOp = -1;                    // l'operatore che porta il feedback dei preset classici
        std::array<int, numOperators> feedbackSource {}; // da chi arriva il feedback di ogni operatore (di solito sé stesso)
    };

    // Il nome dell'algoritmo numero index (0…47) o "MATRIX" (48)
    const Algorithm& algorithm (int index);
    std::string algorithmName (int index);
}
