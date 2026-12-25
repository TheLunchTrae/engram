#include "lab/compare.hpp"

#include "lab/recording.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace engram::lab {

namespace {

// A click this long after the input before it, or longer, or with no input
// before it, is a slow one.
constexpr double kSlowMs = 1000.0;

// A spread below half a step is a click the game times, such as one
// buffered before a landing. It says nothing about the player's timing.
constexpr double kLeastHabitMs = 1000.0 / kStepsPerSecond / 2.0;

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

// How many standard deviations a value must lie above the mean of a normal
// distribution to be above `share` of it.
double deviations(double share) {
    double low = 0;
    double high = 6;
    for (int i = 0; i < 40; ++i) {
        const double middle = (low + high) / 2;
        (1 - tail(middle) < share ? low : high) = middle;
    }
    return high;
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
    const LabTiming* timing = sweepCounts ? timingFor(click, evidence.timings) : nullptr;
    rating.awaitsSweep = sweepCounts && !timing;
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
        ends = 2;
        // A distance that no pass has is the room's own account of a death.
        unexplained = link.inRangeDeaths - link.offGapDeaths;
        outside += link.offGapDeaths;
    } else if (timing) {
        rating.room = Room::Sweep;
        rating.roomX = sweepRoom;
        ends = 2;
    } else if (click.deaths.early + click.deaths.late > 0) {
        rating.room = Room::Deaths;
        rating.roomX = click.highX - click.lowX + step;
        ends = (click.deaths.early > 0 ? 1 : 0) + (click.deaths.late > 0 ? 1 : 0);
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

// How far one click's rating rests on measurement.
double qualityOf(const ClickRating& rating, const Weights& weights) {
    const double samples = std::max(0, rating.samples);
    const double sampled = std::min(1.0, samples / std::max(1, weights.fullSamples));
    return rating.room == Room::Sweep ? std::max(0.5, sampled) : sampled;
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

// The pass rate after `passed` of `attempts`, starting from knowing nothing
// but an estimate that is worth `worth` attempts.
Rate rateAfter(double estimate, double worth, int passed, int attempts) {
    const double passes = 1 + worth * estimate + passed;
    const double fails = 1 + worth * (1 - estimate) + (attempts - passed);
    const double total = passes + fails;
    Rate rate;
    rate.mean = passes / total;
    rate.variance = rate.mean * (1 - rate.mean) / (total + 1);
    return rate;
}

// The chance that the first rate is the higher one.
double ahead(const Rate& a, const Rate& b) {
    const double spread = std::sqrt(a.variance + b.variance);
    if (!(spread > 0)) return a.mean > b.mean ? 1 : (a.mean < b.mean ? 0 : 0.5);
    return 1 - tail((a.mean - b.mean) / spread);
}

struct Tally {
    int attempts = 0;
    int passed = 0;
};

// The last `window` of the first `upTo` runs.
Tally tally(const std::vector<std::uint8_t>& runs, std::size_t upTo, int window) {
    upTo = std::min(upTo, runs.size());
    const std::size_t from = upTo - std::min(upTo, static_cast<std::size_t>(std::max(0, window)));
    Tally result;
    for (std::size_t i = from; i < upTo; ++i) {
        ++result.attempts;
        result.passed += runs[i];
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
// played: 1 for a pass. A pattern with too few passes has no death read
// against it, so its passes say nothing about its pass rate.
std::vector<std::uint8_t> runsOf(const Candidate& candidate, const Candidate& other) {
    std::vector<std::uint8_t> runs;
    if (!candidate.which.established) return runs;
    for (const PatternOutcome& outcome : candidate.pattern->outcomes) {
        if (!outcome.tellsFrom(other.place)) continue;
        runs.push_back(outcome.passed ? 1 : 0);
    }
    return runs;
}

// The room of a side's tightest click as a time, or nothing where none is
// marked or the speed is not known.
std::optional<double> tightestMs(const ClickPattern& pattern, const Side& side) {
    if (side.hardest < 0) return std::nullopt;
    const ClickRating& rating = side.clicks[static_cast<std::size_t>(side.hardest)];
    if (rating.room == Room::Unmarked) return std::nullopt;
    return toMs(rating.roomX, pattern.clicks[static_cast<std::size_t>(rating.click)].speed);
}

Duel duel(const Candidate& a, const Candidate& b, const Evidence& evidence, const Weights& weights) {
    const int shared = sharedClicks(*a.pattern, *b.pattern);
    Side first = rate(*a.pattern, shared, evidence, weights);
    Side second = rate(*b.pattern, shared, evidence, weights);
    first.which = a.which;
    second.which = b.which;

    const std::vector<std::uint8_t> firstRuns = runsOf(a, b);
    const std::vector<std::uint8_t> secondRuns = runsOf(b, a);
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

    // The two estimates count as far as both rest on measurement. A
    // measured estimate against a guess compares nothing: it would only
    // pull the one side toward its estimate and leave the other at even
    // odds.
    const double measured = std::min(first.quality, second.quality);
    // Attempts take the estimate's place. Once both sides have enough of
    // them to be settled, the pass rates stand alone.
    const int fewest = std::min(first.attempts, second.attempts);
    const double left = weights.settledAttempts > 0
        ? std::clamp(1.0 - static_cast<double>(fewest) / weights.settledAttempts, 0.0, 1.0)
        : 0.0;
    const double worth = std::max(0.0, weights.estimateAttempts) * measured * left;
    const auto rated = [&](const Side& side, const Tally& runs, double estimateWorth) {
        return rateAfter(side.estimate, estimateWorth, runs.passed, runs.attempts);
    };

    const Rate firstRate = rated(first, firstLatest, worth);
    const Rate secondRate = rated(second, secondLatest, worth);
    first.expected = firstRate.mean;
    second.expected = secondRate.mean;

    // The chance that the first pattern is the easier one, by each side's
    // latest attempts and by its attempts at matched practice: with the
    // estimate, and by the pass rates alone.
    const bool practiced = matchedAt > 0;
    const auto chances = [&](double estimateWorth) {
        const double latest =
            ahead(rated(first, firstLatest, estimateWorth), rated(second, secondLatest, estimateWorth));
        const double matched = practiced
            ? ahead(rated(first, firstMatched, estimateWorth), rated(second, secondMatched, estimateWorth))
            : latest;
        return std::pair{latest, matched};
    };
    const auto [latest, matched] = chances(worth);
    const auto [latestResults, matchedResults] = chances(0);
    // The same by the two estimates alone, at what they still count for.
    const double estimate = ahead(rated(first, {}, worth), rated(second, {}, worth));

    const bool firstLeads = firstRate.mean >= secondRate.mean;
    const auto forLeader = [&](double chance) { return firstLeads ? chance : 1 - chance; };

    Duel result;
    result.leader = firstLeads ? std::move(first) : std::move(second);
    result.other = firstLeads ? std::move(second) : std::move(first);
    const ClickPattern& leaderPattern = firstLeads ? *a.pattern : *b.pattern;
    const ClickPattern& otherPattern = firstLeads ? *b.pattern : *a.pattern;
    Side& leader = result.leader;
    Side& other = result.other;

    // A leader with more practice has to lead at matched practice too: the
    // lower chance counts. One with less practice leads in spite of it.
    const bool morePractice = leader.practice > other.practice;
    const auto lead = [&](double byLatest, double byMatched) {
        return morePractice ? std::min(forLeader(byLatest), forLeader(byMatched)) : forLeader(byLatest);
    };
    result.chance = lead(latest, matched);
    const double byResults = lead(latestResults, matchedResults);

    // The parts of the two estimates, each as what the leader is ahead by.
    const double byTiming = std::log(std::max(leader.timing, 1e-9)) - std::log(std::max(other.timing, 1e-9));
    const double byClicks = std::log(leader.slips) - std::log(other.slips);
    const double byStrain = std::log(leader.strain) - std::log(other.strain);

    // The leader is clearly ahead only when the pass rates say so by
    // themselves, or the two estimates do. Together they can add up to a
    // lead that neither carries: an estimate moves a side with few attempts
    // further than one with many.
    const bool settled = fewest >= weights.settledAttempts;
    const bool resultsLean = fewest >= weights.minAttempts && byResults >= weights.leaning;
    const bool estimatesLean = forLeader(estimate) >= weights.leaning;
    if (result.chance >= weights.confident && settled) {
        result.confidence = Confidence::Confident;
        result.basis = Basis::Results;
    } else if (result.chance >= weights.leaning && (resultsLean || estimatesLean)) {
        result.confidence = Confidence::Leaning;
        result.basis = resultsLean ? Basis::Results : Basis::Estimate;
    } else {
        // What the pass rates differ by may be practice. Each chance is
        // that the more practiced pattern passes more often, by the pass
        // rates alone: an estimate says nothing about practice, and neither
        // do fewer attempts than say anything by themselves.
        const auto forOlder = [&](double chance) { return morePractice ? forLeader(chance) : 1 - forLeader(chance); };
        const double olderNow = forOlder(latestResults);
        const double olderThen = forOlder(matchedResults);
        if (fewest < weights.minAttempts) {
            result.split = Split::None;
        } else if (olderNow >= weights.leaning && olderThen < weights.leaning) {
            result.split = Split::AheadByPractice;
        } else if (1 - olderThen >= weights.leaning && 1 - olderNow < weights.leaning) {
            result.split = Split::CatchingUp;
        }
        const bool close = settled && result.split == Split::None;
        result.confidence = close ? Confidence::CloseCall : Confidence::TooEarly;
        result.basis = Basis::Results;
    }

    // The reason: the pass rates, or the part of the estimate that the
    // leader is furthest ahead by.
    const std::optional<double> leaderRoom = tightestMs(leaderPattern, leader);
    const std::optional<double> otherRoom = tightestMs(otherPattern, other);
    const bool lessRoom = leaderRoom && otherRoom && *leaderRoom < *otherRoom;
    // A part the leader is behind by, the largest first. A hundredth of the
    // chance of a pass is too little to name.
    constexpr double kWorthNaming = 0.01;
    const auto behind = [&](bool timing, bool clicks, bool strain) {
        Concession concession = Concession::None;
        double most = -kWorthNaming;
        if (timing && byTiming < most) {
            most = byTiming;
            concession = lessRoom ? Concession::LessRoom : Concession::Timing;
        }
        if (clicks && byClicks < most) {
            most = byClicks;
            concession = Concession::MoreClicks;
        }
        if (strain && byStrain < most) concession = Concession::MoreStrain;
        return concession;
    };
    if (result.basis == Basis::Results) {
        result.reason = Reason::PassRate;
        result.concession = behind(true, true, true);
        if (result.concession == Concession::None && leader.practice < other.practice) {
            result.concession = Concession::LessPractice;
        }
    } else if (byTiming >= byClicks && byTiming >= byStrain) {
        result.reason = Reason::Timing;
        result.concession = lessRoom ? Concession::LessRoom : behind(false, true, true);
    } else if (byClicks >= byStrain) {
        result.reason = Reason::Clicks;
        result.concession = behind(true, false, true);
    } else {
        // The rate kept up for a second, or the fastest two presses,
        // whichever the leader saves more by.
        const double kept = keptCost(other, weights) - keptCost(leader, weights);
        const double burst = burstCost(other, weights) - burstCost(leader, weights);
        result.reason = kept >= burst ? Reason::Strain : Reason::Burst;
        result.concession = behind(true, true, false);
    }

    if (result.confidence != Confidence::Confident) {
        // How many attempts on each would make the difference seen a sure
        // one. Pass rates are read from the latest attempts only, so a
        // difference that needs more than those is one the lab cannot see.
        const double gap = std::abs(leader.expected - other.expected);
        const double noise = leader.expected * (1 - leader.expected) + other.expected * (1 - other.expected);
        const double sure = deviations(weights.confident);
        const double needed = gap > 0 ? sure * sure * noise / (gap * gap) : weights.recentAttempts + 1.0;
        const int target = static_cast<int>(std::clamp(
            std::ceil(needed), static_cast<double>(weights.settledAttempts), static_cast<double>(weights.recentAttempts)
        ));
        result.leaderAttempts = std::max(0, target - leader.attempts);
        result.otherAttempts = std::max(0, target - other.attempts);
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
    }
    return result;
}

} // namespace

std::vector<Habit> habitsOf(const ClickAnalysis& analysis, const Weights& weights) {
    std::vector<Habit> habits;
    for (const SectionClicks& section : analysis.sections) {
        for (const ClickPattern& pattern : section.patterns) {
            for (std::size_t i = 0; i < pattern.clicks.size(); ++i) {
                const ClickStat& click = pattern.clicks[i];
                if (click.samples < weights.fullSamples) continue;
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

    double quality = 1;
    for (std::size_t i = first; i < pattern.clicks.size(); ++i) {
        ClickRating rating = rateClick(pattern, i, evidence, weights);
        if (side.hardest < 0 || rating.hit < side.clicks[static_cast<std::size_t>(side.hardest)].hit) {
            side.hardest = static_cast<int>(side.clicks.size());
        }
        side.timing *= rating.hit;
        quality = std::min(quality, qualityOf(rating, weights));
        side.clicks.push_back(rating);
    }
    // A part with no click has nothing for the estimate to rate.
    side.quality = side.clicks.empty() ? 0 : quality;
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

    // A cue tag is for a click of the section it was set in.
    const std::vector<CueTag> tags = sectionTags(evidence.tags, section.fromPct, evidence.tolerancePct);
    Evidence own = evidence;
    own.tags = tags;

    // Every pattern against every other. duels[i][j] has i before j.
    const std::size_t count = candidates.size();
    std::vector<std::vector<Duel>> duels(count);
    std::vector<int> wins(count, 0);
    std::vector<int> losses(count, 0);
    for (std::size_t i = 0; i < count; ++i) {
        for (std::size_t j = i + 1; j < count; ++j) {
            duels[i].push_back(duel(candidates[i], candidates[j], own, weights));
            const Duel& fought = duels[i].back();
            if (fought.confidence < Confidence::Leaning) continue;
            const bool firstWon = fought.leader.which == candidates[i].which;
            ++wins[firstWon ? i : j];
            ++losses[firstWon ? j : i];
        }
    }
    // The leading pattern loses to the fewest, then beats the most. Of
    // equals, the one before the other: the more used.
    std::size_t leading = 0;
    for (std::size_t i = 1; i < count; ++i) {
        if (losses[i] < losses[leading] || (losses[i] == losses[leading] && wins[i] > wins[leading])) leading = i;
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
    const auto decided = [&](const Duel& fought) {
        return fought.confidence != Confidence::TooEarly
            || std::min(fought.leader.attempts, fought.other.attempts) >= weights.minAttempts;
    };
    std::stable_sort(comparison.duels.begin(), comparison.duels.end(), [&](const Duel& a, const Duel& b) {
        if (decided(a) != decided(b)) return decided(a);
        if (a.confidence != b.confidence) return a.confidence < b.confidence;
        return decided(a) && a.chance < b.chance;
    });

    const Duel& deciding = comparison.duels.front();
    // A pattern that leans ahead of the leading one, which then leads only
    // for want of a better, leaves nothing to recommend.
    const bool beaten = std::any_of(comparison.duels.begin(), comparison.duels.end(), [&](const Duel& fought) {
        return fought.confidence >= Confidence::Leaning && !(fought.leader.which == comparison.leading);
    });
    comparison.confidence = beaten ? Confidence::TooEarly : deciding.confidence;
    return comparison;
}

} // namespace engram::lab
