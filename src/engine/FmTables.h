#pragma once

#include <array>
#include <cmath>
#include <cstdint>

// Le tabelle del motore FM: il seno, le forme d'onda degli operatori e le scale dei livelli.
// C++ puro, senza JUCE. Le tabelle si calcolano una volta sola (al primo uso) e poi si leggono soltanto.
namespace Fm
{
    constexpr int numOperators = 8;
    constexpr double twoPi = 6.283185307179586;
    constexpr double pi = 3.141592653589793;

    // Le forme d'onda di un operatore. Le prime due vengono dai synth FM degli anni '80, le altre dai chip FM dei
    // computer (mezzo seno, seno rettificato, quarti, seno a velocità doppia): il seno è il suono pulito, le altre
    // aggiungono armoniche già prima della modulazione
    enum class Wave : int { sine, half, abs, quarter, alternate, camel, count };

    inline const char* waveName (Wave w)
    {
        static const char* names[] { "Sine", "Half", "Abs", "Quarter", "Alternate", "Camel" };
        return names[(int) w];
    }

    // Il seno in 4096 punti (più uno, per leggere tra l'ultimo e il primo), letto con l'interpolazione lineare
    class SineTable
    {
    public:
        static constexpr int size = 4096;

        static const SineTable& get()
        {
            static const SineTable table;
            return table;
        }

        // phase in giri (0…1)
        float lookup (float phase) const
        {
            const auto position = phase * (float) size;
            const auto index = (int) position;
            const auto fraction = position - (float) index;
            const auto i = index & (size - 1);
            return values[(size_t) i] + (values[(size_t) i + 1] - values[(size_t) i]) * fraction;
        }

    private:
        SineTable()
        {
            for (int i = 0; i <= size; ++i)
                values[(size_t) i] = (float) std::sin (twoPi * i / size);
        }

        std::array<float, size + 1> values {};
    };

    // Una forma d'onda letta a phase (in giri, 0…1)
    inline float waveAt (Wave wave, float phase)
    {
        const auto& sine = SineTable::get();

        switch (wave)
        {
            case Wave::sine:      return sine.lookup (phase);
            case Wave::half:      return phase < 0.5f ? sine.lookup (phase) : 0.0f;
            case Wave::abs:       return std::fabs (sine.lookup (phase));
            case Wave::quarter:   return (phase < 0.25f || (phase >= 0.5f && phase < 0.75f)) ? std::fabs (sine.lookup (phase)) : 0.0f;
            case Wave::alternate: return phase < 0.5f ? sine.lookup (phase * 2.0f) : 0.0f;
            case Wave::camel:     return phase < 0.5f ? std::fabs (sine.lookup (phase * 2.0f)) : 0.0f;
            case Wave::count:     break;
        }

        return 0.0f;
    }

    // I livelli 0…99 (dell'uscita di un operatore e dell'inviluppo) diventano "passi" da 0,75 dB, da 0 a 127:
    // 99 è il massimo (127), sotto 20 la scala scende più in fretta (come sui synth FM classici)
    inline float levelSteps (float level)
    {
        static constexpr std::array<float, 20> low { 0, 5, 9, 13, 17, 20, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 42, 43, 45, 46 };

        if (level <= 0.0f)
            return 0.0f;

        if (level >= 20.0f)
            return 28.0f + level;

        const auto i = (int) level;
        const auto next = i + 1 < 20 ? low[(size_t) i + 1] : 48.0f;
        return low[(size_t) i] + (next - low[(size_t) i]) * (level - (float) i);
    }

    // Da passi (0,75 dB l'uno, 0 = il massimo) a ampiezza lineare
    inline float stepsToGain (float stepsBelowMax)
    {
        return stepsBelowMax >= 160.0f ? 0.0f : std::exp2 (-stepsBelowMax / 8.0f);
    }

    // Quanto si sposta la fase (in giri) quando un modulatore suona al massimo (ampiezza 1): circa 4π radianti,
    // l'indice di modulazione dei synth FM a sei operatori con l'uscita a 99
    constexpr float modulationTurns = 2.0f;

    // Il feedback 0…7 in giri di fase (7 = un giro intero sulla media degli ultimi due campioni)
    inline float feedbackTurns (float feedback)
    {
        if (feedback <= 0.0f)
            return 0.0f;

        return feedback < 1.0f ? feedback * std::exp2 (-6.0f) : std::exp2 (feedback - 7.0f);
    }

    // Le curve dello scaling della tastiera (quanto un operatore si abbassa o si alza allontanandosi dal punto di
    // rottura): -LIN, -EXP, +EXP, +LIN
    enum class KeyCurve : int { minusLinear, minusExp, plusExp, plusLinear };

    // Lo scaling della tastiera in passi (+ = più forte), per gruppi di tre semitoni dal punto di rottura
    inline float keyScaleSteps (int group, float depth, KeyCurve curve)
    {
        static constexpr std::array<int, 33> exp { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 14, 16, 19, 23, 27, 33, 39, 47, 56, 66,
                                                   80, 94, 110, 126, 142, 158, 174, 190, 206, 222, 238, 250 };
        const auto linear = curve == KeyCurve::minusLinear || curve == KeyCurve::plusLinear;
        const auto scale = linear ? (float) group * depth * 329.0f / 4096.0f
                                  : (float) exp[(size_t) std::min (group, 32)] * depth * 329.0f / 32768.0f;
        const auto positive = curve == KeyCurve::plusExp || curve == KeyCurve::plusLinear;
        return positive ? scale : -scale;
    }
}
