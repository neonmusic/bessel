#include "FmEngine.h"

#include <algorithm>
#include <cmath>

namespace Fm
{
    namespace
    {
        // La forza del tasto in passi (come i synth FM classici: + 5 dB al massimo, giù fino a -78 dB con la
        // sensibilità 7)
        float velocitySteps (int velocity, int sensitivity)
        {
            const auto curve = 254.0f * std::pow (std::clamp (velocity, 1, 127) / 127.0f, 0.35f);
            return (float) sensitivity * (curve - 239.0f) / 16.0f;
        }

        float keyScaleSteps (const OperatorPatch& op, int note)
        {
            const auto offset = note - op.breakPoint - 17;

            if (offset >= 0)
                return Fm::keyScaleSteps ((offset + 1) / 3, op.rightDepth, op.rightCurve);

            return Fm::keyScaleSteps (-(offset - 1) / 3, op.leftDepth, op.leftCurve);
        }

        int rateBoostFor (int note, int sensitivity)
        {
            const auto x = std::clamp (note / 3 - 7, 0, 31);
            return (sensitivity * x) >> 3;
        }

        // La velocità dell'LFO (0…99) in Hz: da 0,06 Hz a circa 50 Hz, la tabella misurata su un DX7 vero (dal progetto
        // Dexed, GPL); fra un gradino e l'altro (MORPH) in linea retta
        double lfoHz (float speed)
        {
            static constexpr double table[100] {
                0.062541, 0.125031, 0.312393, 0.437120, 0.624610, 0.750694, 0.936330, 1.125302, 1.249609, 1.436782,
                1.560915, 1.752081, 1.875117, 2.062494, 2.247191, 2.374451, 2.560492, 2.686728, 2.873976, 2.998950,
                3.188013, 3.369840, 3.500175, 3.682224, 3.812065, 4.000800, 4.186202, 4.310716, 4.501260, 4.623209,
                4.814636, 4.930480, 5.121901, 5.315191, 5.434783, 5.617346, 5.750431, 5.946717, 6.062811, 6.248438,
                6.431695, 6.564264, 6.749460, 6.868132, 7.052186, 7.250580, 7.375719, 7.556294, 7.687577, 7.877738,
                7.993605, 8.181967, 8.372405, 8.504848, 8.685079, 8.810573, 8.986341, 9.122423, 9.300595, 9.500285,
                9.607994, 9.798158, 9.950249, 10.117361, 11.251125, 11.384335, 12.562814, 13.676149, 13.904338, 15.092062,
                16.366612, 16.638935, 17.869907, 19.193858, 19.425019, 20.833333, 21.034918, 22.502250, 24.003841, 24.260068,
                25.746653, 27.173913, 27.578599, 29.052876, 30.693677, 31.191516, 32.658393, 34.317090, 34.674064, 36.416606,
                38.197097, 38.550501, 40.387722, 40.749796, 42.625746, 44.326241, 44.883303, 46.772685, 48.590865, 49.261084 };

            const auto x = std::clamp ((double) speed, 0.0, 99.0);
            const auto i = std::min (98, (int) x);
            // Dexed moltiplica la tabella per 4437500000 / 2^32
            return (table[i] + (table[i + 1] - table[i]) * (x - i)) * 1.0331757;
        }

        // Il ritardo dell'LFO (0…99) in secondi (0 = subito, 99 = più di 5 secondi)
        float lfoDelaySeconds (float delay)
        {
            if (delay <= 0.0f)
                return 0.0f;

            const auto a = 99.0f - delay;
            const auto rate = (16.0f + std::fmod (a, 16.0f)) * std::exp2 (1.0f + std::floor (a / 16.0f));
            return (float) (4294967296.0 / (32837.0 * rate) * 64.0 / 49096.0);
        }

        constexpr float pitchSensitivity[8] { 0.0f, 10.0f / 255, 20.0f / 255, 33.0f / 255, 55.0f / 255, 92.0f / 255, 153.0f / 255, 1.0f };
        constexpr float ampSensitivity[4] { 0.0f, 66.0f / 255, 109.0f / 255, 1.0f };
    }

    void Engine::prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        clickLength = std::max (8, (int) (0.0015 * sampleRate));
        gravity.prepare (sampleRate);

        for (auto& v : voices)
            for (auto& e : v.envelopes)
                e.prepare (sampleRate);

        reset();
    }

    void Engine::reset()
    {
        for (auto& v : voices)
        {
            v = Voice {};

            for (auto& e : v.envelopes)
                e.prepare (sampleRate);
        }

        heldCount = 0;
        sustainDown = false;
        gravity.reset();
        follower = 0.0f;
        freeBeats = 0.0;
        stepValue = 0.0f;
        lfoPhase = 0.0;
        controlLeft = 0;
        ++version;
    }

    void Engine::setPatch (const Patch& patch)
    {
        setSounds (patch, nullptr, Simple {}, MorphSettings {});
    }

    void Engine::setSounds (const Patch& a, const Patch* b, const Simple& newSimple, const MorphSettings& newMorph)
    {
        soundA = a;
        soundA.voices = std::clamp (soundA.voices, 1, maxVoices);
        hasB = b != nullptr;

        if (hasB)
            soundB = *b;

        simple = newSimple;
        morphSettings = newMorph;
        shared = soundA;
        applySimple (shared, simple);
        const auto t = hasB ? std::clamp (morphSettings.amount, 0.0f, 1.0f) : 0.0f;
        gravityPatch = shared;

        if (hasB)
            morphEffects (gravityPatch, soundB, t);

        lfoSpeed = soundA.lfoSpeed + (hasB ? (soundB.lfoSpeed - soundA.lfoSpeed) * t : 0.0f);
        lfoWave = hasB && t >= 0.5f ? soundB.lfoWave : soundA.lfoWave;
        ++version;
    }

    // Il punto fra A e B di una voce: la manopola, più ruota, velocity, LFO e il viaggio dall'attacco
    float Engine::morphFor (const Voice& v) const
    {
        if (! hasB)
            return 0.0f;

        const auto& m = morphSettings;
        auto t = m.amount + wheel * m.wheel + (float) v.velocity / 127.0f * m.velocity + lfoOut * m.lfo * 0.5f;

        if (m.time > 0.0f)
            t += std::min (1.0f, v.lfoDelayElapsed / m.time);

        return std::clamp (t, 0.0f, 1.0f);
    }

    void Engine::updateSound (Voice& v, bool force)
    {
        const auto m = morphFor (v);

        if (! force && v.version == version && std::abs (m - v.morphValue) < 0.002f)
            return;

        if (hasB)
        {
            v.patch = morph (soundA, soundB, m, morphSettings.harmonic);
            applySimple (v.patch, simple);
        }
        else
        {
            v.patch = shared;
        }

        applyRot (v);
        buildRouting (v.patch, v.routing);
        v.morphValue = m;
        v.version = version;
        setupOperators (v);
    }

    // CARTRIDGE ROT: gli scarti di questa nota sopra il suono (livelli, velocità, intonazione)
    void Engine::applyRot (Voice& v) const
    {
        const auto amount = v.patch.cartridgeRot;

        if (amount <= 0.0f)
            return;

        for (int k = 0; k < numOperators; ++k)
        {
            auto& op = v.patch.op[k];

            if (op.level > 0.0f)
                op.level = std::clamp (op.level + v.rotLevel[k] * amount * 6.0f, 0.0f, 99.0f);

            for (auto& r : op.rates)
                r = std::clamp (r + v.rotRate[k] * amount * 10.0f, 0.0f, 99.0f);

            op.detune += v.rotTune[k] * amount * 4.0f + v.rotPitch * amount * 8.0f;
        }
    }

    void Engine::buildRouting (const Patch& current, Routing& routing)
    {
        Routing r;
        const auto& algo = algorithm (current.algorithm);
        const auto matrix = current.algorithm == matrixAlgorithm;
        int carriers = 0;

        for (int target = 0; target < numOperators; ++target)
        {
            for (int source = 0; source < numOperators; ++source)
            {
                if (source == target || ! current.op[source].on)
                    continue;

                const auto amount = matrix ? current.matrix[target][source] : (algo.links[(size_t) target][(size_t) source] ? 1.0f : 0.0f);

                if (amount > 0.0005f)
                {
                    const auto n = r.sourceCount[target]++;
                    r.sources[target][n] = source;
                    r.amounts[target][n] = amount * modulationTurns;
                }
            }

            r.carrierGain[target] = current.op[target].on ? (matrix ? current.out[target] : (algo.carrier[(size_t) target] ? 1.0f : 0.0f)) : 0.0f;
            r.feedbackSource[target] = algo.feedbackSource[(size_t) target];
            r.feedbackTurns[target] = feedbackTurns (current.op[target].feedback);

            if (r.carrierGain[target] > 0.0f && current.op[target].level > 0.0f)
                ++carriers;
        }

        // AUDIO PLANET: l'8 è l'audio che entra. Se non modula nessuno che si sente (i CLASSIC: 8 > 7 col 7 muto), va
        // sui portanti
        if (current.audioPlanet)
        {
            auto heard = false;

            for (int t = 0; t < numOperators; ++t)
                for (int j = 0; j < r.sourceCount[t]; ++j)
                    if (r.sources[t][j] == 7 && current.op[t].on && current.op[t].level > 0.0f)
                        heard = true;

            if (! heard)
                for (int t = 0; t < numOperators - 1; ++t)
                    if (r.carrierGain[t] > 0.0f && current.op[t].level > 0.0f)
                    {
                        const auto n = r.sourceCount[t]++;
                        r.sources[t][n] = 7;
                        r.amounts[t][n] = modulationTurns;
                    }
        }

        // Più portanti, ognuno un po' più piano: la somma resta in un volume simile (una nota sola a -12 dB, così un
        // accordo di quattro note resta sotto il massimo)
        r.outputScale = 0.25f / std::pow ((float) std::max (1, carriers), 0.75f);
        routing = r;
    }

    float Engine::noteFrequency (int note) const
    {
        const auto semitones = tunedPitch (note + soundA.transpose) - 69.0f + bend * soundA.bendRange;
        return 440.0f * std::exp2 (semitones / 12.0f);
    }

    // TUNING: la nota Do (+ la radice) resta dov'è; le scale a 12 note spostano i tasti di qualche centesimo, quelle con
    // più o meno note per ottava (gamelan, 19 note, quarti di tono, armonici) mettono un grado su ogni tasto, di fila
    float Engine::tunedPitch (int note) const
    {
        return Fm::tunedPitch (gravityPatch, note);
    }

    float tunedPitch (const Patch& p, int note)
    {
        if (p.tuning == Tuning::equal)
            return (float) note;

        static const float just[] { 0.0f, 111.73f, 203.91f, 315.64f, 386.31f, 498.04f, 590.22f, 701.96f, 813.69f, 884.36f, 1017.6f, 1088.27f };
        static const float pythagorean[] { 0.0f, 90.22f, 203.91f, 294.13f, 407.82f, 498.04f, 588.27f, 701.96f, 792.18f, 905.87f, 996.09f, 1109.78f };
        static const float meantone[] { 0.0f, 76.05f, 193.16f, 310.26f, 386.31f, 503.42f, 579.47f, 696.58f, 772.63f, 889.74f, 1006.84f, 1082.89f };
        static const float pelog[] { 0.0f, 120.0f, 270.0f, 540.0f, 670.0f, 785.0f, 950.0f };
        static const float slendro[] { 0.0f, 231.0f, 474.0f, 717.0f, 955.0f };

        const auto anchor = 60 + std::clamp (p.tuningRoot, 0, 11);
        const auto offset = note - anchor;
        auto degreeCents = [offset] (const float* table, int size)
        {
            const auto degree = ((offset % size) + size) % size;
            const auto octaves = (offset - degree) / size;
            return (float) octaves * 1200.0f + table[degree];
        };

        float cents = 0.0f;

        switch (p.tuning)
        {
            case Tuning::just:        cents = degreeCents (just, 12); break;
            case Tuning::pythagorean: cents = degreeCents (pythagorean, 12); break;
            case Tuning::meantone:    cents = degreeCents (meantone, 12); break;
            case Tuning::pelog:       cents = degreeCents (pelog, 7); break;
            case Tuning::slendro:     cents = degreeCents (slendro, 5); break;
            case Tuning::nineteen:    cents = (float) offset * 1200.0f / 19.0f; break;
            case Tuning::quarter:     cents = (float) offset * 50.0f; break;
            case Tuning::harmonic:
            {
                // Gli armonici dall'8 al 15, poi si ricomincia un'ottava sopra
                const auto degree = ((offset % 8) + 8) % 8;
                cents = (float) ((offset - degree) / 8) * 1200.0f + 1200.0f * std::log2 ((8.0f + (float) degree) / 8.0f);
                break;
            }
            case Tuning::equal:
            case Tuning::count:       cents = (float) offset * 100.0f; break;
        }

        return (float) anchor + cents / 100.0f;
    }

    // STEPS: il passo di adesso (a tempo con la canzone, o coi battiti contati da sé), con GLIDE verso il nuovo valore
    void Engine::advanceSteps (int samples)
    {
        const auto& p = gravityPatch;

        if (p.stepsDepth <= 0.0f)
        {
            stepValue = 0.0f;
            stepPlaying.store (-1, std::memory_order_relaxed);
            return;
        }

        const auto beatsPerStep = (double) stepBeats[std::clamp (p.stepsRate, 0, numStepRates - 1)];
        const auto length = std::clamp (p.stepsLength, 1, numSteps);

        if (! playing)
            freeBeats += samples / sampleRate * tempo / 60.0;

        const auto beats = playing ? songPosition : freeBeats;
        const auto position = beats / beatsPerStep;
        const auto index = (int) ((((long long) std::floor (position)) % length + length) % length);
        const auto previous = (index + length - 1) % length;
        const auto into = (float) (position - std::floor (position));
        const auto glide = std::clamp (p.stepsGlide, 0.0f, 1.0f);
        const auto travel = glide <= 0.0f ? 1.0f : std::min (1.0f, into / glide);
        stepValue = p.steps[previous] + (p.steps[index] - p.steps[previous]) * travel;
        stepPlaying.store (index, std::memory_order_relaxed);
    }

    void Engine::setupOperators (Voice& v)
    {
        for (int k = 0; k < numOperators; ++k)
        {
            const auto& op = v.patch.op[k];
            auto steps = levelSteps (op.level) + keyScaleSteps (op, v.note);
            steps = std::min (127.0f, steps) + velocitySteps (v.velocity, op.velocity);
            v.outSteps[k] = steps;
            v.envelopes[k].setup (op.rates, op.levels, steps, rateBoostFor (v.note, op.rateScale));
        }

        v.pitchEnvelope.setup (v.patch.pitchRates, v.patch.pitchLevels);
    }

    void Engine::startVoice (Voice& v, int note, int velocity, bool fresh)
    {
        // Ripresa senza ripartire da zero: le fasi si azzerano solo se la voce è già quasi muta (niente click)
        auto quiet = true;

        for (int k = 0; k < numOperators; ++k)
            if (v.envelopes[k].total() > 40.0f)
                quiet = false;

        v.note = note;
        v.velocity = velocity;
        v.active = true;
        v.keyDown = true;
        v.sustained = false;
        v.age = ++clock;
        v.lfoDelayElapsed = 0.0f;
        v.fadeLeft = 0;
        v.pendingNote = -1;

        // CARTRIDGE ROT: gli scarti di questa nota (sempre scelti, contano solo se la manopola è su)
        auto randomOne = [this]
        {
            rotRandom = rotRandom * 1664525u + 1013904223u;
            return (float) (rotRandom >> 8) / 8388608.0f - 1.0f;
        };

        for (int k = 0; k < numOperators; ++k)
        {
            v.rotLevel[k] = randomOne();
            v.rotRate[k] = randomOne();
            v.rotTune[k] = randomOne();
        }

        v.rotPitch = randomOne();

        if (fresh)
            for (int i = 0; i < 2; ++i)
                v.ic1[i] = v.ic2[i] = 0.0f;

        for (int k = 0; k < numOperators; ++k)
        {
            if (fresh)
            {
                v.envelopes[k].reset();
                v.gain[k] = v.gainStep[k] = 0.0f;
                v.out[k] = v.previous[k] = 0.0f;
            }

            if ((fresh || quiet) && soundA.oscSync)
                v.phase[k] = 0.0;
        }

        if (soundA.lfoSync)
            lfoPhase = 0.0;

        updateSound (v, true);
        morphPosition.store (v.morphValue, std::memory_order_relaxed);

        for (auto& e : v.envelopes)
            e.keyDown();

        v.pitchEnvelope.start();

        // SLINGSHOT: più forte il tasto, più lontano vanno i pianeti
        v.sling = v.patch.slingshot ? 26.0f * std::clamp (((float) velocity - 50.0f) / 77.0f, 0.0f, 1.0f) : 0.0f;

        if (v.patch.keyClick)
        {
            v.clickLeft = clickLength;
            v.clickGain = 0.1f * (0.35f + 0.65f * (float) velocity / 127.0f);
        }

        control (v, 0);
    }

    void Engine::releaseVoice (Voice& v)
    {
        v.keyDown = false;
        v.sustained = false;

        for (auto& e : v.envelopes)
            e.keyUp();

        v.pitchEnvelope.keyUp();
    }

    void Engine::noteOn (int note, int velocity)
    {
        if (velocity <= 0)
        {
            noteOff (note);
            return;
        }

        if (soundA.mono)
        {
            // Mono: l'ultima nota vince; con un tasto già giù la nota cambia senza ripartire (legato)
            if (heldCount < (int) held.size())
                held[(size_t) heldCount++] = note;

            auto& v = voices[0];

            if (v.active && v.keyDown)
            {
                v.note = note;
                setupOperators (v);
                control (v, 0);
                return;
            }

            startVoice (v, note, velocity, ! v.active);
            return;
        }

        const auto limit = soundA.voices;

        // La stessa nota che suona ancora: riparte nella stessa voce
        for (int i = 0; i < limit; ++i)
            if (voices[(size_t) i].active && voices[(size_t) i].note == note && voices[(size_t) i].fadeLeft == 0)
                return startVoice (voices[(size_t) i], note, velocity, false);

        for (int i = 0; i < limit; ++i)
            if (! voices[(size_t) i].active)
                return startVoice (voices[(size_t) i], note, velocity, true);

        // Tutte occupate: si ruba quella rilasciata più piano, o la più vecchia
        Voice* steal = nullptr;
        auto quietest = 1.0e9f;

        for (int i = 0; i < limit; ++i)
        {
            auto& v = voices[(size_t) i];

            if (v.keyDown || v.sustained || v.fadeLeft > 0)
                continue;

            float loudest = 0.0f;

            for (int k = 0; k < numOperators; ++k)
                if (v.routing.carrierGain[k] > 0.0f)
                    loudest = std::max (loudest, v.envelopes[k].total());

            if (loudest < quietest)
            {
                quietest = loudest;
                steal = &v;
            }
        }

        if (steal == nullptr)
        {
            for (int i = 0; i < limit; ++i)
                if (voices[(size_t) i].fadeLeft == 0 && (steal == nullptr || voices[(size_t) i].age < steal->age))
                    steal = &voices[(size_t) i];
        }

        if (steal == nullptr)
            steal = &voices[0];

        // Scende a zero in un attimo, poi parte la nota nuova
        steal->fadeLeft = fadeLength;
        steal->pendingNote = note;
        steal->pendingVelocity = velocity;
        steal->keyDown = false;
    }

    void Engine::noteOff (int note)
    {
        if (soundA.mono)
        {
            for (int i = 0; i < heldCount; ++i)
            {
                if (held[(size_t) i] == note)
                {
                    for (int j = i; j < heldCount - 1; ++j)
                        held[(size_t) j] = held[(size_t) j + 1];

                    --heldCount;
                    break;
                }
            }

            auto& v = voices[0];

            if (! v.active || v.note != note)
                return;

            if (heldCount > 0)
            {
                // Torna alla nota tenuta di prima, sempre legato
                v.note = held[(size_t) heldCount - 1];
                setupOperators (v);
                control (v, 0);
                return;
            }

            if (sustainDown)
            {
                v.keyDown = false;
                v.sustained = true;
            }
            else
            {
                releaseVoice (v);
            }

            return;
        }

        for (auto& v : voices)
        {
            if (v.pendingNote == note)
                v.pendingNote = -2 - note; // partirà e si rilascerà subito

            if (! v.active || v.note != note || ! v.keyDown)
                continue;

            if (sustainDown)
            {
                v.keyDown = false;
                v.sustained = true;
            }
            else
            {
                releaseVoice (v);
            }
        }
    }

    void Engine::setSustain (bool down)
    {
        sustainDown = down;

        if (! down)
            for (auto& v : voices)
                if (v.active && v.sustained)
                    releaseVoice (v);
    }

    void Engine::allNotesOff()
    {
        heldCount = 0;

        for (auto& v : voices)
        {
            if (v.active)
                releaseVoice (v);

            if (v.pendingNote != -1)
                v.pendingNote = -1;
        }
    }

    void Engine::allSoundOff()
    {
        heldCount = 0;

        for (auto& v : voices)
        {
            v.active = false;
            v.fadeLeft = 0;
            v.pendingNote = -1;

            for (auto& e : v.envelopes)
                e.reset();
        }
    }

    int Engine::activeVoices() const
    {
        return (int) std::count_if (voices.begin(), voices.end(), [] (const Voice& v) { return v.active; });
    }

    void Engine::advanceLfo (int samples)
    {
        lfoPhase += lfoHz (lfoSpeed) * samples / sampleRate;

        if (lfoPhase >= 1.0)
        {
            lfoPhase -= std::floor (lfoPhase);
            lfoRandom = lfoRandom * 1664525u + 1013904223u;
            lfoHold = (float) (lfoRandom >> 8) / 8388608.0f - 1.0f;
        }

        const auto p = (float) lfoPhase;

        switch (lfoWave)
        {
            case LfoWave::triangle:   lfoOut = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
            case LfoWave::sawDown:    lfoOut = 1.0f - 2.0f * p; break;
            case LfoWave::sawUp:      lfoOut = 2.0f * p - 1.0f; break;
            case LfoWave::square:     lfoOut = p < 0.5f ? 1.0f : -1.0f; break;
            case LfoWave::sine:       lfoOut = SineTable::get().lookup (p); break;
            case LfoWave::sampleHold: lfoOut = lfoHold; break;
        }

        lfoValue.store (lfoOut, std::memory_order_relaxed);
    }

    // Ogni 16 campioni: intonazione (pitch bend, LFO), inviluppi e il volume di arrivo di ogni operatore
    void Engine::control (Voice& v, int samples)
    {
        const auto seconds = (float) (samples / sampleRate);
        v.lfoDelayElapsed += seconds;
        updateSound (v, false);
        const auto& current = v.patch;
        const auto& routing = v.routing;

        // L'LFO entra dopo il suo ritardo, in dissolvenza
        const auto delay = lfoDelaySeconds (current.lfoDelay);
        const auto fadeIn = delay <= 0.0f ? 1.0f : std::clamp ((v.lfoDelayElapsed - delay) / delay, 0.0f, 1.0f);

        const auto pitchDepth = std::min (1.0f, current.lfoPitchDepth / 99.0f + wheel * current.wheelPitchDepth / 99.0f);
        const auto lfoSemitones = lfoOut * pitchDepth * pitchSensitivity[std::clamp (current.lfoPitchSens, 0, 7)] * 12.0f * fadeIn;
        const auto pitchOctaves = v.pitchEnvelope.advance (samples, sampleRate);
        const auto baseHz = noteFrequency (v.note);

        // DRIFT: ogni nota va per conto suo, piano (fino a ±15 centesimi)
        v.driftClock += seconds;

        if (v.driftClock > 0.7f)
        {
            v.driftClock = 0.0f;
            rotRandom = rotRandom * 1664525u + 1013904223u;
            v.driftTarget = (float) (rotRandom >> 8) / 8388608.0f - 1.0f;
        }

        v.driftNow += (v.driftTarget - v.driftNow) * std::min (1.0f, seconds * 1.5f);
        const auto driftSemitones = gravityPatch.drift * 0.15f * v.driftNow;

        // STEPS: quanto si muove questo pezzo (0 = niente)
        const auto& global = gravityPatch;
        const auto stepAmount = stepValue * std::clamp (global.stepsDepth, 0.0f, 1.0f);
        const auto stepPitch = global.stepsTarget == StepsTarget::pitch ? std::round (stepAmount * 12.0f) : 0.0f;
        const auto noteHz = baseHz * std::exp2 ((lfoSemitones + driftSemitones + stepPitch) / 12.0f + pitchOctaves);

        // Il detune conta di più sulle note basse, come sul DX7 (circa 1 centesimo a passo sul La 440, 2 due ottave
        // sotto): i battimenti restano simili su tutta la tastiera
        const auto log2Hz = std::log2 (std::max (1.0f, baseHz));
        const auto detuneCents = 1200.0f * 0.0209f / 7.0f * std::exp (-0.396f * log2Hz) * log2Hz;
        const auto ampDepth = current.lfoAmpDepth / 99.0f * (0.5f + 0.5f * lfoOut) * fadeIn;

        const auto sling = slingshot (v);

        for (int k = 0; k < numOperators; ++k)
        {
            const auto& op = current.op[k];

            // SWAP (le collisioni): il rapporto viene dall'operatore con cui ha fatto cambio
            const auto swapped = gravity.swapWith (k);
            const auto& tuning = swapped >= 0 ? current.op[swapped] : op;
            const auto modulator = routing.carrierGain[k] <= 0.0f;
            auto ratio = (tuning.coarse == 0 ? 0.5f : (float) tuning.coarse) * (1.0f + tuning.fine / 100.0f);

            // STRETCH: i rapporti si allargano o si stringono (2 diventa un po' più o meno di 2)
            if (global.stretch != 0.0f)
                ratio = std::pow (ratio, 1.0f + 0.12f * global.stretch);

            // STEPS sul rapporto: i modulatori saltano fra 0,5 e 3 volte
            if (modulator && global.stepsTarget == StepsTarget::ratio && stepAmount != 0.0f)
            {
                static const float jumps[] { 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f };
                ratio *= jumps[std::clamp ((int) std::lround (stepAmount * 3.0f) + 3, 0, 6)];
            }

            auto hz = tuning.fixed ? std::pow (10.0f, (float) (tuning.coarse & 3) + tuning.fine / 100.0f) : noteHz * ratio;
            hz *= std::exp2 (op.detune * (tuning.fixed ? 0.96f : detuneCents) / 1200.0f);

            // SHIFT: tutti gli operatori a rapporto spostati degli stessi Hz (le armoniche non tornano più)
            if (! tuning.fixed)
                hz = std::max (0.0f, hz + global.shift);

            v.increment[k] = hz / sampleRate;

            auto steps = v.envelopes[k].advance (samples);
            steps -= ampDepth * ampSensitivity[std::clamp (op.ampMod, 0, 3)] * 48.0f;

            // GRAVITY: i modulatori più vicini modulano di più (solo se suonano: il silenzio resta silenzio)
            if (modulator && steps > 0.0f)
            {
                const auto stepMod = global.stepsTarget == StepsTarget::modulation ? stepAmount * 24.0f : 0.0f;
                steps = std::max (0.0f, steps + gravity.levelOffset (k) + sling + stepMod);
            }
            auto target = op.on ? stepsToGain (120.0f - steps) : 0.0f;

            // STEPS sul volume: il cancello a tempo sui portanti (-1 = muto, +1 = pieno)
            if (! modulator && global.stepsTarget == StepsTarget::gate)
                target *= 1.0f - std::clamp (global.stepsDepth, 0.0f, 1.0f) * (1.0f - 0.5f * (stepValue + 1.0f));

            if (samples > 0)
            {
                v.gainStep[k] = (target - v.gain[k]) / (float) samples;
            }
            else
            {
                v.gainStep[k] = 0.0f;
            }
        }

        setupFilter (v);

        // Finita: tasto su e tutti i portanti tornati al silenzio
        if (! v.keyDown && ! v.sustained && v.fadeLeft == 0)
        {
            auto done = true;

            for (int k = 0; k < numOperators; ++k)
                if ((routing.carrierGain[k] > 0.0f || routing.sourceCount[k] == 0) && ! v.envelopes[k].isSilentAndDone())
                    done = false;

            if (done && samples > 0)
                v.active = false;
        }
    }

    // SLINGSHOT: i pianeti volano via (meno modulazione), poi ricadono più vicini (di più) e si calmano
    float Engine::slingshot (const Voice& v) const
    {
        if (v.sling <= 0.0f)
            return 0.0f;

        const auto t = v.lfoDelayElapsed;
        return -v.sling * std::exp (-t / 0.45f) * std::cos ((float) pi * t / 0.35f);
    }

    // FILTER: il taglio dalla manopola, aperto da ENV (col volume dei portanti) e da KEY (le note alte)
    void Engine::setupFilter (Voice& v)
    {
        const auto& p = v.patch;
        v.filterMode = p.filterMode;

        if (p.filterMode == FilterMode::off)
            return;

        float envelope = 0.0f;

        for (int k = 0; k < numOperators; ++k)
            if (v.routing.carrierGain[k] > 0.0f)
                envelope = std::max (envelope, v.envelopes[k].envelopeLevel() / 126.0f);

        const auto octaves = p.filterEnvelope * 6.0f * std::min (1.0f, envelope) + p.filterKey * (float) (v.note - 60) / 12.0f;
        const auto cutoff = std::clamp (p.filterCutoff * std::exp2 (octaves), 20.0f, (float) sampleRate * 0.45f);
        const auto g = std::tan ((float) pi * cutoff / (float) sampleRate);
        const auto resonant = 2.0f - 1.94f * std::clamp (p.filterResonance, 0.0f, 1.0f);

        // 24 dB: il primo stadio piatto (Butterworth), la risonanza sul secondo
        v.filterK[0] = p.filterMode == FilterMode::lowpass24 ? 1.414f : resonant;
        v.filterK[1] = resonant;

        for (int i = 0; i < 2; ++i)
        {
            v.filterA1[i] = 1.0f / (1.0f + g * (g + v.filterK[i]));
            v.filterA2[i] = g * v.filterA1[i];
            v.filterA3[i] = g * v.filterA2[i];
        }
    }

    void Engine::render (float* left, float* right, int numSamples)
    {
        int position = 0;

        while (position < numSamples)
        {
            if (controlLeft == 0)
            {
                advanceLfo (controlStep);
                gravity.advance (gravityPatch, controlStep, tempo, songPosition, playing);
                advanceSteps (controlStep);

                if (playing)
                    songPosition += controlStep / sampleRate * tempo / 60.0;

                float loudest[numOperators] {};

                for (auto& v : voices)
                {
                    if (! v.active)
                        continue;

                    control (v, controlStep);

                    for (int k = 0; k < numOperators; ++k)
                        loudest[k] = std::max (loudest[k], v.gain[k]);
                }

                for (int k = 0; k < numOperators; ++k)
                    operatorLevels[(size_t) k].store (loudest[k], std::memory_order_relaxed);

                // Dove sta MORPH nella nota più recente (per la finestra)
                const Voice* newest = nullptr;

                for (const auto& v : voices)
                    if (v.active && (newest == nullptr || v.age > newest->age))
                        newest = &v;

                morphPosition.store (newest != nullptr && hasB ? newest->morphValue : -1.0f, std::memory_order_relaxed);

                controlLeft = controlStep;
            }

            const auto chunk = std::min (numSamples - position, controlLeft);
            const auto fold = std::clamp (gravityPatch.fold, 0.0f, 1.0f);
            const auto foldDrive = 1.0f + fold * 8.0f;

            // Per tutto lo strumento in questo pezzo: SPARK, il cancello di GLITCH, l'audio di AUDIO PLANET
            float sparks[numOperators];

            for (int k = 0; k < numOperators; ++k)
                sparks[k] = gravity.spark (k);

            float gate[controlStep];
            const auto glitch = gravityPatch.collisions == Collisions::glitch;

            if (glitch)
                gravity.fillGate (gate, chunk);

            float audio[controlStep] {}, loudness[controlStep] {};
            const auto audioPlanet = gravityPatch.audioPlanet;
            const auto audioGain = 0.5f * std::pow (10.0f, gravityPatch.audioInput / 20.0f);
            const auto follow = std::clamp (gravityPatch.audioFollow, 0.0f, 1.0f);

            if (audioPlanet)
            {
                const auto attack = 1.0f - std::exp (-1.0f / (0.005f * (float) sampleRate));
                const auto release = 1.0f - std::exp (-1.0f / (0.12f * (float) sampleRate));

                for (int s = 0; s < chunk; ++s)
                {
                    const auto x = sidechain != nullptr ? sidechain[position + s] * audioGain : 0.0f;
                    const auto level = std::abs (x);
                    follower += (level > follower ? attack : release) * (level - follower);
                    audio[s] = x * (1.0f - follow);
                    loudness[s] = std::min (2.0f, follower * 2.0f) * follow;
                }
            }

            for (auto& v : voices)
            {
                if (! v.active)
                    continue;

                const auto& routing = v.routing;
                Wave waves[numOperators], waves2[numOperators];
                float mixes[numOperators];
                bool on[numOperators];

                for (int k = 0; k < numOperators; ++k)
                {
                    waves[k] = v.patch.op[k].wave;
                    waves2[k] = v.patch.op[k].wave2;
                    mixes[k] = v.patch.op[k].waveMix;
                    on[k] = v.patch.op[k].on;
                }

                for (int s = 0; s < chunk; ++s)
                {
                    float sample = 0.0f;

                    for (int k = numOperators - 1; k >= 0; --k)
                    {
                        if (! on[k])
                        {
                            v.out[k] = 0.0f;
                            continue;
                        }

                        float modulation = 0.0f;

                        for (int j = 0; j < routing.sourceCount[k]; ++j)
                            modulation += routing.amounts[k][j] * v.out[routing.sources[k][j]];

                        const auto feedback = routing.feedbackTurns[k] + sparks[k];

                        if (feedback > 0.0f)
                        {
                            const auto f = routing.feedbackSource[k];
                            modulation += feedback * 0.5f * (v.out[f] + v.previous[f]);
                        }

                        auto phase = (float) v.phase[k] + modulation;
                        phase -= std::floor (phase);
                        auto y = waveAt (waves[k], phase);

                        if (mixes[k] > 0.0f)
                            y += (waveAt (waves2[k], phase) - y) * mixes[k];

                        // AUDIO PLANET: l'8 è l'audio che entra (e il suo seno, mosso dal volume dell'audio)
                        if (k == 7 && audioPlanet)
                            y = audio[s] + loudness[s] * y;
                        else
                            y *= v.gain[k];

                        v.previous[k] = v.out[k];
                        v.out[k] = y;
                        v.phase[k] += v.increment[k];

                        if (v.phase[k] >= 1.0)
                            v.phase[k] -= 1.0;

                        v.gain[k] += v.gainStep[k];
                        sample += routing.carrierGain[k] * y;
                    }

                    sample *= routing.outputScale;

                    // FOLD: l'onda si piega su sé stessa (più si spinge, più si accartoccia)
                    if (fold > 0.0f)
                        sample = std::sin (sample * foldDrive * 3.0f) / (3.0f * std::sqrt (foldDrive));

                    if (v.filterMode != FilterMode::off)
                    {
                        // Il filtro di stato (forma "a trapezi"): lp, bp, hp dallo stesso calcolo
                        auto stage = [&v] (int i, float x, float& bp, float& hp)
                        {
                            const auto v3 = x - v.ic2[i];
                            const auto v1 = v.filterA1[i] * v.ic1[i] + v.filterA2[i] * v3;
                            const auto v2 = v.ic2[i] + v.filterA2[i] * v.ic1[i] + v.filterA3[i] * v3;
                            v.ic1[i] = 2.0f * v1 - v.ic1[i];
                            v.ic2[i] = 2.0f * v2 - v.ic2[i];
                            bp = v1;
                            hp = x - v.filterK[i] * v1 - v2;
                            return v2;
                        };

                        float bp = 0.0f, hp = 0.0f;

                        switch (v.filterMode)
                        {
                            case FilterMode::lowpass12: sample = stage (1, sample, bp, hp); break;
                            case FilterMode::lowpass24: sample = stage (1, stage (0, sample, bp, hp), bp, hp); break;
                            case FilterMode::bandpass:  stage (1, sample, bp, hp); sample = bp * v.filterK[1]; break;
                            case FilterMode::highpass:  stage (1, sample, bp, hp); sample = hp; break;
                            case FilterMode::off:       break;
                        }
                    }

                    if (glitch)
                        sample *= gate[s];

                    if (v.clickLeft > 0)
                    {
                        const auto t = 1.0f - (float) v.clickLeft / (float) clickLength;
                        sample += v.clickGain * std::sin ((float) pi * t) * (1.0f - t);
                        --v.clickLeft;
                    }

                    if (v.fadeLeft > 0)
                    {
                        sample *= (float) v.fadeLeft / (float) fadeLength;

                        if (--v.fadeLeft == 0)
                        {
                            // Rubata e ora muta: parte la nota nuova da zero
                            const auto pending = v.pendingNote;
                            const auto releaseNow = pending <= -2;
                            const auto note = releaseNow ? -2 - pending : pending;

                            if (note >= 0)
                            {
                                startVoice (v, note, v.pendingVelocity, true);

                                if (releaseNow)
                                    releaseVoice (v);
                            }
                            else
                            {
                                v.active = false;
                            }
                        }
                    }

                    left[position + s] += sample;
                    right[position + s] += sample;
                }
            }

            position += chunk;
            controlLeft -= chunk;
        }
    }
}
