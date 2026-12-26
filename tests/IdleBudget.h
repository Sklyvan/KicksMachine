#pragma once
// What a waiting render thread may cost (P4-CCH-007 row 6, P4-CCH-008 row 12, D-615).

namespace km::test {

constexpr double kIdleShare = 0.0005; ///< 0.05 percent of a core
/// One poll in 10 ms, and 10 percent. Not from kIdleWaitMs, which it judges.
constexpr double kMostPollsPerMs = 1.1 / 10.0;

struct IdleCost {
    double value = 1.0, limit = kIdleShare;      ///< what is judged
    double added = 1.0, addedLimit = kIdleShare; ///< the thread above the sleeper
    bool whole = true;                           ///< the whole share is judged, not the added one
    [[nodiscard]] double used() const { return value / limit; }
};

/// Where a bare sleeper stays under the budget the thread must too, else the thread may cost at most the
/// budget more than the sleeper.
///
/// Report only (KM_BENCH_REPORT_ONLY=1, D-615) is not the reference machine. A sleeper just under the budget
/// leaves no room there, whatever the thread does, so the thread's own part is judged instead: half of the
/// budget, 2.5 us of the 5 us that 0.05 percent leaves for each of 100 polls a second.
inline IdleCost idleCost(double thread, double sleeper, bool reportOnly) {
    const bool fits = sleeper < kIdleShare;
    IdleCost cost;
    cost.added = thread - sleeper;
    cost.addedLimit = fits && reportOnly ? kIdleShare / 2.0 : kIdleShare;
    cost.whole = fits && !reportOnly;
    cost.value = cost.whole ? thread : cost.added;
    cost.limit = cost.whole ? kIdleShare : cost.addedLimit;
    return cost;
}

} // namespace km::test
