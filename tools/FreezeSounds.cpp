// Sceglie i suoni di fabbrica fatti con GENERATE e li congela in src/plugin/FactoryGenerated.inc.
// Per ogni stile prova un seme dopo l'altro e tiene i suoni che passano gli esami:
// - suonano (né muti né rotti) e un accordo di quattro note resta sotto il massimo;
// - non sono troppo aspri per il loro stile (quanto pesano gli acuti);
// - fanno quello che lo stile promette: i suoni percussivi si spengono, quelli tenuti restano, i pad entrano piano;
// - sono diversi da quelli già scelti (nome, algoritmo, brillantezza).
// Uso: FreezeSounds [quanti per stile]   (di serie 9)

#include "../src/engine/FmEngine.h"
#include "../src/engine/FmGenerate.h"
#include "../src/plugin/BesselParams.h"
#include "../src/plugin/FactorySounds.h"

#include <iostream>
#include <map>
#include <set>

namespace
{
    constexpr double rate = 44100.0;

    // Suona note (tutte insieme) per held secondi, poi le lascia per tail secondi; col volume del suono
    std::vector<float> play (const Fm::Patch& p, std::initializer_list<int> notes, double held, double tail)
    {
        auto engine = std::make_unique<Fm::Engine>();
        engine->prepare (rate);
        engine->setPatch (p);
        std::vector<float> left ((size_t) ((held + tail) * rate)), right (left.size());
        const auto split = (int) (held * rate);

        for (auto n : notes)
            engine->noteOn (n, 100);

        engine->render (left.data(), right.data(), split);

        for (auto n : notes)
            engine->noteOff (n);

        engine->render (left.data() + split, right.data() + split, (int) left.size() - split);
        const auto gain = std::pow (10.0f, p.volumeDb / 20.0f);

        for (auto& x : left)
            x *= gain;

        return left;
    }

    float rms (const std::vector<float>& s, double from, double to)
    {
        double sum = 0.0;
        const auto a = (size_t) (from * rate), b = std::min (s.size(), (size_t) (to * rate));

        for (auto i = a; i < b; ++i)
            sum += (double) s[i] * s[i];

        return (float) std::sqrt (sum / (double) std::max<size_t> (1, b - a));
    }

    float peak (const std::vector<float>& s)
    {
        float p = 0.0f;

        for (auto x : s)
            p = std::isfinite (x) ? std::max (p, std::abs (x)) : 1.0e9f;

        return p;
    }

    // Quanto pesano gli acuti: l'rms della differenza fra due campioni sull'rms del suono (un seno a 5 kHz dà 0,7)
    float brightness (const std::vector<float>& s, double from, double to)
    {
        double sum = 0.0, diff = 0.0;
        const auto a = (size_t) (from * rate) + 1, b = std::min (s.size(), (size_t) (to * rate));

        for (auto i = a; i < b; ++i)
        {
            sum += (double) s[i] * s[i];
            diff += (double) (s[i] - s[i - 1]) * (s[i] - s[i - 1]);
        }

        return sum > 0.0 ? (float) std::sqrt (diff / sum) : 0.0f;
    }

    struct Verdict
    {
        bool ok = false;
        float bright = 0.0f;
        std::string why;
    };

    Verdict judge (Fm::Style style, const Fm::Patch& p)
    {
        Verdict v;
        const auto note = play (p, { 60 }, 1.6, 0.6);
        const auto chord = play (p, { 57, 60, 64, 67 }, 1.0, 0.5);
        const auto low = play (p, { 36 }, 0.8, 0.3), high = play (p, { 84 }, 0.8, 0.3);
        v.bright = brightness (note, 0.05, 0.6);

        const float maxBright[] { 0.45f, 0.5f, 0.6f, 0.5f, 0.35f, 0.5f, 0.55f, 0.4f, 0.8f, 0.9f };
        const auto early = rms (note, 0.05, 0.3), late = rms (note, 1.2, 1.5), attack = rms (note, 0.0, 0.04), middle = rms (note, 0.5, 0.8);

        if (peak (chord) > 0.9f || peak (low) > 0.6f || peak (high) > 0.6f)
            v.why = "troppo forte";
        else if (rms (note, 0.02, 0.3) < 0.025f || peak (high) < 0.01f || peak (low) < 0.01f)
            v.why = "troppo piano";
        else if (v.bright > maxBright[(int) style])
            v.why = "troppo aspro";
        else if ((style == Fm::Style::ePiano || style == Fm::Style::bell || style == Fm::Style::pluck || style == Fm::Style::metal) && late > early * 0.5f)
            v.why = "non si spegne";
        else if ((style == Fm::Style::brass || style == Fm::Style::lead || style == Fm::Style::pad) && late < middle * 0.35f)
            v.why = "non tiene";
        else if (style == Fm::Style::pad && attack > middle * 0.6f)
            v.why = "entra troppo presto";
        else
            v.ok = true;

        return v;
    }

    // Solo le manopole diverse da Init: "id=valore;id=valore"
    juce::String values (const Fm::Patch& p)
    {
        const auto mine = BesselParams::toTree (p, "Patch"), init = BesselParams::toTree (FactorySounds::init(), "Patch");
        juce::StringArray list;

        for (int i = 0; i < mine.getNumProperties(); ++i)
        {
            const auto id = mine.getPropertyName (i);
            const auto v = (float) mine.getProperty (id);

            if (std::abs (v - (float) init.getProperty (id, -1.0f)) < 1.0e-4f)
                continue;

            list.add (id.toString() + "=" + (std::abs (v - std::round (v)) < 1.0e-4f ? juce::String ((int) std::lround (v)) : juce::String (v, 3)));
        }

        return list.joinIntoString (";");
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juce;
    const auto perStyle = argc > 1 ? juce::String (argv[1]).getIntValue() : 9;

    // I nomi già presi (i suoni fatti a mano)
    std::set<std::string> names { "Init", "Glass Tines", "Tubular Glow", "Solid Bass", "Neon Brass", "Crystal Pluck", "Night Choir",
                                  "Gamelan Metal", "Ouroboros", "Sine Organ" };
    juce::String out ("// Scritto da tools/FreezeSounds: non modificare a mano (rilanciare lo strumento)\n");
    int total = 0;

    for (int s = 0; s < (int) Fm::Style::count; ++s)
    {
        const auto style = (Fm::Style) s;
        std::vector<std::pair<int, float>> chosen; // algoritmo, brillantezza
        std::map<std::string, int> rejected, nounsUsed; // la seconda parola del nome: al massimo due volte per stile
        int tried = 0;

        for (uint64_t seed = (uint64_t) (s + 1) * 100000; (int) chosen.size() < perStyle && tried < 3000; ++seed, ++tried)
        {
            const auto g = Fm::generate (style, seed);

            const auto noun = g.name.substr (g.name.find (' ') + 1);

            if (names.count (g.name) > 0 || nounsUsed[noun] >= 2)
            {
                ++rejected["nome già usato"];
                continue;
            }

            const auto v = judge (style, g.patch);

            if (! v.ok)
            {
                ++rejected[v.why];
                continue;
            }

            auto similar = false;

            for (const auto& [algorithm, bright] : chosen)
                similar = similar || (algorithm == g.patch.algorithm && std::abs (bright - v.bright) < 0.05f);

            if (similar)
            {
                ++rejected["troppo simile"];
                continue;
            }

            chosen.push_back ({ g.patch.algorithm, v.bright });
            names.insert (g.name);
            ++nounsUsed[noun];
            out << "{ \"" << g.name << "\", \"" << Fm::styleName (style) << "\", \"" << values (g.patch) << "\" },\n";
            ++total;
        }

        std::cout << Fm::styleName (style) << ": " << chosen.size() << " scelti su " << tried << " provati";

        for (const auto& [why, count] : rejected)
            std::cout << " · " << why << " " << count;

        std::cout << "\n";
    }

    const auto file = juce::File (BESSEL_SOURCE_DIR).getChildFile ("src/plugin/FactoryGenerated.inc");

    if (! file.replaceWithText (out))
    {
        std::cout << "Non riesco a scrivere " << file.getFullPathName() << "\n";
        return 1;
    }

    std::cout << total << " suoni scritti in " << file.getFullPathName() << "\n";
    return 0;
}
