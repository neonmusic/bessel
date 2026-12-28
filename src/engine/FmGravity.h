#pragma once

#include "FmPatch.h"

#include <array>
#include <atomic>
#include <cstdint>

// GRAVITY: il sistema solare degli operatori (C++ puro; lo muove il motore ogni 16 campioni, la finestra lo disegna).
// - I portanti sono i soli, in fila al centro. Ogni modulatore è un pianeta che gira intorno al primo operatore che
//   modula; la distanza "a riposo" viene dal suo livello (più alto = più vicino).
// - La distanza vera decide la modulazione: un pianeta a metà della sua distanza modula 20 livelli di più
//   (levelOffset). SPREAD fa le orbite ellittiche, PULL avvicina o allontana tutti, CHAOS scuote le distanze.
// - I giri: SPEED in battute; con SYNC i pianeti seguono la posizione della canzone. I più lontani girano due, quattro,
//   otto volte più piano (come Keplero, ma a tempo). FREEZE li ferma.
// - COLLISIONS: quando due pianeti si toccano: SPARK (una scarica di feedback su tutti e due), SWAP (si scambiano i
//   rapporti, fino al prossimo urto), GLITCH (la nota balbetta). DEBRIS: quanto.
// Spazio in unità: i soli stanno fra -0,5 e +0,5 in orizzontale; le orbite arrivano a circa 0,9.
namespace Fm
{
    class Gravity
    {
    public:
        void prepare (double sampleRate);
        void reset();

        // Muove i pianeti di n campioni. ppq: la posizione della canzone in battiti (con playing e SYNC le orbite la
        // seguono)
        void advance (const Patch&, int samples, double bpm, double ppq, bool playing);

        // Per ogni operatore: quanti livelli in più (o in meno) per la distanza, il feedback in più di SPARK (giri),
        // con chi ha scambiato il rapporto (-1 = nessuno)
        float levelOffset (int op) const { return offsets[(size_t) op]; }
        float spark (int op) const { return sparks[(size_t) op]; }
        int swapWith (int op) const { return swaps[(size_t) op]; }

        // GLITCH: il cancello che fa balbettare (1 = passa), per n campioni da adesso
        void fillGate (float* gate, int n);

        // Il raggio "a riposo" di un pianeta col suo livello, e il livello per un raggio (per trascinare i pianeti)
        static float radiusForLevel (float level);
        static float levelForRadius (float radius);

        // Per la finestra: dove sta ogni operatore, se si vede, intorno a chi gira, se è un sole
        std::array<std::atomic<float>, numOperators> x {}, y {};
        std::array<std::atomic<int>, numOperators> target {};
        std::array<std::atomic<bool>, numOperators> shown {}, sun {};
        std::atomic<int> collisions { 0 };
        std::atomic<float> collisionX { 0.0f }, collisionY { 0.0f };

    private:
        double sampleRate = 44100.0;
        double phases[numOperators] {};
        float offsets[numOperators] {}, sparks[numOperators] {};
        int swaps[numOperators] { -1, -1, -1, -1, -1, -1, -1, -1 };
        float chaos[numOperators] {}, chaosTarget[numOperators] {};
        float chaosClock = 0.0f;
        bool touching[numOperators][numOperators] {};
        uint32_t random = 4242;
        int glitchLeft = 0, glitchClock = 0;
        float gateValue = 1.0f;
        Collisions lastMode = Collisions::nothing;

        float randomOne();
        void collide (const Patch&, int a, int b, float px, float py);
    };
}
