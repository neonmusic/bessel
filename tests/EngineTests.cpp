// Il motore FM: tabelle, inviluppi, algoritmi, voci, MATRIX, consumo.

#include "../src/engine/FmEngine.h"
#include "../src/engine/FmEffects.h"
#include "../src/engine/FmGenerate.h"
#include "../src/engine/FmMorph.h"
#include "../src/engine/SyxBank.h"
#include "../src/plugin/FactorySounds.h"
#include "TestAudio.h"
#include "TestCheck.h"

#include <chrono>

namespace
{
    using namespace TestAudio;

    // Suona una nota per held secondi, poi la lascia e continua per tail secondi
    std::vector<float> play (const Fm::Patch& patch, int note, int velocity, double held, double tail)
    {
        Fm::Engine engine;
        engine.prepare (sampleRate);
        engine.setPatch (patch);
        std::vector<float> left ((size_t) ((held + tail) * sampleRate)), right (left.size());
        const auto split = (int) (held * sampleRate);
        engine.noteOn (note, velocity);
        engine.render (left.data(), right.data(), split);
        engine.noteOff (note);
        engine.render (left.data() + split, right.data() + split, (int) left.size() - split);
        return left;
    }

    Fm::Patch sinePatch()
    {
        return FactorySounds::init();
    }

    void tables()
    {
        const auto& sine = Fm::SineTable::get();
        auto worst = 0.0f;

        for (int i = 0; i < 1000; ++i)
        {
            const auto phase = (float) i / 1000.0f;
            worst = std::max (worst, std::abs (sine.lookup (phase) - (float) std::sin (Fm::twoPi * phase)));
        }

        check (worst < 2.0e-6f, "seno dalla tabella: errore massimo " + juce::String (worst, 8));
        check (Fm::levelSteps (99.0f) == 127.0f && Fm::levelSteps (0.0f) == 0.0f && Fm::levelSteps (20.0f) == 48.0f,
               "livelli: 99 = 127 passi, 20 = 48, 0 = 0");
        check (std::abs (Fm::stepsToGain (8.0f) - 0.5f) < 1.0e-6f, "8 passi = metà ampiezza (6 dB)");
        check (Fm::waveAt (Fm::Wave::half, 0.75f) == 0.0f && Fm::waveAt (Fm::Wave::abs, 0.75f) > 0.99f, "le forme Half e Abs");
    }

    void algorithms()
    {
        check (Fm::algorithmName (0) == "CLASSIC 01" && Fm::algorithmName (Fm::numClassic) == "NEW 01 · TWIN TOWERS"
                   && Fm::algorithmName (Fm::matrixAlgorithm) == "MATRIX",
               "i nomi: CLASSIC 01, NEW 01 · TWIN TOWERS, MATRIX");

        const auto& a1 = Fm::algorithm (0);
        check (a1.carrier[0] && a1.carrier[2] && a1.carrier[6] && ! a1.carrier[1] && a1.links[0][1] && a1.links[2][3] && a1.feedbackOp == 5,
               "CLASSIC 01: portanti 1 e 3 (più la coppia 8 > 7), 2 > 1, 4 > 3, feedback sul 6");

        const auto& a4 = Fm::algorithm (3);
        check (a4.feedbackSource[5] == 3, "CLASSIC 04: il 6 riceve il feedback dal 4");

        const auto& a32 = Fm::algorithm (31);
        int carriers = 0;

        for (int k = 0; k < 6; ++k)
            carriers += a32.carrier[(size_t) k] ? 1 : 0;

        check (carriers == 6, "CLASSIC 32: sei portanti");
        check (Fm::algorithm (Fm::numClassic + 15).links[7][0], "NEW 16 (OUROBOROS): l'1 modula l'8, all'indietro");
    }

    void envelopes()
    {
        // Un seno con L2 a metà: sale subito, scende verso L2 e lì resta; dopo il rilascio tace
        auto p = sinePatch();
        p.op[0].rates[1] = 50.0f;
        p.op[0].levels[1] = 70.0f;
        p.op[0].levels[2] = 70.0f;
        p.op[0].rates[3] = 70.0f;
        const auto s = play (p, 69, 127, 2.0, 1.0);

        const auto attack = peak (s, 0, (size_t) (0.005 * sampleRate));
        const auto held = rms (s, (size_t) (1.5 * sampleRate), (size_t) (1.9 * sampleRate)) * std::sqrt (2.0f);
        const auto end = rms (s, (size_t) (2.8 * sampleRate), s.size());
        // L2 = 70: 98 passi contro i 126 del massimo (l'inviluppo va a passi doppi) → 28 passi sotto, -21 dB
        const auto expected = 0.25f * std::exp2 (-28.0f / 8.0f);
        check (attack > 0.24f, "R1 = 99: in 5 ms è già al massimo (" + juce::String (attack, 3) + ")");
        check (std::abs (held / expected - 1.0f) < 0.08f, "tenuta su L2 = 70: " + juce::String (held, 4) + " (atteso " + juce::String (expected, 4) + ")");
        check (end < 0.0005f, "dopo il rilascio tace (" + juce::String (end, 6) + ")");
        writeWav ("envelope", s);
    }

    void pitch()
    {
        // Un seno puro sul La: 440 Hz, ampiezza 0,25 (un portante: -12 dB)
        const auto s = play (sinePatch(), 69, 127, 1.0, 0.0);
        const auto at440 = magnitudeAt (s, 4410, 16384, 440.0);
        const auto at880 = magnitudeAt (s, 4410, 16384, 880.0);
        check (std::abs (at440 - 0.25f) < 0.01f && at880 < 0.002f, "La = 440 Hz puro: " + juce::String (at440, 3) + " a 440, " + juce::String (at880, 4) + " a 880");

        // Fisso: 100 Hz su qualunque tasto
        auto p = sinePatch();
        p.op[0].fixed = true;
        p.op[0].coarse = 2;
        const auto low = play (p, 40, 127, 1.0, 0.0), high = play (p, 90, 127, 1.0, 0.0);
        check (magnitudeAt (low, 4410, 16384, 100.0) > 0.22f && magnitudeAt (high, 4410, 16384, 100.0) > 0.22f, "FIXED: 100 Hz sul tasto basso e su quello alto");

        // L'inviluppo del pitch: le tabelle (50 = la nota, 82 = un'ottava sopra, 0 = quattro sotto)
        check (Fm::PitchEnvelope::octaves (50.0f) == 0.0f && Fm::PitchEnvelope::octaves (82.0f) == 1.0f && Fm::PitchEnvelope::octaves (0.0f) == -4.0f,
               "pitch envelope: 50 = la nota, 82 = +1 ottava, 0 = -4 ottave");

        // Tenuto a +1 ottava: il La suona a 880
        auto up = sinePatch();
        const float upLevels[4] { 82, 82, 82, 50 };
        std::copy (upLevels, upLevels + 4, up.pitchLevels);
        const auto octave = play (up, 69, 127, 1.0, 0.0);
        check (magnitudeAt (octave, 4410, 16384, 880.0) > 0.22f && magnitudeAt (octave, 4410, 16384, 440.0) < 0.01f,
               "pitch envelope tenuto a 82: il La suona un'ottava sopra (" + juce::String (magnitudeAt (octave, 4410, 16384, 880.0), 3) + ")");

        // Cade dentro la nota: parte sopra, dopo mezzo secondo è sul La
        auto drop = sinePatch();
        const float dropRates[4] { 99, 55, 99, 99 }, dropLevels[4] { 72, 50, 50, 50 };
        std::copy (dropRates, dropRates + 4, drop.pitchRates);
        std::copy (dropLevels, dropLevels + 4, drop.pitchLevels);
        const auto fall = play (drop, 69, 127, 1.0, 0.0);
        check (magnitudeAt (fall, 22050, 16384, 440.0) > 0.22f && magnitudeAt (fall, 0, 1024, 440.0) < 0.15f,
               "pitch envelope che cade: all'inizio sopra, poi sul La (" + juce::String (magnitudeAt (fall, 22050, 16384, 440.0), 3) + ")");
        writeWav ("pitch-drop", fall);
    }

    // I banchi .syx: scritti e riletti uguali; la voce singola; il banco senza intestazione
    void syx()
    {
        std::vector<Fm::Syx::Voice> voices;

        // Fino a 20 suoni (gli ultimi 12 posti del banco restano vuoti)
        // (senza la pagina FX, che un DX7 non ha)
        for (const auto& sound : FactorySounds::all())
        {
            auto dry = sound.patch;
            const Fm::Patch plain;
            dry.era = plain.era;
            dry.cartridgeRot = plain.cartridgeRot;
            dry.chorus = plain.chorus;
            dry.delayMix = plain.delayMix;
            dry.spaceMix = plain.spaceMix;
            dry.filterMode = plain.filterMode;

            if (voices.size() < 20 && dry.algorithm < Fm::numClassic && Fm::Syx::whatGetsLost (dry).empty())
                voices.push_back ({ sound.name.toStdString(), dry });
        }

        const auto bank = Fm::Syx::makeBank (voices);
        check (bank.size() == 4104 && bank.front() == 0xf0 && bank.back() == 0xf7, "banco da 32 voci: 4104 byte");

        int sum = 0;

        for (size_t i = 6; i < 4102; ++i)
            sum += bank[i];

        check (((sum + bank[4102]) & 0x7f) == 0, "la somma di controllo torna");

        const auto back = Fm::Syx::parse (bank.data(), bank.size());
        check (back.size() == 32, "riletto: 32 voci (" + juce::String (back.size()) + ")");

        if (back.size() == 32 && ! voices.empty())
        {
            auto same = true;

            for (size_t v = 0; v < voices.size(); ++v)
            {
                const auto& a = voices[v].patch;
                const auto& b = back[v].patch;
                same = same && back[v].name == voices[v].name.substr (0, 10) && a.algorithm == b.algorithm && a.transpose == b.transpose
                       && a.lfoSpeed == b.lfoSpeed && a.lfoWave == b.lfoWave;

                for (int k = 0; k < 6; ++k)
                {
                    const auto& x = a.op[k];
                    const auto& y = b.op[k];
                    // nel .syx stanno numeri interi
                    same = same && std::round (x.level) == y.level && x.coarse == y.coarse && std::round (x.fine) == y.fine && std::round (x.detune) == y.detune
                           && std::round (x.feedback) == y.feedback && x.velocity == y.velocity && std::round (x.rightDepth) == y.rightDepth
                           && std::round (x.rates[1]) == y.rates[1] && std::round (x.levels[1]) == y.levels[1];

                    if (! same)
                    {
                        std::cout << "  (diverso: " << voices[v].name << ", operatore " << k + 1 << ")\n";
                        break;
                    }
                }
            }

            check (same, juce::String (voices.size()) + " suoni di fabbrica scritti in .syx e riletti identici");

            // E suonano uguali
            const auto which = voices.size() > 1 ? (size_t) 1 : (size_t) 0;
            auto original = voices[which].patch, reread = back[which].patch;
            original.volumeDb = reread.volumeDb = 0.0f;
            const auto x = play (original, 60, 100, 0.5, 0.2), y = play (reread, 60, 100, 0.5, 0.2);
            auto difference = 0.0f;

            for (size_t i = 0; i < x.size(); ++i)
                difference = std::max (difference, std::abs (x[i] - y[i]));

            check (difference < 1.0e-6f, juce::String (voices[which].name) + " dal .syx suona identico (differenza " + juce::String (difference, 8) + ")");
        }

        check (back.size() == 32 && back[31].name == "INIT VOICE" && back[31].patch.op[0].level == 99.0f && back[31].patch.op[1].level == 0.0f,
               "le voci che mancano sono INIT VOICE");

        // Senza intestazione: solo i 4096 byte
        const auto raw = Fm::Syx::parse (bank.data() + 6, 4096);
        check (raw.size() == 32 && raw[0].name == back[0].name, "banco nudo (4096 byte): 32 voci");

        // Una voce singola (155 byte aperti): algoritmo 5, operatore 1 al massimo, il nome
        std::vector<uint8_t> single { 0xf0, 0x43, 0x00, 0x00, 0x01, 0x1b };
        std::vector<uint8_t> data (155, 0);

        for (int i = 0; i < 6; ++i)
        {
            auto* op = data.data() + i * 21;

            for (int j = 0; j < 4; ++j)
                op[j] = 99;

            op[4] = op[5] = op[6] = 99;
            op[18] = 1;  // coarse 1
            op[20] = 7;  // detune al centro
        }

        data[5 * 21 + 16] = 99; // l'operatore 1 (l'ultimo nei dati)
        data[4 * 21 + 16] = 70; // l'operatore 2
        data[4 * 21 + 20] = 10; // detune +3

        for (int j = 0; j < 4; ++j)
        {
            data[126 + (size_t) j] = 99;
            data[130 + (size_t) j] = 50;
        }

        data[134] = 4;   // algoritmo 5
        data[135] = 6;   // feedback 6 (sul 6)
        data[144] = 24;  // nessuna trasposizione

        const std::string name = "TEST VOICE";
        std::copy (name.begin(), name.end(), data.begin() + 145);
        int total = 0;

        for (auto b : data)
            total += b;

        single.insert (single.end(), data.begin(), data.end());
        single.push_back ((uint8_t) ((128 - (total & 0x7f)) & 0x7f));
        single.push_back (0xf7);

        const auto one = Fm::Syx::parse (single.data(), single.size());
        check (one.size() == 1 && one[0].name == "TEST VOICE" && one[0].patch.algorithm == 4 && one[0].patch.op[0].level == 99.0f
                   && one[0].patch.op[1].level == 70.0f && one[0].patch.op[1].detune == 3.0f && one[0].patch.op[5].feedback == 6.0f
                   && one[0].patch.op[6].level == 0.0f && one[0].patch.transpose == 0,
               "voce singola: nome, algoritmo 5, livelli, detune, feedback sul 6");

        const auto heard = play (one[0].patch, 69, 100, 0.5, 0.1);
        check (peak (heard) > 0.05f && peak (heard) < 1.0f, "la voce singola suona (picco " + juce::String (peak (heard), 3) + ")");

        // Spazzatura: niente voci (anche lunga esattamente 4096 byte)
        std::vector<uint8_t> junk (5000, 0x55), junkBank (4096, 0x55);
        check (Fm::Syx::parse (junk.data(), junk.size()).empty() && Fm::Syx::parse (junkBank.data(), junkBank.size()).empty(),
               "un file qualsiasi: nessuna voce");

        // Quello che un DX7 non sa fare
        auto eight = sinePatch();
        eight.algorithm = Fm::numClassic + 1;
        eight.op[7].level = 80.0f;
        check (! Fm::Syx::whatGetsLost (eight).empty() && Fm::Syx::whatGetsLost (sinePatch()).empty(), "l'avviso per i suoni che un DX7 non sa fare");
    }

    void modulation()
    {
        // Un modulatore 1:1 crea le armoniche; con indice I l'armonica n vale circa J_n(I)
        auto p = sinePatch();
        p.op[1].level = 80.0f;
        const auto s = play (p, 57, 127, 1.0, 0.0); // 220 Hz
        const auto h1 = magnitudeAt (s, 4410, 16384, 220.0), h2 = magnitudeAt (s, 4410, 16384, 440.0), h3 = magnitudeAt (s, 4410, 16384, 660.0);
        check (h2 > 0.025f && h3 > 0.005f, "2 > 1: nascono le armoniche (" + juce::String (h1, 3) + ", " + juce::String (h2, 3) + ", " + juce::String (h3, 3) + ")");
        writeWav ("fm-1-to-1", s);

        // Feedback: un seno su sé stesso diventa via via un dente di sega
        auto f = sinePatch();
        f.op[0].feedback = 6.0f;
        const auto fb = play (f, 57, 127, 1.0, 0.0);
        check (magnitudeAt (fb, 4410, 16384, 440.0) > 0.025f, "feedback 6: compare la seconda armonica");
        writeWav ("feedback-6", fb);

        // Gli zeri di Bessel: con l'indice 2,405 il portante sparisce (è il nome dello strumento).
        // Portante 8:1 sul La basso (880 Hz), modulatore 1:1 (110 Hz): le bande a 770, 990... non si sovrappongono.
        // Indice 2,405 rad = ampiezza 0,1914 del modulatore → passi sotto il massimo = -8 log2 (0,1914)
        auto z = sinePatch();
        z.op[0].coarse = 8;
        const auto steps = -8.0f * std::log2 (2.405f / (float) Fm::twoPi / Fm::modulationTurns);
        z.op[1].level = 99.0f - steps; // sopra 20: un passo per livello
        const auto zero = play (z, 45, 127, 1.0, 0.0);
        const auto carrier = magnitudeAt (zero, 4410, 16384, 880.0), side = magnitudeAt (zero, 4410, 16384, 990.0);
        check (carrier < 0.005f && side > 0.1f, "indice 2,405: il portante quasi sparisce (" + juce::String (carrier, 4) + "), la prima banda resta (" + juce::String (side, 3) + ")");
        writeWav ("bessel-zero", zero);
    }

    void matrix()
    {
        // La MATRIX con gli stessi collegamenti di un algoritmo suona identica
        const auto sound = FactorySounds::find ("Glass Tines")->patch; // CLASSIC 05
        auto asMatrix = sound;
        asMatrix.algorithm = Fm::matrixAlgorithm;
        const auto& algo = Fm::algorithm (sound.algorithm);

        for (int t = 0; t < Fm::numOperators; ++t)
        {
            for (int s = 0; s < Fm::numOperators; ++s)
                asMatrix.matrix[t][s] = algo.links[(size_t) t][(size_t) s] ? 1.0f : 0.0f;

            asMatrix.out[t] = algo.carrier[(size_t) t] ? 1.0f : 0.0f;
        }

        const auto a = play (sound, 60, 100, 0.5, 0.5), b = play (asMatrix, 60, 100, 0.5, 0.5);
        float difference = 0.0f;

        for (size_t i = 0; i < a.size(); ++i)
            difference = std::max (difference, std::abs (a[i] - b[i]));

        check (difference < 1.0e-6f, "MATRIX = CLASSIC 05 con gli stessi collegamenti (differenza " + juce::String (difference, 8) + ")");

        // Collegamenti all'indietro e un giro chiuso: suona, non esplode
        auto loop = sinePatch();
        loop.algorithm = Fm::matrixAlgorithm;
        loop.op[1].level = 85.0f;
        loop.matrix[0][1] = 1.0f;
        loop.matrix[1][0] = 1.0f;
        const auto l = play (loop, 60, 127, 1.0, 0.2);
        auto finite = true;

        for (auto x : l)
            finite = finite && std::isfinite (x);

        check (finite && peak (l) < 1.0f && peak (l) > 0.05f, "giro chiuso 1 > 2 > 1: suona senza esplodere (picco " + juce::String (peak (l), 3) + ")");
    }

    void voices()
    {
        Fm::Engine engine;
        engine.prepare (sampleRate);
        auto p = sinePatch();
        p.op[0].rates[3] = 60.0f;
        engine.setPatch (p);
        std::vector<float> l (512), r (512);

        for (int n = 0; n < 20; ++n)
            engine.noteOn (40 + n, 100);

        engine.render (l.data(), r.data(), 512);
        check (engine.activeVoices() == 16, "20 note: 16 voci al massimo (" + juce::String (engine.activeVoices()) + ")");

        engine.allNotesOff();

        for (int b = 0; b < 400; ++b)
        {
            std::fill (l.begin(), l.end(), 0.0f);
            engine.render (l.data(), r.data(), 512);
        }

        check (engine.activeVoices() == 0, "dopo il rilascio le voci si liberano");

        // Rubare una voce non fa click: il salto più grande fra due campioni resta piccolo
        p.voices = 1;
        engine.setPatch (p);
        std::vector<float> s (44100), s2 (44100);
        engine.noteOn (60, 127);
        engine.render (s.data(), s2.data(), 22050);
        engine.noteOn (67, 127);
        engine.render (s.data() + 22050, s2.data() + 22050, 22050);
        float jump = 0.0f;

        for (size_t i = 22040; i < 22300; ++i)
            jump = std::max (jump, std::abs (s[i] - s[i - 1]));

        check (jump < 0.03f, "una voce rubata scende e riparte senza click (salto " + juce::String (jump, 4) + ")");

        // Mono, legato: la seconda nota non riparte (nessun nuovo attacco), cambia solo l'altezza
        auto mono = sinePatch();
        mono.mono = true;
        mono.op[0].rates[0] = 30.0f;
        Fm::Engine e2;
        e2.prepare (sampleRate);
        e2.setPatch (mono);
        e2.noteOn (60, 100);
        e2.render (l.data(), r.data(), 512);
        e2.noteOn (64, 100);
        check (e2.activeVoices() == 1, "MONO: una voce sola anche con due tasti");
    }

    void cpu()
    {
        Fm::Engine engine;
        engine.prepare (48000.0);
        engine.setPatch (FactorySounds::find ("Night Choir")->patch); // Night Choir: otto operatori, quattro portanti

        for (int n = 0; n < 16; ++n)
            engine.noteOn (36 + n * 3, 100);

        std::vector<float> l (512), r (512);
        const auto start = std::chrono::steady_clock::now();
        const auto blocks = (int) (48000.0 * 5.0 / 512.0);

        for (int b = 0; b < blocks; ++b)
            engine.render (l.data(), r.data(), 512);

        const auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count();
        const auto percent = ms / 5000.0 * 100.0;
        check (percent < 25.0, "16 voci × 8 operatori: " + juce::String (percent, 1) + "% di un core");
    }

    // GENERATE e MUTATE: lo stesso seme dà lo stesso suono; ogni stile suona; MUTATE cambia poco o tanto
    void generator()
    {
        auto same = true, allPlay = true, classicFits = true;
        juce::StringArray quiet;

        for (int s = 0; s < (int) Fm::Style::count; ++s)
        {
            const auto style = (Fm::Style) s;

            for (uint64_t seed = 1; seed <= 6; ++seed)
            {
                const auto a = Fm::generate (style, seed), b = Fm::generate (style, seed);
                same = same && a.name == b.name && a.patch.algorithm == b.patch.algorithm && a.patch.op[1].level == b.patch.op[1].level
                       && a.patch.op[2].rates[1] == b.patch.op[2].rates[1] && a.patch.volumeDb == b.patch.volumeDb;

                auto heard = play (a.patch, 60, 100, 0.6, 0.2);
                const auto gain = std::pow (10.0f, a.patch.volumeDb / 20.0f);

                for (auto& x : heard)
                    x *= gain;

                const auto p = peak (heard);
                allPlay = allPlay && std::isfinite (p) && p < 0.5f;

                if (p < 0.02f)
                    quiet.add (Fm::styleName (style) + juce::String (" ") + juce::String (seed));

                if (a.patch.algorithm < Fm::numClassic)
                    classicFits = classicFits && a.patch.op[6].level == 0.0f && a.patch.op[7].level == 0.0f;
            }
        }

        check (same, "GENERATE: lo stesso seme dà lo stesso suono");
        check (allPlay && quiet.size() <= 3, "GENERATE: 60 suoni (6 per stile) suonano senza saturare (muti: " + juce::String (quiet.size()) + " " + quiet.joinIntoString (", ") + ")");
        check (classicFits, "GENERATE: con un algoritmo CLASSIC gli operatori 7 e 8 restano muti (passa in un .syx)");
        check (Fm::styleFromName ("BRASS") == Fm::Style::brass && Fm::styleFromName ("nope") == Fm::Style::count, "gli stili per nome");

        // MUTATE: un poco cambia poco, selvaggio cambia di più; il volume resta a posto
        const auto source = FactorySounds::find ("Glass Tines")->patch;
        auto distance = [&source] (const Fm::Patch& p)
        {
            float d = 0.0f;

            for (int k = 0; k < Fm::numOperators; ++k)
            {
                d += std::abs (p.op[k].level - source.op[k].level) + std::abs (Fm::ratioOf (p.op[k]) - Fm::ratioOf (source.op[k])) * 10.0f;

                for (int i = 0; i < 4; ++i)
                    d += std::abs (p.op[k].rates[i] - source.op[k].rates[i]);
            }

            return d;
        };

        float little = 0.0f, wild = 0.0f;

        for (uint64_t seed = 1; seed <= 10; ++seed)
        {
            little += distance (Fm::mutate (source, 0.15f, seed));
            wild += distance (Fm::mutate (source, 1.0f, seed));
        }

        check (little > 0.0f && wild > little * 3.0f, "MUTATE: un poco " + juce::String (little / 10.0f, 1) + ", selvaggio " + juce::String (wild / 10.0f, 1));
        const auto mutated = Fm::mutate (source, 0.5f, 7);
        auto heard = play (mutated, 60, 100, 0.6, 0.2);
        check (peak (heard) * std::pow (10.0f, mutated.volumeDb / 20.0f) < 0.5f && peak (heard) > 0.0f, "MUTATE: il suono mutato suona, col volume a posto");
        writeWav ("generated-brass", play (Fm::generate (Fm::Style::brass, 3).patch, 60, 100, 1.5, 0.8));
    }

    float biggestDifference (const std::vector<float>& a, const std::vector<float>& b);

    // La pagina FX: FILTER, KEY CLICK e CARTRIDGE ROT nelle voci; ERA, CHORUS, DELAY e SPACE dopo
    void effects()
    {
        // FILTER: un La con le armoniche (2 > 1), il passa-basso a 600 Hz toglie la seconda
        auto bright = sinePatch();
        bright.algorithm = 0;
        bright.op[1].level = 80.0f;
        auto filtered = bright;
        filtered.filterMode = Fm::FilterMode::lowpass24;
        filtered.filterCutoff = 600.0f;
        const auto open = play (bright, 69, 100, 0.6, 0.0), closed = play (filtered, 69, 100, 0.6, 0.0);
        const auto openH2 = magnitudeAt (open, 4410, 16384, 880.0), closedH2 = magnitudeAt (closed, 4410, 16384, 880.0);
        check (closedH2 < openH2 * 0.25f && magnitudeAt (closed, 4410, 16384, 440.0) > 0.05f,
               "FILTER LP 24 a 600 Hz: la seconda armonica scende da " + juce::String (openH2, 3) + " a " + juce::String (closedH2, 3));

        // ENV: il filtro si apre col volume della nota
        auto swept = filtered;
        swept.filterCutoff = 200.0f;
        swept.filterEnvelope = 0.8f;
        const auto sweep = play (swept, 69, 100, 0.6, 0.0);
        check (magnitudeAt (sweep, 4410, 16384, 880.0) > closedH2, "FILTER ENV: con l'inviluppo il filtro si apre");

        // KEY CLICK: il clic all'attacco
        auto click = sinePatch();
        click.keyClick = true;
        const auto withClick = play (click, 69, 127, 0.1, 0.0), without = play (sinePatch(), 69, 127, 0.1, 0.0);
        check (biggestDifference (withClick, without) > 0.02f, "KEY CLICK: si sente all'attacco (" + juce::String (biggestDifference (withClick, without), 3) + ")");

        // CARTRIDGE ROT: la stessa nota due volte non è uguale
        auto rot = FactorySounds::find ("Glass Tines")->patch;
        rot.cartridgeRot = 1.0f;
        Fm::Engine engine;
        engine.prepare (sampleRate);
        engine.setPatch (rot);
        std::vector<float> first (8820), second (8820), scratch (8820);
        engine.noteOn (60, 100);
        engine.render (first.data(), scratch.data(), 8820);
        engine.allSoundOff();
        engine.noteOn (60, 100);
        engine.render (second.data(), scratch.data(), 8820);
        check (biggestDifference (first, second) > 0.01f, "CARTRIDGE ROT: ogni nota un po' diversa");

        // Dopo le voci: tutto a zero passa identico
        Fm::Effects fx;
        fx.prepare (sampleRate);
        const auto source = play (FactorySounds::find ("Glass Tines")->patch, 60, 100, 1.0, 0.5);
        auto processed = [&fx, &source] (const Fm::Patch& settings, std::vector<float>& right)
        {
            fx.reset();
            auto left = source;
            right = source;
            fx.process (left.data(), right.data(), (int) left.size(), settings, 120.0);
            return left;
        };

        std::vector<float> right;
        const Fm::Patch dry;
        check (biggestDifference (processed (dry, right), source) == 0.0f, "FX tutti a zero: il suono passa identico");

        // ERA: si sgrana, ma resta lo stesso suono
        auto eighties = dry;
        eighties.era = 1.0f;
        const auto era = processed (eighties, right);
        const auto difference = biggestDifference (era, source);
        check (difference > 0.0005f && difference < 0.3f && std::abs (rms (era, 0, era.size()) / rms (source, 0, source.size()) - 1.0f) < 0.3f,
               "ERA 1983: un poco diverso (" + juce::String (difference, 4) + "), stesso volume");
        writeWav ("fx-era-1983", era);

        // CHORUS: sinistra e destra diverse
        auto chorus = dry;
        chorus.chorus = Fm::ChorusMode::both;
        chorus.chorusMix = 0.8f;
        const auto chorusLeft = processed (chorus, right);
        check (biggestDifference (chorusLeft, right) > 0.01f, "CHORUS I+II: sinistra e destra diverse");

        // DELAY: un colpo solo, l'eco a 1/8 di 120 bpm (0,25 s) a sinistra, la seconda a destra (ping-pong)
        {
            std::vector<float> l ((size_t) sampleRate), r ((size_t) sampleRate);
            l[100] = r[100] = 1.0f;
            auto echo = dry;
            echo.delayMix = 1.0f;
            echo.delayTone = 1.0f;
            fx.reset();
            fx.process (l.data(), r.data(), (int) l.size(), echo, 120.0);
            const auto at = (size_t) (100 + 0.25 * sampleRate);
            check (peak (l, at - 40, at + 40) > 0.3f && peak (r, at - 40, at + 40) < 0.05f && peak (r, 2 * at - 140, 2 * at - 60) > 0.1f,
                   "DELAY 1/8 a 120 bpm: l'eco a 0,25 s a sinistra, poi a destra");
        }

        // SPACE: dopo la nota resta la coda, che poi si spegne; niente esplosioni
        for (int type = 0; type < 4; ++type)
        {
            std::vector<float> l ((size_t) (sampleRate * 6.0)), r (l.size());
            std::copy (source.begin(), source.end(), l.begin());
            std::copy (source.begin(), source.end(), r.begin());
            auto room = dry;
            room.space = (Fm::SpaceType) type;
            room.spaceMix = 0.6f;
            room.spaceSize = 1.0f;
            fx.reset();
            fx.process (l.data(), r.data(), (int) l.size(), room, 120.0);
            const auto tail = rms (l, source.size() + 4410, source.size() + 8820), end = rms (l, l.size() - 4410, l.size());
            auto finite = true;

            for (auto x : l)
                finite = finite && std::isfinite (x);

            check (finite && tail > 0.002f && peak (l) < 1.0f && (type == 3 || end < tail),
                   "SPACE " + juce::String (type) + ": la coda resta (" + juce::String (tail, 4) + ") e si spegne (" + juce::String (end, 4) + ")");

            if (type == 2)
                writeWav ("fx-space-hall", l);
        }

        // Quanto costa: tutto acceso, 10 secondi
        {
            auto all = dry;
            all.era = 0.6f;
            all.chorus = Fm::ChorusMode::both;
            all.delayMix = 0.3f;
            all.spaceMix = 0.4f;
            all.space = Fm::SpaceType::cosmos;
            std::vector<float> l ((size_t) (sampleRate * 10.0), 0.1f), r (l.size(), 0.1f);
            const auto start = std::chrono::steady_clock::now();
            fx.process (l.data(), r.data(), (int) l.size(), all, 120.0);
            const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            check (seconds < 1.0, "tutti gli effetti accesi: " + juce::String (seconds * 10.0, 1) + "% di un core");
        }
    }

    // GRAVITY: le orbite, PULL, SYNC, SLINGSHOT, le collisioni, AUDIO PLANET
    void gravity()
    {
        // Un portante (1) e un modulatore (2), rapporto 1: la seconda armonica dice quanto modula
        auto base = sinePatch();
        base.op[1].level = 78.0f;
        auto secondHarmonic = [] (const std::vector<float>& s, double at) { return magnitudeAt (s, (size_t) (at * sampleRate), 4096, 880.0); };

        // SPREAD: l'orbita ellittica, mezza battuta a 120 bpm (1 s): la modulazione va su e giù
        auto orbit = base;
        orbit.orbitSpread = 0.9f;
        orbit.orbitSpeed = 1;
        orbit.orbitSync = false;
        const auto moving = play (orbit, 69, 100, 2.0, 0.0);
        float low = 1.0f, high = 0.0f;

        for (double t = 0.1; t < 1.9; t += 0.1)
        {
            low = std::min (low, secondHarmonic (moving, t));
            high = std::max (high, secondHarmonic (moving, t));
        }

        check (high > low * 2.0f, "GRAVITY SPREAD: la modulazione respira con l'orbita (" + juce::String (low, 3) + " … " + juce::String (high, 3) + ")");
        writeWav ("gravity-orbit", moving);

        // PULL: pianeti vicini, più modulazione (da un indice basso: lì la seconda armonica cresce con l'indice)
        auto near = base, far = base;
        near.op[1].level = far.op[1].level = 60.0f;
        near.orbitPull = 1.0f;
        far.orbitPull = 0.0f;
        check (secondHarmonic (play (near, 69, 100, 0.5, 0.0), 0.2) > secondHarmonic (play (far, 69, 100, 0.5, 0.0), 0.2) * 2.0f, "GRAVITY PULL: vicini modulano di più");

        // SYNC: la posizione della canzone decide dove stanno i pianeti
        {
            auto synced = orbit;
            synced.orbitSync = true;
            Fm::Engine a, b;

            for (auto* e : { &a, &b })
            {
                e->prepare (sampleRate);
                e->setPatch (synced);
            }

            std::vector<float> l (4096), r (4096);
            a.setTransport (120.0, 3.0, true);
            b.setTransport (120.0, 3.0, true);
            a.render (l.data(), r.data(), 4096);
            b.render (l.data(), r.data(), 4096);
            const auto same = std::abs (a.gravity.x[1].load() - b.gravity.x[1].load()) < 1.0e-6f;
            b.setTransport (120.0, 4.0, true);
            b.render (l.data(), r.data(), 4096);
            check (same && std::abs (a.gravity.x[1].load() - b.gravity.x[1].load()) > 0.01f, "GRAVITY SYNC: i pianeti seguono la posizione della canzone");
        }

        // SLINGSHOT: un tasto forte lancia via i pianeti (all'inizio meno modulazione)
        auto sling = base;
        sling.slingshot = true;
        check (secondHarmonic (play (sling, 69, 127, 0.3, 0.0), 0.02) < secondHarmonic (play (base, 69, 127, 0.3, 0.0), 0.02) * 0.6f,
               "SLINGSHOT: all'attacco i pianeti sono lontani");

        // COLLISIONS: due pianeti quasi alla stessa distanza, uno gira il doppio più in fretta: si incontrano
        auto pair = base;
        pair.algorithm = Fm::matrixAlgorithm;
        pair.matrix[0][1] = pair.matrix[0][2] = 1.0f;
        pair.op[2].level = 77.0f;
        pair.orbitSpeed = 0;
        pair.orbitSync = false;
        pair.collisions = Fm::Collisions::glitch;
        pair.debris = 1.0f;
        {
            Fm::Engine e;
            e.prepare (sampleRate);
            e.setPatch (pair);
            std::vector<float> l ((size_t) (sampleRate * 3.0)), r (l.size());
            e.noteOn (69, 100);
            e.render (l.data(), r.data(), (int) l.size());
            const auto hits = e.gravity.collisions.load();
            auto silentBits = 0;

            for (size_t i = 4410; i + 64 < l.size(); i += 64)
                silentBits += peak (l, i, i + 64) < 0.01f ? 1 : 0;

            check (hits > 0 && silentBits > 10, "COLLISIONS GLITCH: i pianeti si scontrano (" + juce::String (hits) + " volte) e la nota balbetta");
            writeWav ("gravity-glitch", l);
        }

        // AUDIO PLANET: un seno a 300 Hz che entra modula il La (nascono 140 e 740 Hz)
        {
            auto planet = sinePatch();
            planet.audioPlanet = true;
            planet.audioFollow = 0.0f;
            planet.audioInput = 6.0f;
            std::vector<float> input ((size_t) sampleRate);

            for (size_t i = 0; i < input.size(); ++i)
                input[i] = 0.5f * (float) std::sin (Fm::twoPi * 300.0 * (double) i / sampleRate);

            Fm::Engine e;
            e.prepare (sampleRate);
            e.setPatch (planet);
            e.setSidechain (input.data());
            std::vector<float> l (input.size()), r (input.size());
            e.noteOn (69, 100);
            e.render (l.data(), r.data(), (int) l.size());
            const auto side = magnitudeAt (l, 4410, 16384, 740.0);
            check (side > 0.02f && magnitudeAt (play (sinePatch(), 69, 100, 1.0, 0.0), 4410, 16384, 740.0) < 0.002f,
                   "AUDIO PLANET: l'audio che entra modula il suono (banda a 740 Hz: " + juce::String (side, 3) + ")");
        }
    }

    // La frequenza di un suono (quasi) puro: i passaggi per lo zero in salita, con l'interpolazione
    float frequencyOf (const std::vector<float>& s, size_t from, size_t to)
    {
        double first = -1.0, last = -1.0;
        int crossings = 0;

        for (size_t i = from + 1; i < to; ++i)
            if (s[i - 1] <= 0.0f && s[i] > 0.0f)
            {
                const auto at = (double) (i - 1) + (double) (-s[i - 1] / (s[i] - s[i - 1]));

                if (first < 0.0)
                    first = at;
                else
                    ++crossings;

                last = at;
            }

        return crossings > 0 ? (float) (crossings * sampleRate / (last - first)) : 0.0f;
    }

    // LAB: TUNING, STRETCH, SHIFT, FOLD, STEPS, DRIFT
    void lab()
    {
        auto pitchOf = [] (const Fm::Patch& p, int note) { const auto s = play (p, note, 100, 1.0, 0.0); return frequencyOf (s, 4410, s.size()); };
        auto tuned = [] (Fm::Tuning t) { auto p = sinePatch(); p.tuning = t; return p; };

        const auto justE = pitchOf (tuned (Fm::Tuning::just), 64);
        check (std::abs (justE - 261.626f * std::exp2 (386.31f / 1200.0f)) < 0.3f, "TUNING Just: il Mi è una terza pura (" + juce::String (justE, 2) + " Hz)");
        const auto slendro = pitchOf (tuned (Fm::Tuning::slendro), 61);
        check (std::abs (slendro - 261.626f * std::exp2 (231.0f / 1200.0f)) < 0.3f, "TUNING Slendro: il tasto dopo il Do sale di 231 centesimi (" + juce::String (slendro, 2) + " Hz)");
        const auto harmonic = pitchOf (tuned (Fm::Tuning::harmonic), 63);
        check (std::abs (harmonic - 261.626f * 11.0f / 8.0f) < 0.3f, "TUNING Harmonic: il terzo tasto è l'armonico 11 (" + juce::String (harmonic, 2) + " Hz)");
        auto rooted = tuned (Fm::Tuning::just);
        rooted.tuningRoot = 9;
        check (std::abs (pitchOf (rooted, 69) - 440.0f) < 0.3f, "TUNING con radice La: il La resta 440");

        auto stretched = sinePatch();
        stretched.op[0].coarse = 2;
        stretched.stretch = 1.0f;
        const auto two = pitchOf (stretched, 69);
        check (std::abs (two - 440.0f * std::pow (2.0f, 1.12f)) < 1.0f, "STRETCH: il rapporto 2 diventa " + juce::String (two / 440.0f, 3));

        auto shifted = sinePatch();
        shifted.shift = 100.0f;
        check (std::abs (pitchOf (shifted, 69) - 540.0f) < 0.5f, "SHIFT +100 Hz: il La suona a 540 Hz");

        auto folded = sinePatch();
        folded.fold = 1.0f;
        const auto plain = play (sinePatch(), 69, 100, 0.5, 0.0), bent = play (folded, 69, 100, 0.5, 0.0);
        check (magnitudeAt (bent, 4410, 8192, 1320.0) > 0.02f && magnitudeAt (plain, 4410, 8192, 1320.0) < 0.002f, "FOLD: l'onda piegata ha la terza armonica");

        // STEPS: il cancello (passi pieni e muti alternati, 1/16 a 120 bpm = 0,125 s)
        auto gated = sinePatch();
        gated.stepsTarget = Fm::StepsTarget::gate;
        gated.stepsDepth = 1.0f;
        gated.stepsLength = 2;
        gated.steps[0] = 1.0f;
        gated.steps[1] = -1.0f;
        const auto gate = play (gated, 69, 100, 1.0, 0.0);
        const auto open = rms (gate, (size_t) (0.02 * sampleRate), (size_t) (0.1 * sampleRate));
        const auto shut = rms (gate, (size_t) (0.15 * sampleRate), (size_t) (0.23 * sampleRate));
        check (open > 0.1f && shut < open * 0.1f, "STEPS GATE: un passo suona, il dopo tace (" + juce::String (open, 3) + " / " + juce::String (shut, 4) + ")");

        auto octave = sinePatch();
        octave.stepsTarget = Fm::StepsTarget::pitch;
        octave.stepsDepth = 1.0f;
        octave.stepsLength = 1;
        octave.steps[0] = 1.0f;
        check (std::abs (pitchOf (octave, 69) - 880.0f) < 1.0f, "STEPS PITCH: +12 semitoni");

        // DRIFT: la nota si sposta un poco nel tempo
        auto drifting = sinePatch();
        drifting.drift = 1.0f;
        const auto wander = play (drifting, 69, 100, 4.0, 0.0);
        float lowest = 1000.0f, highest = 0.0f;

        for (double t = 0.5; t < 3.9; t += 0.4)
        {
            const auto f = frequencyOf (wander, (size_t) (t * sampleRate), (size_t) ((t + 0.3) * sampleRate));
            lowest = std::min (lowest, f);
            highest = std::max (highest, f);
        }

        check (highest - lowest > 0.4f && highest < 445.0f && lowest > 435.0f,
               "DRIFT: la nota si muove fra " + juce::String (lowest, 2) + " e " + juce::String (highest, 2) + " Hz");
    }

    void factory()
    {
        // Tutti i suoni di fabbrica suonano, non saturano, e finiscono in test-wav/ per ascoltarli
        for (const auto& sound : FactorySounds::all())
        {
            Fm::Engine engine;
            engine.prepare (sampleRate);
            engine.setPatch (sound.patch);
            std::vector<float> l ((size_t) (sampleRate * 4.0)), r (l.size());
            const int chord[] { 48, 55, 60, 64 };
            const auto bass = sound.style == "BASS";

            for (int i = 0; i < (bass ? 1 : 4); ++i)
                engine.noteOn (bass ? 36 : chord[i], 100);

            engine.render (l.data(), r.data(), (int) (sampleRate * 2.0));

            for (int note : chord)
                engine.noteOff (bass ? 36 : note);

            engine.noteOff (36);
            engine.render (l.data() + (size_t) (sampleRate * 2.0), r.data() + (size_t) (sampleRate * 2.0), (int) (sampleRate * 2.0));
            const auto gain = std::pow (10.0f, sound.patch.volumeDb / 20.0f); // il volume del suono, come nel plugin

            for (auto& x : l)
                x *= gain;

            const auto p = peak (l), loud = rms (l, 0, (size_t) (sampleRate * 0.5));
            check (p > 0.05f && p < 1.0f, sound.name + " (accordo di 4 note): picco " + juce::String (p, 3) + ", rms iniziale " + juce::String (loud, 3));
            writeWav ("sound-" + sound.name.toLowerCase().replace (" ", "-"), l);
        }
    }
}

namespace
{
    // Suona con A, B, SIMPLE e MORPH
    std::vector<float> playMorph (const Fm::Patch& a, const Fm::Patch* b, const Fm::Simple& simple, const Fm::MorphSettings& m,
                                  int note, double seconds)
    {
        Fm::Engine engine;
        engine.prepare (sampleRate);
        engine.setSounds (a, b, simple, m);
        std::vector<float> left ((size_t) (seconds * sampleRate)), right (left.size());
        engine.noteOn (note, 100);
        engine.render (left.data(), right.data(), (int) left.size());
        return left;
    }

    float biggestDifference (const std::vector<float>& a, const std::vector<float>& b)
    {
        float d = 0.0f;

        for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
            d = std::max (d, std::abs (a[i] - b[i]));

        return d;
    }

    void morphAndSimple()
    {
        const auto& sounds = FactorySounds::all();
        const auto tines = FactorySounds::find ("Glass Tines")->patch, choir = FactorySounds::find ("Night Choir")->patch; // CLASSIC 05 e NEW 03: algoritmi diversi
        const Fm::Simple neutral;

        Fm::MorphSettings atA, atB;
        atB.amount = 1.0f;
        const auto plainA = play (tines, 60, 100, 0.5, 0.0), plainB = play (choir, 60, 100, 0.5, 0.0);
        const auto morphA = playMorph (tines, &choir, neutral, atA, 60, 0.5), morphB = playMorph (tines, &choir, neutral, atB, 60, 0.5);
        check (biggestDifference (plainA, morphA) < 1.0e-6f, "MORPH a 0: il suono A identico");
        check (biggestDifference (plainB, morphB) < 1.0e-4f, "MORPH a 1: il suono B identico (anche con un altro algoritmo)");

        // A metà: i rapporti sulla scala delle note (1 e 4 → 2), con HARMONIC sugli armonici (1 e 3,5 → 2)
        auto a = FactorySounds::init(), b = a;
        b.op[1].coarse = 4;
        check (std::abs (Fm::ratioOf (Fm::morph (a, b, 0.5f, false).op[1]) - 2.0f) < 0.001f, "MORPH a metà: rapporto 1 → 4 passa da 2 (scala delle note)");
        b.op[1].coarse = 3;
        b.op[1].fine = 16.6667f;
        const auto free = Fm::ratioOf (Fm::morph (a, b, 0.5f, false).op[1]), snapped = Fm::ratioOf (Fm::morph (a, b, 0.5f, true).op[1]);
        check (std::abs (free - 1.8708f) < 0.01f && snapped == 2.0f, "1 → 3,5: libero " + juce::String (free, 3) + ", HARMONIC " + juce::String (snapped, 2));

        // Due algoritmi diversi a metà strada: una MATRIX coi collegamenti di tutti e due a metà forza
        const auto half = Fm::morph (tines, choir, 0.5f, false);
        check (half.algorithm == Fm::matrixAlgorithm && std::abs (half.matrix[0][1] - 1.0f) < 0.001f && std::abs (half.matrix[6][7] - 1.0f) < 0.001f
                   && std::abs (half.out[6] - 1.0f) < 0.001f && std::abs (half.out[4] - 1.0f) < 0.001f,
               "algoritmi diversi: a metà diventano una MATRIX");

        // SIMPLE al centro non cambia niente; RATIO B × 2 raddoppia i modulatori che toccano i portanti
        check (biggestDifference (plainA, playMorph (tines, nullptr, neutral, atA, 60, 0.5)) < 1.0e-6f, "SIMPLE al centro: il suono identico");
        auto shifted = tines;
        Fm::Simple twice;
        twice.ratioB = 2.0f;
        Fm::applySimple (shifted, twice);
        check (shifted.op[1].coarse == 28 && shifted.op[3].coarse == 2 && shifted.op[0].coarse == 1, "RATIO B × 2: i modulatori raddoppiano, i portanti no");

        int groups[Fm::numOperators];
        Fm::operatorGroups (FactorySounds::find ("Solid Bass")->patch, groups); // Solid Bass, CLASSIC 03: 3 > 2 > 1, 6 > 5 > 4
        check (groups[0] == 0 && groups[1] == 1 && groups[2] == 2 && groups[3] == 0 && groups[4] == 1 && groups[5] == 2,
               "i gruppi: portanti A, modulatori B, quelli sopra C");

        // ZERO SNAP: HARMONICS porta l'indice sullo zero di Bessel più vicino e il portante sparisce
        auto z = FactorySounds::init();
        z.op[0].coarse = 8;
        z.op[1].level = 77.0f;
        Fm::Simple snap;
        snap.zeroSnap = true;
        auto snappedPatch = z;
        Fm::applySimple (snappedPatch, snap);
        check (std::abs (Fm::modulationIndex (snappedPatch.op[1].level) - Fm::besselZeros[0]) < 0.01f, "ZERO SNAP: l'indice va a 2,405");
        const auto zero = playMorph (z, nullptr, snap, atA, 45, 1.0);
        check (magnitudeAt (zero, 4410, 16384, 880.0) < 0.003f, "ZERO SNAP: il portante sparisce (" + juce::String (magnitudeAt (zero, 4410, 16384, 880.0), 4) + ")");

        // Il viaggio: con time = 1 s ogni nota va da A (La) a B (un'ottava sopra) in un secondo
        auto low = FactorySounds::init(), high = low;
        high.op[0].coarse = 2;
        Fm::MorphSettings travel;
        travel.time = 1.0f;
        travel.harmonic = true;
        const auto trip = playMorph (low, &high, neutral, travel, 57, 2.0);
        const auto startLow = magnitudeAt (trip, 0, 8192, 220.0), endHigh = magnitudeAt (trip, 66150, 16384, 440.0);
        check (startLow > 0.2f && endHigh > 0.2f, "MORPH TIME: la nota parte su A (" + juce::String (startLow, 3) + ") e arriva su B (" + juce::String (endHigh, 3) + ")");
        writeWav ("morph-travel", trip);

        // Da Glass Tines a Night Choir in 3 secondi, da ascoltare
        Fm::MorphSettings slow;
        slow.time = 3.0f;
        writeWav ("morph-tines-to-choir", playMorph (tines, &choir, neutral, slow, 57, 4.0));
    }
}

void runEngineTests()
{
    std::cout << "\nMotore FM\n";
    tables();
    algorithms();
    envelopes();
    pitch();
    syx();
    modulation();
    matrix();
    voices();
    cpu();
    morphAndSimple();
    generator();
    effects();
    gravity();
    lab();
    factory();
}
