#pragma once

namespace engram {

// Every threshold the analysis and the scheduler use. The mod fills this from
// its settings; the defaults here are the shipped defaults.
struct Config {
    // Anchors. Starts within the tolerance of a cluster's most used start are
    // one cluster, and a cluster is a candidate once this many attempts
    // started there. A candidate is an anchor for good when one exact start
    // was used in anchorMinSessions separate sessions: a start position or a
    // saved checkpoint outlives a visit, a practice checkpoint placed by hand
    // does not. Any other candidate is an anchor until more than
    // anchorFreshDays days with attempts have followed its last start.
    double anchorTolerancePct = 0.3;
    int anchorMinAttempts = 3;
    int anchorMinSessions = 3;
    int anchorFreshDays = 3;

    // Attempts flagged for speedhack or noclip stay in the log and are left
    // out of every calculation unless this is set.
    bool countFlagged = false;

    // Acquired: this many passes within a window of consecutive entries.
    int acquirePasses = 5;
    int acquireWindow = 10;

    // Cold attempts are the first entries of each calendar day. A day counts
    // when enough of them pass; maintenance needs that on the most recent
    // days, plus a warm rolling rate.
    int coldAttemptsPerDay = 3;
    int coldPassesPerDay = 2;
    int coldDays = 2;
    int warmPasses = 8;
    int warmWindow = 10;

    // Backward chain: the start moves back when the run to 100% is stable.
    int stablePasses = 3;
    int stableWindow = 5;

    // Growing windows: passes a window needs before the next one is asked for.
    int windowPasses = 1;

    // Interleaved review.
    double weightCold = 0.5;
    double weightRecency = 0.3;
    double weightEnd = 0.2;
    double recencyHalfLifeDays = 2.0;
    int interleaveRun = 3;
};

} // namespace engram
