#pragma once

#include "Algorithms.h"

// Tutto quello che decide il suono di BESSEL, come numeri semplici (niente JUCE): il plugin lo riempie dalle manopole,
// il motore lo legge. Le scale sono quelle dei synth FM classici (0…99, 0…7), così i banchi .syx entrano senza conti.
namespace Fm
{
    struct OperatorPatch
    {
        bool on = true;
        Wave wave = Wave::sine;
        bool fixed = false;          // frequenza fissa (in Hz) invece del rapporto con la nota
        int coarse = 1;              // rapporto 0 (= 0,5) … 31; fisso: 0…3 = 1, 10, 100, 1000 Hz
        float fine = 0.0f;           // 0…99: il rapporto × (1 + fine / 100); fisso: × 10^(fine / 100)
        float detune = 0.0f;         // -7…+7 (centesimi di semitono, circa)
        float level = 99.0f;         // 0…99, il livello d'uscita
        int velocity = 0;            // 0…7, quanto conta la forza del tasto
        float feedback = 0.0f;       // 0…7, il feedback (di solito su sé stesso; vedi Algorithm::feedbackSource)
        int ampMod = 0;              // 0…3, quanto l'LFO muove il volume di questo operatore
        int rateScale = 0;           // 0…7, le note alte hanno inviluppi più veloci
        int breakPoint = 39;         // 0…99 (39 = Do centrale), lo scaling della tastiera
        float leftDepth = 0.0f, rightDepth = 0.0f; // 0…99
        KeyCurve leftCurve = KeyCurve::minusLinear, rightCurve = KeyCurve::minusLinear;
        float rates[4] { 99.0f, 99.0f, 99.0f, 99.0f };  // 0…99, velocità delle quattro fasi
        float levels[4] { 99.0f, 99.0f, 99.0f, 0.0f };  // 0…99, dove arriva ogni fase (L3 = sustain, L4 = fine)

        // Solo durante MORPH: la forma d'onda di B e quanto se ne sente (0 = solo wave, 1 = solo wave2)
        Wave wave2 = Wave::sine;
        float waveMix = 0.0f;
    };

    enum class LfoWave : int { triangle, sawDown, sawUp, square, sine, sampleHold };
    enum class FilterMode : int { off, lowpass12, lowpass24, bandpass, highpass };
    enum class ChorusMode : int { off, one, two, both };
    enum class SpaceType : int { room, plate, hall, cosmos };
    enum class Collisions : int { nothing, spark, swap, glitch };
    enum class Tuning : int { equal, just, pythagorean, meantone, pelog, slendro, nineteen, quarter, harmonic, count };
    enum class StepsTarget : int { modulation, ratio, pitch, gate };

    // STEPS: quanto dura un passo, in battiti (1/8, 1/16, 1/32, 1/8 T, 1/16 T)
    constexpr float stepBeats[] { 0.5f, 0.25f, 0.125f, 1.0f / 3.0f, 1.0f / 6.0f };
    constexpr int numStepRates = 5, numSteps = 16;

    // GRAVITY: quanto dura un giro dell'orbita, in battute (i pianeti più lontani girano due o quattro volte più piano)
    constexpr float orbitBars[] { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
    constexpr int numOrbitSpeeds = 7;

    // I tempi del DELAY in battiti (1/32 … 1/1, con le terzine e i puntati), col tempo della DAW
    constexpr float delayBeats[] { 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 4.0f / 3.0f, 1.5f, 2.0f, 4.0f };
    constexpr int numDelayTimes = 13;

    struct Patch
    {
        OperatorPatch op[numOperators];
        int algorithm = 0;                          // 0…47, o matrixAlgorithm
        float matrix[numOperators][numOperators] {}; // MATRIX: matrix[bersaglio][modulatore] 0…1 (la diagonale non si usa: è il feedback)
        float out[numOperators] { 1.0f };           // MATRIX: quanto di ogni operatore va all'uscita, 0…1

        int transpose = 0;            // semitoni
        int voices = 16;              // 1…16
        bool mono = false;
        bool oscSync = true;          // all'attacco della nota le fasi ripartono da zero
        float bendRange = 2.0f;       // semitoni

        LfoWave lfoWave = LfoWave::triangle;
        float lfoSpeed = 35.0f;       // 0…99
        float lfoDelay = 0.0f;        // 0…99
        float lfoPitchDepth = 0.0f;   // 0…99 (PMD)
        float lfoAmpDepth = 0.0f;     // 0…99 (AMD)
        int lfoPitchSens = 3;         // 0…7 (PMS)
        bool lfoSync = false;         // l'LFO riparte a ogni nota
        float wheelPitchDepth = 50.0f; // 0…99: quanto vibrato aggiunge la rotella

        // L'inviluppo del pitch (tutti gli operatori a rapporto): 50 = la nota giusta, 0 = 4 ottave sotto, 99 = 4 sopra
        float pitchRates[4] { 99.0f, 99.0f, 99.0f, 99.0f };
        float pitchLevels[4] { 50.0f, 50.0f, 50.0f, 50.0f };

        // CHARACTER (la pagina FX): ERA porta il suono pulito verso il convertitore del 1983 (12 bit, il filtro d'uscita);
        // CARTRIDGE ROT fa ogni nota un po' diversa (una cartuccia consumata); DAC GRIT un convertitore più sporco;
        // KEY CLICK il piccolo clic all'attacco
        float era = 0.0f;              // 0…1
        float cartridgeRot = 0.0f;     // 0…1
        bool dacGrit = false;
        bool keyClick = false;

        // FILTER: uno per voce, dopo gli operatori. ENV lo apre col volume della nota, KEY lo apre sulle note alte
        FilterMode filterMode = FilterMode::off;
        float filterCutoff = 20000.0f; // Hz
        float filterResonance = 0.0f;  // 0…1
        float filterEnvelope = 0.0f;   // -1…+1 (fino a ±6 ottave)
        float filterKey = 0.0f;        // 0…1 (1 = il filtro segue la tastiera)

        // FX: CHORUS, DELAY (col tempo della DAW), SPACE (il riverbero)
        ChorusMode chorus = ChorusMode::off;
        float chorusMix = 0.5f;        // 0…1
        float delayMix = 0.0f;         // 0…1
        int delayTime = 5;             // in delayBeats (5 = 1/8)
        float delayFeedback = 0.35f;   // 0…0,95
        bool delayPingPong = true;
        float delayTone = 0.6f;        // 0 = scuro, 1 = brillante
        SpaceType space = SpaceType::plate;
        float spaceMix = 0.0f;         // 0…1
        float spaceSize = 0.5f;        // 0…1

        // GRAVITY: i modulatori sono pianeti che girano intorno a chi modulano; più vicini = più modulazione.
        // SPREAD le fa ellittiche (a zero il suono non si muove), PULL avvicina o allontana tutti, CHAOS le scompone.
        // SLINGSHOT: un tasto forte li lancia fuori e poi ricadono. COLLISIONS: cosa succede quando due si toccano.
        // AUDIO PLANET: l'operatore 8 diventa l'audio che entra nel plugin (il sidechain)
        int orbitSpeed = 2;            // in orbitBars (2 = una battuta)
        bool orbitSync = true;         // col tempo e la posizione della DAW
        float orbitPull = 0.5f;        // 0…1 (0,5 = come il suono)
        float orbitChaos = 0.0f;       // 0…1
        float orbitSpread = 0.0f;      // 0…1
        bool orbitFreeze = false;
        bool slingshot = false;
        Collisions collisions = Collisions::nothing;
        float debris = 0.3f;           // 0…1: quanto pesano le collisioni
        bool audioPlanet = false;
        float audioInput = 0.0f;       // dB, -24…+12
        float audioFollow = 0.4f;      // 0 = l'audio modula com'è, 1 = solo il suo volume muove il seno dell'8

        // LAB. TUNING: la scala della tastiera (con tuningRoot = la nota da cui parte) e DRIFT (ogni nota un po' stonata,
        // e si muove piano). PARTIALS: STRETCH allarga o stringe i rapporti (le armoniche storte del pianoforte), SHIFT
        // sposta tutti gli operatori di qualche Hz (inarmonico), FOLD piega l'onda di ogni voce.
        // STEPS: 16 passi a tempo con la canzone che muovono la modulazione, il rapporto dei modulatori, l'altezza o il
        // volume (DEPTH = quanto; 0 = spenti)
        Tuning tuning = Tuning::equal;
        int tuningRoot = 0;            // 0 = Do … 11 = Si
        float drift = 0.0f;            // 0…1 (fino a ±15 centesimi)
        float stretch = 0.0f;          // -1…+1
        float shift = 0.0f;            // Hz, -200…+200
        float fold = 0.0f;             // 0…1
        StepsTarget stepsTarget = StepsTarget::modulation;
        int stepsRate = 1;             // in stepBeats (1 = 1/16)
        int stepsLength = 16;          // 1…16
        float stepsDepth = 0.0f;       // 0…1
        float stepsGlide = 0.0f;       // 0…1
        float steps[numSteps] {};      // -1…+1

        float volumeDb = 0.0f;
    };

    // Il suono vuoto: solo l'operatore 1, un seno pieno finché il tasto è giù (la "voce vuota" dei synth FM)
    inline Patch initPatch()
    {
        Patch p;

        for (int k = 0; k < numOperators; ++k)
            p.op[k].level = k == 0 ? 99.0f : 0.0f;

        return p;
    }
}

namespace Fm
{
    // Le manopole della vista SIMPLE: si appoggiano sopra il suono (non lo cambiano) e muovono gli operatori a gruppi.
    // I gruppi vengono dall'algoritmo: A = i portanti, B = chi modula direttamente un portante, C = i modulatori più in
    // alto. Tutte al centro (i valori qui sotto) il suono è quello degli operatori, identico.
    struct Simple
    {
        float ratioA = 1.0f, ratioB = 1.0f, ratioC = 1.0f; // moltiplicano i rapporti dei tre gruppi
        float harmonics = 0.0f;   // -40…+20: più o meno modulazione (livello dei modulatori B e C)
        bool zeroSnap = false;    // HARMONICS si ferma dove il portante sparisce (gli zeri di Bessel)
        float detune = 0.0f;      // 0…1: i portanti si allargano fino a ±25 centesimi
        float feedback = 0.0f;    // -7…+7, sull'operatore col feedback
        float blend = 0.0f;       // -1…+1: la prima metà dei portanti contro la seconda
        float modAttack[2] { 1.0f, 1.0f }, modDecay[2] { 1.0f, 1.0f }; // MOD ENV A (gruppo B) e B (gruppo C): tempi × 0,1…10
        float modEnd[2] { 0.0f, 0.0f };                               // dove arriva la modulazione, ±99
        float ampAttack = 1.0f, ampDecay = 1.0f, ampRelease = 1.0f;   // AMP (i portanti): tempi × 0,1…10
        float ampSustain = 0.0f;  // ±99
        float ampVelocity = 0.0f; // ±7

        bool isNeutral() const;
    };

    // MORPH: dal suono A al suono B. amount è la manopola; ruota, velocity e LFO la spostano; con time ogni nota
    // viaggia verso B in time secondi
    struct MorphSettings
    {
        float amount = 0.0f;
        float wheel = 0.0f, velocity = 0.0f, lfo = 0.0f; // -1…+1
        float time = 0.0f;                               // secondi (0 = spento)
        bool harmonic = false;                           // i rapporti saltano solo sui valori armonici (0,5, 1, 2, 3...)
    };
}
