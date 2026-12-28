#include "BesselParams.h"
#include "FactorySounds.h"

namespace BesselParams
{
    const juce::StringArray& algorithmNames()
    {
        static const juce::StringArray names = []
        {
            juce::StringArray n;

            for (int i = 0; i <= Fm::matrixAlgorithm; ++i)
                n.add (juce::String::fromUTF8 (Fm::algorithmName (i).c_str()));

            return n;
        }();

        return names;
    }

    const juce::StringArray& waveNames()
    {
        static const juce::StringArray names = []
        {
            juce::StringArray n;

            for (int i = 0; i < (int) Fm::Wave::count; ++i)
                n.add (Fm::waveName ((Fm::Wave) i));

            return n;
        }();

        return names;
    }

    const juce::StringArray& curveNames()
    {
        static const juce::StringArray names { "-LIN", "-EXP", "+EXP", "+LIN" };
        return names;
    }

    const juce::StringArray& lfoWaveNames()
    {
        static const juce::StringArray names { "Triangle", "Saw down", "Saw up", "Square", "Sine", "Sample & hold" };
        return names;
    }

    const juce::StringArray& filterModeNames()
    {
        static const juce::StringArray names { "Off", "LP 12", "LP 24", "BP", "HP" };
        return names;
    }

    const juce::StringArray& chorusModeNames()
    {
        static const juce::StringArray names { "Off", "I", "II", "I+II" };
        return names;
    }

    const juce::StringArray& delayTimeNames()
    {
        static const juce::StringArray names { "1/32", "1/16 T", "1/16", "1/8 T", "1/16 .", "1/8", "1/4 T", "1/8 .", "1/4", "1/2 T", "1/4 .", "1/2", "1/1" };
        return names;
    }

    const juce::StringArray& orbitSpeedNames()
    {
        static const juce::StringArray names { "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" };
        return names;
    }

    const juce::StringArray& collisionNames()
    {
        static const juce::StringArray names { "Nothing", "Spark", "Swap", "Glitch" };
        return names;
    }

    const juce::StringArray& tuningNames()
    {
        static const juce::StringArray names { "Equal", "Just", "Pythagorean", "Meantone", "Pelog", "Slendro", "19 notes", "Quarter tones", "Harmonic" };
        return names;
    }

    const juce::StringArray& stepsTargetNames()
    {
        static const juce::StringArray names { "Modulation", "Ratio", "Pitch", "Gate" };
        return names;
    }

    const juce::StringArray& spaceTypeNames()
    {
        static const juce::StringArray names { "Room", "Plate", "Hall", "Cosmos" };
        return names;
    }

    juce::String breakPointName (int value)
    {
        static const char* notes[] { "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#" };
        const auto semitone = value % 12;
        const auto octave = (value + 9) / 12 - 1; // 0 = A-1, 3 = C0, 39 = C3
        return juce::String (notes[semitone]) + juce::String (octave);
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;

        auto addBool = [&layout] (const String& id, const String& name, bool value)
        {
            layout.add (std::make_unique<AudioParameterBool> (ParameterID (id, 1), name, value));
        };

        auto addInt = [&layout] (const String& id, const String& name, int low, int high, int value, std::function<String (int)> text = {})
        {
            auto attributes = AudioParameterIntAttributes();

            if (text)
                attributes = attributes.withStringFromValueFunction ([text] (int v, int) { return text (v); });

            layout.add (std::make_unique<AudioParameterInt> (ParameterID (id, 1), name, low, high, value, attributes));
        };

        auto addFloat = [&layout] (const String& id, const String& name, float low, float high, float value, int decimals = 0, const String& unit = {})
        {
            auto attributes = AudioParameterFloatAttributes().withStringFromValueFunction ([decimals, unit] (float v, int)
            {
                return String (v, decimals) + unit;
            });

            layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, NormalisableRange<float> (low, high), value, attributes));
        };

        auto addChoice = [&layout] (const String& id, const String& name, const StringArray& choices, int value)
        {
            layout.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), name, choices, value));
        };

        // Gli otto operatori. Di serie suona solo l'1, un seno puro (come la "voce vuota" dei synth FM)
        const Fm::OperatorPatch init;

        for (int k = 0; k < Fm::numOperators; ++k)
        {
            const auto name = "Op " + String (k + 1) + " ";
            addBool (opId (k, "on"), name + "on", true);
            addChoice (opId (k, "wave"), name + "wave", waveNames(), 0);
            addBool (opId (k, "fixed"), name + "fixed frequency", false);
            addInt (opId (k, "coarse"), name + "coarse", 0, 31, 1, [] (int c) { return c == 0 ? String ("0.50") : String (c) + ".00"; });
            addFloat (opId (k, "fine"), name + "fine", 0.0f, 99.0f, 0.0f);
            addFloat (opId (k, "detune"), name + "detune", -7.0f, 7.0f, 0.0f, 1);
            addFloat (opId (k, "level"), name + "level", 0.0f, 99.0f, k == 0 ? 99.0f : 0.0f);
            addInt (opId (k, "vel"), name + "velocity", 0, 7, 0);
            addFloat (opId (k, "fb"), name + "feedback", 0.0f, 7.0f, 0.0f, 1);
            addInt (opId (k, "ams"), name + "amp mod", 0, 3, 0);
            addInt (opId (k, "rs"), name + "rate scaling", 0, 7, 0);
            addInt (opId (k, "break"), name + "break point", 0, 99, 39, [] (int v) { return breakPointName (v); });
            addFloat (opId (k, "ldepth"), name + "left depth", 0.0f, 99.0f, 0.0f);
            addFloat (opId (k, "rdepth"), name + "right depth", 0.0f, 99.0f, 0.0f);
            addChoice (opId (k, "lcurve"), name + "left curve", curveNames(), 0);
            addChoice (opId (k, "rcurve"), name + "right curve", curveNames(), 0);

            for (int i = 0; i < 4; ++i)
            {
                addFloat (opId (k, ("r" + std::to_string (i + 1)).c_str()), name + "rate " + String (i + 1), 0.0f, 99.0f, init.rates[i]);
                addFloat (opId (k, ("l" + std::to_string (i + 1)).c_str()), name + "level " + String (i + 1), 0.0f, 99.0f, init.levels[i]);
            }
        }

        addChoice ("algorithm", "Algorithm", algorithmNames(), 0);

        // La griglia MATRIX: righe = chi riceve, colonne = chi modula; e quanto va all'uscita
        for (int t = 0; t < Fm::numOperators; ++t)
            for (int s = 0; s < Fm::numOperators; ++s)
                if (s != t)
                    addFloat (matrixId (t, s), "Matrix " + String (s + 1) + " to " + String (t + 1), 0.0f, 1.0f, 0.0f, 2);

        for (int k = 0; k < Fm::numOperators; ++k)
            addFloat (outId (k), "Matrix out " + String (k + 1), 0.0f, 1.0f, k == 0 ? 1.0f : 0.0f, 2);

        // Il resto
        addInt ("voices", "Voices", 1, 16, 16);
        addBool ("mono", "Mono", false);
        addBool ("osc_sync", "Oscillator key sync", true);
        addInt ("transpose", "Transpose", -24, 24, 0, [] (int st) { return (st > 0 ? "+" : "") + String (st) + " st"; });
        addInt ("bend_range", "Pitch bend range", 0, 12, 2, [] (int st) { return String (st) + " st"; });
        addChoice ("lfo_wave", "LFO wave", lfoWaveNames(), 0);
        addFloat ("lfo_speed", "LFO speed", 0.0f, 99.0f, 35.0f);
        addFloat ("lfo_delay", "LFO delay", 0.0f, 99.0f, 0.0f);
        addFloat ("lfo_pmd", "LFO pitch depth", 0.0f, 99.0f, 0.0f);
        addFloat ("lfo_amd", "LFO amp depth", 0.0f, 99.0f, 0.0f);
        addInt ("lfo_pms", "LFO pitch sensitivity", 0, 7, 3);
        addBool ("lfo_sync", "LFO key sync", false);
        addFloat ("wheel_pmd", "Mod wheel vibrato", 0.0f, 99.0f, 50.0f);

        // L'inviluppo del pitch: 50 = la nota giusta
        for (int i = 0; i < 4; ++i)
        {
            addFloat ("pitch_r" + String (i + 1), "Pitch envelope rate " + String (i + 1), 0.0f, 99.0f, 99.0f);
            addFloat ("pitch_l" + String (i + 1), "Pitch envelope level " + String (i + 1), 0.0f, 99.0f, 50.0f);
        }

        // La pagina FX: CHARACTER, FILTER, CHORUS, DELAY, SPACE (fanno parte del suono)
        {
            auto percent = [] (float v) { return String (roundToInt (v * 100.0f)) + "%"; };
            auto addUnit = [&layout] (const String& id, const String& name, float low, float high, float value, std::function<String (float)> text)
            {
                auto attributes = AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); });
                layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, NormalisableRange<float> (low, high), value, attributes));
            };

            addUnit ("era", "ERA (clean to 1983)", 0.0f, 1.0f, 0.0f, [] (float v)
            {
                return v < 0.005f ? String ("clean") : String (roundToInt (v * 100.0f)) + "%";
            });
            addUnit ("cartridge_rot", "Cartridge rot", 0.0f, 1.0f, 0.0f, percent);
            addBool ("dac_grit", "DAC grit", false);
            addBool ("key_click", "Key click", false);

            addChoice ("filter_mode", "Filter mode", filterModeNames(), 0);
            NormalisableRange<float> cutoff (20.0f, 20000.0f);
            cutoff.setSkewForCentre (800.0f);
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID ("filter_cutoff", 1), "Filter cutoff", cutoff, 20000.0f,
                                                               AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                               {
                                                                   return v < 1000.0f ? String (roundToInt (v)) + " Hz" : String (v / 1000.0f, 1) + " kHz";
                                                               })));
            addUnit ("filter_reso", "Filter resonance", 0.0f, 1.0f, 0.0f, percent);
            addUnit ("filter_env", "Filter envelope", -1.0f, 1.0f, 0.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (roundToInt (v * 100.0f)) + "%"; });
            addUnit ("filter_key", "Filter key tracking", 0.0f, 1.0f, 0.0f, percent);

            addChoice ("chorus_mode", "Chorus", chorusModeNames(), 0);
            addUnit ("chorus_mix", "Chorus mix", 0.0f, 1.0f, 0.5f, percent);
            addUnit ("delay_mix", "Delay mix", 0.0f, 1.0f, 0.0f, percent);
            addChoice ("delay_time", "Delay time", delayTimeNames(), 5);
            addUnit ("delay_feedback", "Delay feedback", 0.0f, 0.95f, 0.35f, percent);
            addBool ("delay_pingpong", "Delay ping-pong", true);
            addUnit ("delay_tone", "Delay tone", 0.0f, 1.0f, 0.6f, percent);
            addChoice ("space_type", "Space", spaceTypeNames(), 1);
            addUnit ("space_mix", "Space mix", 0.0f, 1.0f, 0.0f, percent);
            addUnit ("space_size", "Space size", 0.0f, 1.0f, 0.5f, percent);

            // GRAVITY
            addChoice ("orbit_speed", "Orbit speed", orbitSpeedNames(), 2);
            addBool ("orbit_sync", "Orbits follow the song", true);
            addUnit ("orbit_pull", "Orbit pull", 0.0f, 1.0f, 0.5f, percent);
            addUnit ("orbit_chaos", "Orbit chaos", 0.0f, 1.0f, 0.0f, percent);
            addUnit ("orbit_spread", "Orbit spread", 0.0f, 1.0f, 0.0f, percent);
            addBool ("orbit_freeze", "Orbits freeze", false);
            addBool ("slingshot", "Slingshot", false);
            addChoice ("collisions", "Collisions", collisionNames(), 0);
            addUnit ("debris", "Debris", 0.0f, 1.0f, 0.3f, percent);
            addBool ("audio_planet", "Audio planet (operator 8 is the audio input)", false);
            addUnit ("audio_input", "Audio planet input", -24.0f, 12.0f, 0.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; });
            addUnit ("audio_follow", "Audio planet follow", 0.0f, 1.0f, 0.4f, percent);

            // LAB
            addChoice ("tuning", "Tuning", tuningNames(), 0);
            addChoice ("tuning_root", "Tuning root", StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
            addUnit ("drift", "Drift", 0.0f, 1.0f, 0.0f, percent);
            addUnit ("stretch", "Stretch", -1.0f, 1.0f, 0.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (roundToInt (v * 100.0f)) + "%"; });
            addUnit ("shift", "Shift", -200.0f, 200.0f, 0.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " Hz"; });
            addUnit ("fold", "Fold", 0.0f, 1.0f, 0.0f, percent);
            addChoice ("steps_target", "Steps move", stepsTargetNames(), 0);
            addChoice ("steps_rate", "Steps rate", StringArray { "1/8", "1/16", "1/32", "1/8 T", "1/16 T" }, 1);
            addInt ("steps_length", "Steps length", 1, Fm::numSteps, Fm::numSteps);
            addUnit ("steps_depth", "Steps depth", 0.0f, 1.0f, 0.0f, percent);
            addUnit ("steps_glide", "Steps glide", 0.0f, 1.0f, 0.0f, percent);

            for (int i = 0; i < Fm::numSteps; ++i)
                addUnit ("step" + String (i + 1), "Step " + String (i + 1), -1.0f, 1.0f, 0.0f,
                         [] (float v) { return (v > 0.0f ? "+" : "") + String (roundToInt (v * 100.0f)) + "%"; });
        }

        addFloat ("volume", "Volume", -40.0f, 12.0f, 0.0f, 1, " dB");
        addBool ("safe_output", "Safe Output", true);

        // Una manopola a scala logaritmica (rapporti, tempi): il centro fa da "come il suono"
        auto addLog = [&layout] (const String& id, const String& name, float low, float high, float value, std::function<String (float)> text)
        {
            NormalisableRange<float> range (low, high,
                                            [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                                            [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
            auto attributes = AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); });
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, range, value, attributes));
        };

        auto times = [] (float v) { return String::fromUTF8 ("×") + String (v, v < 1.0f ? 2 : 1); };
        auto signedText = [] (int decimals) { return [decimals] (float v) { return (v > 0.0f ? "+" : "") + String (v, decimals); }; };

        // SIMPLE: sopra il suono, tutto al centro = il suono com'è
        addLog ("simple_ratio_a", "Simple ratio A (carriers)", 0.25f, 8.0f, 1.0f, times);
        addLog ("simple_ratio_b", "Simple ratio B (modulators)", 0.25f, 8.0f, 1.0f, times);
        addLog ("simple_ratio_c", "Simple ratio C (top)", 0.25f, 8.0f, 1.0f, times);

        auto addSigned = [&layout] (const String& id, const String& name, float low, float high, std::function<String (float)> text)
        {
            auto attributes = AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); });
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, NormalisableRange<float> (low, high), 0.0f, attributes));
        };

        addSigned ("simple_harmonics", "Simple harmonics", -40.0f, 20.0f, signedText (0));
        addBool ("simple_zero_snap", "Zero snap", false);
        addSigned ("simple_detune", "Simple detune", 0.0f, 1.0f, [] (float v) { return String (juce::roundToInt (v * 100.0f)) + "%"; });
        addSigned ("simple_feedback", "Simple feedback", -7.0f, 7.0f, signedText (1));
        addSigned ("simple_blend", "Simple blend", -1.0f, 1.0f, [] (float v)
        {
            return "A " + String (juce::roundToInt ((1.0f - std::max (0.0f, v)) * 100.0f)) + String::fromUTF8 (" · B ") + String (juce::roundToInt ((1.0f - std::max (0.0f, -v)) * 100.0f));
        });

        for (const auto& [prefix, name] : { std::pair { "moda_", "Mod env A " }, std::pair { "modb_", "Mod env B " } })
        {
            addLog (String (prefix) + "attack", String (name) + "attack", 0.1f, 10.0f, 1.0f, times);
            addLog (String (prefix) + "decay", String (name) + "decay", 0.1f, 10.0f, 1.0f, times);
            addSigned (String (prefix) + "end", String (name) + "end", -99.0f, 99.0f, signedText (0));
        }

        addLog ("amp_attack", "Amp attack", 0.1f, 10.0f, 1.0f, times);
        addLog ("amp_decay", "Amp decay", 0.1f, 10.0f, 1.0f, times);
        addSigned ("amp_sustain", "Amp sustain", -99.0f, 99.0f, signedText (0));
        addLog ("amp_release", "Amp release", 0.1f, 10.0f, 1.0f, times);
        addSigned ("amp_velocity", "Amp velocity", -7.0f, 7.0f, signedText (0));

        // MORPH: dal suono A al suono B
        addFloat ("morph", "Morph", 0.0f, 1.0f, 0.0f, 2);
        addSigned ("morph_wheel", "Morph by mod wheel", -1.0f, 1.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (juce::roundToInt (v * 100.0f)) + "%"; });
        addSigned ("morph_velocity", "Morph by velocity", -1.0f, 1.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (juce::roundToInt (v * 100.0f)) + "%"; });
        addSigned ("morph_lfo", "Morph by LFO", -1.0f, 1.0f, [] (float v) { return (v > 0.0f ? "+" : "") + String (juce::roundToInt (v * 100.0f)) + "%"; });
        {
            NormalisableRange<float> range (0.0f, 20.0f);
            range.setSkewForCentre (2.0f);
            auto attributes = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            {
                return v < 0.01f ? String ("off") : (v < 1.0f ? String (juce::roundToInt (v * 1000.0f)) + " ms" : String (v, 1) + " s");
            });
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID ("morph_time", 1), "Morph time (each note travels to B)", range, 0.0f, attributes));
        }
        addBool ("morph_harmonic", "Morph harmonic ratios", false);
        return layout;
    }

    namespace
    {
        float value (const juce::AudioProcessorValueTreeState& state, const juce::String& id)
        {
            if (auto* raw = state.getRawParameterValue (id))
                return raw->load();

            jassertfalse;
            return 0.0f;
        }
    }

    // Ogni numero del suono col suo nome di manopola: read, write, toTree e fromTree passano tutti da qui.
    // visit chiama f (id, valore) con il valore come float (vero/falso = 1/0, le scelte col loro numero) e poi rimette
    // nel suono quello che f ha lasciato
    namespace
    {
        template <typename F>
        void visitOperator (Fm::OperatorPatch& op, int k, F&& f)
        {
            auto real = [&] (const char* name, float& v) { f (opId (k, name), v); };
            auto whole = [&] (const char* name, int& v) { auto x = (float) v; f (opId (k, name), x); v = (int) std::lround (x); };
            auto flag = [&] (const char* name, bool& v) { auto x = v ? 1.0f : 0.0f; f (opId (k, name), x); v = x > 0.5f; };

            flag ("on", op.on);
            auto wave = (int) op.wave;
            whole ("wave", wave);
            op.wave = (Fm::Wave) juce::jlimit (0, (int) Fm::Wave::count - 1, wave);
            flag ("fixed", op.fixed);
            whole ("coarse", op.coarse);
            real ("fine", op.fine);
            real ("detune", op.detune);
            real ("level", op.level);
            whole ("vel", op.velocity);
            real ("fb", op.feedback);
            whole ("ams", op.ampMod);
            whole ("rs", op.rateScale);
            whole ("break", op.breakPoint);
            real ("ldepth", op.leftDepth);
            real ("rdepth", op.rightDepth);
            auto left = (int) op.leftCurve, right = (int) op.rightCurve;
            whole ("lcurve", left);
            whole ("rcurve", right);
            op.leftCurve = (Fm::KeyCurve) juce::jlimit (0, 3, left);
            op.rightCurve = (Fm::KeyCurve) juce::jlimit (0, 3, right);

            for (int i = 0; i < 4; ++i)
            {
                real (("r" + std::to_string (i + 1)).c_str(), op.rates[i]);
                real (("l" + std::to_string (i + 1)).c_str(), op.levels[i]);
            }
        }

        template <typename F>
        void visit (Fm::Patch& patch, F&& f)
        {
            auto real = [&] (const char* id, float& v) { f (juce::String (id), v); };
            auto whole = [&] (const char* id, int& v) { auto x = (float) v; f (juce::String (id), x); v = (int) std::lround (x); };
            auto flag = [&] (const char* id, bool& v) { auto x = v ? 1.0f : 0.0f; f (juce::String (id), x); v = x > 0.5f; };

            for (int k = 0; k < Fm::numOperators; ++k)
                visitOperator (patch.op[k], k, f);

            whole ("algorithm", patch.algorithm);

            for (int t = 0; t < Fm::numOperators; ++t)
            {
                for (int s = 0; s < Fm::numOperators; ++s)
                    if (s != t)
                        f (matrixId (t, s), patch.matrix[t][s]);

                f (outId (t), patch.out[t]);
            }

            whole ("voices", patch.voices);
            flag ("mono", patch.mono);
            flag ("osc_sync", patch.oscSync);
            whole ("transpose", patch.transpose);
            real ("bend_range", patch.bendRange);
            auto lfoWave = (int) patch.lfoWave;
            whole ("lfo_wave", lfoWave);
            patch.lfoWave = (Fm::LfoWave) juce::jlimit (0, 5, lfoWave);
            real ("lfo_speed", patch.lfoSpeed);
            real ("lfo_delay", patch.lfoDelay);
            real ("lfo_pmd", patch.lfoPitchDepth);
            real ("lfo_amd", patch.lfoAmpDepth);
            whole ("lfo_pms", patch.lfoPitchSens);
            flag ("lfo_sync", patch.lfoSync);
            real ("wheel_pmd", patch.wheelPitchDepth);

            for (int i = 0; i < 4; ++i)
            {
                f ("pitch_r" + juce::String (i + 1), patch.pitchRates[i]);
                f ("pitch_l" + juce::String (i + 1), patch.pitchLevels[i]);
            }

            real ("era", patch.era);
            real ("cartridge_rot", patch.cartridgeRot);
            flag ("dac_grit", patch.dacGrit);
            flag ("key_click", patch.keyClick);
            auto filterMode = (int) patch.filterMode;
            whole ("filter_mode", filterMode);
            patch.filterMode = (Fm::FilterMode) juce::jlimit (0, 4, filterMode);
            real ("filter_cutoff", patch.filterCutoff);
            real ("filter_reso", patch.filterResonance);
            real ("filter_env", patch.filterEnvelope);
            real ("filter_key", patch.filterKey);
            auto chorus = (int) patch.chorus;
            whole ("chorus_mode", chorus);
            patch.chorus = (Fm::ChorusMode) juce::jlimit (0, 3, chorus);
            real ("chorus_mix", patch.chorusMix);
            real ("delay_mix", patch.delayMix);
            whole ("delay_time", patch.delayTime);
            real ("delay_feedback", patch.delayFeedback);
            flag ("delay_pingpong", patch.delayPingPong);
            real ("delay_tone", patch.delayTone);
            auto space = (int) patch.space;
            whole ("space_type", space);
            patch.space = (Fm::SpaceType) juce::jlimit (0, 3, space);
            real ("space_mix", patch.spaceMix);
            real ("space_size", patch.spaceSize);
            whole ("orbit_speed", patch.orbitSpeed);
            flag ("orbit_sync", patch.orbitSync);
            real ("orbit_pull", patch.orbitPull);
            real ("orbit_chaos", patch.orbitChaos);
            real ("orbit_spread", patch.orbitSpread);
            flag ("orbit_freeze", patch.orbitFreeze);
            flag ("slingshot", patch.slingshot);
            auto collisions = (int) patch.collisions;
            whole ("collisions", collisions);
            patch.collisions = (Fm::Collisions) juce::jlimit (0, 3, collisions);
            real ("debris", patch.debris);
            flag ("audio_planet", patch.audioPlanet);
            real ("audio_input", patch.audioInput);
            real ("audio_follow", patch.audioFollow);
            auto tuning = (int) patch.tuning;
            whole ("tuning", tuning);
            patch.tuning = (Fm::Tuning) juce::jlimit (0, (int) Fm::Tuning::count - 1, tuning);
            whole ("tuning_root", patch.tuningRoot);
            real ("drift", patch.drift);
            real ("stretch", patch.stretch);
            real ("shift", patch.shift);
            real ("fold", patch.fold);
            auto stepsTarget = (int) patch.stepsTarget;
            whole ("steps_target", stepsTarget);
            patch.stepsTarget = (Fm::StepsTarget) juce::jlimit (0, 3, stepsTarget);
            whole ("steps_rate", patch.stepsRate);
            whole ("steps_length", patch.stepsLength);
            real ("steps_depth", patch.stepsDepth);
            real ("steps_glide", patch.stepsGlide);

            for (int i = 0; i < Fm::numSteps; ++i)
                f ("step" + juce::String (i + 1), patch.steps[i]);

            real ("volume", patch.volumeDb);
        }
    }

    void read (const juce::AudioProcessorValueTreeState& state, Fm::Patch& patch)
    {
        visit (patch, [&state] (const juce::String& id, float& v) { v = value (state, id); });
    }

    void set (juce::AudioProcessorValueTreeState& state, const juce::String& id, float v)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    }

    float get (const juce::AudioProcessorValueTreeState& state, const juce::String& id)
    {
        return value (state, id);
    }

    void writeOperator (juce::AudioProcessorValueTreeState& state, int k, const Fm::OperatorPatch& source)
    {
        auto op = source;
        visitOperator (op, k, [&state] (const juce::String& id, float& v) { set (state, id, v); });
    }

    void write (juce::AudioProcessorValueTreeState& state, const Fm::Patch& source)
    {
        auto patch = source;
        visit (patch, [&state] (const juce::String& id, float& v) { set (state, id, v); });
    }

    juce::ValueTree toTree (const Fm::Patch& source, const juce::Identifier& type)
    {
        juce::ValueTree tree (type);
        auto patch = source;
        visit (patch, [&tree] (const juce::String& id, float& v) { tree.setProperty (juce::Identifier (id), v, nullptr); });
        return tree;
    }

    Fm::Patch fromTree (const juce::ValueTree& tree)
    {
        auto patch = FactorySounds::init();
        visit (patch, [&tree] (const juce::String& id, float& v) { v = (float) tree.getProperty (juce::Identifier (id), v); });
        return patch;
    }

    void readSimple (const juce::AudioProcessorValueTreeState& state, Fm::Simple& s)
    {
        s.ratioA = value (state, "simple_ratio_a");
        s.ratioB = value (state, "simple_ratio_b");
        s.ratioC = value (state, "simple_ratio_c");
        s.harmonics = value (state, "simple_harmonics");
        s.zeroSnap = value (state, "simple_zero_snap") > 0.5f;
        s.detune = value (state, "simple_detune");
        s.feedback = value (state, "simple_feedback");
        s.blend = value (state, "simple_blend");

        for (int e = 0; e < 2; ++e)
        {
            const juce::String prefix (e == 0 ? "moda_" : "modb_");
            s.modAttack[e] = value (state, prefix + "attack");
            s.modDecay[e] = value (state, prefix + "decay");
            s.modEnd[e] = value (state, prefix + "end");
        }

        s.ampAttack = value (state, "amp_attack");
        s.ampDecay = value (state, "amp_decay");
        s.ampSustain = value (state, "amp_sustain");
        s.ampRelease = value (state, "amp_release");
        s.ampVelocity = value (state, "amp_velocity");
    }

    void readMorph (const juce::AudioProcessorValueTreeState& state, Fm::MorphSettings& m)
    {
        m.amount = value (state, "morph");
        m.wheel = value (state, "morph_wheel");
        m.velocity = value (state, "morph_velocity");
        m.lfo = value (state, "morph_lfo");
        m.time = value (state, "morph_time");
        m.harmonic = value (state, "morph_harmonic") > 0.5f;
    }

    const juce::StringArray& simpleIds()
    {
        static const juce::StringArray ids { "simple_ratio_a", "simple_ratio_b", "simple_ratio_c", "simple_harmonics", "simple_zero_snap",
                                             "simple_detune", "simple_feedback", "simple_blend", "moda_attack", "moda_decay", "moda_end",
                                             "modb_attack", "modb_decay", "modb_end", "amp_attack", "amp_decay", "amp_sustain", "amp_release",
                                             "amp_velocity" };
        return ids;
    }
}
