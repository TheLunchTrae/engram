#include "lab/compare.hpp"

#include "lab/recording.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>

namespace engram::lab {

namespace {

// A click this long after the input before it, or longer, or with no input
// before it, is a slow one.
constexpr double kSlowMs = 1000.0;

// A spread below half a step is a click the game times, such as one
// buffered before a landing. It says nothing about the player's timing.
constexpr double kLeastHabitMs = 1000.0 / kStepsPerSecond / 2.0;

// Less than this share of the chance of a pass is too little to name.
constexpr double kWorthNaming = 0.01;

double median(std::vector<double>& values) {
    if (values.empty()) return 0;
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    return values.size() % 2 == 1 ? values[middle] : (values[middle - 1] + values[middle]) / 2;
}

// The chance that a normally distributed value lies more than `z` standard
// deviations below its mean.
double tail(double z) {
    return 0.5 * std::erfc(z / std::numbers::sqrt2);
}

// How long after the input before it click `i` of the pattern comes.
double intervalMs(const ClickPattern& pattern, std::size_t i) {
    if (i == 0) return kSlowMs;
    const ClickStat& click = pattern.clicks[i];
    const ClickStat& before = pattern.clicks[i - 1];
    const auto ms = toMs(click.centerX - before.centerX, click.speed > 0 ? click.speed : before.speed);
    return ms && *ms > 0 ? std::min(*ms, kSlowMs) : kSlowMs;
}

// The spread to assume for a click that comes `interval` after the input
// before it: the player's typical spread on the level's clicks that come
// about as fast, then on all of them, then the weights' own.
double assumedSpreadMs(std::span<const Habit> habits, double interval, const Weights& weights) {
    std::vector<double> similar;
    std::vector<double> all;
    for (const Habit& habit : habits) {
        all.push_back(habit.spreadMs);
        const auto [shorter, longer] = std::minmax(habit.intervalMs, interval);
        if (shorter > 0 && longer / shorter <= weights.similarTempo) similar.push_back(habit.spreadMs);
    }
    const auto enough = static_cast<std::size_t>(std::max(1, weights.tempoClicks));
    if (similar.size() >= enough) return median(similar);
    if (all.size() >= enough) return median(all);
    return weights.assumedSpreadMs;
}

double cueFactor(CueSense sense, const Weights& weights) {
    switch (sense) {
        case CueSense::Unset: return 1;
        case CueSense::Visual: return weights.visualCue;
        case CueSense::Audio: return weights.audioCue;
        case CueSense::None: return weights.noCue;
    }
    return 1;
}

// A spread measured over `samples`, pulled toward an assumed one that is
// worth `assumedSamples`. Spreads are scales, so the two meet on a
// logarithmic one: twice the assumed spread and half of it are as far off.
// A measured spread below `least`, which is all that whole steps can show,
// counts as `least`.
double blend(double measured, int samples, double least, double assumed, double assumedSamples) {
    const double count = std::max(0, samples);
    const double total = count + assumedSamples;
    measured = std::max(measured, least);
    if (!(total > 0) || !(assumed > 0)) return measured;
    if (!(measured > 0)) return count > 0 ? 0 : assumed;
    return std::exp((assumedSamples * std::log(assumed) + count * std::log(measured)) / total);
}

ClickRating rateClick(const ClickPattern& pattern, std::size_t i, const Evidence& evidence, const Weights& weights) {
    const ClickStat& click = pattern.clicks[i];
    ClickRating rating;
    rating.click = static_cast<int>(i);
    rating.cue = cueSenseOf(pattern.clicks, i, evidence.tags);

    // The game applies inputs at steps unless a mod splits them, so a range
    // of x that survived holds one step more of room than its width: the
    // step its last x belongs to. A sweep's window holds as much more as its
    // shifts were apart, which is less than a step for a click the lab moves
    // inside steps.
    const double step = click.speed > 0 ? click.speed / kStepsPerSecond : 0;
    const bool chained = i > 0 && i - 1 < pattern.links.size() && pattern.links[i - 1].dependent;
    const bool leadsChain = i < pattern.links.size() && pattern.links[i].dependent;
    // A sweep moves one click while its neighbors stand still, so for a
    // click that others depend on it measures the distance to them, which
    // their own ratings count already.
    const bool sweepCounts = chained || !leadsChain;
    const LabTiming* timing = sweepCounts ? timingFor(pattern.clicks, i, evidence.timings) : nullptr;
    rating.awaitsSweep = sweepCounts && !timing;
    const int sweepEnds = timing ? (timing->lowOpen ? 0 : 1) + (timing->highOpen ? 0 : 1) : 0;
    const double sweepRoom = timing ? timing->highX - timing->lowX + step * timing->grain : 0;

    double measured = click.spreadX;
    rating.samples = click.samples;
    // The ends of the room that something marks.
    int ends = 0;
    // Deaths that the room does not explain: the click was where it
    // survives, and the run died before the next click all the same. They
    // are a share of the samples that were inside the room.
    int unexplained = click.deaths.inRange;
    int outside = click.deaths.early + click.deaths.late;
    if (chained) {
        const ClickLink& link = pattern.links[i - 1];
        measured = link.spreadGap;
        rating.samples = link.gapSamples;
        rating.chained = true;
        rating.room = timing ? Room::Sweep : Room::Deaths;
        rating.roomX = timing ? sweepRoom : link.highGap - link.lowGap + step;
        ends = timing ? sweepEnds : 2;
        // A distance that no pass has is the room's own account of a death.
        unexplained = link.inRangeDeaths - link.offGapDeaths;
        outside += link.offGapDeaths;
    } else if (timing) {
        rating.room = Room::Sweep;
        rating.roomX = sweepRoom;
        ends = sweepEnds;
    } else if (click.deaths.early + click.deaths.late > 0) {
        rating.room = Room::Deaths;
        rating.roomX = click.highX - click.lowX + step;
        ends = (click.deaths.early > 0 ? 1 : 0) + (click.deaths.late > 0 ? 1 : 0);
    }
    rating.open = timing && sweepEnds < 2;
    // The timing part counts no miss past an open end, so the deaths there
    // count besides. Which end a distance that no pass has was past is not
    // known.
    if (rating.open) {
        const int past = (timing->lowOpen ? click.deaths.early : 0) + (timing->highOpen ? click.deaths.late : 0)
            + (chained ? pattern.links[i - 1].offGapDeaths : 0);
        outside -= past;
        unexplained += past;
    }
    // Only a click whose speed is not known has a room without the step,
    // and one of no width is nothing to rate a spread against.
    if (!(rating.roomX > 0)) {
        rating.room = Room::Unmarked;
        rating.roomX = 0;
    }

    // The assumed spread is a time, which only a known speed turns into x.
    double assumed = 0;
    double assumedSamples = 0;
    if (click.speed > 0) {
        assumed = assumedSpreadMs(evidence.habits, intervalMs(pattern, i), weights) * cueFactor(rating.cue, weights)
            * click.speed / 1000.0;
        assumedSamples = std::max(0.0, weights.assumedSamples);
    }
    // Positions a step apart spread by this much even when every click
    // lands in the same step.
    const double least = step / std::sqrt(12.0);
    rating.spreadX = blend(measured, rating.samples, least, assumed, assumedSamples);

    // The player aims at the middle of the room and misses past an end of
    // it. Where no death says where the room ends, the timing is not known
    // to go wrong, and the click starts out a little short of certain.
    const bool unmarked = rating.room == Room::Unmarked;
    const double timed = unmarked || !(rating.spreadX > 0) ? 1 : 1 - ends * tail(rating.roomX / (2 * rating.spreadX));
    // The share of the runs that got here, less those that mistimed the
    // click, that lived to the next one. A run in which the click never
    // came, or another came in its place, has no sample of it and is lost.
    // Every run that lived makes it likelier that the next one does.
    const int unmade = click.deaths.missing + click.deaths.extra;
    const double count = std::max(0, rating.samples - outside) + unmade;
    const double worth = std::max(0.0, weights.assumedSamples);
    const double lost = std::clamp(static_cast<double>(unexplained + unmade), 0.0, count);
    const double start = unmarked ? weights.unmarkedHit : 1;
    const double lived = count + worth > 0 ? (count - lost + worth * start) / (count + worth) : start;
    rating.hit = std::clamp(timed * lived, 0.0, 1.0);
    return rating;
}

// What a side's presses cost by the rate it keeps up for a second, and by
// its fastest two in a row.
double keptCost(const Side& side, const Weights& weights) {
    return weights.strainPerCps * std::max(0.0, side.sustainedCps - weights.comfortCps);
}

double burstCost(const Side& side, const Weights& weights) {
    return weights.burstPerCps * std::max(0.0, side.peakCps - weights.comfortCps * weights.burstRatio);
}

// The fastest the part from click `first` asks the hand to go.
void rateStrain(const ClickPattern& pattern, std::size_t first, const Weights& weights, Side& side) {
    struct Press {
        int button = 1;
        int player = 1;
        double ms = 0;
        bool own = false;
    };
    std::vector<Press> presses;
    double at = 0;
    for (std::size_t i = 0; i < pattern.clicks.size(); ++i) {
        const ClickStat& click = pattern.clicks[i];
        if (i > 0) {
            const ClickStat& before = pattern.clicks[i - 1];
            const auto ms = toMs(click.centerX - before.centerX, click.speed > 0 ? click.speed : before.speed);
            // Without a speed there is no time, and no strain to rate.
            if (!ms) return;
            at += std::max(0.0, *ms);
        }
        if (click.kind.push) presses.push_back({click.kind.button, click.kind.player, at, i >= first});
    }

    for (std::size_t i = 0; i < presses.size(); ++i) {
        const Press& press = presses[i];
        if (!press.own) continue;
        int inOneSecond = 0;
        bool before = false;
        for (std::size_t back = i + 1; back-- > 0;) {
            const Press& earlier = presses[back];
            // One hand's finger is one button of one player.
            if (earlier.button != press.button || earlier.player != press.player) continue;
            const double gap = press.ms - earlier.ms;
            if (gap >= 1000.0) break;
            ++inOneSecond;
            if (back != i && !before) {
                before = true;
                // No two presses are closer than a step.
                const double rate = gap > 0 ? std::min(1000.0 / gap, kStepsPerSecond) : kStepsPerSecond;
                side.peakCps = std::max(side.peakCps, rate);
            }
        }
        side.sustainedCps = std::max(side.sustainedCps, static_cast<double>(inOneSecond));
    }

    const double cost = keptCost(side, weights) + burstCost(side, weights);
    side.strain = std::exp(-std::max(0.0, weights.strainScale) * cost);
}

// A pass rate as it is known: its expected value, and how unsure that is.
struct Rate {
    double mean = 0.5;
    double variance = 0;
};

// The chance that the first rate is the higher one.
double ahead(const Rate& a, const Rate& b) {
    const double spread = std::sqrt(a.variance + b.variance);
    if (!(spread > 0)) return a.mean > b.mean ? 1 : (a.mean < b.mean ? 0 : 0.5);
    return 1 - tail((a.mean - b.mean) / spread);
}

struct Tally {
    int attempts = 0;
    int passed = 0;

    // The pass rate, starting from one pass and one death, which stand for
    // knowing nothing.
    Rate rate() const {
        const double total = attempts + 2;
        const double mean = (passed + 1) / total;
        return {mean, mean * (1 - mean) / (total + 1)};
    }
};

// A run that tells a pattern from another, by its place in the section's
// history.
struct Run {
    int entry = 0;
    bool passed = false;
};

// The last `window` of the first `upTo` runs.
Tally tally(const std::vector<Run>& runs, std::size_t upTo, int window) {
    upTo = std::min(upTo, runs.size());
    const std::size_t from = upTo - std::min(upTo, static_cast<std::size_t>(std::max(0, window)));
    Tally result;
    for (std::size_t i = from; i < upTo; ++i) {
        ++result.attempts;
        result.passed += runs[i].passed ? 1 : 0;
    }
    return result;
}

struct Candidate {
    const ClickPattern* pattern = nullptr;
    Which which;
    // Its place among the section's patterns followed by its other
    // patterns, which is how a run names the patterns it does not tell
    // apart.
    int place = 0;
};

// The candidate's runs that tell it from `other`, in the order they were
// played. A pattern with too few passes has no death read against it, so its
// passes say nothing about its pass rate.
std::vector<Run> runsOf(const Candidate& candidate, const Candidate& other) {
    std::vector<Run> runs;
    if (!candidate.which.established) return runs;
    for (const PatternOutcome& outcome : candidate.pattern->outcomes) {
        if (!outcome.tellsFrom(other.place)) continue;
        runs.push_back({outcome.entry, outcome.passed});
    }
    return runs;
}

// Those of the other pattern's latest attempts that came after the first
// `head` of the leader's latest.
Tally tallyAfter(std::span<const Run> leader, std::span<const Run> other, int head, int window) {
    const auto latest = [&](std::span<const Run> runs) {
        return runs.last(std::min(runs.size(), static_cast<std::size_t>(std::max(0, window))));
    };
    leader = latest(leader);
    leader = leader.first(std::min(leader.size(), static_cast<std::size_t>(std::max(0, head))));
    Tally result;
    for (const Run& run : latest(other)) {
        if (!leader.empty() && run.entry <= leader.back().entry) continue;
        ++result.attempts;
        result.passed += run.passed ? 1 : 0;
    }
    return result;
}

// The side the estimate is for, and by what. Two timing parts that are
// nearly equal say nothing, so that what is known exactly decides: how many
// clicks there are, and how fast they come.
std::optional<Favorite> favoriteOf(const Side& a, const Side& b, const Weights& weights) {
    if (!a.measured || !b.measured) return std::nullopt;
    const auto ahead = [](double mine, double others) {
        return std::log(std::max(mine, 1e-9)) - std::log(std::max(others, 1e-9));
    };
    double timing = ahead(a.timing, b.timing);
    if (std::abs(timing) < -std::log(1 - std::clamp(weights.timingNoise, 0.0, 0.99))) timing = 0;
    double clicks = ahead(a.slips, b.slips);
    double strain = ahead(a.strain, b.strain);
    const double total = timing + clicks + strain;
    if (std::abs(total) < kWorthNaming) return std::nullopt;

    const bool first = total > 0;
    const Side& favored = first ? a : b;
    const Side& other = first ? b : a;
    if (!first) {
        timing = -timing;
        clicks = -clicks;
        strain = -strain;
    }
    if (timing >= clicks && timing >= strain) return Favorite{favored.which, Part::Timing};
    if (clicks >= strain) return Favorite{favored.which, Part::Clicks};
    // The rate kept up for a second, or the fastest two presses, whichever
    // saves more.
    const double kept = keptCost(other, weights) - keptCost(favored, weights);
    const double burst = burstCost(other, weights) - burstCost(favored, weights);
    return Favorite{favored.which, kept >= burst ? Part::Strain : Part::Burst};
}

Duel duel(const Candidate& a, const Candidate& b, const Evidence& evidence, const Weights& weights) {
    const int shared = sharedClicks(*a.pattern, *b.pattern);
    Side first = rate(*a.pattern, shared, evidence, weights);
    Side second = rate(*b.pattern, shared, evidence, weights);
    first.which = a.which;
    second.which = b.which;

    const std::vector<Run> firstRuns = runsOf(a, b);
    const std::vector<Run> secondRuns = runsOf(b, a);
    first.practice = static_cast<int>(firstRuns.size());
    second.practice = static_cast<int>(secondRuns.size());

    // Two readings of the runs: each pattern's latest attempts, and each
    // pattern's attempts when it had as much practice as the less practiced
    // one has by now.
    const Tally firstLatest = tally(firstRuns, firstRuns.size(), weights.recentAttempts);
    const Tally secondLatest = tally(secondRuns, secondRuns.size(), weights.recentAttempts);
    const std::size_t matchedAt = std::min(firstRuns.size(), secondRuns.size());
    const Tally firstMatched = tally(firstRuns, matchedAt, weights.recentAttempts);
    const Tally secondMatched = tally(secondRuns, matchedAt, weights.recentAttempts);
    first.attempts = firstLatest.attempts;
    first.passed = firstLatest.passed;
    second.attempts = secondLatest.attempts;
    second.passed = secondLatest.passed;

    const Rate firstRate = firstLatest.rate();
    const Rate secondRate = secondLatest.rate();
    first.expected = firstRate.mean;
    second.expected = secondRate.mean;
    const std::optional<Favorite> favorite = favoriteOf(first, second, weights);
    const bool firstLeads = firstRate.mean != secondRate.mean ? firstRate.mean > secondRate.mean
                                                              : !favorite || favorite->which == first.which;
    const auto forLeader = [&](double chance) { return firstLeads ? chance : 1 - chance; };
    const double latest = forLeader(ahead(firstRate, secondRate));
    const double matched = forLeader(ahead(firstMatched.rate(), secondMatched.rate()));

    Duel result;
    result.favorite = favorite;
    result.leader = firstLeads ? std::move(first) : std::move(second);
    result.other = firstLeads ? std::move(second) : std::move(first);
    Side& leader = result.leader;
    Side& other = result.other;

    // A leader with more practice has to lead at matched practice too: the
    // lower chance counts. One with less practice leads in spite of it.
    const bool morePractice = leader.practice > other.practice;
    result.chance = morePractice ? std::min(latest, matched) : latest;

    const int fewest = std::min(leader.attempts, other.attempts);
    const bool enough = fewest >= weights.minAttempts;
    const bool settled = fewest >= weights.settledAttempts;
    // A player who gets better at the section passes more often on whatever
    // is played last. For the lead to be the leader's own, enough of the
    // other's attempts have to come after the first ones of the leader, a
    // third of each while there are few, and it has to lead those as well.
    const int head = std::min(weights.minAttempts, leader.attempts / 3);
    const Tally since = firstLeads ? tallyAfter(firstRuns, secondRuns, head, weights.recentAttempts)
                                   : tallyAfter(secondRuns, firstRuns, head, weights.recentAttempts);
    const double chanceSince = ahead(firstLeads ? firstRate : secondRate, since.rate());
    const bool leads = enough && result.chance >= weights.leaning;
    result.apart = leads && since.attempts < std::min(weights.minAttempts, other.attempts / 3);
    if (settled && !result.apart && std::min(result.chance, chanceSince) >= weights.confident) {
        result.confidence = Confidence::Confident;
        return result;
    }
    if (leads) {
        result.confidence = Confidence::Leaning;
    } else {
        // What the pass rates differ by may be practice, unless there are
        // fewer attempts than say anything. Each chance is that the more
        // practiced pattern passes more often.
        const double olderNow = morePractice ? latest : 1 - latest;
        const double olderThen = morePractice ? matched : 1 - matched;
        if (enough && olderNow >= weights.leaning && olderThen < weights.leaning) {
            result.split = Split::AheadByPractice;
        } else if (enough && 1 - olderThen >= weights.leaning && 1 - olderNow < weights.leaning) {
            result.split = Split::CatchingUp;
        }
        const bool close = settled && result.split == Split::None;
        result.confidence = close ? Confidence::CloseCall : Confidence::TooEarly;
    }

    result.leaderAttempts = std::max(0, weights.settledAttempts - leader.attempts);
    result.otherAttempts = std::max(0, weights.settledAttempts - other.attempts);
    if (result.apart) result.otherAttempts = std::max(result.otherAttempts, weights.minAttempts - since.attempts);
    if (result.split != Split::None) {
        // The less practiced pattern has to catch up before the two
        // readings can agree.
        int& less = morePractice ? result.otherAttempts : result.leaderAttempts;
        less = std::max(less, std::min(std::abs(leader.practice - other.practice), weights.recentAttempts));
    }
    const auto unswept = [&](const Side& side) {
        return side.attempts < weights.settledAttempts
            && std::any_of(side.clicks.begin(), side.clicks.end(), [](const ClickRating& rating) {
                   return rating.awaitsSweep;
               });
    };
    result.sweepLeader = unswept(leader);
    result.sweepOther = unswept(other);
    return result;
}

} // namespace

std::vector<Habit> habitsOf(const ClickAnalysis& analysis, const Weights& weights) {
    std::vector<Habit> habits;
    for (const SectionClicks& section : analysis.sections) {
        for (const ClickPattern& pattern : section.patterns) {
            for (std::size_t i = 0; i < pattern.clicks.size(); ++i) {
                const ClickStat& click = pattern.clicks[i];
                if (click.samples < weights.habitSamples) continue;
                const auto spread = toMs(click.spreadX, click.speed);
                if (!spread || *spread < kLeastHabitMs) continue;
                habits.push_back({intervalMs(pattern, i), *spread});
            }
        }
    }
    return habits;
}

Side rate(const ClickPattern& pattern, int shared, const Evidence& evidence, const Weights& weights) {
    Side side;
    side.passes = pattern.passes;
    side.totalClicks = static_cast<int>(pattern.clicks.size());
    const std::size_t first = std::min(static_cast<std::size_t>(std::max(0, shared)), pattern.clicks.size());

    side.measured = first < pattern.clicks.size();
    for (std::size_t i = first; i < pattern.clicks.size(); ++i) {
        ClickRating rating = rateClick(pattern, i, evidence, weights);
        if (side.hardest < 0 || rating.hit < side.clicks[static_cast<std::size_t>(side.hardest)].hit) {
            side.hardest = static_cast<int>(side.clicks.size());
        }
        side.timing *= rating.hit;
        side.measured = side.measured && (rating.room == Room::Sweep || rating.samples >= weights.minAttempts);
        if (rating.room != Room::Unmarked && !rating.open) {
            const auto room = toMs(rating.roomX, pattern.clicks[i].speed);
            if (room && (!side.leastRoomMs || *room < *side.leastRoomMs)) side.leastRoomMs = room;
        }
        side.clicks.push_back(rating);
    }
    side.slips = std::pow(1 - std::clamp(weights.slip, 0.0, 1.0), static_cast<double>(side.clicks.size()));
    rateStrain(pattern, first, weights, side);
    side.estimate = side.timing * side.slips * side.strain;
    return side;
}

std::optional<Comparison> compare(const SectionClicks& section, const Evidence& evidence, const Weights& weights) {
    if (section.state != ClickState::Ready) return std::nullopt;
    std::vector<Candidate> candidates;
    for (std::size_t i = 0; i < section.patterns.size() && candidates.size() < kMaxCompared; ++i) {
        candidates.push_back({&section.patterns[i], {true, static_cast<int>(i)}, static_cast<int>(i)});
    }
    // Engram keeps other patterns in the order they were first played.
    std::vector<std::size_t> others(section.otherPatterns.size());
    for (std::size_t i = 0; i < others.size(); ++i) others[i] = i;
    std::stable_sort(others.begin(), others.end(), [&](std::size_t a, std::size_t b) {
        return section.otherPatterns[a].passes > section.otherPatterns[b].passes;
    });
    for (const std::size_t i : others) {
        if (candidates.size() >= kMaxCompared) break;
        const int place = static_cast<int>(section.patterns.size() + i);
        candidates.push_back({&section.otherPatterns[i], {false, static_cast<int>(i)}, place});
    }
    if (candidates.size() < 2) return std::nullopt;

    // A cue tag is for a click of the section it was set in, and the place
    // of a timing counts from the start of the section it was found in.
    const std::vector<CueTag> tags = sectionTags(evidence.tags, section.fromPct, evidence.tolerancePct);
    const std::vector<LabTiming> timings = sectionTimings(evidence.timings, section.fromPct, evidence.tolerancePct);
    Evidence own = evidence;
    own.tags = tags;
    own.timings = timings;

    // Every pattern against every other. duels[i][j] has i before j.
    const std::size_t count = candidates.size();
    std::vector<std::vector<Duel>> duels(count);
    struct Record {
        int losses = 0;
        int wins = 0;
        // Close calls broken for the pattern, less those broken against it.
        int favored = 0;
    };
    std::vector<Record> records(count);
    for (std::size_t i = 0; i < count; ++i) {
        for (std::size_t j = i + 1; j < count; ++j) {
            duels[i].push_back(duel(candidates[i], candidates[j], own, weights));
            const Duel& fought = duels[i].back();
            const bool firstLeads = fought.leader.which == candidates[i].which;
            if (fought.confidence >= Confidence::Leaning) {
                ++records[firstLeads ? i : j].wins;
                ++records[firstLeads ? j : i].losses;
            } else if (fought.broken()) {
                ++records[firstLeads ? i : j].favored;
                --records[firstLeads ? j : i].favored;
            }
        }
    }
    // The leading pattern loses to the fewest, then beats the most, then has
    // the most close calls broken for it. Of equals, the one before the
    // other: the more used.
    const auto better = [](const Record& a, const Record& b) {
        if (a.losses != b.losses) return a.losses < b.losses;
        if (a.wins != b.wins) return a.wins > b.wins;
        return a.favored > b.favored;
    };
    std::size_t leading = 0;
    for (std::size_t i = 1; i < count; ++i) {
        if (better(records[i], records[leading])) leading = i;
    }

    Comparison comparison;
    comparison.section = section.section;
    comparison.leading = candidates[leading].which;
    for (std::size_t i = 0; i < count; ++i) {
        if (i == leading) continue;
        const std::size_t low = std::min(i, leading);
        const std::size_t high = std::max(i, leading);
        comparison.duels.push_back(std::move(duels[low][high - low - 1]));
    }
    // Too early after enough attempts on both is something to go by: that
    // no lead shows yet.
    const auto judged = [&](const Duel& fought) {
        return std::min(fought.leader.attempts, fought.other.attempts) >= weights.minAttempts;
    };
    std::stable_sort(comparison.duels.begin(), comparison.duels.end(), [&](const Duel& a, const Duel& b) {
        if (judged(a) != judged(b)) return judged(a);
        if (a.confidence != b.confidence) return a.confidence < b.confidence;
        return judged(a) && a.chance < b.chance;
    });

    const Duel& deciding = comparison.duels.front();
    // A pattern that leans ahead of the leading one, which then leads only
    // for want of a better, leaves nothing to recommend.
    const bool beaten = std::any_of(comparison.duels.begin(), comparison.duels.end(), [&](const Duel& fought) {
        return fought.confidence >= Confidence::Leaning && !(fought.leader.which == comparison.leading);
    });
    comparison.confidence = beaten ? Confidence::TooEarly : deciding.confidence;
    comparison.broken = comparison.confidence == Confidence::CloseCall
        && std::all_of(comparison.duels.begin(), comparison.duels.end(), [&](const Duel& fought) {
               return fought.confidence != Confidence::CloseCall
                   || (fought.broken() && fought.leader.which == comparison.leading);
           });
    return comparison;
}

std::vector<Comparison> compareAll(
    const ClickAnalysis& analysis, std::span<const LabTiming> timings, std::span<const CueTag> tags,
    const Weights& weights
) {
    const std::vector<LabTiming> own = timingsOf(timings, analysis.ofCase, analysis.tolerancePct);
    const std::vector<Habit> habits = habitsOf(analysis, weights);
    const Evidence evidence{own, tags, analysis.tolerancePct, habits};
    std::vector<Comparison> comparisons;
    for (const SectionClicks& section : analysis.sections) {
        if (auto comparison = compare(section, evidence, weights)) comparisons.push_back(std::move(*comparison));
    }
    return comparisons;
}

} // namespace engram::lab
