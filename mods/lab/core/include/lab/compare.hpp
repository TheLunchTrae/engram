#pragma once

#include <engram/cues.hpp>
#include <engram/patterns.hpp>

#include <optional>
#include <span>
#include <vector>

namespace engram::lab {

// The comparison of a section's click patterns: which of the patterns the
// player has passed with is the easiest for this player to hit consistently.
// docs/developer/lab.md gives the model and the reason for every number.

// Every number the comparison weighs with. The first two are the player's
// settings. The rest are judgment calls: no measurement gives them, and they
// are here, in one place, to be argued with.
struct Weights {
    // Presses a second the player finds comfortable to keep up.
    double comfortCps = 6;
    // The strain penalty, as a share of its full size. 0 turns it off.
    double strainScale = 1;

    // How much a player's timing varies on a click nothing is measured
    // about, in milliseconds, and how many of the player's own samples that
    // assumption is worth.
    double assumedSpreadMs = 20;
    double assumedSamples = 5;
    // What a cue tag does to the assumed spread. A tag does nothing to a
    // spread that is measured.
    double visualCue = 0.9;
    double audioCue = 0.8;
    double noCue = 1.25;
    // Two clicks come about as fast as each other when the times since the
    // inputs before them are within this factor, and the level's own clicks
    // replace the assumed spread from this many of them.
    double similarTempo = 1.5;
    int tempoClicks = 3;
    // The chance of timing a click right when nothing marks the ends of its
    // room and the player has no samples of it.
    double unmarkedHit = 0.97;
    // The chance that a click goes wrong for a reason other than its timing.
    double slip = 0.005;

    // The chance of a pass falls by this share for each press a second above
    // the comfortable rate, kept up for a second.
    double strainPerCps = 0.06;
    // A burst strains from this many times the comfortable rate, by this
    // share for each press a second above it.
    double burstRatio = 1.5;
    double burstPerCps = 0.03;

    // Samples of a click that make its measured spread count in full.
    int fullSamples = 20;
    // How many attempts the estimate is worth against real results, when
    // every click it rates is measured in full and neither pattern has an
    // attempt. It is worth less with every attempt, and nothing from
    // `settledAttempts` on each pattern.
    double estimateAttempts = 8;
    // The latest attempts on a pattern that its pass rate is read from.
    int recentAttempts = 50;
    // Fewer attempts than this on a pattern say nothing by themselves.
    int minAttempts = 10;
    // From this many attempts on each pattern, the pass rates stand alone:
    // a difference that still does not show is a close call, and one that
    // shows can be confident.
    int settledAttempts = 30;
    // How likely the leading pattern must be the easier one for the lab to
    // lean toward it, and to be confident.
    double leaning = 0.8;
    double confident = 0.95;
};

// How much the player's timing varies on one well-sampled click of the
// level, and how long after the input before it the click comes.
struct Habit {
    double intervalMs = 0;
    double spreadMs = 0;
};

// One habit for every click of the level's patterns that has enough samples
// and a known speed.
std::vector<Habit> habitsOf(const ClickAnalysis& analysis, const Weights& weights);

// What the comparison reads besides the section's click statistics.
struct Evidence {
    std::span<const LabTiming> timings;
    // The level's cue tags, of every section, and how near a tag's anchor
    // is to a section's start for the tag to be the section's: the click
    // statistics' `tolerancePct`.
    std::span<const CueTag> tags;
    double tolerancePct = 0;
    std::span<const Habit> habits;
};

// Where a click's room is known from.
enum class Room {
    Unmarked,   // nothing marks an end of it
    Deaths,     // the surviving range, with deaths at an end of it
    Sweep,      // the window a lab sweep found
};

// One click of a pattern, rated.
struct ClickRating {
    int click = 0;              // its place in the pattern
    Room room = Room::Unmarked;
    // The click is chained to the one before it, and rated by the distance
    // between the two.
    bool chained = false;
    double roomX = 0;           // 0 when unmarked
    double spreadX = 0;         // the spread the rating used
    int samples = 0;            // of the player's own, behind that spread
    CueSense cue = CueSense::Unset;
    // A lab sweep would measure the click's room, and none has.
    bool awaitsSweep = false;
    // The chance that the click goes right: it is timed inside its room,
    // and the run lives to the next click as often as the player's runs
    // with the click in its surviving range did.
    double hit = 1;
};

// A pattern of a section by where it is: one of the section's patterns, or
// one of its other patterns, which have too few passes for a death to be
// read against them.
struct Which {
    bool established = true;
    int pattern = 0;

    bool operator==(const Which&) const = default;
};

// One pattern in a comparison with one other: the part of it that the other
// pattern does not have.
struct Side {
    Which which;
    int passes = 0;             // of the whole pattern
    int totalClicks = 0;        // of the whole pattern

    // The clicks from the first one the other pattern does not have.
    std::vector<ClickRating> clicks;
    // The click with the lowest chance, as an index into `clicks`. -1 when
    // the pattern has no click of its own.
    int hardest = -1;
    // The most presses in any one second that ends in this part, and the
    // rate of its two fastest presses. 0 where no speed is known.
    double sustainedCps = 0;
    double peakCps = 0;

    // The estimate and its three parts: every click going right, no click
    // slipped, and the hand keeping up.
    double timing = 1;
    double slips = 1;
    double strain = 1;
    double estimate = 1;
    // How far the estimate rests on measurement, from 0 to 1. In a
    // comparison the two estimates count by the lower of the two.
    double quality = 0;

    // Runs that tell this pattern from the other: all of them, and the
    // latest ones with their passes.
    int practice = 0;
    int attempts = 0;
    int passed = 0;
    // The pass rate the lab expects: the estimate, corrected by the latest
    // attempts.
    double expected = 0;
};

enum class Confidence {
    TooEarly,   // more play or a sweep can still turn it
    CloseCall,  // enough play, and no difference that shows
    Leaning,
    Confident,
};

enum class Basis {
    Estimate,   // room, spread, clicks and strain
    Results,    // pass rates
};

// The part the leading pattern is ahead by.
enum class Reason {
    PassRate,
    Timing,
    Clicks,
    // The rate of presses it keeps up for a second.
    Strain,
    // The rate of its fastest two presses in a row.
    Burst,
};

// A part it is behind by all the same.
enum class Concession {
    None,
    LessRoom,       // its tightest click has less room
    Timing,         // its clicks are harder to time
    MoreClicks,
    MoreStrain,
    LessPractice,
};

// How a difference in practice leaves a duel open. Only pass rates from
// `minAttempts` on each pattern say so.
enum class Split {
    None,
    // The more practiced pattern is clearly ahead by now, and was not after
    // as little practice as the other has had.
    AheadByPractice,
    // The less practiced pattern is clearly ahead of where the other was
    // after as little practice, and not of where the other is by now.
    CatchingUp,
};

// Two patterns against each other. The leader is the one the lab expects to
// pass more often, by however little.
struct Duel {
    Side leader;
    Side other;
    Confidence confidence = Confidence::TooEarly;
    Basis basis = Basis::Estimate;
    // How likely the leader is the easier one: by the latest attempts, and
    // for a leader with more practice than the other also by its attempts
    // when it had as little, whichever says less.
    double chance = 0.5;
    Reason reason = Reason::PassRate;
    Concession concession = Concession::None;

    // What would settle it. The patterns have had different amounts of
    // practice, and that may be what they differ by.
    Split split = Split::None;
    // Attempts to add on each pattern.
    int leaderAttempts = 0;
    int otherAttempts = 0;
    // A sweep of the pattern's clicks would measure room that is not known.
    bool sweepLeader = false;
    bool sweepOther = false;

    // The side of this pattern, which is one of the two, and the side it is
    // up against.
    const Side& of(const Which& which) const { return leader.which == which ? leader : other; }
    const Side& against(const Which& which) const { return leader.which == which ? other : leader; }
};

// The patterns of one section, compared.
struct Comparison {
    int section = 0;
    // The pattern that loses to no other, and it against each of the
    // others: first those there is enough to judge, the least sure first,
    // then those it is too early for.
    Which leading;
    std::vector<Duel> duels;
    // How sure the leading pattern is against the patterns there is enough
    // to judge: that of the first duel. Too early when there is no such
    // pattern, and then nothing is recommended.
    Confidence confidence = Confidence::TooEarly;

    bool recommends() const { return confidence >= Confidence::Leaning; }
};

// The most patterns of a section that are compared: its patterns, most
// passes first, then its other patterns.
inline constexpr std::size_t kMaxCompared = 6;

// One pattern's part against another's. `shared` is how many leading clicks
// the two have in common, which are left out. The runs are not read, and
// every cue tag of the evidence is read as a tag of the pattern's own
// section.
Side rate(const ClickPattern& pattern, int shared, const Evidence& evidence, const Weights& weights);

// Nothing for a section that is not ready, or has only one pattern the
// player has passed with.
std::optional<Comparison> compare(const SectionClicks& section, const Evidence& evidence, const Weights& weights);

} // namespace engram::lab
