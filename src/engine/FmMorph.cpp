#include "FmMorph.h"

#include <algorithm>
#include <cmath>

namespace Fm
{
    namespace
    {
        float lerp (float a, float b, float t) { return a + (b - a) * t; }
        int lerpInt (int a, int b, float t) { return (int) std::lround ((float) a + (float) (b - a) * t); }

        // Quanto cambia una velocità (0…99) perché la fase duri mult volte tanto: il tempo raddoppia ogni 6,24 gradini
        float scaleRate (float rate, float mult)
        {
            return std::clamp (rate - 6.24f * std::log2 (std::max (0.01f, mult)), 0.0f, 99.0f);
        }

        bool isLinked (const Patch& p, int target, int source)
        {
            if (p.algorithm == matrixAlgorithm)
                return p.matrix[target][source] > 0.0005f;

            return algorithm (p.algorithm).links[(size_t) target][(size_t) source];
        }

        bool isCarrier (const Patch& p, int k)
        {
            if (p.algorithm == matrixAlgorithm)
                return p.out[k] > 0.0f;

            return algorithm (p.algorithm).carrier[(size_t) k];
        }

        float fixedHz (const OperatorPatch& op) { return std::pow (10.0f, (float) (op.coarse & 3) + op.fine / 100.0f); }

        void setFixedHz (OperatorPatch& op, float hz)
        {
            const auto l = std::clamp (std::log10 (std::max (1.0f, hz)), 0.0f, 3.99f);
            op.coarse = (int) std::floor (l);
            op.fine = std::clamp ((l - (float) op.coarse) * 100.0f, 0.0f, 99.0f);
        }

        float harmonicRatio (float r) { return r < 0.75f ? 0.5f : std::round (r); }
    }

    float modulationIndex (float level)
    {
        return 2.0f * (float) twoPi * stepsToGain (99.0f - level) * 0.5f * modulationTurns;
    }

    float levelForIndex (float index)
    {
        return 99.0f + 8.0f * std::log2 (std::max (1.0e-6f, index / ((float) twoPi * modulationTurns)));
    }

    float ratioOf (const OperatorPatch& op)
    {
        return (op.coarse == 0 ? 0.5f : (float) op.coarse) * (1.0f + op.fine / 100.0f);
    }

    void setRatio (OperatorPatch& op, float r)
    {
        r = std::clamp (r, 0.5f, 31.0f * 1.99f);

        if (r < 1.0f)
        {
            op.coarse = 0;
            op.fine = std::clamp ((r / 0.5f - 1.0f) * 100.0f, 0.0f, 99.0f);
            return;
        }

        op.coarse = std::clamp ((int) std::floor (r + 1.0e-4f), 1, 31);
        op.fine = std::clamp ((r / (float) op.coarse - 1.0f) * 100.0f, 0.0f, 99.0f);
    }

    void operatorGroups (const Patch& p, int groups[numOperators])
    {
        for (int k = 0; k < numOperators; ++k)
            groups[k] = ! p.op[k].on ? -1 : (isCarrier (p, k) ? 0 : -1);

        for (int k = 0; k < numOperators; ++k)
        {
            if (groups[k] == 0 || ! p.op[k].on)
                continue;

            bool feedsCarrier = false, feedsAnything = false;

            for (int t = 0; t < numOperators; ++t)
            {
                if (t == k || ! isLinked (p, t, k))
                    continue;

                feedsAnything = true;
                feedsCarrier = feedsCarrier || groups[t] == 0;
            }

            groups[k] = feedsCarrier ? 1 : (feedsAnything ? 2 : -1);
        }
    }

    Patch toMatrix (const Patch& source)
    {
        auto p = source;

        if (p.algorithm == matrixAlgorithm)
            return p;

        const auto& algo = algorithm (p.algorithm);

        for (int t = 0; t < numOperators; ++t)
        {
            for (int s = 0; s < numOperators; ++s)
                p.matrix[t][s] = s != t && algo.links[(size_t) t][(size_t) s] ? 1.0f : 0.0f;

            p.out[t] = algo.carrier[(size_t) t] ? 1.0f : 0.0f;

            // Il feedback a giro (classici 4 e 6): un collegamento all'indietro di forza simile
            const auto from = algo.feedbackSource[(size_t) t];

            if (from != t)
            {
                p.matrix[t][from] = std::min (1.0f, feedbackTurns (p.op[t].feedback) / modulationTurns);
                p.op[t].feedback = 0.0f;
            }
        }

        p.algorithm = matrixAlgorithm;
        return p;
    }

    Patch morph (const Patch& sourceA, const Patch& sourceB, float t, bool harmonic)
    {
        t = std::clamp (t, 0.0f, 1.0f);

        if (t <= 0.0f && ! harmonic)
            return sourceA;

        if (t >= 1.0f && ! harmonic)
            return sourceB;

        const auto sameRouting = sourceA.algorithm == sourceB.algorithm && sourceA.algorithm != matrixAlgorithm;
        const auto a = sameRouting ? sourceA : toMatrix (sourceA);
        const auto b = sameRouting ? sourceB : toMatrix (sourceB);
        auto r = a;

        for (int k = 0; k < numOperators; ++k)
        {
            const auto& oa = a.op[k];
            const auto& ob = b.op[k];
            auto& o = r.op[k];

            // Un operatore spento da una parte entra (o esce) col livello che sale da zero
            o.on = oa.on || ob.on;
            o.level = lerp (oa.on ? oa.level : 0.0f, ob.on ? ob.level : 0.0f, t);

            if (oa.fixed == ob.fixed)
            {
                if (oa.fixed)
                {
                    setFixedHz (o, std::exp (lerp (std::log (fixedHz (oa)), std::log (fixedHz (ob)), t)));
                }
                else
                {
                    auto ratio = std::exp (lerp (std::log (ratioOf (oa)), std::log (ratioOf (ob)), t));
                    setRatio (o, harmonic ? harmonicRatio (ratio) : ratio);
                }
            }
            else
            {
                const auto& near = t < 0.5f ? oa : ob;
                o.fixed = near.fixed;
                o.coarse = near.coarse;
                o.fine = near.fine;
            }

            o.detune = lerp (oa.detune, ob.detune, t);
            o.feedback = lerp (oa.feedback, ob.feedback, t);
            o.velocity = lerpInt (oa.velocity, ob.velocity, t);
            o.ampMod = lerpInt (oa.ampMod, ob.ampMod, t);
            o.rateScale = lerpInt (oa.rateScale, ob.rateScale, t);
            o.breakPoint = lerpInt (oa.breakPoint, ob.breakPoint, t);
            o.leftDepth = lerp (oa.leftDepth, ob.leftDepth, t);
            o.rightDepth = lerp (oa.rightDepth, ob.rightDepth, t);
            o.leftCurve = t < 0.5f ? oa.leftCurve : ob.leftCurve;
            o.rightCurve = t < 0.5f ? oa.rightCurve : ob.rightCurve;

            for (int i = 0; i < 4; ++i)
            {
                o.rates[i] = lerp (oa.rates[i], ob.rates[i], t);
                o.levels[i] = lerp (oa.levels[i], ob.levels[i], t);
            }

            // Le forme d'onda diverse sfumano una nell'altra
            o.wave = oa.wave;
            o.wave2 = ob.wave;
            o.waveMix = oa.wave == ob.wave ? 0.0f : t;
        }

        if (! sameRouting)
        {
            for (int tg = 0; tg < numOperators; ++tg)
            {
                for (int s = 0; s < numOperators; ++s)
                    r.matrix[tg][s] = lerp (a.matrix[tg][s], b.matrix[tg][s], t);

                r.out[tg] = lerp (a.out[tg], b.out[tg], t);
            }
        }

        r.lfoWave = t < 0.5f ? a.lfoWave : b.lfoWave;
        r.lfoSpeed = lerp (a.lfoSpeed, b.lfoSpeed, t);
        r.lfoDelay = lerp (a.lfoDelay, b.lfoDelay, t);
        r.lfoPitchDepth = lerp (a.lfoPitchDepth, b.lfoPitchDepth, t);
        r.lfoAmpDepth = lerp (a.lfoAmpDepth, b.lfoAmpDepth, t);
        r.lfoPitchSens = lerpInt (a.lfoPitchSens, b.lfoPitchSens, t);
        r.wheelPitchDepth = lerp (a.wheelPitchDepth, b.wheelPitchDepth, t);

        for (int i = 0; i < 4; ++i)
        {
            r.pitchRates[i] = lerp (a.pitchRates[i], b.pitchRates[i], t);
            r.pitchLevels[i] = lerp (a.pitchLevels[i], b.pitchLevels[i], t);
        }

        morphEffects (r, b, t);
        r.volumeDb = lerp (a.volumeDb, b.volumeDb, t);
        return r;
    }

    void morphEffects (Patch& r, const Patch& b, float t)
    {
        const auto a = r;
        r.era = lerp (a.era, b.era, t);
        r.cartridgeRot = lerp (a.cartridgeRot, b.cartridgeRot, t);
        r.dacGrit = t < 0.5f ? a.dacGrit : b.dacGrit;
        r.keyClick = t < 0.5f ? a.keyClick : b.keyClick;

        // Il filtro: se uno dei due è spento, è come un filtro tutto aperto dello stesso tipo dell'altro
        const auto modeA = a.filterMode == FilterMode::off ? b.filterMode : a.filterMode;
        const auto modeB = b.filterMode == FilterMode::off ? a.filterMode : b.filterMode;
        const auto open = [] (FilterMode m) { return m == FilterMode::highpass ? 20.0f : 20000.0f; };
        const auto cutoffA = a.filterMode == FilterMode::off ? open (modeA) : a.filterCutoff;
        const auto cutoffB = b.filterMode == FilterMode::off ? open (modeB) : b.filterCutoff;
        r.filterMode = t < 0.5f ? modeA : modeB;
        r.filterCutoff = std::exp (lerp (std::log (std::max (20.0f, cutoffA)), std::log (std::max (20.0f, cutoffB)), t));
        r.filterResonance = lerp (a.filterResonance, b.filterResonance, t);
        r.filterEnvelope = lerp (a.filterEnvelope, b.filterEnvelope, t);
        r.filterKey = lerp (a.filterKey, b.filterKey, t);

        r.chorus = t < 0.5f ? (a.chorus == ChorusMode::off ? b.chorus : a.chorus) : (b.chorus == ChorusMode::off ? a.chorus : b.chorus);
        r.chorusMix = lerp (a.chorus == ChorusMode::off ? 0.0f : a.chorusMix, b.chorus == ChorusMode::off ? 0.0f : b.chorusMix, t);
        r.delayMix = lerp (a.delayMix, b.delayMix, t);
        r.delayTime = t < 0.5f ? a.delayTime : b.delayTime;
        r.delayFeedback = lerp (a.delayFeedback, b.delayFeedback, t);
        r.delayPingPong = t < 0.5f ? a.delayPingPong : b.delayPingPong;
        r.delayTone = lerp (a.delayTone, b.delayTone, t);
        r.space = t < 0.5f ? a.space : b.space;
        r.spaceMix = lerp (a.spaceMix, b.spaceMix, t);
        r.spaceSize = lerp (a.spaceSize, b.spaceSize, t);

        r.orbitSpeed = t < 0.5f ? a.orbitSpeed : b.orbitSpeed;
        r.orbitSync = t < 0.5f ? a.orbitSync : b.orbitSync;
        r.orbitPull = lerp (a.orbitPull, b.orbitPull, t);
        r.orbitChaos = lerp (a.orbitChaos, b.orbitChaos, t);
        r.orbitSpread = lerp (a.orbitSpread, b.orbitSpread, t);
        r.orbitFreeze = t < 0.5f ? a.orbitFreeze : b.orbitFreeze;
        r.slingshot = t < 0.5f ? a.slingshot : b.slingshot;
        r.collisions = t < 0.5f ? a.collisions : b.collisions;
        r.debris = lerp (a.debris, b.debris, t);
        r.audioPlanet = t < 0.5f ? a.audioPlanet : b.audioPlanet;
        r.audioInput = lerp (a.audioInput, b.audioInput, t);
        r.audioFollow = lerp (a.audioFollow, b.audioFollow, t);

        r.tuning = t < 0.5f ? a.tuning : b.tuning;
        r.tuningRoot = t < 0.5f ? a.tuningRoot : b.tuningRoot;
        r.drift = lerp (a.drift, b.drift, t);
        r.stretch = lerp (a.stretch, b.stretch, t);
        r.shift = lerp (a.shift, b.shift, t);
        r.fold = lerp (a.fold, b.fold, t);
        r.stepsTarget = t < 0.5f ? a.stepsTarget : b.stepsTarget;
        r.stepsRate = t < 0.5f ? a.stepsRate : b.stepsRate;
        r.stepsLength = t < 0.5f ? a.stepsLength : b.stepsLength;
        r.stepsDepth = lerp (a.stepsDepth, b.stepsDepth, t);
        r.stepsGlide = lerp (a.stepsGlide, b.stepsGlide, t);

        for (int i = 0; i < numSteps; ++i)
            r.steps[i] = lerp (a.steps[i], b.steps[i], t);
    }

    bool Simple::isNeutral() const
    {
        const Simple n;
        return ratioA == n.ratioA && ratioB == n.ratioB && ratioC == n.ratioC && harmonics == 0.0f && ! zeroSnap && detune == 0.0f
            && feedback == 0.0f && blend == 0.0f && modAttack[0] == 1.0f && modAttack[1] == 1.0f && modDecay[0] == 1.0f && modDecay[1] == 1.0f
            && modEnd[0] == 0.0f && modEnd[1] == 0.0f && ampAttack == 1.0f && ampDecay == 1.0f && ampRelease == 1.0f && ampSustain == 0.0f
            && ampVelocity == 0.0f;
    }

    void applySimple (Patch& p, const Simple& s)
    {
        if (s.isNeutral())
            return;

        int groups[numOperators];
        operatorGroups (p, groups);
        int carriers[numOperators], carrierCount = 0;

        for (int k = 0; k < numOperators; ++k)
        {
            auto& op = p.op[k];
            const auto g = groups[k];

            if (g < 0)
                continue;

            if (g == 0)
            {
                carriers[carrierCount++] = k;

                if (! op.fixed)
                    setRatio (op, ratioOf (op) * s.ratioA);

                op.rates[0] = scaleRate (op.rates[0], s.ampAttack);
                op.rates[1] = scaleRate (op.rates[1], s.ampDecay);
                op.rates[2] = scaleRate (op.rates[2], s.ampDecay);
                op.rates[3] = scaleRate (op.rates[3], s.ampRelease);
                op.levels[2] = std::clamp (op.levels[2] + s.ampSustain, 0.0f, 99.0f);
                op.velocity = std::clamp ((int) std::lround ((float) op.velocity + s.ampVelocity), 0, 7);
                continue;
            }

            // I modulatori: rapporto del loro gruppo, HARMONICS sul livello, il loro inviluppo (MOD ENV A o B)
            const auto e = g - 1;

            if (! op.fixed)
                setRatio (op, ratioOf (op) * (g == 1 ? s.ratioB : s.ratioC));

            op.level = std::clamp (op.level + s.harmonics, 0.0f, 99.0f);

            if (s.zeroSnap && g == 1)
            {
                // L'indice si ferma sullo zero di Bessel più vicino: il portante sparisce, restano le bande
                const auto index = modulationIndex (op.level);
                auto best = besselZeros[0];

                for (auto z : besselZeros)
                    if (std::abs (z - index) < std::abs (best - index))
                        best = z;

                if (index > 1.2f)
                    op.level = std::clamp (levelForIndex (best), 0.0f, 99.0f);
            }

            op.rates[0] = scaleRate (op.rates[0], s.modAttack[e]);
            op.rates[1] = scaleRate (op.rates[1], s.modDecay[e]);
            op.rates[2] = scaleRate (op.rates[2], s.modDecay[e]);
            op.levels[2] = std::clamp (op.levels[2] + s.modEnd[e], 0.0f, 99.0f);
        }

        // DETUNE: i portanti si aprono a ventaglio, da -25 a +25 centesimi
        if (s.detune > 0.0f && carrierCount > 1)
            for (int i = 0; i < carrierCount; ++i)
                p.op[carriers[i]].detune += s.detune * 26.0f * (-1.0f + 2.0f * (float) i / (float) (carrierCount - 1));

        // BLEND: la prima metà dei portanti contro la seconda (fino a -30 dB)
        if (s.blend != 0.0f && carrierCount > 1)
        {
            for (int i = 0; i < carrierCount; ++i)
            {
                auto& op = p.op[carriers[i]];
                const auto firstHalf = i < (carrierCount + 1) / 2;
                const auto cut = firstHalf ? std::max (0.0f, s.blend) : std::max (0.0f, -s.blend);
                op.level = std::clamp (op.level - cut * 40.0f, 0.0f, 99.0f);
            }
        }

        // FEEDBACK: sugli operatori che lo hanno già, o su quello dell'algoritmo
        if (s.feedback != 0.0f)
        {
            bool any = false;

            for (auto& op : p.op)
                if (op.on && op.feedback > 0.0f)
                {
                    op.feedback = std::clamp (op.feedback + s.feedback, 0.0f, 7.0f);
                    any = true;
                }

            if (! any)
            {
                auto target = p.algorithm == matrixAlgorithm ? -1 : algorithm (p.algorithm).feedbackOp;

                for (int k = numOperators - 1; k >= 0 && target < 0; --k)
                    if (groups[k] > 0)
                        target = k;

                if (target >= 0)
                    p.op[target].feedback = std::clamp (p.op[target].feedback + s.feedback, 0.0f, 7.0f);
            }
        }
    }
}
