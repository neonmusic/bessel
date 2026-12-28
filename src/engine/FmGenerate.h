#pragma once

#include "FmPatch.h"

#include <cstdint>
#include <string>

// GENERATE e MUTATE: suoni nuovi, sempre dentro misure musicali.
// - generate: un suono intero per uno stile. Ogni stile ha i suoi algoritmi, i rapporti dei portanti e dei modulatori,
//   quanto modulano (l'indice), gli inviluppi, il detune, l'LFO, a volte l'inviluppo del pitch e MONO. Gli operatori
//   prendono il loro ruolo dall'algoritmo (portanti, chi li modula, chi sta più in alto). Gli algoritmi CLASSIC lasciano
//   muti il 7 e l'8 (così il suono passa intero in un banco .syx); LAB usa anche NEW, MATRIX e le forme d'onda strane.
// - mutate: lo stesso suono un po' cambiato (amount 0…1: da "un poco" a "selvaggio"); con amount alto può cambiare
//   anche un rapporto o l'algoritmo.
// - normaliseLoudness: suona una nota e regola volumeDb, così tutti i suoni hanno più o meno lo stesso volume.
// Lo stesso seme dà sempre lo stesso suono, su ogni computer (niente rand() della libreria).
namespace Fm
{
    enum class Style : int { ePiano, keys, bell, pluck, bass, brass, lead, pad, metal, lab, count };

    // "E-PIANO", "KEYS"... (gli stessi nomi degli stili della LIBRARY); e il contrario (count se non c'è)
    const char* styleName (Style);
    Style styleFromName (const std::string&);

    struct Generated
    {
        std::string name;
        Patch patch;
    };

    Generated generate (Style, uint64_t seed);
    Patch mutate (const Patch&, float amount, uint64_t seed);
    void normaliseLoudness (Patch&);

    // Gli effetti della pagina FX che si addicono allo stile (chorus sui piani elettrici e sui pad, delay sui plettri e
    // sui lead, lo spazio giusto). seed 0 = la versione tipica (i suoni di fabbrica); un altro seme la varia un po'
    void dressForStyle (Patch&, Style, uint64_t seed);

    // Un nome per un suono di quello stile ("Velvet Tines")
    std::string makeName (Style, uint64_t seed);
}
