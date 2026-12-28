#pragma once

#include "FmPatch.h"

#include <cstdint>
#include <string>
#include <vector>

// I file .syx dei synth FM a sei operatori (quelli che si trovano in rete a migliaia): il banco da 32 voci (4104 byte,
// le voci "impacchettate" in 128 byte) e la voce singola (163 byte, 155 byte di dati). Anche un banco senza
// l'intestazione MIDI (4096 byte nudi) e più messaggi uno dopo l'altro nello stesso file.
// Una voce diventa un suono di BESSEL con gli operatori 1…6 e l'algoritmo CLASSIC dello stesso numero; il 7 e l'8
// restano muti. Le scale sono le stesse (0…99, 0…7), quindi i numeri passano come sono. Una somma di controllo
// sbagliata non ferma la lettura (molti banchi in giro ce l'hanno sbagliata).
// E il contrario: un banco da 32 voci da suoni di BESSEL (solo quello che un DX7 sa fare: operatori 1…6, onda seno).
namespace Fm::Syx
{
    struct Voice
    {
        std::string name;
        Patch patch;
    };

    // Tutte le voci trovate nei dati (vuoto se non è un file .syx di questo tipo)
    std::vector<Voice> parse (const uint8_t* data, size_t size);

    // Una voce da 128 byte (banco) o da 155 byte (voce singola)
    Voice fromPacked (const uint8_t* voice);
    Voice fromUnpacked (const uint8_t* voice);

    // Un banco da 32 voci (le voci che mancano sono vuote), con intestazione e somma di controllo: 4104 byte
    std::vector<uint8_t> makeBank (const std::vector<Voice>&);
    void toPacked (const Voice&, uint8_t* voice);

    // Quello che un DX7 non sa fare (per avvisare prima di esportare): vuoto se il suono passa intero
    std::string whatGetsLost (const Patch&);
}
