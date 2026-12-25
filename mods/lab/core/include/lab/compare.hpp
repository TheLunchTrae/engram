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

    // Samples of a click that make its spread one of the player's habits.
    int habitSamples = 20;
    // Two estimates' timing parts closer than this, as a share, are as good
    // as equal: samples say no more than that of a spread.
    double timingNoise = 0.05;
    // The latest attempts on a pattern that its pass rate is read from.
    int recentAttempts = 50;
    // Fewer attempts than this on a pattern say nothing by themselves. The
    // same goes for the samples of a click, and for attempts on a pattern in
    // the stretch of play that both patterns were played in.
    int minAttempts = 10;
    // From this many attempts on each pattern, a difference that still does
    // not show is a close call, and one that shows can be confident.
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
    // The lab's timings and the player's cue tags for the level, of every
    // section, and how near an anchor is to a section's start for them to be
    // the section's: the click statistics' `tolerancePct`.
    std::span<const LabTiming> timings;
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
    // The sweep found no end of the room on one side or on both.
    bool open = false;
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
    // The estimate rests on measurement: the part has a click, and each of
    // its clicks has a sweep or enough samples.
    bool measured = false;
    // The room of the click with the least of it, as a time. Nothing where
    // no click has a room with its ends marked at a known speed.
    std::optional<double> leastRoomMs;

    // Runs that tell this pattern from the other: all of them, and the
    // latest ones with their passes.
    int practice = 0;
    int attempts = 0;
    int passed = 0;
    // The pass rate the latest attempts lead to expect.
    double expected = 0;
};

enum class Confidence {
    TooEarly,   // more play can still turn it
    CloseCall,  // enough play, and no difference that shows
    Leaning,
    Confident,
};

// A part of the estimate that one pattern is ahead by.
enum class Part {
    Timing,
    Clicks,
    // The rate of presses it keeps up for a second.
    Strain,
    // The rate of its fastest two presses in a row.
    Burst,
};

// The pattern of a duel that the estimate is for, and the part that it is
// furthest ahead by.
struct Favorite {
    Which which;
    Part part = Part::Timing;

    bool operator==(const Favorite&) const = default;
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
// pass more often, by however little, and of equals the estimate's favorite.
struct Duel {
    Side leader;
    Side other;
    // By the pass rates alone.
    Confidence confidence = Confidence::TooEarly;
    // How likely the leader is the easier one: by the latest attempts, and
    // for a leader with more practice than the other also by its attempts
    // when it had as little, whichever says less.
    double chance = 0.5;
    // What the estimate says. Nothing where a side is not measured, or the
    // two are as good as equal.
    std::optional<Favorite> favorite;

    // What would settle it. The patterns have had different amounts of
    // practice, and that may be what they differ by.
    Split split = Split::None;
    // Too few of the other's latest attempts came after the first ones of the
    // leader: what it is ahead by may be that the player got better at the
    // section. It is a leaning then, however large the lead.
    bool apart = false;
    // Attempts to add on each pattern until there is enough to judge by.
    int leaderAttempts = 0;
    int otherAttempts = 0;
    // A sweep of the pattern's clicks would measure room that is not known.
    bool sweepLeader = false;
    bool sweepOther = false;

    // A close call that the estimate breaks. It does so only for the leader:
    // an estimate against the pass rates is as often wrong as right.
    bool broken() const {
        return confidence == Confidence::CloseCall && favorite && favorite->which == leader.which;
    }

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

    // A close call that the estimate breaks for the leading pattern, against
    // every pattern that is level with it.
    bool broken = false;

    bool recommends() const { return confidence >= Confidence::Leaning; }
};

// The most patterns of a section that are compared: its patterns, most
// passes first, then its other patterns.
inline constexpr std::size_t kMaxCompared = 6;

// One pattern's part against another's. `shared` is how many leading clicks
// the two have in common, which are left out. The runs are not read, and
// every timing and cue tag of the evidence is read as one of the pattern's
// own section.
Side rate(const ClickPattern& pattern, int shared, const Evidence& evidence, const Weights& weights);

// Nothing for a section that is not ready, or has only one pattern the
// player has passed with.
std::optional<Comparison> compare(const SectionClicks& section, const Evidence& evidence, const Weights& weights);

// Every section's comparison, in level order. The statistics are of the level
// as the game deals it or of one case, and only the timings that go with them
// are read, so that no comparison mixes cases. A cue tag is the player's note
// on a click and no measurement, and is read whatever case it was set on.
std::vector<Comparison> compareAll(
    const ClickAnalysis& analysis, std::span<const LabTiming> timings, std::span<const CueTag> tags,
    const Weights& weights
);

} // namespace engram::lab
