#pragma once

namespace engram {

// Parts of the rules that are not settings.
//
// A bar that was met holds until the tally falls more than this many passes
// under it. It applies to the warm bar of maintenance and to the backward
// chain's stable runs, which are both read after every attempt: without it, a
// player whose skill sits at the bar sees the verdict change every few
// attempts.
inline constexpr int kKeepSlack = 1;
// Interleaved review: a section is half stale again once this many attempts
// have followed its last entry.
inline constexpr double kRecencyHalfLifeAttempts = 6;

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

    // Cold attempts are the first entries of each practice day. A day counts
    // when enough of them pass; maintenance needs that on the most recent
    // days, plus a warm rolling rate.
    int coldAttemptsPerDay = 3;
    int coldPassesPerDay = 2;
    int coldDays = 2;
    int warmPasses = 8;
    int warmWindow = 10;

    // Backward chain: the start moves back when the run to 100% is stable.
    int stablePasses = 6;
    int stableWindow = 10;

    // Growing windows: passes a window needs before the next one is asked for.
    int windowPasses = 1;

    // Interleaved review.
    double weightCold = 0.5;
    double weightRecency = 0.3;
    double weightEnd = 0.2;
    double recencyHalfLifeDays = 2.0;
    int interleaveRun = 3;

    // Click statistics. A section shows none until this many of its passes
    // have a click track, and a click pattern is a reference once this many
    // passes followed it.
    int clickMinPasses = 20;
    int clickPatternMinPasses = 3;
    // A killer click took at least this share of the section's latest deaths,
    // and at least this many of them. The latest are this many, or
    // killerMinDeaths when that is more.
    double killerShare = 0.15;
    int killerMinDeaths = 3;
    int killerWindow = 50;
    // Two neighboring clicks are a chain once this many deaths had both
    // clicks inside their own surviving ranges and a gap between them that no
    // pass has.
    int chainMinDeaths = 3;

    // Cue helper. Cues show on every attempt while the section's rolling pass
    // rate is at most cueFadeFrom, on none from cueFadeTo, and on a share
    // that falls in a straight line in between.
    double cueFadeFrom = 0.3;
    double cueFadeTo = 0.8;
};

// The thresholds with those that cannot hold together made to: settings are
// moved one at a time, and nothing keeps a window at least as long as the
// passes asked of it.
Config consistent(Config config);

} // namespace engram
