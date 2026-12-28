#pragma once

#include "FmPatch.h"

#include <vector>

// Gli effetti dopo le voci, uguali per tutto lo strumento (C++ puro, niente memoria presa durante il suono):
// 1. ERA: il convertitore dei synth FM del 1983. Il suono passa per un convertitore a 12 bit "a virgola mobile" (i
//    suoni piani restano puliti, la grana si sente sui forti e nelle code), un poco di campionamento più lento e il filtro
//    d'uscita che scalda gli acuti. DAC GRIT: un convertitore più povero (8 bit, metà della frequenza, aliasing).
// 2. CHORUS: due linee di ritardo modulate al contrario, a sinistra e a destra (I lento e largo, II più veloce, I+II
//    tutti e due).
// 3. DELAY: le eco col tempo della DAW (1/32 … 1/1), ping-pong fra sinistra e destra, TONE scurisce le ripetizioni.
// 4. SPACE: un riverbero a otto linee (Room, Plate, Hall, Cosmos), SIZE allunga la coda.
// Tutto a zero (ERA 0, chorus spento, mix a zero) il suono passa identico.
namespace Fm
{
    class Effects
    {
    public:
        void prepare (double sampleRate);
        void reset();

        // left e right: il suono delle voci (diventa stereo); bpm: il tempo della DAW (per il DELAY)
        void process (float* left, float* right, int numSamples, const Patch& settings, double bpm);

        // Quanto dura la coda più lunga (in secondi), per la DAW
        static constexpr double longestTail = 12.0;

    private:
        double sampleRate = 44100.0;

        // ERA
        float eraHold[2] {}, eraPhase = 0.0f, eraLow[2] {}, eraLow2[2] {};

        // CHORUS
        std::vector<float> chorusLine;
        int chorusWrite = 0;
        double chorusPhase[2] {};

        // DELAY
        std::vector<float> delayLine[2];
        int delayWrite = 0;
        float delaySamples = 0.0f, delayLow[2] {}, delayHigh[2] {};

        // SPACE: quattro diffusori, otto linee col filtro, il predelay
        static constexpr int lines = 8, diffusers = 4;
        std::vector<float> spaceLine[lines], diffuser[diffusers], preDelay;
        int spaceWrite[lines] {}, diffuserWrite[diffusers] {}, preWrite = 0;
        float spaceDamp[lines] {};
        double spacePhase = 0.0;

        void era (float* left, float* right, int n, float amount, bool grit);
        void chorus (float* left, float* right, int n, ChorusMode, float mix);
        void delay (float* left, float* right, int n, const Patch&, double bpm);
        void space (float* left, float* right, int n, const Patch&);
    };
}
