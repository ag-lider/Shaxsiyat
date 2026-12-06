#pragma once
// ---------------------------------------------------------------------------
// scoring.h - result calculation for the Shaxsiyat test.
// Plain C++17 with no Qt, so it can be compiled and tested on its own
// (see test_scoring.cpp).
//
// Input for every question:
//   trait    : "EI", "SN", "TF" or "JP"
//   positive : true  -> agreeing points to E, N, T or J
//              false -> agreeing points to I, S, F or P
//   answerId : 0..6 = the seven circles from LEFT (strongly agree)
//              to RIGHT (strongly disagree); -4 = not answered
// ---------------------------------------------------------------------------
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

struct ScoreResult {
    int sum[4]     = {0, 0, 0, 0};       // order: EI, SN, TF, JP (positive = E, N, T, J)
    int count[4]   = {0, 0, 0, 0};       // answered questions per pair
    int percent[4] = {50, 50, 50, 50};   // percent toward E, N, T, J (the other side is 100 - percent)
    bool tie[4]    = {false, false, false, false};
    std::string code;                    // for example "ENFJ"
};

inline int traitIndex(const std::string &trait) {
    if (trait == "EI") return 0;
    if (trait == "SN") return 1;
    if (trait == "TF") return 2;
    if (trait == "JP") return 3;
    return -1;
}

inline ScoreResult calculateScore(const std::vector<std::string> &traits,
                                  const std::vector<bool> &positive,
                                  const std::vector<int> &answerIds) {
    ScoreResult r;
    const size_t n = std::min(traits.size(), std::min(positive.size(), answerIds.size()));

    for (size_t i = 0; i < n; ++i) {
        const int id = answerIds[i];
        if (id < 0 || id > 6) continue;              // unanswered (-4) or invalid
        const int d = traitIndex(traits[i]);
        if (d < 0) continue;
        const int agree = 3 - id;                    // +3 strongly agree ... -3 strongly disagree
        r.sum[d] += positive[i] ? agree : -agree;
        r.count[d] += 1;
    }

    const char *firstLetters  = "ENTJ";
    const char *secondLetters = "ISFP";
    for (int d = 0; d < 4; ++d) {
        const int maxScore = 3 * std::max(r.count[d], 1);
        r.percent[d] = static_cast<int>(std::lround(50.0 + 50.0 * r.sum[d] / maxScore));
        r.tie[d] = (r.sum[d] == 0);
        // Rule: a pair that ends exactly in the middle gets its first letter (E, N, T, J).
        r.code += (r.sum[d] >= 0) ? firstLetters[d] : secondLetters[d];
    }
    return r;
}
