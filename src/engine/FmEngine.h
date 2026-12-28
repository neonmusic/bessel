#pragma once

#include "FmEnvelope.h"
#include "FmGravity.h"
#include "FmMorph.h"

#include <array>
#include <atomic>
#include <cstdint>

// Il motore di BESSEL: fino a 16 voci, ognuna con otto operatori collegati dall'algoritmo (o dalla griglia MATRIX).
// C++ puro, senza JUCE: lo usano il plugin e i test. Niente memoria presa durante il suono.
//
// Ogni campione, in ogni voce, gli operatori si calcolano dall'8 all'1: chi modula un operatore con un numero più basso
// arriva "in tempo" (come negli schemi classici, dove i modulatori stanno sopra); chi modula all'indietro (MATRIX, o
// l'algoritmo NEW 16) arriva col ritardo di un campione. Il feedback usa la media degli ultimi due campioni.
// Inviluppi, LFO e intonazione si aggiornano ogni 16 campioni; il volume di ogni operatore scivola tra un
// aggiornamento e l'altro, senza scalini.
namespace Fm
{
    // TUNING: l'altezza di un tasto con la scala del suono (in semitoni MIDI, coi decimali: 64 = Mi temperato)
    float tunedPitch (const Patch&, int note);

    class Engine
    {
    public:
        static constexpr int maxVoices = 16;
        static constexpr int controlStep = 16;

        void prepare (double sampleRate);
        void reset();

        // Il suono da usare (si può cambiare in ogni momento: le note che suonano lo seguono subito)
        void setPatch (const Patch&);

        // Il suono completo: A, B per MORPH (nullptr = nessun B), le manopole SIMPLE sopra e come si muove MORPH.
        // Con B ogni voce ha il suo punto fra A e B (ruota, velocity, LFO, il tempo dall'attacco)
        void setSounds (const Patch& a, const Patch* b, const Simple&, const MorphSettings&);
        const Patch& patch() const { return soundA; }

        // Dove sta MORPH (0…1) nella voce suonata più di recente, per la finestra (-1 = nessuna voce)
        std::atomic<float> morphPosition { -1.0f };

        void noteOn (int note, int velocity);
        void noteOff (int note);
        void allNotesOff();   // rilascia tutto (gli inviluppi vanno a L4)
        void allSoundOff();   // silenzio subito
        void setPitchBend (float minusOneToOne) { bend = minusOneToOne; }
        void setModWheel (float zeroToOne) { wheel = zeroToOne; }
        void setSustain (bool down);

        // GRAVITY: il tempo e la posizione della canzone (in battiti) all'inizio del blocco; l'audio che entra (mono,
        // AUDIO PLANET) da qui in avanti, nullptr = silenzio
        void setTransport (double bpm, double ppq, bool isPlaying) { tempo = bpm; songPosition = ppq; playing = isPlaying; }
        void setSidechain (const float* mono) { sidechain = mono; }

        // I pianeti (la finestra li disegna da qui)
        Gravity gravity;

        // STEPS: il passo che suona (per la finestra; -1 = spenti)
        std::atomic<int> stepPlaying { -1 };

        // Aggiunge il suono a left e right (mono per ora: lo stesso nei due canali)
        void render (float* left, float* right, int numSamples);

        int activeVoices() const;

        // Per la finestra: quanto suona ogni operatore (il più forte fra le voci, 0…1) e se l'LFO è su o giù
        std::array<std::atomic<float>, numOperators> operatorLevels {};
        std::atomic<float> lfoValue { 0.0f };

    private:
        struct Routing
        {
            int sourceCount[numOperators] {};
            int sources[numOperators][numOperators] {};
            float amounts[numOperators][numOperators] {};
            float carrierGain[numOperators] {};
            int feedbackSource[numOperators] {};
            float feedbackTurns[numOperators] {};
            float outputScale = 0.5f;
        };

        struct Voice
        {
            Patch patch;                // il suono di questa voce (A, B, MORPH e SIMPLE già fatti)
            Routing routing;
            float morphValue = -1.0f;
            uint32_t version = 0;

            int note = -1;
            int velocity = 0;
            bool active = false, keyDown = false, sustained = false;
            uint32_t age = 0;

            Envelope envelopes[numOperators];
            PitchEnvelope pitchEnvelope;
            double phase[numOperators] {};
            double increment[numOperators] {};
            float gain[numOperators] {}, gainStep[numOperators] {};
            float out[numOperators] {}, previous[numOperators] {};
            float outSteps[numOperators] {};

            // Rubata: prima scende a zero in fadeLength campioni, poi parte la nota nuova
            int fadeLeft = 0;
            int pendingNote = -1, pendingVelocity = 0;

            float lfoDelayElapsed = 0.0f; // secondi dall'attacco (per il ritardo dell'LFO)

            // FILTER: due filtri di stato da 12 dB (per i 24 dB uno dopo l'altro); coefficienti ogni 16 campioni
            FilterMode filterMode = FilterMode::off;
            float filterK[2] { 2.0f, 2.0f }, filterA1[2] {}, filterA2[2] {}, filterA3[2] {};
            float ic1[2] {}, ic2[2] {};

            // KEY CLICK: i campioni che restano del clic e quanto è forte
            int clickLeft = 0;
            float clickGain = 0.0f;

            // CARTRIDGE ROT: quanto si sposta ogni operatore in questa nota (-1…+1, poi × la manopola)
            float rotLevel[numOperators] {}, rotRate[numOperators] {}, rotTune[numOperators] {};
            float rotPitch = 0.0f;

            // SLINGSHOT: quanto forte questa nota ha lanciato i pianeti (livelli)
            float sling = 0.0f;

            // DRIFT: dove sta la stonatura di questa nota (-1…+1) e dove sta andando
            float driftNow = 0.0f, driftTarget = 0.0f, driftClock = 0.0f;
        };

        static constexpr int fadeLength = 64;

        double sampleRate = 44100.0;
        Patch soundA, soundB, shared;   // shared: A con SIMPLE, per le voci quando non c'è MORPH
        Patch gravityPatch;             // shared con GRAVITY dove sta la manopola MORPH: i pianeti
        double tempo = 120.0, songPosition = 0.0;
        bool playing = false;
        const float* sidechain = nullptr;
        float follower = 0.0f;
        double freeBeats = 0.0;         // STEPS senza la DAW in play: i battiti contati da qui
        float stepValue = 0.0f;         // STEPS: il valore di adesso (-1…+1, con GLIDE)
        bool hasB = false;
        Simple simple;
        MorphSettings morphSettings;
        uint32_t version = 1;           // cresce a ogni suono nuovo: le voci si aggiornano
        float lfoSpeed = 35.0f;         // l'LFO è uno per tutte le voci: velocità e forma seguono la manopola MORPH
        LfoWave lfoWave = LfoWave::triangle;
        std::array<Voice, maxVoices> voices;
        uint32_t clock = 0;
        float bend = 0.0f, wheel = 0.0f;
        bool sustainDown = false;

        // Mono: i tasti tenuti, per tornare alla nota di prima quando si alza l'ultimo
        std::array<int, 16> held {};
        int heldCount = 0;

        // LFO
        double lfoPhase = 0.0;
        float lfoHold = 0.0f, lfoOut = 0.0f;
        uint32_t lfoRandom = 22222;
        uint32_t rotRandom = 777;
        int clickLength = 66;
        int controlLeft = 0;

        static void buildRouting (const Patch&, Routing&);
        float slingshot (const Voice&) const;
        float tunedPitch (int note) const;   // TUNING: l'altezza della nota (in semitoni MIDI, con i decimali)
        void advanceSteps (int samples);
        void updateSound (Voice&, bool force);
        float morphFor (const Voice&) const;
        void startVoice (Voice&, int note, int velocity, bool fresh);
        void releaseVoice (Voice&);
        void setupOperators (Voice&);
        void applyRot (Voice&) const;
        void setupFilter (Voice&);
        void control (Voice&, int samples);
        void advanceLfo (int samples);
        Voice* findVoice (int note);
        float noteFrequency (int note) const;
    };
}
