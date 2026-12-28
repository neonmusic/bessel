#include "FmGravity.h"
#include "FmMorph.h"

#include <algorithm>
#include <cmath>

namespace Fm
{
    namespace
    {
        bool linked (const Patch& p, int t, int s)
        {
            if (p.algorithm == matrixAlgorithm)
                return p.matrix[t][s] > 0.0005f;

            return algorithm (p.algorithm).links[(size_t) t][(size_t) s];
        }
    }

    void Gravity::prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        reset();
    }

    void Gravity::reset()
    {
        for (int k = 0; k < numOperators; ++k)
        {
            phases[k] = 0.37 * k;
            offsets[k] = sparks[k] = chaos[k] = chaosTarget[k] = 0.0f;
            swaps[k] = -1;

            for (auto& t : touching[k])
                t = false;
        }

        glitchLeft = 0;
        gateValue = 1.0f;
    }

    float Gravity::randomOne()
    {
        random = random * 1664525u + 1013904223u;
        return (float) (random >> 8) / 8388608.0f - 1.0f;
    }

    float Gravity::radiusForLevel (float level)
    {
        return 0.10f + 0.42f * (1.0f - std::clamp (level, 0.0f, 99.0f) / 99.0f);
    }

    float Gravity::levelForRadius (float radius)
    {
        return std::clamp (99.0f * (1.0f - (radius - 0.10f) / 0.42f), 0.0f, 99.0f);
    }

    void Gravity::advance (const Patch& p, int samples, double bpm, double ppq, bool playing)
    {
        const auto seconds = (float) (samples / sampleRate);
        int groups[numOperators];
        operatorGroups (p, groups);

        auto active = [&p] (int k) { return p.op[k].on && p.op[k].level > 0.0f; };

        // I soli: i portanti che suonano, in fila al centro
        float px[numOperators] {}, py[numOperators] {};
        bool placed[numOperators] {}, planet[numOperators] {};
        int parent[numOperators] { -1, -1, -1, -1, -1, -1, -1, -1 };
        int suns[numOperators], sunCount = 0;

        for (int k = 0; k < numOperators; ++k)
            if (groups[k] == 0 && active (k))
                suns[sunCount++] = k;

        for (int i = 0; i < sunCount; ++i)
        {
            px[suns[i]] = ((float) i - (float) (sunCount - 1) * 0.5f) * (sunCount > 4 ? 0.2f : 0.28f);
            placed[suns[i]] = true;
        }

        // I pianeti: intorno al primo operatore già al suo posto che modulano (prima chi gira intorno ai soli)
        float radius[numOperators] {};
        int order[numOperators], count = 0;

        for (int pass = 0; pass < numOperators; ++pass)
            for (int k = 0; k < numOperators; ++k)
            {
                if (placed[k] || planet[k] || groups[k] <= 0 || ! active (k))
                    continue;

                for (int t = 0; t < numOperators; ++t)
                    if (t != k && (placed[t] || planet[t]) && linked (p, t, k))
                    {
                        parent[k] = t;
                        planet[k] = true;
                        radius[k] = radiusForLevel (p.op[k].level);
                        order[count++] = k;
                        break;
                    }
            }

        // I giri: i pianeti più lontani girano due, quattro, otto volte più piano
        const auto bars = orbitBars[std::clamp (p.orbitSpeed, 0, numOrbitSpeeds - 1)];
        const auto beatsPerOrbit = (double) bars * 4.0;
        const auto secondsPerOrbit = p.orbitSync ? beatsPerOrbit * 60.0 / std::clamp (bpm, 30.0, 300.0) : (double) bars * 2.0;

        for (int i = 0; i < count; ++i)
        {
            const auto k = order[i];
            int rank = 0;

            for (int j = 0; j < count; ++j)
                rank += radius[order[j]] < radius[k] ? 1 : 0;

            const auto mult = (double) (1 << std::min (rank, 3));

            if (p.orbitFreeze)
                continue;

            if (p.orbitSync && playing)
                phases[k] = ppq / (beatsPerOrbit * mult) + 0.37 * k;
            else
                phases[k] += (double) seconds / (secondsPerOrbit * mult);

            phases[k] -= std::floor (phases[k]);
        }

        // CHAOS: ogni tanto ogni pianeta sceglie dove andare, e ci va piano
        chaosClock += seconds;

        if (chaosClock > 0.4f)
        {
            chaosClock = 0.0f;

            for (auto& t : chaosTarget)
                t = randomOne();
        }

        for (int k = 0; k < numOperators; ++k)
        {
            chaos[k] += (chaosTarget[k] - chaos[k]) * std::min (1.0f, seconds * 3.0f);
            sparks[k] *= std::exp (-seconds / 0.25f);
            offsets[k] = 0.0f;
        }

        // Dove stanno, e quanto modulano per la distanza
        const auto pull = std::exp2 ((0.5f - p.orbitPull) * 2.0f);

        for (int i = 0; i < count; ++i)
        {
            const auto k = order[i];
            const auto angle = (float) (twoPi * phases[k]) + (float) k * 0.9f;
            auto distance = radius[k] * pull * (1.0f + std::clamp (p.orbitSpread, 0.0f, 1.0f) * 0.7f * std::cos (angle));
            distance *= std::exp2 (std::clamp (p.orbitChaos, 0.0f, 1.0f) * 0.6f * chaos[k]);
            px[k] = px[parent[k]] + distance * std::cos (angle);
            py[k] = py[parent[k]] + 0.62f * distance * std::sin (angle);
            offsets[k] = std::clamp (-20.0f * std::log2 (distance / radius[k]), -40.0f, 24.0f);
        }

        // COLLISIONS: due pianeti che si toccano (e poi si staccano: un urto alla volta)
        if (p.collisions != lastMode)
        {
            for (auto& s : swaps)
                s = -1;

            lastMode = p.collisions;
        }

        if (p.collisions != Collisions::nothing)
        {
            for (int i = 0; i < count; ++i)
                for (int j = i + 1; j < count; ++j)
                {
                    const auto a = order[i], b = order[j];
                    const auto d = std::hypot (px[a] - px[b], py[a] - py[b]);

                    if (d < 0.035f && ! touching[a][b])
                    {
                        touching[a][b] = true;
                        collide (p, a, b, 0.5f * (px[a] + px[b]), 0.5f * (py[a] + py[b]));
                    }
                    else if (d > 0.07f)
                    {
                        touching[a][b] = false;
                    }
                }
        }

        for (int k = 0; k < numOperators; ++k)
        {
            x[(size_t) k].store (px[k], std::memory_order_relaxed);
            y[(size_t) k].store (py[k], std::memory_order_relaxed);
            target[(size_t) k].store (parent[k], std::memory_order_relaxed);
            shown[(size_t) k].store (placed[k] || planet[k], std::memory_order_relaxed);
            sun[(size_t) k].store (placed[k], std::memory_order_relaxed);
        }
    }

    void Gravity::collide (const Patch& p, int a, int b, float cx, float cy)
    {
        collisions.fetch_add (1, std::memory_order_relaxed);
        collisionX.store (cx, std::memory_order_relaxed);
        collisionY.store (cy, std::memory_order_relaxed);
        const auto debris = std::clamp (p.debris, 0.0f, 1.0f);

        switch (p.collisions)
        {
            case Collisions::spark:
                sparks[a] = sparks[b] = 0.1f + 0.8f * debris;
                break;

            case Collisions::swap:
                if (0.5f + 0.5f * randomOne() < 0.3f + 0.7f * debris)
                {
                    if (swaps[a] == b)
                    {
                        swaps[a] = swaps[b] = -1;
                    }
                    else
                    {
                        for (auto k : { a, b })
                            if (swaps[k] >= 0)
                                swaps[swaps[k]] = -1;

                        swaps[a] = b;
                        swaps[b] = a;
                    }
                }

                break;

            case Collisions::glitch:
                glitchLeft = std::max (1, (int) ((0.08f + 0.42f * debris) * (float) sampleRate));
                glitchClock = 0;
                break;

            case Collisions::nothing:
                break;
        }
    }

    void Gravity::fillGate (float* gate, int n)
    {
        const auto period = std::max (2, (int) (0.025 * sampleRate));

        for (int i = 0; i < n; ++i)
        {
            auto open = 1.0f;

            if (glitchLeft > 0)
            {
                open = (glitchClock % period) < period * 55 / 100 ? 1.0f : 0.0f;
                ++glitchClock;
                --glitchLeft;
            }

            gateValue += (open - gateValue) * 0.08f; // spigoli appena smussati
            gate[i] = gateValue;
        }
    }
}
