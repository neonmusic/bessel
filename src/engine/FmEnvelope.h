#pragma once

#include "FmTables.h"

#include <algorithm>
#include <cmath>

// L'inviluppo di un operatore: quattro velocità (R1…R4) e quattro livelli (L1…L4), come sui synth FM classici.
// Tasto giù: da dove si trova va a L1, poi L2, poi L3 e lì resta; tasto su: va a L4.
// Lavora in "passi" da 0,75 dB: le discese sono esponenziali (dritte in dB) e le salite partono veloci e rallentano
// vicino all'arrivo, con lo stesso andamento dei chip originali. Il livello dell'inviluppo resta separato dal livello
// d'uscita dell'operatore (si sommano solo per suonare): girando LEVEL mentre una nota tiene, il suono cambia subito.
// Il livello di partenza di una nota nuova è il silenzio; una nota ripresa riparte da dove era (niente click).
namespace Fm
{
    class Envelope
    {
    public:
        // Il livello del sintetizzatore originale girava a 49096 Hz: le velocità si ricalcolano per la frequenza vera
        void prepare (double sampleRate) { rateScale = (float) (49096.0 / sampleRate); }

        // outSteps: il livello d'uscita dell'operatore in passi (livello, scaling della tastiera, velocity), 0…~130;
        // rateBoost: lo scaling delle velocità per la nota suonata (0…31)
        void setup (const float* newRates, const float* newLevels, float newOutSteps, int newRateBoost)
        {
            for (int i = 0; i < 4; ++i)
            {
                rates[i] = newRates[i];
                levels[i] = newLevels[i];
            }

            outSteps = newOutSteps;
            rateBoost = newRateBoost;

            if (stage < 4)
                aim (stage);
        }

        void keyDown()
        {
            down = true;
            aim (0);
        }

        void keyUp()
        {
            down = false;
            aim (3);
        }

        void reset()
        {
            level = 0.0f;
            stage = 4;
            down = false;
        }

        // Avanza di n campioni e restituisce il livello totale in passi (0 = silenzio, 120 = il massimo)
        float advance (int n)
        {
            const auto running = stage < 3 || (stage == 3 && ! down);

            if (! running)
                return total();

            if (rising)
            {
                // da sotto qui si salta: la salita non parte mai "dal nulla"
                const auto jumpTarget = 53.6f - outSteps + 133.0f;

                if (level < jumpTarget)
                    level = std::min (jumpTarget, target);

                // più si è in basso, più si sale in fretta (da 17 volte vicino al silenzio a 2 volte in cima)
                level += (17.0f - std::floor (std::max (0.0f, total()) / 8.0f)) * speed * (float) n;

                if (level >= target)
                {
                    level = target;
                    aim (stage + 1);
                }
            }
            else
            {
                level -= speed * (float) n;

                if (level <= target)
                {
                    level = target;
                    aim (stage + 1);
                }
            }

            return total();
        }

        // Il livello totale in passi: inviluppo + uscita dell'operatore (0 = silenzio, 120 = il massimo)
        float total() const { return std::max (0.0f, level + outSteps - 133.0f); }
        int currentStage() const { return stage; }

        // Solo l'inviluppo, senza il livello d'uscita: 0 = silenzio, circa 126 = in cima (per il FILTER)
        float envelopeLevel() const { return level; }
        bool isKeyDown() const { return down; }

        // Finita: dopo il rilascio è arrivata a L4 ed è (quasi) silenzio
        bool isSilentAndDone() const { return stage >= 4 && total() < 8.0f; }

        // Il livello dell'inviluppo in passi per L (0…99), a passi doppi come l'originale
        static float targetFor (float envelopeLevel) { return 2.0f * std::floor (levelSteps (envelopeLevel) / 2.0f); }

    private:
        float rates[4] { 99, 99, 99, 99 }, levels[4] { 99, 99, 99, 0 };
        float outSteps = 127.0f;
        int rateBoost = 0;
        float rateScale = 1.0f;

        float level = 0.0f, target = 0.0f, speed = 0.0f;
        int stage = 4;
        bool rising = false, down = false;

        void aim (int newStage)
        {
            stage = newStage;

            if (stage > 3)
                return;

            target = targetFor (levels[stage]);
            rising = target > level;

            // La velocità (passi a campione): raddoppia ogni 4 gradini di "qrate" (0…63)
            const auto qrate = std::min (63.0f, rates[stage] * 41.0f / 64.0f + (float) rateBoost);
            speed = 4.0f * std::exp2 (qrate / 4.0f - 19.0f) * rateScale;
        }
    };
    // L'inviluppo del pitch: quattro velocità e quattro livelli come quello degli operatori, ma sposta l'intonazione.
    // Livello 50 = la nota giusta; le tabelle (livello → ottave, velocità → ottave al secondo) sono quelle misurate sui
    // synth FM a sei operatori (dal progetto Dexed / MSFA, GPL). Parte da L4, col tasto giù va a L1, L2, L3 e lì resta;
    // tasto su: torna a L4.
    class PitchEnvelope
    {
    public:
        void setup (const float* newRates, const float* newLevels)
        {
            for (int i = 0; i < 4; ++i)
            {
                rates[i] = newRates[i];
                levels[i] = newLevels[i];
            }

            if (stage < 4)
                aim (stage);
        }

        // Una nota nuova: parte da L4
        void start()
        {
            level = octaves (levels[3]);
            down = true;
            aim (0);
        }

        void keyUp()
        {
            if (! down)
                return;

            down = false;
            aim (3);
        }

        // Avanza di n campioni e restituisce lo spostamento in ottave
        float advance (int n, double sampleRate)
        {
            if (stage < 3 || (stage == 3 && ! down))
            {
                const auto step = speed * (float) n / (float) sampleRate;

                if (level < target)
                    level = std::min (target, level + step);
                else
                    level = std::max (target, level - step);

                if (level == target)
                    aim (stage + 1);
            }

            return level;
        }

        // Il livello (0…99) in ottave: da -4 a quasi +4, con 50 = 0
        static float octaves (float pitchLevel)
        {
            static constexpr signed char table[100] {
                -128, -116, -104, -95, -85, -76, -68, -61, -56, -52, -49, -46, -43, -41, -39, -37, -35, -33, -32, -31,
                -30, -29, -28, -27, -26, -25, -24, -23, -22, -21, -20, -19, -18, -17, -16, -15, -14, -13, -12, -11,
                -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
                10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29,
                30, 31, 32, 33, 34, 35, 38, 40, 43, 46, 49, 53, 58, 65, 73, 82, 92, 103, 115, 127 };
            return lookup (table, pitchLevel) / 32.0f;
        }

        // La velocità (0…99) in ottave al secondo
        static float octavesPerSecond (float rate)
        {
            static constexpr unsigned char table[100] {
                1, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11,
                12, 12, 13, 13, 14, 14, 15, 16, 16, 17, 18, 18, 19, 20, 21, 22, 23, 24, 25, 26,
                27, 28, 30, 31, 33, 34, 36, 37, 38, 39, 41, 42, 44, 46, 47, 49, 51, 53, 54, 56,
                58, 60, 62, 64, 66, 68, 70, 72, 74, 76, 79, 82, 85, 88, 91, 94, 98, 102, 106, 110,
                115, 120, 125, 130, 135, 141, 147, 153, 159, 165, 171, 178, 185, 193, 202, 211, 232, 243, 254, 255 };
            return lookup (table, rate) / 21.3f;
        }

    private:
        float rates[4] { 99, 99, 99, 99 }, levels[4] { 50, 50, 50, 50 };
        float level = 0.0f, target = 0.0f, speed = 0.0f;
        int stage = 4;
        bool down = false;

        void aim (int newStage)
        {
            stage = newStage;

            if (stage > 3)
                return;

            target = octaves (levels[stage]);
            speed = octavesPerSecond (rates[stage]);
        }

        // Fra due gradini della tabella (con MORPH i valori non sono interi)
        template <typename T>
        static float lookup (const T (&table)[100], float x)
        {
            x = std::clamp (x, 0.0f, 99.0f);
            const auto i = std::min (98, (int) x);
            const auto f = x - (float) i;
            return (float) table[i] + ((float) table[i + 1] - (float) table[i]) * f;
        }
    };
}
