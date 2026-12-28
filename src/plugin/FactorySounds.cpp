#include "FactorySounds.h"
#include "BesselParams.h"
#include "../engine/FmGenerate.h"

namespace FactorySounds
{
    namespace
    {
        // Un operatore in una riga: rapporto (coarse, fine), livello, velocità e livelli dell'inviluppo, velocity, feedback,
        // detune
        struct Op
        {
            int coarse = 1;
            float fine = 0.0f;
            float level = 0.0f;
            std::array<float, 4> rates { 99, 99, 99, 99 };
            std::array<float, 4> levels { 99, 99, 99, 0 };
            int velocity = 0;
            float feedback = 0.0f;
            float detune = 0.0f;
        };

        void set (Fm::Patch& p, int number, const Op& o)
        {
            auto& op = p.op[number - 1];
            op.coarse = o.coarse;
            op.fine = o.fine;
            op.level = o.level;
            op.velocity = o.velocity;
            op.feedback = o.feedback;
            op.detune = o.detune;

            for (int i = 0; i < 4; ++i)
            {
                op.rates[i] = o.rates[(size_t) i];
                op.levels[i] = o.levels[(size_t) i];
            }
        }

        Fm::Patch withAlgorithm (int algorithm)
        {
            auto p = init();
            p.algorithm = algorithm;
            p.op[0].level = 0.0f;
            return p;
        }

        constexpr int classic (int n) { return n - 1; }
        constexpr int fresh (int n) { return Fm::numClassic + n - 1; }

        std::vector<Sound> build()
        {
            std::vector<Sound> list;
            list.push_back ({ "Init", "INIT", init() });

            // Piano elettrico: tre coppie. La prima fa il "dente" metallico (1:14) che si spegne subito, le altre due il corpo
            {
                auto p = withAlgorithm (classic (5));
                set (p, 1, { 1, 0, 98, { 96, 25, 25, 67 }, { 99, 75, 0, 0 }, 2 });
                set (p, 2, { 14, 0, 58, { 95, 50, 35, 78 }, { 99, 0, 0, 0 }, 7 });
                set (p, 3, { 1, 0, 99, { 95, 20, 20, 50 }, { 99, 95, 0, 0 }, 2, 0, 3 });
                set (p, 4, { 1, 0, 86, { 95, 29, 20, 50 }, { 99, 95, 0, 0 }, 7 });
                set (p, 5, { 1, 0, 96, { 95, 20, 20, 50 }, { 99, 95, 0, 0 }, 2, 0, -3 });
                set (p, 6, { 1, 0, 76, { 95, 29, 20, 50 }, { 99, 95, 0, 0 }, 6, 3 });
                p.op[3].rightDepth = 19.0f;
                p.lfoSpeed = 34.0f;
                list.push_back ({ "Glass Tines", "E-PIANO", p });
            }

            // Campana tubolare: rapporto 1:3,5 (non armonico), lunghe code
            {
                auto p = withAlgorithm (classic (5));
                set (p, 1, { 1, 0, 95, { 99, 30, 20, 30 }, { 99, 60, 0, 0 }, 2 });
                set (p, 2, { 3, 50, 78, { 99, 35, 25, 30 }, { 99, 50, 0, 0 }, 4 });
                set (p, 3, { 2, 0, 82, { 99, 32, 22, 30 }, { 99, 55, 0, 0 }, 2 });
                set (p, 4, { 7, 0, 68, { 99, 38, 25, 30 }, { 99, 40, 0, 0 }, 5 });
                set (p, 5, { 1, 0, 80, { 99, 28, 20, 30 }, { 99, 60, 0, 0 }, 2, 0, 5 });
                set (p, 6, { 3, 50, 72, { 99, 33, 22, 30 }, { 99, 45, 0, 0 }, 4, 0, -4 });
                p.volumeDb = 6.0f;
                list.push_back ({ "Tubular Glow", "BELL", p });
            }

            // Basso: due pile da tre, una sulla nota e una un'ottava sotto (sub), il colpo iniziale viene dal 3
            {
                auto p = withAlgorithm (classic (3));
                set (p, 1, { 1, 0, 97, { 99, 40, 30, 70 }, { 99, 90, 85, 0 }, 3 });
                set (p, 2, { 1, 0, 82, { 99, 55, 30, 70 }, { 99, 40, 30, 0 }, 5 });
                set (p, 3, { 1, 0, 70, { 99, 70, 40, 70 }, { 99, 0, 0, 0 }, 6 });
                set (p, 4, { 0, 0, 85, { 99, 20, 20, 70 }, { 99, 95, 90, 0 }, 1 });
                set (p, 5, { 0, 0, 50, { 99, 50, 30, 70 }, { 99, 30, 20, 0 }, 4 });
                set (p, 6, { 0, 0, 40, { 99, 60, 40, 70 }, { 99, 10, 0, 0 }, 3, 5 });
                p.volumeDb = 2.0f;
                list.push_back ({ "Solid Bass", "BASS", p });
            }

            // Ottoni anni '80: quattro portanti un po' stonati tra loro, i modulatori si aprono piano (la "soffiata")
            {
                auto p = withAlgorithm (classic (22));
                set (p, 1, { 1, 0, 92, { 72, 30, 20, 60 }, { 99, 92, 88, 0 }, 2 });
                set (p, 2, { 1, 0, 82, { 60, 40, 20, 60 }, { 99, 85, 75, 0 }, 4 });
                set (p, 3, { 1, 0, 90, { 72, 30, 20, 60 }, { 99, 92, 88, 0 }, 2, 0, 3 });
                set (p, 4, { 1, 0, 90, { 72, 30, 20, 60 }, { 99, 92, 88, 0 }, 2, 0, -3 });
                set (p, 5, { 2, 0, 70, { 72, 30, 20, 60 }, { 99, 90, 85, 0 }, 2 });
                set (p, 6, { 1, 0, 78, { 55, 35, 25, 60 }, { 99, 80, 70, 0 }, 4, 6 });
                p.lfoPitchDepth = 6.0f;
                p.lfoDelay = 40.0f;
                p.lfoSpeed = 34.0f;
                p.volumeDb = 5.0f;
                list.push_back ({ "Neon Brass", "BRASS", p });
            }

            // Pizzicato di cristallo: due coppie che si spengono in fretta
            {
                auto p = withAlgorithm (classic (5));
                set (p, 1, { 1, 0, 97, { 99, 45, 30, 60 }, { 99, 0, 0, 0 }, 3 });
                set (p, 2, { 4, 0, 75, { 99, 60, 40, 60 }, { 99, 0, 0, 0 }, 6 });
                set (p, 3, { 2, 0, 85, { 99, 50, 30, 60 }, { 99, 0, 0, 0 }, 3, 0, 2 });
                set (p, 4, { 1, 0, 70, { 99, 65, 40, 60 }, { 99, 0, 0, 0 }, 6 });
                p.volumeDb = 3.0f;
                list.push_back ({ "Crystal Pluck", "PLUCK", p });
            }

            // Coro di notte: quattro coppie (NEW 03) lente, stonate tra loro, con un respiro dell'LFO sul volume
            {
                auto p = withAlgorithm (fresh (3));
                set (p, 1, { 1, 0, 92, { 45, 30, 25, 35 }, { 99, 95, 90, 0 }, 1, 0, -4 });
                set (p, 2, { 1, 0, 64, { 40, 30, 20, 35 }, { 99, 80, 70, 0 }, 3 });
                set (p, 3, { 1, 0, 90, { 45, 30, 25, 35 }, { 99, 95, 90, 0 }, 1, 0, 2 });
                set (p, 4, { 2, 0, 58, { 38, 28, 20, 35 }, { 99, 75, 65, 0 }, 3 });
                set (p, 5, { 2, 0, 72, { 42, 30, 25, 35 }, { 99, 95, 90, 0 }, 1, 0, -1 });
                set (p, 6, { 3, 0, 52, { 36, 28, 20, 35 }, { 99, 70, 60, 0 }, 3 });
                set (p, 7, { 1, 0, 88, { 48, 30, 25, 35 }, { 99, 95, 90, 0 }, 1, 0, 6 });
                set (p, 8, { 1, 0, 60, { 40, 30, 20, 35 }, { 99, 78, 68, 0 }, 3, 2 });

                for (int k : { 1, 3, 5, 7 })
                    p.op[k].ampMod = 1;

                p.lfoSpeed = 30.0f;
                p.lfoPitchDepth = 3.0f;
                p.lfoAmpDepth = 12.0f;
                p.volumeDb = 6.0f;
                list.push_back ({ "Night Choir", "PAD", p });
            }

            // Metallo di gamelan: un solo modulatore (l'8) su sette portanti con rapporti non armonici (NEW 06, SUN)
            {
                auto p = withAlgorithm (fresh (6));
                const std::array<std::pair<int, float>, 7> partials { { { 1, 0 }, { 2, 38 }, { 5, 8 }, { 8, 12 }, { 11, 40 }, { 14, 5 }, { 17, 30 } } };
                const std::array<float, 7> levels { 92, 82, 74, 68, 62, 56, 50 };

                for (int k = 0; k < 7; ++k)
                {
                    set (p, k + 1, { partials[(size_t) k].first, partials[(size_t) k].second, levels[(size_t) k],
                                     { 99, 40.0f + (float) k * 3.0f, 30, 35 }, { 99, 40, 0, 0 }, 3 });
                    p.op[k].rateScale = 3;
                }

                set (p, 8, { 1, 41, 66, { 99, 45, 30, 40 }, { 99, 20, 0, 0 }, 5 });
                p.volumeDb = 10.0f;
                list.push_back ({ "Gamelan Metal", "METAL", p });
            }

            // Ouroboros: la catena che si morde la coda (NEW 16), rapporti storti e feedback: suono vivo e instabile
            {
                auto p = withAlgorithm (fresh (16));
                set (p, 1, { 1, 0, 95, { 80, 30, 25, 50 }, { 99, 90, 85, 0 }, 2 });
                set (p, 2, { 1, 50, 66, { 70, 25, 15, 50 }, { 99, 70, 60, 0 }, 4 });
                set (p, 3, { 3, 0, 60, { 60, 20, 15, 50 }, { 99, 80, 50, 0 }, 4 });
                set (p, 4, { 0, 30, 62, { 50, 22, 15, 50 }, { 99, 60, 70, 0 }, 3 });
                set (p, 5, { 2, 71, 58, { 70, 25, 15, 50 }, { 99, 85, 75, 0 }, 3 });
                set (p, 6, { 5, 0, 55, { 40, 30, 20, 50 }, { 99, 70, 60, 0 }, 3 });
                set (p, 7, { 1, 41, 56, { 30, 25, 20, 50 }, { 99, 90, 80, 0 }, 2 });
                set (p, 8, { 7, 7, 50, { 35, 20, 15, 50 }, { 99, 80, 70, 0 }, 2, 4 });
                p.op[7].ampMod = 3;
                p.lfoWave = Fm::LfoWave::sampleHold;
                p.lfoSpeed = 45.0f;
                p.lfoAmpDepth = 40.0f;
                p.volumeDb = 2.0f;
                list.push_back ({ "Ouroboros", "LAB", p });
            }

            // Organo a canne di seno: otto portanti come i registri (NEW 04, DRAWBARS)
            {
                auto p = withAlgorithm (fresh (4));
                const std::array<std::pair<int, float>, 8> ratios { { { 0, 0 }, { 1, 0 }, { 1, 50 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 } } };
                const std::array<float, 8> levels { 90, 99, 80, 88, 72, 70, 0, 64 };

                for (int k = 0; k < 8; ++k)
                    set (p, k + 1, { ratios[(size_t) k].first, ratios[(size_t) k].second, levels[(size_t) k], { 99, 99, 99, 90 }, { 99, 99, 99, 0 } });

                p.lfoSpeed = 38.0f;
                p.lfoPitchDepth = 8.0f;
                p.lfoPitchSens = 2;
                p.volumeDb = 6.0f;
                list.push_back ({ "Sine Organ", "KEYS", p });
            }

            // I suoni fatti con GENERATE, scelti e congelati da tools/FreezeSounds.cpp (così non cambiano se cambia il
            // generatore): nome, stile e le manopole diverse da Init, "id=valore;id=valore..."
            struct Frozen
            {
                const char* name;
                const char* style;
                const char* values;
            };

            static const Frozen frozen[] {
               #include "FactoryGenerated.inc"
                { nullptr, nullptr, nullptr }
            };

            for (const auto& f : frozen)
            {
                if (f.name == nullptr)
                    break;

                juce::ValueTree tree ("Patch");

                for (const auto& pair : juce::StringArray::fromTokens (f.values, ";", {}))
                    if (pair.contains ("="))
                        tree.setProperty (pair.upToFirstOccurrenceOf ("=", false, false), pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue(), nullptr);

                list.push_back ({ f.name, f.style, BesselParams::fromTree (tree) });
            }

            // Gli effetti tipici dello stile (la pagina FX), uguali per tutti i suoni di fabbrica dello stesso stile
            for (auto& sound : list)
            {
                const auto style = Fm::styleFromName (sound.style.toStdString());

                if (style != Fm::Style::count)
                    Fm::dressForStyle (sound.patch, style, 0);
            }

            // In ordine di stile (Init per primo); dentro lo stile prima quelli fatti a mano
            const juce::StringArray order { "INIT", "E-PIANO", "KEYS", "BELL", "PLUCK", "BASS", "BRASS", "LEAD", "PAD", "METAL", "LAB" };
            std::stable_sort (list.begin(), list.end(), [&order] (const Sound& a, const Sound& b) { return order.indexOf (a.style) < order.indexOf (b.style); });
            return list;
        }
    }

    const Sound* find (const juce::String& name)
    {
        for (const auto& s : all())
            if (s.name == name)
                return &s;

        return nullptr;
    }

    Fm::Patch init()
    {
        return Fm::initPatch();
    }

    const std::vector<Sound>& all()
    {
        static const std::vector<Sound> list = build();
        return list;
    }
}
