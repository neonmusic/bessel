#include "Algorithms.h"

#include <algorithm>
#include <sstream>
#include <vector>

namespace Fm
{
    namespace
    {
        struct Recipe
        {
            const char* links;     // "6>5 5>4": il 6 modula il 5, il 5 modula il 4
            const char* carriers;  // "1 3"
            const char* feedback;  // "6" (il 6 su sé stesso) o "6<4" (il 6 riceve il feedback dal 4)
            const char* name;
        };

        // I 32 classici (operatori 1…6, il portante in basso)
        const Recipe classic[numClassic] {
            { "2>1 6>5 5>4 4>3",         "1 3",       "6",   "" },
            { "2>1 6>5 5>4 4>3",         "1 3",       "2",   "" },
            { "3>2 2>1 6>5 5>4",         "1 4",       "6",   "" },
            { "3>2 2>1 6>5 5>4",         "1 4",       "6<4", "" },
            { "2>1 4>3 6>5",             "1 3 5",     "6",   "" },
            { "2>1 4>3 6>5",             "1 3 5",     "6<5", "" },
            { "2>1 4>3 5>3 6>5",         "1 3",       "6",   "" },
            { "2>1 4>3 5>3 6>5",         "1 3",       "4",   "" },
            { "2>1 4>3 5>3 6>5",         "1 3",       "2",   "" },
            { "3>2 2>1 5>4 6>4",         "1 4",       "3",   "" },
            { "3>2 2>1 5>4 6>4",         "1 4",       "6",   "" },
            { "2>1 4>3 5>3 6>3",         "1 3",       "2",   "" },
            { "2>1 4>3 5>3 6>3",         "1 3",       "6",   "" },
            { "2>1 4>3 5>4 6>4",         "1 3",       "6",   "" },
            { "2>1 4>3 5>4 6>4",         "1 3",       "2",   "" },
            { "2>1 4>3 3>1 6>5 5>1",     "1",         "6",   "" },
            { "2>1 4>3 3>1 6>5 5>1",     "1",         "2",   "" },
            { "2>1 3>1 6>5 5>4 4>1",     "1",         "3",   "" },
            { "3>2 2>1 6>4 6>5",         "1 4 5",     "6",   "" },
            { "3>1 3>2 5>4 6>4",         "1 2 4",     "3",   "" },
            { "3>1 3>2 6>4 6>5",         "1 2 4 5",   "3",   "" },
            { "2>1 6>3 6>4 6>5",         "1 3 4 5",   "6",   "" },
            { "3>2 6>4 6>5",             "1 2 4 5",   "6",   "" },
            { "6>3 6>4 6>5",             "1 2 3 4 5", "6",   "" },
            { "6>4 6>5",                 "1 2 3 4 5", "6",   "" },
            { "3>2 5>4 6>4",             "1 2 4",     "6",   "" },
            { "3>2 5>4 6>4",             "1 2 4",     "3",   "" },
            { "2>1 5>4 4>3",             "1 3 6",     "5",   "" },
            { "4>3 6>5",                 "1 2 3 5",   "6",   "" },
            { "5>4 4>3",                 "1 2 3 6",   "5",   "" },
            { "6>5",                     "1 2 3 4 5", "6",   "" },
            { "",                        "1 2 3 4 5 6", "6", "" },
        };

        // I 16 nuovi, pensati per otto operatori
        const Recipe fresh[numNew] {
            { "4>3 3>2 2>1 8>7 7>6 6>5",                 "1 5",           "4",   "TWIN TOWERS" },
            { "8>7 7>6 6>5 5>4 4>3 3>2 2>1",             "1",             "8",   "LONG CHAIN" },
            { "2>1 4>3 6>5 8>7",                         "1 3 5 7",       "8",   "FOUR PAIRS" },
            { "",                                        "1 2 3 4 5 6 7 8", "8", "DRAWBARS" },
            { "3>2 2>1 6>5 5>4 8>7",                     "1 4 7",         "8",   "THREE STACKS" },
            { "8>1 8>2 8>3 8>4 8>5 8>6 8>7",             "1 2 3 4 5 6 7", "8",   "SUN" },
            { "2>1 3>1 4>1 5>1 6>1 7>1 8>1",             "1",             "8",   "FUNNEL" },
            { "2>1 4>3 3>1 6>5 5>1 8>7 7>1",             "1",             "8",   "BELL TREE" },
            { "4>3 3>2 2>1 8>7 7>6 6>5 7>2 3>6",         "1 5",           "8",   "CROSSED TOWERS" },
            { "4>1 4>2 4>3 8>5 8>6 8>7",                 "1 2 3 5 6 7",   "8",   "DOUBLE FAN" },
            { "8>6 8>7 6>2 6>3 7>4 7>5",                 "1 2 3 4 5",     "8",   "PYRAMID" },
            { "2>1 8>7 7>6 6>5 5>4 4>3",                 "1 3",           "8",   "STACK AND PAIR" },
            { "8>7 7>6 6>5 5>1 5>2 5>3 5>4",             "1 2 3 4",       "8",   "SHARED STACK" },
            { "3>2 2>1 4>1 5>1 8>7 7>6",                 "1 6",           "3",   "BASS ENGINE" },
            { "2>1 2>3 4>3 4>5 6>5 6>7 8>7 8>1",         "1 3 5 7",       "8",   "CHOIR RING" },
            { "8>7 7>6 6>5 5>4 4>3 3>2 2>1 1>8",         "1",             "8",   "OUROBOROS" },
        };

        Algorithm build (const Recipe& recipe, const std::string& name, bool extraPair)
        {
            Algorithm a;
            a.name = name;
            a.shortName = recipe.name;

            for (int i = 0; i < numOperators; ++i)
                a.feedbackSource[(size_t) i] = i;

            std::istringstream links (recipe.links);
            std::string link;

            while (links >> link)
            {
                const auto source = link[0] - '1', target = link[2] - '1';
                a.links[(size_t) target][(size_t) source] = true;
            }

            std::istringstream carriers (recipe.carriers);
            int c = 0;

            while (carriers >> c)
                a.carrier[(size_t) c - 1] = true;

            const std::string feedback (recipe.feedback);
            a.feedbackOp = feedback[0] - '1';

            if (feedback.size() == 3)
                a.feedbackSource[(size_t) a.feedbackOp] = feedback[2] - '1';

            // Nei classici gli operatori 7 e 8 fanno una coppia in più (8 > 7), che resta muta finché il 7 è a zero
            if (extraPair)
            {
                a.links[6][7] = true;
                a.carrier[6] = true;
            }

            return a;
        }

        std::string twoDigits (int n) { return (n < 10 ? "0" : "") + std::to_string (n); }

        const std::vector<Algorithm>& all()
        {
            static const std::vector<Algorithm> list = []
            {
                std::vector<Algorithm> l;

                for (int i = 0; i < numClassic; ++i)
                    l.push_back (build (classic[i], "CLASSIC " + twoDigits (i + 1), true));

                for (int i = 0; i < numNew; ++i)
                    l.push_back (build (fresh[i], "NEW " + twoDigits (i + 1), false));

                Algorithm matrix;
                matrix.name = "MATRIX";
                matrix.shortName = "FREE ROUTING";

                for (int i = 0; i < numOperators; ++i)
                    matrix.feedbackSource[(size_t) i] = i;

                l.push_back (matrix);
                return l;
            }();

            return list;
        }
    }

    const Algorithm& algorithm (int index)
    {
        const auto& list = all();
        return list[(size_t) std::max (0, std::min (index, (int) list.size() - 1))];
    }

    std::string algorithmName (int index)
    {
        const auto& a = algorithm (index);
        return a.shortName.empty() || index == matrixAlgorithm ? a.name : a.name + " · " + a.shortName;
    }
}
