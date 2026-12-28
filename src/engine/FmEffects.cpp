#include "FmEffects.h"
#include "FmTables.h"

#include <algorithm>
#include <cmath>

namespace Fm
{
    namespace
    {
        // Un campione da una linea circolare, fra due posizioni (in linea retta)
        float readLine (const std::vector<float>& line, int write, float delay)
        {
            const auto size = (int) line.size();
            auto position = (float) write - delay;

            while (position < 0.0f)
                position += (float) size;

            const auto i = (int) position;
            const auto f = position - (float) i;
            const auto a = line[(size_t) (i % size)];
            const auto b = line[(size_t) ((i + 1) % size)];
            return a + (b - a) * f;
        }

        float onePole (float hz, double sampleRate)
        {
            return 1.0f - std::exp (-(float) twoPi * hz / (float) sampleRate);
        }

        float triangle (double phase)
        {
            const auto p = (float) (phase - std::floor (phase));
            return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
        }

        // SPACE: per ogni tipo le linee (ms, poi × SIZE), la coda (secondi), quanto si scurisce, il predelay
        struct SpaceShape
        {
            float lengths[8];
            float sizeLow, sizeHigh;   // le linee × (sizeLow … sizeHigh)
            float decayLow, decayHigh; // T60 in secondi
            float damping;             // Hz
            float preDelay;            // ms
            float diffusion;           // la misura dei diffusori
            bool moving;               // le linee si muovono appena (Cosmos)
        };

        const SpaceShape& shapeOf (SpaceType type)
        {
            static const SpaceShape shapes[] {
                { { 11.3f, 13.7f, 16.1f, 18.9f, 21.3f, 23.9f, 27.1f, 30.7f }, 0.6f, 1.4f, 0.4f, 1.6f, 6000.0f, 4.0f, 0.6f, false },
                { { 8.9f, 10.7f, 12.4f, 14.6f, 16.3f, 18.1f, 20.9f, 23.3f }, 0.8f, 1.2f, 1.0f, 4.0f, 9000.0f, 8.0f, 0.8f, false },
                { { 29.0f, 34.0f, 39.0f, 44.0f, 51.0f, 58.0f, 66.0f, 73.0f }, 0.7f, 1.3f, 1.5f, 6.0f, 5000.0f, 22.0f, 1.0f, false },
                { { 43.0f, 51.0f, 61.0f, 71.0f, 83.0f, 97.0f, 109.0f, 127.0f }, 0.8f, 1.3f, 5.0f, 20.0f, 3500.0f, 40.0f, 1.2f, true },
            };
            return shapes[std::clamp ((int) type, 0, 3)];
        }

        constexpr float diffuserLengths[] { 4.7f, 3.6f, 12.7f, 9.3f }; // ms
    }

    void Effects::prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        chorusLine.assign ((size_t) (0.05 * sampleRate) + 4, 0.0f);

        for (auto& line : delayLine)
            line.assign ((size_t) (3.0 * sampleRate) + 4, 0.0f);

        for (auto& line : spaceLine)
            line.assign ((size_t) (0.22 * sampleRate) + 4, 0.0f);

        for (auto& d : diffuser)
            d.assign ((size_t) (0.02 * sampleRate) + 4, 0.0f);

        preDelay.assign ((size_t) (0.05 * sampleRate) + 4, 0.0f);
        reset();
    }

    void Effects::reset()
    {
        for (auto* line : { &chorusLine, &delayLine[0], &delayLine[1], &preDelay })
            std::fill (line->begin(), line->end(), 0.0f);

        for (auto& line : spaceLine)
            std::fill (line.begin(), line.end(), 0.0f);

        for (auto& d : diffuser)
            std::fill (d.begin(), d.end(), 0.0f);

        for (int c = 0; c < 2; ++c)
            eraHold[c] = eraLow[c] = eraLow2[c] = delayLow[c] = delayHigh[c] = 0.0f;

        for (auto& d : spaceDamp)
            d = 0.0f;

        eraPhase = 0.0f;
        delaySamples = 0.0f;
    }

    void Effects::process (float* left, float* right, int n, const Patch& p, double bpm)
    {
        if (p.era > 0.0f)
            era (left, right, n, p.era, p.dacGrit);

        if (p.chorus != ChorusMode::off && p.chorusMix > 0.0f)
            chorus (left, right, n, p.chorus, p.chorusMix);

        if (p.delayMix > 0.0f)
            delay (left, right, n, p, bpm);

        if (p.spaceMix > 0.0f)
            space (left, right, n, p);
    }

    // ERA: tenuta più lenta, i bit "a virgola mobile", il filtro d'uscita, un poco di saturazione
    void Effects::era (float* left, float* right, int n, float amount, bool grit)
    {
        const auto hold = 1.0f - amount * (grit ? 0.5f : 0.1f);
        const auto bits = 24.0f - amount * (24.0f - (grit ? 8.0f : 12.0f));
        const auto lowestExponent = grit ? -1 : -3; // sotto qui il convertitore non scende: i suoni piani si sgranano
        const auto cutoff = onePole (20000.0f + amount * ((grit ? 7000.0f : 12000.0f) - 20000.0f), sampleRate);
        float* channels[2] { left, right };

        for (int i = 0; i < n; ++i)
        {
            eraPhase += hold;
            const auto take = eraPhase >= 1.0f;

            if (take)
                eraPhase -= 1.0f;

            for (int c = 0; c < 2; ++c)
            {
                auto& x = channels[c][i];

                if (take)
                {
                    int exponent = 0;
                    std::frexp (x, &exponent);
                    exponent = std::max (exponent, lowestExponent);
                    const auto step = std::ldexp (1.0f, exponent - (int) bits);
                    eraHold[c] = std::round (x / step) * step;
                }

                eraLow[c] += cutoff * (eraHold[c] - eraLow[c]);
                eraLow2[c] += cutoff * (eraLow[c] - eraLow2[c]);
                const auto y = eraLow2[c];
                x = y + amount * 0.3f * (std::tanh (y) - y);
            }
        }
    }

    void Effects::chorus (float* left, float* right, int n, ChorusMode mode, float mix)
    {
        const double rates[] { 0.513, 0.863 };
        const auto useOne = mode == ChorusMode::one || mode == ChorusMode::both;
        const auto useTwo = mode == ChorusMode::two || mode == ChorusMode::both;
        const auto size = (int) chorusLine.size();
        const auto base = (float) (0.0035 * sampleRate), depth = (float) (0.0018 * sampleRate);

        for (int i = 0; i < n; ++i)
        {
            chorusLine[(size_t) chorusWrite] = 0.5f * (left[i] + right[i]);

            for (int l = 0; l < 2; ++l)
            {
                chorusPhase[l] += rates[l] / sampleRate;

                if (chorusPhase[l] >= 1.0)
                    chorusPhase[l] -= 1.0;
            }

            auto lfo = 0.0f;

            if (useOne)
                lfo += triangle (chorusPhase[0]);

            if (useTwo)
                lfo += triangle (chorusPhase[1]);

            if (useOne && useTwo)
                lfo *= 0.6f;

            const auto wetLeft = readLine (chorusLine, chorusWrite, base + depth * lfo);
            const auto wetRight = readLine (chorusLine, chorusWrite, base - depth * lfo);
            left[i] = left[i] * (1.0f - 0.5f * mix) + wetLeft * 0.75f * mix;
            right[i] = right[i] * (1.0f - 0.5f * mix) + wetRight * 0.75f * mix;

            if (++chorusWrite >= size)
                chorusWrite = 0;
        }
    }

    void Effects::delay (float* left, float* right, int n, const Patch& p, double bpm)
    {
        const auto beats = delayBeats[std::clamp (p.delayTime, 0, numDelayTimes - 1)];
        const auto size = (int) delayLine[0].size();
        const auto target = std::clamp ((float) (60.0 / std::clamp (bpm, 30.0, 300.0) * beats * sampleRate), 16.0f, (float) size - 4.0f);

        if (delaySamples <= 0.0f)
            delaySamples = target;

        const auto feedback = std::clamp (p.delayFeedback, 0.0f, 0.95f);
        const auto low = onePole (1200.0f * std::exp2 (std::clamp (p.delayTone, 0.0f, 1.0f) * 4.0f), sampleRate);
        const auto high = onePole (90.0f, sampleRate);
        const auto glide = (float) (1.0 - std::exp (-1.0 / (0.05 * sampleRate))); // un cambio di tempo scivola in 50 ms

        for (int i = 0; i < n; ++i)
        {
            delaySamples += glide * (target - delaySamples);
            float taps[2], back[2];

            for (int c = 0; c < 2; ++c)
            {
                taps[c] = readLine (delayLine[c], delayWrite, delaySamples);

                // TONE e un taglio dei bassi: le ripetizioni si scuriscono e non rimbombano
                delayLow[c] += low * (taps[c] - delayLow[c]);
                delayHigh[c] += high * (delayLow[c] - delayHigh[c]);
                back[c] = (delayLow[c] - delayHigh[c]) * feedback;
            }

            if (p.delayPingPong)
            {
                delayLine[0][(size_t) delayWrite] = 0.5f * (left[i] + right[i]) + back[1];
                delayLine[1][(size_t) delayWrite] = back[0];
            }
            else
            {
                delayLine[0][(size_t) delayWrite] = left[i] + back[0];
                delayLine[1][(size_t) delayWrite] = right[i] + back[1];
            }

            left[i] += p.delayMix * taps[0];
            right[i] += p.delayMix * taps[1];

            if (++delayWrite >= size)
                delayWrite = 0;
        }
    }

    // SPACE: predelay, quattro diffusori (allpass) e otto linee con la matrice di Householder
    void Effects::space (float* left, float* right, int n, const Patch& p)
    {
        const auto& shape = shapeOf (p.space);
        const auto size = std::clamp (p.spaceSize, 0.0f, 1.0f);
        const auto scale = shape.sizeLow + (shape.sizeHigh - shape.sizeLow) * size;
        const auto decay = shape.decayLow + (shape.decayHigh - shape.decayLow) * size;
        const auto damp = onePole (shape.damping, sampleRate);
        const auto lineSize = (int) spaceLine[0].size();
        float lengths[lines], gains[lines];

        for (int l = 0; l < lines; ++l)
        {
            lengths[l] = std::min ((float) lineSize - 8.0f, shape.lengths[l] * scale * 0.001f * (float) sampleRate);
            gains[l] = std::pow (10.0f, -3.0f * lengths[l] / (decay * (float) sampleRate));
        }

        const auto pre = shape.preDelay * 0.001f * (float) sampleRate;
        const auto preSize = (int) preDelay.size();
        float diffuse[diffusers];

        for (int d = 0; d < diffusers; ++d)
            diffuse[d] = std::min ((float) diffuser[d].size() - 4.0f, diffuserLengths[d] * shape.diffusion * 0.001f * (float) sampleRate);

        for (int i = 0; i < n; ++i)
        {
            preDelay[(size_t) preWrite] = 0.5f * (left[i] + right[i]);
            auto x = readLine (preDelay, preWrite, pre);

            if (++preWrite >= preSize)
                preWrite = 0;

            // I diffusori: l'attacco si sparpaglia prima di entrare nelle linee
            for (int d = 0; d < diffusers; ++d)
            {
                auto& line = diffuser[d];
                const auto delayed = readLine (line, diffuserWrite[d], diffuse[d]);
                const auto in = x + 0.6f * delayed;
                line[(size_t) diffuserWrite[d]] = in;
                x = delayed - 0.6f * in;

                if (++diffuserWrite[d] >= (int) line.size())
                    diffuserWrite[d] = 0;
            }

            if (shape.moving)
                spacePhase += 0.3 / sampleRate;

            float out[lines], sum = 0.0f;

            for (int l = 0; l < lines; ++l)
            {
                auto length = lengths[l];

                if (shape.moving && l < 2)
                    length += (float) (0.0012 * sampleRate * std::sin (twoPi * (spacePhase + 0.25 * l)));

                const auto o = readLine (spaceLine[l], spaceWrite[l], length);
                spaceDamp[l] += damp * (o - spaceDamp[l]);
                out[l] = spaceDamp[l] * gains[l];
                sum += out[l];
            }

            auto wetLeft = 0.0f, wetRight = 0.0f;

            for (int l = 0; l < lines; ++l)
            {
                spaceLine[l][(size_t) spaceWrite[l]] = x * 0.35f + out[l] - 0.25f * sum;

                if (++spaceWrite[l] >= lineSize)
                    spaceWrite[l] = 0;

                const auto sign = (l / 2) % 2 == 0 ? 1.0f : -1.0f;
                (l % 2 == 0 ? wetLeft : wetRight) += sign * out[l];
            }

            left[i] = left[i] * (1.0f - 0.3f * p.spaceMix) + wetLeft * 0.7f * p.spaceMix;
            right[i] = right[i] * (1.0f - 0.3f * p.spaceMix) + wetRight * 0.7f * p.spaceMix;
        }
    }
}
