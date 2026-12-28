#include "FmGenerate.h"
#include "FmEngine.h"
#include "FmMorph.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace Fm
{
    namespace
    {
        // Numeri a caso ripetibili (xorshift64*): lo stesso seme dà lo stesso suono ovunque
        struct Rng
        {
            uint64_t s;

            explicit Rng (uint64_t seed) : s ((seed * 0x9E3779B97F4A7C15ull) ^ 0xD1B54A32D192ED03ull)
            {
                if (s == 0)
                    s = 1;

                next();
                next();
            }

            uint64_t next()
            {
                s ^= s >> 12;
                s ^= s << 25;
                s ^= s >> 27;
                return s * 2685821657736338717ull;
            }

            float uniform() { return (float) ((double) (next() >> 40) / 16777216.0); } // 0…1 (1 escluso)
            float range (float a, float b) { return a + (b - a) * uniform(); }
            float range (const float (&r)[2]) { return range (r[0], r[1]); }
            int whole (int a, int b) { return std::min (b, a + (int) (uniform() * (float) (b - a + 1))); } // a…b
            bool chance (float p) { return uniform() < p; }

            template <typename T>
            const T& pick (const std::vector<T>& v) { return v[(size_t) whole (0, (int) v.size() - 1)]; }
        };

        // Un inviluppo come quattro intervalli per le velocità e quattro per i livelli
        struct EnvelopeRange
        {
            float rates[4][2], levels[4][2];
        };

        struct Recipe
        {
            std::vector<int> algorithms;              // numeri: 0…31 CLASSIC, 32…47 NEW, 48 MATRIX
            std::vector<float> carrierRatios, modRatios, topRatios;
            float index[2];                           // quanto modulano i modulatori sui portanti (radianti)
            float topScale;                           // quelli più in alto: l'indice × 0,3…topScale
            EnvelopeRange carrier, modulator;
            float feedback[2];
            float detune;                             // i portanti si allargano fino a ± detune
            int velocity[2];                          // dei portanti (i modulatori un po' di più)
            float vibrato, pitchMove, mono;           // probabilità
            float keyDamp;                            // i modulatori si addolciscono sulle note alte (profondità massima)
            int rateScale;
        };

        constexpr int classic (int n) { return n - 1; }
        constexpr int fresh (int n) { return numClassic + n - 1; }

        const Recipe& recipe (Style style)
        {
            static const Recipe recipes[(int) Style::count] {
                // E-PIANO: coppie con il "dente" (1:14) che si spegne subito, il corpo morbido
                { { classic (5), classic (5), classic (6), classic (3), classic (1), fresh (3) },
                  { 1, 1, 1, 2 }, { 1, 1, 14, 1, 3, 7 }, { 1, 3, 14 },
                  { 0.6f, 2.0f }, 1.0f,
                  { { { 92, 99 }, { 22, 38 }, { 18, 32 }, { 45, 65 } }, { { 99, 99 }, { 70, 92 }, { 0, 8 }, { 0, 0 } } },
                  { { { 95, 99 }, { 30, 60 }, { 25, 45 }, { 50, 75 } }, { { 99, 99 }, { 40, 85 }, { 0, 20 }, { 0, 0 } } },
                  { 0, 4 }, 3, { 1, 3 }, 0.3f, 0.03f, 0.0f, 40, 3 },

                // KEYS: organi a registri (tanti portanti) e clavicembali percussivi
                { { classic (32), classic (31), classic (25), classic (24), fresh (4), fresh (4), classic (19) },
                  { 0.5f, 1, 1, 2, 3, 4, 6, 8 }, { 1, 2, 3 }, { 1, 2 },
                  { 0.2f, 1.2f }, 0.7f,
                  { { { 95, 99 }, { 60, 99 }, { 60, 99 }, { 70, 90 } }, { { 99, 99 }, { 95, 99 }, { 90, 99 }, { 0, 0 } } },
                  { { { 95, 99 }, { 50, 80 }, { 40, 70 }, { 70, 90 } }, { { 99, 99 }, { 60, 90 }, { 40, 80 }, { 0, 0 } } },
                  { 0, 5 }, 2, { 0, 1 }, 0.4f, 0.0f, 0.0f, 20, 1 },

                // BELL: rapporti non armonici, lunghe code
                { { classic (5), classic (7), classic (3), classic (1), fresh (8), fresh (8) },
                  { 1, 1, 2, 0.5f, 3 }, { 3.5f, 1.41f, 2.76f, 4.2f, 5.4f, 7, 3, 1.73f }, { 1.41f, 3.5f, 2 },
                  { 1.0f, 3.0f }, 1.5f,
                  { { { 97, 99 }, { 20, 34 }, { 14, 26 }, { 22, 38 } }, { { 99, 99 }, { 55, 75 }, { 0, 0 }, { 0, 0 } } },
                  { { { 97, 99 }, { 25, 45 }, { 18, 30 }, { 25, 40 } }, { { 99, 99 }, { 40, 70 }, { 0, 0 }, { 0, 0 } } },
                  { 0, 3 }, 5, { 1, 3 }, 0.1f, 0.0f, 0.0f, 30, 2 },

                // PLUCK: attacco secco, si spegne presto
                { { classic (1), classic (2), classic (5), classic (3), classic (7), fresh (1) },
                  { 1, 1, 2 }, { 1, 2, 3, 4, 5, 1, 2 }, { 1, 2, 3 },
                  { 1.0f, 3.0f }, 1.2f,
                  { { { 99, 99 }, { 45, 65 }, { 30, 45 }, { 55, 72 } }, { { 99, 99 }, { 0, 25 }, { 0, 0 }, { 0, 0 } } },
                  { { { 99, 99 }, { 55, 80 }, { 40, 60 }, { 60, 75 } }, { { 99, 99 }, { 0, 15 }, { 0, 0 }, { 0, 0 } } },
                  { 0, 5 }, 3, { 2, 4 }, 0.1f, 0.15f, 0.1f, 35, 4 },

                // BASS: in basso (0,5), col feedback; spesso MONO
                { { classic (1), classic (3), classic (16), classic (18), classic (5), fresh (14), fresh (14) },
                  { 0.5f, 1, 0.5f, 1 }, { 0.5f, 1, 1, 2, 3 }, { 1, 2 },
                  { 1.2f, 3.5f }, 1.5f,
                  { { { 99, 99 }, { 40, 65 }, { 25, 45 }, { 70, 90 } }, { { 99, 99 }, { 80, 95 }, { 55, 85 }, { 0, 0 } } },
                  { { { 99, 99 }, { 50, 75 }, { 35, 55 }, { 70, 90 } }, { { 99, 99 }, { 40, 75 }, { 20, 55 }, { 0, 0 } } },
                  { 2, 6 }, 2, { 1, 3 }, 0.0f, 0.2f, 0.5f, 20, 2 },

                // BRASS: la modulazione sale insieme al volume (il "morso"), feedback, a volte lo scoop
                { { classic (22), classic (18), classic (16), classic (1), classic (15) },
                  { 1, 1, 1, 2 }, { 1, 1, 2 }, { 1, 2 },
                  { 1.2f, 2.6f }, 1.2f,
                  { { { 55, 78 }, { 35, 55 }, { 25, 40 }, { 55, 70 } }, { { 99, 99 }, { 90, 97 }, { 85, 95 }, { 0, 0 } } },
                  { { { 50, 72 }, { 40, 60 }, { 25, 40 }, { 55, 70 } }, { { 99, 99 }, { 85, 95 }, { 75, 90 }, { 0, 0 } } },
                  { 3, 6 }, 4, { 1, 2 }, 0.6f, 0.35f, 0.2f, 15, 2 },

                // LEAD: tenuto, vibrato che arriva dopo, spesso MONO
                { { classic (16), classic (17), classic (1), classic (3), classic (2), classic (18), fresh (2) },
                  { 1, 1, 2, 0.5f }, { 1, 2, 3, 1 }, { 1, 2, 3, 4 },
                  { 1.0f, 3.2f }, 1.5f,
                  { { { 85, 99 }, { 45, 65 }, { 35, 60 }, { 60, 78 } }, { { 99, 99 }, { 92, 99 }, { 85, 97 }, { 0, 0 } } },
                  { { { 80, 99 }, { 45, 65 }, { 35, 55 }, { 60, 78 } }, { { 99, 99 }, { 75, 95 }, { 60, 90 }, { 0, 0 } } },
                  { 3, 7 }, 3, { 1, 2 }, 0.8f, 0.15f, 0.55f, 20, 1 },

                // PAD: attacchi lenti, portanti allargati, poca modulazione che si muove piano
                { { classic (5), classic (21), classic (22), classic (15), classic (24), classic (29), fresh (3), fresh (15), fresh (11) },
                  { 1, 1, 2, 1, 0.5f }, { 1, 2, 1, 3, 0.5f }, { 1, 2, 3 },
                  { 0.3f, 1.4f }, 1.0f,
                  { { { 28, 50 }, { 22, 38 }, { 18, 32 }, { 28, 45 } }, { { 99, 99 }, { 92, 99 }, { 85, 97 }, { 0, 0 } } },
                  { { { 22, 48 }, { 15, 35 }, { 15, 30 }, { 25, 45 } }, { { 70, 99 }, { 60, 95 }, { 50, 90 }, { 0, 0 } } },
                  { 0, 4 }, 6, { 0, 1 }, 0.5f, 0.05f, 0.0f, 15, 1 },

                // METAL: rapporti strani, tanto indice, feedback
                { { classic (1), classic (5), classic (7), classic (3), classic (9), fresh (6), fresh (9), fresh (10) },
                  { 1, 1.41f, 0.5f, 1.73f }, { 1.41f, 1.73f, 2.23f, 2.8f, 3.5f, 4.12f, 5.19f, 7.07f, 9.1f }, { 1.41f, 2.23f, 3.5f, 6.2f },
                  { 1.5f, 4.5f }, 1.6f,
                  { { { 97, 99 }, { 25, 50 }, { 18, 35 }, { 30, 50 } }, { { 99, 99 }, { 45, 75 }, { 0, 10 }, { 0, 0 } } },
                  { { { 97, 99 }, { 25, 55 }, { 20, 40 }, { 30, 50 } }, { { 99, 99 }, { 50, 90 }, { 0, 30 }, { 0, 0 } } },
                  { 2, 7 }, 7, { 1, 3 }, 0.0f, 0.15f, 0.0f, 25, 3 },

                // LAB: NEW, MATRIX, forme d'onda strane, inviluppi del pitch: tutto può succedere
                { { fresh (5), fresh (7), fresh (9), fresh (10), fresh (12), fresh (13), fresh (16), matrixAlgorithm, matrixAlgorithm, matrixAlgorithm, classic (32) },
                  { 0.5f, 1, 2, 1.5f }, { 0.5f, 1, 1.5f, 2, 3, 3.5f, 5, 7, 11 }, { 0.5f, 1, 2.5f, 4, 9 },
                  { 0.5f, 5.0f }, 2.0f,
                  { { { 30, 99 }, { 20, 80 }, { 15, 70 }, { 30, 80 } }, { { 99, 99 }, { 50, 99 }, { 0, 95 }, { 0, 0 } } },
                  { { { 20, 99 }, { 15, 80 }, { 10, 70 }, { 30, 80 } }, { { 60, 99 }, { 20, 99 }, { 0, 95 }, { 0, 0 } } },
                  { 0, 7 }, 7, { 0, 4 }, 0.3f, 0.6f, 0.3f, 0, 5 },
            };

            return recipes[std::clamp ((int) style, 0, (int) Style::count - 1)];
        }

        void setEnvelope (OperatorPatch& op, const EnvelopeRange& e, Rng& rng)
        {
            for (int i = 0; i < 4; ++i)
            {
                op.rates[i] = std::round (rng.range (e.rates[i]));
                op.levels[i] = std::round (rng.range (e.levels[i]));
            }
        }

        // MATRIX a caso: da 4 a 8 operatori, da 1 a 3 portanti, ognuno degli altri modula qualcuno che arriva all'uscita
        void randomMatrix (Patch& p, Rng& rng)
        {
            int order[numOperators];

            for (int k = 0; k < numOperators; ++k)
                order[k] = k;

            for (int k = numOperators - 1; k > 0; --k)
                std::swap (order[k], order[rng.whole (0, k)]);

            const auto used = rng.whole (4, numOperators);
            const auto carriers = rng.whole (1, std::min (3, used - 1));
            std::vector<int> connected;

            for (int t = 0; t < numOperators; ++t)
            {
                p.out[t] = 0.0f;

                for (int s = 0; s < numOperators; ++s)
                    p.matrix[t][s] = 0.0f;
            }

            for (int i = 0; i < used; ++i)
            {
                const auto k = order[i];
                p.op[k].on = true;

                if (i < carriers)
                {
                    p.out[k] = 1.0f;
                    connected.push_back (k);
                    continue;
                }

                p.matrix[rng.pick (connected)][k] = std::round (rng.range (0.4f, 1.0f) * 100.0f) / 100.0f;

                if (rng.chance (0.3f))
                    p.matrix[rng.pick (connected)][k] = std::round (rng.range (0.2f, 0.8f) * 100.0f) / 100.0f;

                connected.push_back (k);
            }

            // A volte un portante torna indietro su un modulatore: un giro chiuso
            if (used > carriers && rng.chance (0.35f))
                p.matrix[order[rng.whole (carriers, used - 1)]][order[0]] = std::round (rng.range (0.1f, 0.4f) * 100.0f) / 100.0f;

            for (int i = used; i < numOperators; ++i)
                p.op[order[i]].level = 0.0f;
        }

        // I nomi: un aggettivo e un nome dello stile
        const std::vector<std::string>& adjectives()
        {
            static const std::vector<std::string> words { "Velvet", "Neon", "Silver", "Hollow", "Bright", "Soft", "Distant", "Golden", "Frozen",
                                                          "Electric", "Midnight", "Glass", "Liquid", "Dusty", "Warm", "Cold", "Crystal", "Amber",
                                                          "Cobalt", "Violet", "Lunar", "Solar", "Paper", "Iron", "Copper", "Quiet", "Deep",
                                                          "Shiny", "Wired", "Rusty", "Pale", "Royal", "Tiny", "Wide", "Sugar", "Smoky", "Wild",
                                                          "Polar", "Ghost", "Satin", "Chrome", "Tidal", "Ember", "Static", "Blue", "Night" };
            return words;
        }

        const std::vector<std::string>& nouns (Style style)
        {
            static const std::vector<std::string> words[(int) Style::count] {
                { "Tines", "Keys", "Suitcase", "Lounge", "Stage", "Hammers", "Reeds", "Ballad", "Tine Piano", "Bars" },
                { "Organ", "Drawbars", "Clav", "Chapel", "Harmonium", "Keys", "Pipes", "Combo", "Reed Organ", "Console" },
                { "Bells", "Chimes", "Bowl", "Carillon", "Tower", "Glock", "Toll", "Halo", "Bell Tree", "Celesta" },
                { "Pluck", "Harp", "Koto", "Picks", "Kalimba", "Drops", "Mallet", "Zither", "Strings", "Harpsichord" },
                { "Bass", "Sub", "Slap", "Pulse", "Low End", "Thump", "Bottom", "Growl", "Rubber Bass", "Bass Line" },
                { "Brass", "Horns", "Section", "Fanfare", "Stabs", "Trumpets", "Herald", "Brass Pad", "Big Band", "Bugle" },
                { "Lead", "Solo", "Whistle", "Hero", "Laser", "Siren", "Line", "Flute", "Synth Lead", "Voice" },
                { "Pad", "Choir", "Clouds", "Haze", "Strings", "Waves", "Air", "Drift", "Fog", "Aurora" },
                { "Metal", "Anvil", "Gamelan", "Plate", "Gong", "Chain", "Foundry", "Pipe", "Rail", "Hammer" },
                { "Signal", "Machine", "Glitch", "Probe", "Engine", "Orbit", "Mutation", "Circuit", "Transmitter", "Reactor" },
            };
            return words[std::clamp ((int) style, 0, (int) Style::count - 1)];
        }

        // Il prossimo rapporto armonico sopra o sotto (MUTATE)
        float neighbourRatio (float r, bool up)
        {
            static const float steps[] { 0.5f, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14 };
            const auto count = (int) (sizeof (steps) / sizeof (steps[0]));
            int nearest = 0;

            for (int i = 0; i < count; ++i)
                if (std::abs (steps[i] - r) < std::abs (steps[nearest] - r))
                    nearest = i;

            return steps[std::clamp (nearest + (up ? 1 : -1), 0, count - 1)];
        }

        int carrierCount (const Patch& p)
        {
            int groups[numOperators], n = 0;
            operatorGroups (p, groups);

            for (auto g : groups)
                n += g == 0 ? 1 : 0;

            return n;
        }
    }

    const char* styleName (Style s)
    {
        static const char* names[] { "E-PIANO", "KEYS", "BELL", "PLUCK", "BASS", "BRASS", "LEAD", "PAD", "METAL", "LAB" };
        return names[std::clamp ((int) s, 0, (int) Style::count - 1)];
    }

    Style styleFromName (const std::string& name)
    {
        for (int i = 0; i < (int) Style::count; ++i)
            if (name == styleName ((Style) i))
                return (Style) i;

        return Style::count;
    }

    std::string makeName (Style style, uint64_t seed)
    {
        Rng rng (seed ^ 0x5bd1e995ull);
        const auto& noun = rng.pick (nouns (style));
        auto adjective = rng.pick (adjectives());

        // niente "Static Static" o "Glass Glass Tines"
        while (noun.find (adjective) != std::string::npos)
            adjective = rng.pick (adjectives());

        return adjective + " " + noun;
    }

    Generated generate (Style style, uint64_t seed)
    {
        Rng rng (seed);
        const auto& r = recipe (style);
        auto p = initPatch();
        p.op[0].level = 0.0f;
        p.algorithm = rng.pick (r.algorithms);

        if (p.algorithm == matrixAlgorithm)
            randomMatrix (p, rng);

        int groups[numOperators];
        operatorGroups (p, groups);
        const auto classicOnly = p.algorithm < numClassic; // il 7 e l'8 restano muti: il suono va bene anche in un .syx
        const auto carrierVelocity = rng.whole (r.velocity[0], r.velocity[1]);
        std::vector<int> carriers;
        float firstIndex = 0.0f;

        for (int k = 0; k < numOperators; ++k)
        {
            auto& op = p.op[k];

            if (groups[k] < 0 || (classicOnly && k >= 6) || (p.algorithm == matrixAlgorithm && ! op.on))
            {
                op.level = 0.0f;
                continue;
            }

            if (groups[k] == 0)
            {
                // Il primo portante quasi sempre sulla nota; gli altri dalla lista, un po' più piano
                const auto ratio = carriers.empty() && rng.chance (0.75f) ? 1.0f : rng.pick (r.carrierRatios);
                setRatio (op, ratio);
                op.level = carriers.empty() ? 99.0f : std::round (rng.range (86.0f, 99.0f));
                setEnvelope (op, r.carrier, rng);
                op.velocity = carrierVelocity;
                carriers.push_back (k);
            }
            else
            {
                const auto top = groups[k] == 2;
                setRatio (op, rng.pick (top ? r.topRatios : r.modRatios));
                auto index = rng.range (r.index);

                if (top)
                    index *= rng.range (0.3f, r.topScale);
                else if (firstIndex == 0.0f)
                    firstIndex = index;

                op.level = std::round (std::clamp (levelForIndex (index), 0.0f, 99.0f));
                setEnvelope (op, r.modulator, rng);
                op.velocity = std::min (7, carrierVelocity + rng.whole (1, 3));
                op.rightDepth = std::round (rng.range (0.0f, r.keyDamp));
                op.rightCurve = rng.chance (0.5f) ? KeyCurve::minusLinear : KeyCurve::minusExp;
                op.breakPoint = rng.whole (39, 60);
            }

            op.rateScale = rng.whole (0, r.rateScale);

            // METAL: a volte un modulatore a frequenza fissa; LAB: forme d'onda strane
            if (style == Style::metal && groups[k] != 0 && rng.chance (0.2f))
            {
                op.fixed = true;
                op.coarse = rng.whole (2, 3);
                op.fine = std::round (rng.range (0.0f, 60.0f));
            }

            if (style == Style::lab && rng.chance (0.4f))
                op.wave = (Wave) rng.whole (1, (int) Wave::count - 1);
            else if (style == Style::metal && groups[k] != 0 && rng.chance (0.15f))
                op.wave = rng.chance (0.5f) ? Wave::half : Wave::abs;
        }

        // Il feedback sull'operatore dell'algoritmo che lo porta (in MATRIX su un modulatore a caso)
        auto feedbackOp = p.algorithm == matrixAlgorithm ? -1 : algorithm (p.algorithm).feedbackOp;

        if (p.algorithm == matrixAlgorithm)
            for (int k = 0; k < numOperators; ++k)
                if (groups[k] > 0 && p.op[k].level > 0.0f && (feedbackOp < 0 || rng.chance (0.3f)))
                    feedbackOp = k;

        if (feedbackOp >= 0 && p.op[feedbackOp].level > 0.0f)
            p.op[feedbackOp].feedback = std::round (rng.range (r.feedback));

        // Il detune: i portanti si aprono a ventaglio
        if (carriers.size() > 1)
            for (size_t i = 0; i < carriers.size(); ++i)
                p.op[carriers[i]].detune = std::round (r.detune * (-1.0f + 2.0f * (float) i / (float) (carriers.size() - 1)) * rng.range (0.5f, 1.0f));
        else if (! carriers.empty())
            p.op[carriers[0]].detune = std::round (rng.range (-r.detune, r.detune) * 0.3f);

        // LFO: il vibrato che arriva dopo; nei pad a volte il volume che respira
        p.lfoWave = rng.chance (0.5f) ? LfoWave::triangle : LfoWave::sine;
        p.lfoSpeed = std::round (rng.range (28.0f, 40.0f));

        if (rng.chance (r.vibrato))
        {
            p.lfoDelay = std::round (rng.range (25.0f, 60.0f));
            p.lfoPitchDepth = std::round (rng.range (3.0f, 9.0f));
            p.lfoPitchSens = rng.whole (3, 4);
        }

        if (style == Style::pad && rng.chance (0.35f))
        {
            p.lfoSpeed = std::round (rng.range (15.0f, 28.0f));
            p.lfoAmpDepth = std::round (rng.range (6.0f, 18.0f));

            for (auto k : carriers)
                p.op[k].ampMod = 1;
        }

        if (style == Style::lab && rng.chance (0.3f))
        {
            p.lfoWave = (LfoWave) rng.whole (0, 5);
            p.lfoSpeed = std::round (rng.range (20.0f, 80.0f));
            p.lfoPitchDepth = std::round (rng.range (5.0f, 40.0f));
            p.lfoPitchSens = rng.whole (3, 7);
        }

        // L'inviluppo del pitch: cade dentro la nota (bassi, plettri, metalli), sale dentro (ottoni, lead), o di tutto (LAB)
        if (rng.chance (r.pitchMove))
        {
            const float flat[4] { 50, 50, 50, 50 };
            std::copy (flat, flat + 4, p.pitchLevels);

            if (style == Style::lab)
            {
                for (int i = 0; i < 4; ++i)
                {
                    p.pitchRates[i] = std::round (rng.range (20.0f, 99.0f));
                    p.pitchLevels[i] = std::round (rng.range (30.0f, 70.0f));
                }

                p.pitchLevels[2] = std::round (rng.range (44.0f, 56.0f));
            }
            else if (style == Style::brass || style == Style::lead)
            {
                p.pitchRates[0] = 99.0f;
                p.pitchRates[1] = std::round (rng.range (60.0f, 80.0f));
                p.pitchLevels[0] = std::round (rng.range (44.0f, 48.0f));
            }
            else
            {
                p.pitchRates[0] = 99.0f;
                p.pitchRates[1] = std::round (rng.range (50.0f, 72.0f));
                p.pitchLevels[0] = std::round (rng.range (56.0f, 72.0f));
            }
        }

        if (rng.chance (r.mono))
        {
            p.mono = true;
            p.voices = 1;
        }

        dressForStyle (p, style, seed);
        normaliseLoudness (p);
        return { makeName (style, seed), p };
    }

    Patch mutate (const Patch& source, float amount, uint64_t seed)
    {
        Rng rng (seed);
        auto p = source;
        amount = std::clamp (amount, 0.0f, 1.0f);

        // Con amount alto a volte cambia l'algoritmo (con gli stessi portanti, se si può)
        if (amount > 0.6f && p.algorithm < numClassic && rng.chance (amount * 0.4f))
        {
            const auto carriers = carrierCount (p);
            std::vector<int> similar;

            for (int a = 0; a < numClassic; ++a)
            {
                auto test = p;
                test.algorithm = a;

                if (a != p.algorithm && carrierCount (test) == carriers)
                    similar.push_back (a);
            }

            if (! similar.empty())
                p.algorithm = rng.pick (similar);
        }

        int groups[numOperators];
        operatorGroups (p, groups);
        auto nudge = [&rng] (float v, float by, float low, float high) { return std::clamp (std::round (v + rng.range (-by, by)), low, high); };

        for (int k = 0; k < numOperators; ++k)
        {
            auto& op = p.op[k];

            if (groups[k] < 0 || op.level <= 0.0f)
                continue;

            const auto carrier = groups[k] == 0;
            op.level = nudge (op.level, amount * (carrier ? 3.0f : 9.0f), carrier ? 70.0f : 0.0f, carrier ? 99.0f : 96.0f);

            for (int i = 0; i < 4; ++i)
            {
                op.rates[i] = nudge (op.rates[i], amount * 14.0f, 1.0f, 99.0f);

                if (i == 1 || i == 2)
                    op.levels[i] = nudge (op.levels[i], amount * 12.0f, 0.0f, 99.0f);
            }

            op.detune = std::clamp (std::round (op.detune + rng.range (-2.0f, 2.0f) * amount), -7.0f, 7.0f);

            if (rng.chance (amount * 0.3f))
                op.velocity = std::clamp (op.velocity + rng.whole (-1, 1), 0, 7);

            if (! op.fixed)
            {
                // I modulatori cambiano rapporto più spesso; i portanti al massimo di un'ottava
                if (! carrier && rng.chance (amount * 0.35f))
                    setRatio (op, neighbourRatio (ratioOf (op), rng.chance (0.5f)));
                else if (carrier && rng.chance (amount * 0.12f))
                    setRatio (op, std::clamp (ratioOf (op) * (rng.chance (0.5f) ? 2.0f : 0.5f), 0.5f, 8.0f));

                if (amount > 0.6f && ! carrier && rng.chance (amount * 0.25f))
                    op.fine = std::clamp (op.fine + std::round (rng.range (1.0f, 12.0f)), 0.0f, 99.0f);
            }

            if (op.feedback > 0.0f || (amount > 0.6f && rng.chance (0.15f)))
                op.feedback = std::clamp (std::round (op.feedback + rng.range (-2.0f, 2.0f) * amount), 0.0f, 7.0f);
        }

        p.lfoSpeed = nudge (p.lfoSpeed, amount * 10.0f, 0.0f, 99.0f);

        if (p.lfoPitchDepth > 0.0f)
            p.lfoPitchDepth = nudge (p.lfoPitchDepth, amount * 4.0f, 0.0f, 99.0f);

        if (rng.chance (amount * 0.2f))
        {
            p.pitchRates[1] = std::round (rng.range (50.0f, 80.0f));
            p.pitchLevels[0] = std::round (rng.range (44.0f, 60.0f));
        }

        normaliseLoudness (p);
        return p;
    }

    void dressForStyle (Patch& p, Style style, uint64_t seed)
    {
        Rng rng (seed ^ 0xA5A5A5A5ull);
        const auto vary = seed != 0;
        auto amount = [&rng, vary] (float v) { return vary ? std::clamp (std::round (v * rng.range (0.7f, 1.3f) * 100.0f) / 100.0f, 0.0f, 1.0f) : v; };

        auto withSpace = [&] (SpaceType type, float mix, float size)
        {
            p.space = type;
            p.spaceMix = amount (mix);
            p.spaceSize = amount (size);
        };

        auto withDelay = [&] (int time, float mix, float feedback)
        {
            p.delayTime = time;
            p.delayMix = amount (mix);
            p.delayFeedback = std::min (0.8f, amount (feedback));
            p.delayTone = 0.5f;
        };

        switch (style)
        {
            case Style::ePiano:
                p.chorus = ChorusMode::one;
                p.chorusMix = amount (0.45f);
                withSpace (SpaceType::room, 0.18f, 0.4f);

                if (vary && rng.chance (0.3f))
                    p.era = amount (0.4f);

                break;

            case Style::keys:
                withSpace (SpaceType::room, 0.15f, 0.35f);
                break;

            case Style::bell:
                withSpace (SpaceType::plate, 0.28f, 0.55f);
                break;

            case Style::pluck:
                withDelay (7, 0.18f, 0.3f);
                withSpace (SpaceType::room, 0.12f, 0.4f);
                break;

            case Style::bass:
                // A volte il filtro che si apre con la nota (il suono "analogico")
                if (vary && rng.chance (0.35f))
                {
                    p.filterMode = FilterMode::lowpass24;
                    p.filterCutoff = std::round (rng.range (250.0f, 1200.0f));
                    p.filterResonance = amount (0.3f);
                    p.filterEnvelope = amount (0.45f);
                    p.filterKey = 0.5f;
                }

                break;

            case Style::brass:
                p.era = amount (0.3f);
                withSpace (SpaceType::hall, 0.15f, 0.4f);
                break;

            case Style::lead:
                withDelay (5, 0.2f, 0.35f);
                withSpace (SpaceType::plate, 0.15f, 0.45f);

                if (vary && rng.chance (0.25f))
                {
                    p.filterMode = FilterMode::lowpass12;
                    p.filterCutoff = std::round (rng.range (900.0f, 3000.0f));
                    p.filterResonance = amount (0.35f);
                    p.filterEnvelope = amount (0.35f);
                    p.filterKey = 0.6f;
                }

                break;

            case Style::pad:
                p.chorus = ChorusMode::both;
                p.chorusMix = amount (0.5f);
                withSpace (SpaceType::hall, 0.35f, 0.6f);
                break;

            case Style::metal:
                withSpace (SpaceType::plate, 0.25f, 0.5f);
                break;

            case Style::lab:
                withDelay (4, 0.25f, 0.5f);
                withSpace (SpaceType::cosmos, 0.3f, 0.5f);
                p.cartridgeRot = amount (0.2f);
                break;

            case Style::count:
                break;
        }
    }

    void normaliseLoudness (Patch& p)
    {
        auto engine = std::make_unique<Engine>();
        engine->prepare (44100.0);
        auto test = p;
        test.volumeDb = 0.0f;
        engine->setPatch (test);

        constexpr int length = 30870; // 0,7 secondi
        std::vector<float> left ((size_t) length), right ((size_t) length);
        engine->noteOn (60, 100);
        engine->render (left.data(), right.data(), length);

        double sum = 0.0;
        float peak = 0.0f;

        for (int i = 882; i < length; ++i)
        {
            sum += (double) left[(size_t) i] * left[(size_t) i];
            peak = std::max (peak, std::abs (left[(size_t) i]));
        }

        for (int i = 0; i < 882; ++i)
            peak = std::max (peak, std::abs (left[(size_t) i]));

        const auto rms = (float) std::sqrt (sum / (double) (length - 882));

        // Una nota con l'rms di circa 0,07 e il picco sotto 0,22: un accordo di quattro note (che partono tutte in fase)
        // resta sotto il massimo
        const auto gain = std::min (0.07f / std::max (rms, 1.0e-5f), 0.22f / std::max (peak, 1.0e-5f));
        p.volumeDb = std::clamp (std::round (20.0f * std::log10 (gain) * 2.0f) / 2.0f, -24.0f, 12.0f);
    }
}
