#include "SyxBank.h"

#include <algorithm>
#include <cmath>

namespace Fm::Syx
{
    namespace
    {
        constexpr size_t packedSize = 128, unpackedSize = 155, bankData = 4096;
        constexpr int dxOperators = 6;

        // La voce "aperta" (155 byte): per ogni operatore, dal 6 all'1, 21 byte
        // R1-R4 L1-L4 BP LD RD LC RC RS AMS KVS OL MODE FC FF DET; poi l'inviluppo del pitch (126), l'algoritmo (134),
        // il feedback, la sync degli oscillatori, l'LFO, la trasposizione (144) e il nome (145, 10 lettere)
        using Unpacked = std::array<uint8_t, unpackedSize>;

        int clampTo (int v, int high) { return std::clamp (v, 0, high); }

        Unpacked unpack (const uint8_t* p)
        {
            Unpacked u {};

            for (int i = 0; i < dxOperators; ++i)
            {
                const auto* in = p + i * 17;
                auto* out = u.data() + i * 21;

                for (int j = 0; j < 11; ++j)
                    out[j] = in[j] & 0x7f;

                out[11] = in[11] & 3;          // LC
                out[12] = (in[11] >> 2) & 3;   // RC
                out[13] = in[12] & 7;          // RS
                out[14] = in[13] & 3;          // AMS
                out[15] = (in[13] >> 2) & 7;   // KVS
                out[16] = in[14] & 0x7f;       // OL
                out[17] = in[15] & 1;          // MODE
                out[18] = (in[15] >> 1) & 31;  // FC
                out[19] = in[16] & 0x7f;       // FF
                out[20] = (in[12] >> 3) & 15;  // DET
            }

            for (int j = 0; j < 8; ++j)
                u[126 + (size_t) j] = p[102 + j] & 0x7f;

            u[134] = p[110] & 31;
            u[135] = p[111] & 7;
            u[136] = (p[111] >> 3) & 1;
            u[137] = p[112] & 0x7f;
            u[138] = p[113] & 0x7f;
            u[139] = p[114] & 0x7f;
            u[140] = p[115] & 0x7f;
            u[141] = p[116] & 1;
            u[142] = (p[116] >> 1) & 7;
            u[143] = (p[116] >> 4) & 7;
            u[144] = p[117] & 0x7f;

            for (int j = 0; j < 10; ++j)
                u[145 + (size_t) j] = p[118 + j] & 0x7f;

            return u;
        }

        void pack (const Unpacked& u, uint8_t* p)
        {
            for (int i = 0; i < dxOperators; ++i)
            {
                const auto* in = u.data() + i * 21;
                auto* out = p + i * 17;

                for (int j = 0; j < 11; ++j)
                    out[j] = in[j];

                out[11] = (uint8_t) ((in[11] & 3) | ((in[12] & 3) << 2));
                out[12] = (uint8_t) ((in[13] & 7) | ((in[20] & 15) << 3));
                out[13] = (uint8_t) ((in[14] & 3) | ((in[15] & 7) << 2));
                out[14] = in[16];
                out[15] = (uint8_t) ((in[17] & 1) | ((in[18] & 31) << 1));
                out[16] = in[19];
            }

            for (int j = 0; j < 8; ++j)
                p[102 + j] = u[126 + (size_t) j];

            p[110] = u[134] & 31;
            p[111] = (uint8_t) ((u[135] & 7) | ((u[136] & 1) << 3));
            p[112] = u[137];
            p[113] = u[138];
            p[114] = u[139];
            p[115] = u[140];
            p[116] = (uint8_t) ((u[141] & 1) | ((u[142] & 7) << 1) | ((u[143] & 7) << 4));
            p[117] = u[144];

            for (int j = 0; j < 10; ++j)
                p[118 + j] = u[145 + (size_t) j];
        }

        // Una voce da 128 byte che sembra vera: velocità, livelli e nome dentro le misure giuste
        bool plausible (const uint8_t* p)
        {
            for (int i = 0; i < dxOperators; ++i)
            {
                const auto* op = p + i * 17;

                for (int j = 0; j < 11; ++j)
                    if (op[j] > 99)
                        return false;

                if (op[14] > 99 || op[16] > 99)
                    return false;
            }

            if (p[110] > 31 || p[117] > 48)
                return false;

            for (int j = 118; j < 128; ++j)
                if (p[j] < 32 || p[j] > 127)
                    return false;

            return true;
        }

        Voice fromData (const Unpacked& u)
        {
            Voice voice;
            auto& patch = voice.patch;
            patch = initPatch();

            for (int i = 0; i < dxOperators; ++i)
            {
                const auto* d = u.data() + i * 21;
                auto& op = patch.op[dxOperators - 1 - i]; // nei dati viene prima l'operatore 6
                op = OperatorPatch {};

                for (int j = 0; j < 4; ++j)
                {
                    op.rates[j] = (float) clampTo (d[j], 99);
                    op.levels[j] = (float) clampTo (d[4 + j], 99);
                }

                op.breakPoint = clampTo (d[8], 99);
                op.leftDepth = (float) clampTo (d[9], 99);
                op.rightDepth = (float) clampTo (d[10], 99);
                op.leftCurve = (KeyCurve) (d[11] & 3);
                op.rightCurve = (KeyCurve) (d[12] & 3);
                op.rateScale = d[13] & 7;
                op.ampMod = d[14] & 3;
                op.velocity = d[15] & 7;
                op.level = (float) clampTo (d[16], 99);
                op.fixed = (d[17] & 1) != 0;
                op.coarse = d[18] & 31;
                op.fine = (float) clampTo (d[19], 99);
                op.detune = (float) (clampTo (d[20], 14) - 7);
            }

            for (int k = dxOperators; k < numOperators; ++k)
                patch.op[k].level = 0.0f;

            for (int j = 0; j < 4; ++j)
            {
                patch.pitchRates[j] = (float) clampTo (u[126 + (size_t) j], 99);
                patch.pitchLevels[j] = (float) clampTo (u[130 + (size_t) j], 99);
            }

            patch.algorithm = u[134] & 31;
            const auto feedbackOp = algorithm (patch.algorithm).feedbackOp;

            if (feedbackOp >= 0)
                patch.op[feedbackOp].feedback = (float) (u[135] & 7);

            patch.oscSync = (u[136] & 1) != 0;
            patch.lfoSpeed = (float) clampTo (u[137], 99);
            patch.lfoDelay = (float) clampTo (u[138], 99);
            patch.lfoPitchDepth = (float) clampTo (u[139], 99);
            patch.lfoAmpDepth = (float) clampTo (u[140], 99);
            patch.lfoSync = (u[141] & 1) != 0;
            patch.lfoWave = (LfoWave) clampTo (u[142], 5);
            patch.lfoPitchSens = u[143] & 7;
            patch.transpose = clampTo (u[144], 48) - 24;

            // Il nome: le lettere che non si stampano diventano spazi, e via gli spazi in fondo
            for (int j = 0; j < 10; ++j)
            {
                const auto c = (char) u[145 + (size_t) j];
                voice.name += (c >= 32 && c < 127) ? c : ' ';
            }

            while (! voice.name.empty() && voice.name.back() == ' ')
                voice.name.pop_back();

            while (! voice.name.empty() && voice.name.front() == ' ')
                voice.name.erase (voice.name.begin());

            if (voice.name.empty())
                voice.name = "(no name)";

            return voice;
        }

        // L'algoritmo classico più vicino a un suono che ne usa un altro (NEW, MATRIX): quello che ha più collegamenti
        // uguali fra gli operatori 1…6
        int closestClassic (const Patch& p)
        {
            bool links[dxOperators][dxOperators] {};
            bool carriers[dxOperators] {};
            const auto& algo = algorithm (p.algorithm);

            for (int t = 0; t < dxOperators; ++t)
            {
                for (int s = 0; s < dxOperators; ++s)
                    links[t][s] = s != t && (p.algorithm == matrixAlgorithm ? p.matrix[t][s] > 0.05f : algo.links[(size_t) t][(size_t) s]);

                carriers[t] = p.algorithm == matrixAlgorithm ? p.out[t] > 0.05f : algo.carrier[(size_t) t];
            }

            int best = 0, bestScore = -1;

            for (int c = 0; c < numClassic; ++c)
            {
                const auto& classic = algorithm (c);
                int score = 0;

                for (int t = 0; t < dxOperators; ++t)
                {
                    score += classic.carrier[(size_t) t] == carriers[t] ? 2 : 0;

                    for (int s = 0; s < dxOperators; ++s)
                        score += s != t && classic.links[(size_t) t][(size_t) s] == links[t][s] ? 1 : 0;
                }

                if (score > bestScore)
                {
                    bestScore = score;
                    best = c;
                }
            }

            return best;
        }

        Unpacked toData (const Voice& voice)
        {
            const auto& p = voice.patch;
            Unpacked u {};
            auto round = [] (float v, int high) { return (uint8_t) std::clamp ((int) std::lround (v), 0, high); };

            for (int i = 0; i < dxOperators; ++i)
            {
                const auto& op = p.op[dxOperators - 1 - i];
                auto* d = u.data() + i * 21;

                for (int j = 0; j < 4; ++j)
                {
                    d[j] = round (op.rates[j], 99);
                    d[4 + j] = round (op.levels[j], 99);
                }

                d[8] = (uint8_t) clampTo (op.breakPoint, 99);
                d[9] = round (op.leftDepth, 99);
                d[10] = round (op.rightDepth, 99);
                d[11] = (uint8_t) ((int) op.leftCurve & 3);
                d[12] = (uint8_t) ((int) op.rightCurve & 3);
                d[13] = (uint8_t) clampTo (op.rateScale, 7);
                d[14] = (uint8_t) clampTo (op.ampMod, 3);
                d[15] = (uint8_t) clampTo (op.velocity, 7);
                d[16] = op.on ? round (op.level, 99) : 0;
                d[17] = op.fixed ? 1 : 0;
                d[18] = (uint8_t) clampTo (op.coarse, 31);
                d[19] = round (op.fine, 99);
                d[20] = round (op.detune + 7.0f, 14);
            }

            for (int j = 0; j < 4; ++j)
            {
                u[126 + (size_t) j] = round (p.pitchRates[j], 99);
                u[130 + (size_t) j] = round (p.pitchLevels[j], 99);
            }

            const auto algo = p.algorithm < numClassic ? p.algorithm : closestClassic (p);
            u[134] = (uint8_t) algo;
            const auto feedbackOp = algorithm (algo).feedbackOp;
            u[135] = feedbackOp >= 0 ? round (p.op[feedbackOp].feedback, 7) : 0;
            u[136] = p.oscSync ? 1 : 0;
            u[137] = round (p.lfoSpeed, 99);
            u[138] = round (p.lfoDelay, 99);
            u[139] = round (p.lfoPitchDepth, 99);
            u[140] = round (p.lfoAmpDepth, 99);
            u[141] = p.lfoSync ? 1 : 0;
            u[142] = (uint8_t) clampTo ((int) p.lfoWave, 5);
            u[143] = (uint8_t) clampTo (p.lfoPitchSens, 7);
            u[144] = (uint8_t) clampTo (p.transpose + 24, 48);

            for (size_t j = 0; j < 10; ++j)
            {
                const auto c = j < voice.name.size() ? voice.name[j] : ' ';
                u[145 + j] = (uint8_t) ((c >= 32 && c < 127) ? c : ' ');
            }

            return u;
        }
    }

    Voice fromPacked (const uint8_t* voice) { return fromData (unpack (voice)); }

    Voice fromUnpacked (const uint8_t* voice)
    {
        Unpacked u;
        std::copy (voice, voice + unpackedSize, u.begin());

        for (auto& b : u)
            b &= 0x7f;

        return fromData (u);
    }

    void toPacked (const Voice& voice, uint8_t* out) { pack (toData (voice), out); }

    std::vector<Voice> parse (const uint8_t* data, size_t size)
    {
        std::vector<Voice> voices;
        auto addBank = [&voices] (const uint8_t* bank)
        {
            for (size_t v = 0; v < 32; ++v)
                voices.push_back (fromPacked (bank + v * packedSize));
        };

        size_t i = 0;

        while (i + 6 <= size)
        {
            // F0 43 0n ff ...: un messaggio del costruttore dei synth FM classici
            if (data[i] != 0xf0 || data[i + 1] != 0x43)
            {
                ++i;
                continue;
            }

            const auto format = data[i + 3];

            if (format == 0x09 && i + 6 + bankData <= size)
            {
                addBank (data + i + 6);
                i += 6 + bankData;
            }
            else if (format == 0x00 && i + 6 + unpackedSize <= size)
            {
                voices.push_back (fromUnpacked (data + i + 6));
                i += 6 + unpackedSize;
            }
            else
            {
                ++i;
            }
        }

        // Nessun messaggio: forse un banco nudo, solo i 4096 byte (o più banchi uno dopo l'altro), se quasi tutte le voci
        // sembrano vere
        if (voices.empty() && size >= bankData && size % bankData == 0)
        {
            int good = 0;

            for (size_t v = 0; v < size / packedSize; ++v)
                good += plausible (data + v * packedSize) ? 1 : 0;

            if (good * 8 >= (int) (size / packedSize) * 7)
                for (size_t start = 0; start + bankData <= size; start += bankData)
                    addBank (data + start);
        }

        return voices;
    }

    std::vector<uint8_t> makeBank (const std::vector<Voice>& voices)
    {
        std::vector<uint8_t> out { 0xf0, 0x43, 0x00, 0x09, 0x20, 0x00 };
        out.resize (6 + bankData);
        Voice empty { "INIT VOICE", initPatch() };

        for (size_t v = 0; v < 32; ++v)
            toPacked (v < voices.size() ? voices[v] : empty, out.data() + 6 + v * packedSize);

        int sum = 0;

        for (size_t j = 6; j < 6 + bankData; ++j)
            sum += out[j];

        out.push_back ((uint8_t) ((128 - (sum & 0x7f)) & 0x7f));
        out.push_back (0xf7);
        return out;
    }

    std::string whatGetsLost (const Patch& p)
    {
        std::vector<std::string> lost;

        if (p.algorithm >= numClassic)
            lost.push_back (p.algorithm == matrixAlgorithm ? "the MATRIX (becomes the closest CLASSIC algorithm)" : "the NEW algorithm (becomes the closest CLASSIC one)");

        for (int k = dxOperators; k < numOperators; ++k)
            if (p.op[k].on && p.op[k].level > 0.0f)
            {
                lost.push_back ("operators 7 and 8");
                break;
            }

        for (int k = 0; k < dxOperators; ++k)
            if (p.op[k].wave != Wave::sine)
            {
                lost.push_back ("the waves that are not sine");
                break;
            }

        const auto algo = p.algorithm < numClassic ? p.algorithm : closestClassic (p);
        const auto feedbackOp = algorithm (algo).feedbackOp;

        for (int k = 0; k < dxOperators; ++k)
            if (k != feedbackOp && p.op[k].feedback > 0.0f)
            {
                lost.push_back ("the feedback on operator " + std::to_string (k + 1));
                break;
            }

        if (p.era > 0.0f || p.cartridgeRot > 0.0f || p.dacGrit || p.keyClick || p.filterMode != FilterMode::off || p.chorus != ChorusMode::off
            || p.delayMix > 0.0f || p.spaceMix > 0.0f)
            lost.push_back ("the FX page (filter, chorus, delay, space, ERA)");

        std::string text;

        for (size_t i = 0; i < lost.size(); ++i)
            text += (i == 0 ? "" : (i + 1 == lost.size() ? " and " : ", ")) + lost[i];

        return text;
    }
}
