#pragma once
// km_bench exit policy (DECISIONS D-022, D-140). Budget gates are only meaningful on the reference
// machine (BRIEF 9b): there an over-budget run fails the process. Shared CI runners set
// KM_BENCH_REPORT_ONLY=1 (bench.yml), where over-budget runs are printed and recorded but the
// process exits 0. Header only, so the unit tests check the policy without Google Benchmark.

#include <array>
#include <cstddef>
#include <string_view>

namespace km::bench {

/// True when the KM_BENCH_REPORT_ONLY value is exactly "1" (nullptr: unset).
constexpr bool reportOnly(const char* env) noexcept {
    return env != nullptr && env[0] == '1' && env[1] == '\0';
}

/// Process exit code for `overBudget` over-budget runs.
constexpr int exitCode(int overBudget, bool reportOnlyMode) noexcept {
    return overBudget > 0 && !reportOnlyMode ? 1 : 0;
}

/// Re-measure rounds for the confirming re-measure (D-125): `rounds` when the gate decides, none
/// in report-only mode, where nothing is decided and every reference case on a shared runner
/// reads over the share (re-measuring them all would push bench.yml past its time limit, D-127).
constexpr int confirmRounds(int rounds, bool reportOnlyMode) noexcept {
    return reportOnlyMode ? 0 : rounds;
}

/// Confirming re-measure (D-125): a reading `first` above `share` (or NaN) is re-measured with
/// `measure()` up to `rounds` times, stopping at the first reading at or under the share. Returns
/// the best (lowest) reading. These rounds run straight after the case, so they span only
/// seconds; a case still over after them is not failed yet but confirmed again at the end of the
/// pass, time-separated (confirmDeferred(), D-166).
template <typename Measure>
double confirmedBest(double first, double share, int rounds, Measure&& measure) {
    double best = first;
    for (int i = 0; i < rounds && !(best <= share); ++i) {
        const double r = measure();
        if (r < best || best != best) best = r; // also replaces a NaN first reading
    }
    return best;
}

// ---- Time-separated confirmation (D-166, amends D-125) ----
// A load burst of several seconds can cover a case and its back-to-back re-measure rounds (PR #7
// round 6: sine fold read 156.2 ms in a full pass, 91 to 97 ms isolated). So a case still over
// after the immediate rounds is only marked pending; once the whole pass has run, the pending
// cases are re-measured in rounds separated by a growing back-off, and a case fails only when
// its in-pass reading and every end-of-pass round read over its threshold.

/// End-of-pass rounds on the reference machine (confirmRounds() makes it 0 in report-only mode).
inline constexpr int kDeferredConfirmRounds = 3;

/// Back-off before end-of-pass round `round` (1-based), in seconds: 10, 30, 90 (x3 per round).
constexpr double deferredBackoffSeconds(int round) noexcept {
    double s = 10.0;
    for (int i = 1; i < round; ++i) s *= 3.0;
    return s;
}

/// One case over its threshold after the immediate rounds.
struct PendingCase {
    double bestMs;      ///< lowest reading so far (NaN counts as over)
    double thresholdMs; ///< the share, or a listed case's bound (confirmThreshold())
    bool over = true;   ///< still over after the rounds so far
};

/// Time-separated confirmation (D-166): for round r = 1..rounds, while any case is still over,
/// `wait(deferredBackoffSeconds(r))`, then `measure(i)` once for every case i still over. A case
/// clears at its first reading at or under its threshold and keeps its lowest reading. Returns
/// the number of cases still over (those fail the gate).
template <typename Wait, typename Measure>
int confirmDeferred(PendingCase* cases, std::size_t count, int rounds, Wait&& wait, Measure&& measure) {
    int over = 0;
    for (std::size_t i = 0; i < count; ++i) {
        cases[i].over = !(cases[i].bestMs <= cases[i].thresholdMs);
        if (cases[i].over) ++over;
    }
    for (int r = 1; r <= rounds && over > 0; ++r) {
        wait(deferredBackoffSeconds(r));
        for (std::size_t i = 0; i < count; ++i) {
            if (!cases[i].over) continue;
            const double v = measure(i);
            if (v < cases[i].bestMs || cases[i].bestMs != cases[i].bestMs) cases[i].bestMs = v;
            if (cases[i].bestMs <= cases[i].thresholdMs) {
                cases[i].over = false;
                --over;
            }
        }
    }
    return over;
}

// ---- Known-over list (D-139) ----
// Cases of group layouts that the D-139 rule rejects (NonlinearStage::checkLayout(): above drive
// 16, two or more shapers of one oversampling group outside their exactly linear range) stay in
// BM_WorstCaseKick2s and are printed, but are over the 120 ms shaper share by construction. Each
// carries a cost bound: the worst confirmed reading across the recorded runs plus 10%, and the
// BLOCKERS entry that tracks the layout. On the reference machine the gate exits 0 only when no
// case outside the list is over the share, and fails when a listed case exceeds its bound.

/// Margin of a listed case's bound over its worst confirmed reading.
inline constexpr double kKnownOverMargin = 1.10;

struct KnownOver {
    std::string_view caseName;   ///< worst::caseName() in bench_dsp.cpp, matched exactly
    double worstConfirmedMs;     ///< the reading (thread CPU ms) the bound was set from; pinned (D-167)
    std::string_view blockers;   ///< the docs/BLOCKERS.md entry that tracks it
    /// Highest reading on record (thread CPU ms), for the record only: above worstConfirmedMs for
    /// two entries set before a higher reading came in. The bound is NOT raised from it (rule 8,
    /// D-167); 0 when it equals worstConfirmedMs.
    double worstOnRecordMs = 0.0;
    /// BM_WorstCaseKick2s drive index (Arg 1) the entry covers; -1 for every drive (kKnownOver).
    int driveArg = -1;
    constexpr double boundMs() const noexcept { return worstConfirmedMs * kKnownOverMargin; }
    constexpr double recordMs() const noexcept { return worstOnRecordMs > 0.0 ? worstOnRecordMs : worstConfirmedMs; }
};

inline constexpr std::string_view kKnownOverBlockers = "docs/BLOCKERS.md, NOTE D-139 rejected group layouts";

/// The list of rejected layouts (D-139), one entry per case name for every drive above 16.
/// [diode asym 0.5, hard clip]: bound set from 161.3 ms (the reviewer's run in PR #7 round 5; the
/// fixer's run in round 4 read 154.2 ms), 177.4 ms; the worst reading on record is 169.5 ms
/// (the fixer's second run in round 5), inside the bound. [diode asym 0.5, tanh unity]: bound set
/// from 223.2 ms (worst of the fixer's two runs in round 5), 245.5 ms; the reviewer's round-6
/// reading 229.6 ms is the worst on record, inside the bound. The other two pairs: the worst of
/// two runs in round 5, bounds 245.1 and 233.9 ms; [diode asym 0.5, diode asym 0.5] read 243.3 ms
/// at drive 10.2 in the round-6 full gate pass (D-165), inside its 245.1 ms bound by 1.8 ms. The bounds stand (rule 8 forbids raising a
/// pinned value, D-167); load bursts are handled by the time-separated confirmation (D-166).
inline constexpr KnownOver kKnownOver[] = {
    {"[diode asym 0.5, hard clip]", 161.3, kKnownOverBlockers, 169.5},
    {"[diode asym 0.5, tanh unity]", 223.2, kKnownOverBlockers, 229.6},
    {"[diode asym 0.5, diode asym 0.5]", 222.8, kKnownOverBlockers, 243.3},
    {"[tanh, tanh]", 212.6, kKnownOverBlockers},
};

/// The rejected-layout entry for `caseName`, or nullptr when the case is not listed.
constexpr const KnownOver* findKnownOver(std::string_view caseName) noexcept {
    for (const KnownOver& k : kKnownOver)
        if (k.caseName == caseName) return &k;
    return nullptr;
}

// ---- Rejected multi-shaper cases at the D-190 drives, per drive (D-191) ----
// The multi-shaper cases also run at drive indices 2 (the last accepted float of the two-shaper
// limit), 3 (just above it) and 4 (a moderate drive, where the ADAA2 cost of curved shapers
// peaks); see gateDrive() in bench_dsp.cpp. A case whose layout checkLayout() rejects at one of
// those drives and that is new there is listed here per case name AND drive, with a bound by the
// D-139 formula (worst of at least two fresh runs + 10%). A rejected case with no entry here is
// decided by its kKnownOver entry (by name; those bounds are pinned, D-167).

inline constexpr std::string_view kRejectedPerDriveBlockers = kKnownOverBlockers;

/// Readings: reference machine, PR #7 round 8 (D-191), each case's confirmed reading (lowest of
/// the in-pass and the time-separated rounds, D-166), worst over the 13 inputs, worst of two fresh
/// runs (run 1 / run 2: 217.3 / 216.2, 215.4 / 207.0, 145.1 / 151.9, 147.0 / 145.3 ms);
/// worstOnRecordMs is the highest in-pass reading on record when it is above the bound's basis.
/// The rejected layouts run the fail-safe 16x, hence the cost.
inline constexpr std::array<KnownOver, 4> kKnownOverRejectedPerDrive{{
    {"[diode asym 0.5, diode asym 0.5]", 217.3, kRejectedPerDriveBlockers, 0.0, 2},
    {"[diode asym 0.5, diode asym 0.5]", 215.4, kRejectedPerDriveBlockers, 226.6, 3},
    {"[waveshaper atan, hard clip 2.0]", 151.9, kRejectedPerDriveBlockers, 154.9, 3},
    {"[waveshaper atan, hard clip at drive]", 147.0, kRejectedPerDriveBlockers, 152.4, 3},
}};

/// The per-drive rejected entry for `caseName` at drive index `driveArg`, or nullptr.
constexpr const KnownOver* findKnownOverRejected(std::string_view caseName, int driveArg) noexcept {
    for (const KnownOver& k : kKnownOverRejectedPerDrive)
        if (k.caseName == caseName && k.driveArg == driveArg) return &k;
    return nullptr;
}

// ---- Accepted multi-shaper groups at reference 16x over the share (D-165, emptied by D-190) ----
// D-165 ran groups with two or more shapers outside their linear range at reference FIR 16x
// between two limits and listed the cases over the 120 ms share here. D-190 drops that tier (its
// cost is over the share: 148 to 209 ms), so no accepted layout runs 16x and the list is empty.
// It stays as the place for such an entry, which would need a new decision.

inline constexpr std::string_view kAccepted16xBlockers =
    "docs/BLOCKERS.md, NOTE D-165 accepted multi-shaper groups at reference 16x over the share";

inline constexpr std::array<KnownOver, 0> kKnownOverAccepted16x{};

/// The accepted-16x entry for `caseName` at drive index `driveArg`, or nullptr.
constexpr const KnownOver* findKnownOverAccepted(std::string_view caseName, int driveArg) noexcept {
    for (const KnownOver& k : kKnownOverAccepted16x)
        if (k.caseName == caseName && k.driveArg == driveArg) return &k;
    return nullptr;
}

/// The entry that decides a reference case (D-168, D-191), chosen by its layout: a case whose
/// layout checkLayout() rejects is decided by its per-drive rejected entry when it has one, else
/// by kKnownOver (by name); an accepted case never is, only by kKnownOverAccepted16x at its drive
/// (or by the share when it has no entry).
constexpr const KnownOver* knownOverFor(std::string_view caseName, int driveArg, bool layoutSupported) noexcept {
    if (layoutSupported) return findKnownOverAccepted(caseName, driveArg);
    if (const KnownOver* k = findKnownOverRejected(caseName, driveArg)) return k;
    return findKnownOver(caseName);
}

/// Bench setup check (D-168), per registered reference case: a rejected layout must be on
/// kKnownOver or on kKnownOverRejectedPerDrive at its drive, and must not have an accepted-16x
/// entry; an accepted one must not have a per-drive rejected entry. True when consistent. The
/// converse (every kKnownOver name has a rejected case, every per-drive entry a rejected case at
/// its drive, every accepted-16x entry an accepted one) is checked over all registered cases by
/// km_bench before the pass.
constexpr bool listingConsistent(std::string_view caseName, int driveArg, bool layoutSupported) noexcept {
    if (layoutSupported) return findKnownOverRejected(caseName, driveArg) == nullptr;
    return (findKnownOver(caseName) != nullptr || findKnownOverRejected(caseName, driveArg) != nullptr) &&
           findKnownOverAccepted(caseName, driveArg) == nullptr;
}

enum class CaseVerdict {
    Under,     ///< at or under the share
    KnownOver, ///< listed, over the share, at or under its bound: printed, does not fail
    OverBound, ///< listed and over its bound (or NaN): fails
    Over,      ///< not listed and over the share (or NaN): fails
};

/// Verdict for a case's confirmed best reading. `known`: its list entry, or nullptr.
constexpr CaseVerdict caseVerdict(double bestMs, double shareMs, const KnownOver* known) noexcept {
    if (bestMs <= shareMs) return CaseVerdict::Under;
    if (known != nullptr) return bestMs <= known->boundMs() ? CaseVerdict::KnownOver : CaseVerdict::OverBound;
    return CaseVerdict::Over;
}

/// True for the verdicts that count toward exitCode().
constexpr bool failsGate(CaseVerdict v) noexcept { return v == CaseVerdict::OverBound || v == CaseVerdict::Over; }

/// Reading above which the confirming re-measure (D-125) runs: the share, or a listed case's bound
/// (a listed case is over the share on every run, so only its bound is decided).
constexpr double confirmThreshold(double shareMs, const KnownOver* known) noexcept {
    return known != nullptr ? known->boundMs() : shareMs;
}

/// Labels for over-share readings. In report-only mode nothing is re-measured (D-127), so a
/// reading over the share there is unconfirmed.
constexpr std::string_view overLabel(bool reportOnlyMode) noexcept {
    return reportOnlyMode ? "OVER BUDGET (unconfirmed, report only)" : "OVER BUDGET";
}
constexpr std::string_view knownOverLabel(bool reportOnlyMode) noexcept {
    return reportOnlyMode ? "KNOWN OVER (unconfirmed, report only)" : "KNOWN OVER";
}

} // namespace km::bench
