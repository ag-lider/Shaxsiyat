// Build and run (no Qt needed):
//   g++ -std=c++17 test_scoring.cpp -o test_scoring && ./test_scoring        (Linux)
//   g++ -std=c++17 test_scoring.cpp -o test_scoring.exe ; .\test_scoring.exe  (Windows PowerShell)
#include "scoring.h"
#include <iostream>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { ++failures; std::cout << "FAIL: " << msg << "\n"; } } while (0)

int main() {
    const char *pairs[4] = {"EI", "SN", "TF", "JP"};

    // 1. Four questions per pair (2 "positive", 2 "negative"), 16 types reachable.
    std::vector<std::string> traits;
    std::vector<bool> positive;
    for (int d = 0; d < 4; ++d)
        for (int k = 0; k < 4; ++k) { traits.push_back(pairs[d]); positive.push_back(k % 2 == 0); }

    const char *first = "ENTJ", *second = "ISFP";
    int reached = 0;
    for (int mask = 0; mask < 16; ++mask) {
        std::string want;
        std::vector<int> ans;
        for (int d = 0; d < 4; ++d) {
            const bool wantFirst = (mask >> d) & 1;
            want += wantFirst ? first[d] : second[d];
            for (int k = 0; k < 4; ++k) {
                const bool pos = positive[d * 4 + k];
                const bool agree = (pos == wantFirst);   // agree if the question points where we want to go
                ans.push_back(agree ? 0 : 6);            // 0 = strongly agree, 6 = strongly disagree
            }
        }
        ScoreResult r = calculateScore(traits, positive, ans);
        CHECK(r.code == want, "type " + want + " got " + r.code);
        if (r.code == want) ++reached;
    }
    std::cout << "types reached: " << reached << "/16\n";

    // 2. Same answers always give the same result.
    std::vector<int> a;
    for (size_t i = 0; i < traits.size(); ++i) a.push_back(static_cast<int>((i * 5) % 7));
    CHECK(calculateScore(traits, positive, a).code == calculateScore(traits, positive, a).code, "deterministic");

    // 3. Reversing every answer reverses every letter (when no pair is tied).
    std::vector<int> rev;
    for (int x : a) rev.push_back(6 - x);
    ScoreResult ra = calculateScore(traits, positive, a), rr = calculateScore(traits, positive, rev);
    for (int d = 0; d < 4; ++d) if (ra.sum[d] != 0) CHECK(rr.sum[d] == -ra.sum[d], "reverse flips sum");

    // 4. All neutral (middle circle, id 3): every pair is a tie, 50 percent, first letters.
    std::vector<int> neutral(traits.size(), 3);
    ScoreResult rn = calculateScore(traits, positive, neutral);
    CHECK(rn.code == "ENTJ", "neutral tie rule");
    for (int d = 0; d < 4; ++d) CHECK(rn.percent[d] == 50 && rn.tie[d], "neutral is 50 percent");

    // 5. The circle with id 2 ("Qisman qo'shilaman", mild agree) must count. It used to be
    //    lost because the old code gave it id -1, the same value Qt uses for "nothing selected".
    std::vector<std::string> t1 = {"EI"};
    std::vector<bool> p1 = {true};
    CHECK(calculateScore(t1, p1, {2}).sum[0] == 1, "mild agree counts as +1");
    CHECK(calculateScore(t1, p1, {4}).sum[0] == -1, "mild disagree counts as -1");

    // 6. Unanswered (-4) is ignored.
    CHECK(calculateScore(t1, p1, {-4}).count[0] == 0, "unanswered ignored");

    // 7. Strong agreement on all positive questions gives 100 percent.
    std::vector<int> all0(traits.size());
    for (size_t i = 0; i < traits.size(); ++i) all0[i] = positive[i] ? 0 : 6;
    ScoreResult rs = calculateScore(traits, positive, all0);
    CHECK(rs.code == "ENTJ" && rs.percent[0] == 100, "extreme answers give ENTJ 100%");

    std::cout << (failures ? "SOME TESTS FAILED\n" : "ALL TESTS PASSED\n");
    return failures ? 1 : 0;
}
