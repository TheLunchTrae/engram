#include "engram/patterns.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace engram {

// The names are values of the export's schema: docs/developer/formats.md.
std::string_view nameOf(ClickState state) {
    switch (state) {
        case ClickState::TooFewPasses: return "too_few_passes";
        case ClickState::Backward: return "backwards";
        case ClickState::NoPattern: return "no_pattern";
        case ClickState::Ready: return "ready";
    }
    return "too_few_passes";
}

void DeathTally::add(DeathCause cause) {
    switch (cause) {
        case DeathCause::Early: ++early; break;
        case DeathCause::Late: ++late; break;
        case DeathCause::Missing: ++missing; break;
        case DeathCause::Extra: ++extra; break;
        case DeathCause::InRange: ++inRange; break;
    }
}

std::optional<double> toMs(double distance, double speed) {
    if (!(speed > 0)) return std::nullopt;
    return distance / speed * 1000.0;
}

int sharedClicks(const ClickPattern& a, const ClickPattern& b) {
    const std::size_t most = std::min(a.clicks.size(), b.clicks.size());
    std::size_t count = 0;
    while (count < most) {
        const ClickStat& one = a.clicks[count];
        const ClickStat& other = b.clicks[count];
        if (one.kind != other.kind || one.lowX > other.highX || other.lowX > one.highX) break;
        ++count;
    }
    return static_cast<int>(count);
}

const ClickStat& ClickAnalysis::at(const ClickRef& ref) const {
    return sections[static_cast<std::size_t>(ref.section)]
        .patterns[static_cast<std::size_t>(ref.pattern)]
        .clicks[static_cast<std::size_t>(ref.click)];
}

namespace {

using Inputs = std::span<const Click>;

// One counted attempt's time in one section.
struct Entry {
    Inputs inputs;
    bool passed = false;
    double deathX = 0;      // where a death ended it
};

// Sorts `values`. 0 for none.
double median(std::vector<double>& values) {
    if (values.empty()) return 0;
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    return values.size() % 2 == 1 ? values[middle] : (values[middle - 1] + values[middle]) / 2;
}

// The median distance from `center`, scaled so that it reads as a standard
// deviation when the values are normally distributed.
double spreadAround(double center, const std::vector<double>& values) {
    std::vector<double> distances;
    distances.reserve(values.size());
    for (const double value : values) distances.push_back(std::abs(value - center));
    return 1.4826 * median(distances);
}

double correlation(const std::vector<double>& a, const std::vector<double>& b) {
    const auto count = static_cast<double>(a.size());
    if (a.size() < 2) return 0;
    double meanA = 0;
    double meanB = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        meanA += a[i] / count;
        meanB += b[i] / count;
    }
    double both = 0;
    double onlyA = 0;
    double onlyB = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        both += (a[i] - meanA) * (b[i] - meanB);
        onlyA += (a[i] - meanA) * (a[i] - meanA);
        onlyB += (b[i] - meanB) * (b[i] - meanB);
    }
    if (!(onlyA > 0) || !(onlyB > 0)) return 0;
    return std::clamp(both / std::sqrt(onlyA * onlyB), -1.0, 1.0);
}

bool sameInputs(Inputs a, Inputs b) {
    return a.size() == b.size()
        && std::equal(a.begin(), a.end(), b.begin(), [](const Click& x, const Click& y) {
               return x.kind == y.kind;
           });
}

// x falls by more than rounding somewhere in the run of inputs.
bool goesBackward(Inputs inputs) {
    constexpr double kSlack = 0.5;
    for (std::size_t i = 1; i < inputs.size(); ++i) {
        if (inputs[i].x < inputs[i - 1].x - kSlack) return true;
    }
    return false;
}

// What a death looks like against one pattern.
struct Verdict {
    // Inputs that followed the pattern inside its ranges before anything
    // went wrong.
    int followed = 0;
    // The click the death is put down to, or -1 for none.
    int click = -1;
    DeathCause cause = DeathCause::InRange;
    // An input left the pattern, as opposed to a death with every input in
    // range.
    bool deviated = false;
    // The input that left the pattern is the click itself at another time,
    // so it is a sample of where the player clicks.
    bool timed = false;
    // How far outside the click's surviving range that input was.
    double off = 0;
};

bool nearer(double x, double to, double than) {
    return std::abs(x - to) < std::abs(x - than);
}

Verdict judge(const ClickPattern& pattern, const Entry& death) {
    const auto& clicks = pattern.clicks;
    const int count = static_cast<int>(clicks.size());
    const auto deviation = [](int at, int click, DeathCause cause) { return Verdict{at, click, cause, true}; };
    const auto mistimed = [](int at, DeathCause cause, double off) {
        return Verdict{at, at, cause, true, true, off};
    };

    for (int i = 0; i < static_cast<int>(death.inputs.size()); ++i) {
        const Click& input = death.inputs[static_cast<std::size_t>(i)];
        // Past the pattern's last click every input is one too many.
        if (i >= count) return deviation(i, count - 1, DeathCause::Extra);

        const ClickStat& due = clicks[static_cast<std::size_t>(i)];
        const ClickStat* next = i + 1 < count ? &clicks[static_cast<std::size_t>(i) + 1] : nullptr;
        if (input.kind != due.kind) {
            // The wrong input here is the next click when it sits where that
            // one belongs: the click that was due never came.
            const bool skipped = next && input.kind == next->kind && nearer(input.x, next->centerX, due.centerX);
            return deviation(i, i, skipped ? DeathCause::Missing : DeathCause::Extra);
        }
        if (input.x < due.lowX) {
            // The click itself, early, unless the player then makes the same
            // kind of input inside the click's range. The early one is then
            // taken for an input too many, as in an extra tap inside a hold.
            // Which of two such inputs was meant cannot be told from the
            // log: the one in the range is the better guess.
            bool stray = false;
            for (std::size_t again = static_cast<std::size_t>(i) + 1; again < death.inputs.size() && !stray; ++again) {
                const Click& repeat = death.inputs[again];
                stray = repeat.kind == due.kind && repeat.x >= due.lowX && repeat.x <= due.highX;
            }
            return stray ? deviation(i, i, DeathCause::Extra) : mistimed(i, DeathCause::Early, due.lowX - input.x);
        }
        if (input.x > due.highX) {
            // With one button, presses and releases alternate, so a click
            // that was left out shows as the same kind of input arriving
            // where the pattern has its next one.
            for (int later = i + 1; later < count; ++later) {
                const ClickStat& other = clicks[static_cast<std::size_t>(later)];
                if (other.kind != due.kind) continue;
                if (nearer(input.x, other.centerX, due.centerX)) return deviation(i, i, DeathCause::Missing);
                break;
            }
            return mistimed(i, DeathCause::Late, input.x - due.highX);
        }
    }

    const int made = static_cast<int>(death.inputs.size());
    // The run ended past where the next click ever survived.
    if (made < count && death.deathX > clicks[static_cast<std::size_t>(made)].highX) {
        return deviation(made, made, DeathCause::Missing);
    }
    Verdict verdict;
    verdict.followed = made;
    verdict.click = made - 1;
    return verdict;
}

// Which of two patterns a death belongs to, from what it looks like against
// each: positive for the first, negative for the second, 0 when the death
// does not say. The pattern it followed further, then the one it never
// left, then the one whose own click the stray input was, then the one whose
// click that input was nearer. `shared` is how many leading clicks the two
// patterns have in common: a death that ended among them says nothing.
int belongs(const Verdict& a, const Verdict& b, int shared) {
    if (a.followed != b.followed) return a.followed > b.followed ? 1 : -1;
    if (a.deviated != b.deviated) return a.deviated ? -1 : 1;
    if (!a.deviated || a.followed < shared) return 0;
    if (a.timed != b.timed) return a.timed ? 1 : -1;
    if (a.timed && a.off != b.off) return a.off < b.off ? 1 : -1;
    return 0;
}

// The passes' side of a pattern: every click's surviving range and the gaps
// between neighbors.
ClickPattern describe(const std::vector<const Entry*>& passes) {
    ClickPattern pattern;
    pattern.passes = static_cast<int>(passes.size());
    const std::size_t count = passes.front()->inputs.size();
    pattern.clicks.resize(count);
    pattern.links.resize(count > 0 ? count - 1 : 0);

    std::vector<double> xs;
    std::vector<double> before;
    std::vector<double> values;
    for (std::size_t i = 0; i < count; ++i) {
        ClickStat& stat = pattern.clicks[i];
        stat.kind = passes.front()->inputs[i].kind;

        before = xs;
        xs.clear();
        for (const Entry* pass : passes) xs.push_back(pass->inputs[i].x);
        const auto [low, high] = std::minmax_element(xs.begin(), xs.end());
        stat.lowX = *low;
        stat.highX = *high;

        if (i > 0) {
            ClickLink& link = pattern.links[i - 1];
            values.clear();
            for (std::size_t pass = 0; pass < xs.size(); ++pass) values.push_back(xs[pass] - before[pass]);
            const auto [lowGap, highGap] = std::minmax_element(values.begin(), values.end());
            link.lowGap = *lowGap;
            link.highGap = *highGap;
            link.correlation = correlation(before, xs);
        }

        values = xs;
        stat.centerX = median(values);

        values.clear();
        for (const Entry* pass : passes) values.push_back(pass->inputs[i].pct);
        stat.pct = median(values);
        values.clear();
        for (const Entry* pass : passes) values.push_back(pass->inputs[i].songMs);
        stat.songMs = median(values);
        values.clear();
        for (const Entry* pass : passes) {
            if (pass->inputs[i].speed > 0) values.push_back(pass->inputs[i].speed);
        }
        stat.speed = median(values);
    }
    return pattern;
}

// What the entries that followed one pattern did, gathered while they are
// read: where each click was, how far each was from the click before it,
// and the entries themselves.
struct Followed {
    explicit Followed(std::size_t clicks) : xs(clicks), gaps(clicks > 0 ? clicks - 1 : 0) {}

    // The first `count` inputs of `entry` are the pattern's first clicks.
    void sample(const Entry& entry, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) {
            xs[i].push_back(entry.inputs[i].x);
            if (i > 0) gaps[i - 1].push_back(entry.inputs[i].x - entry.inputs[i - 1].x);
        }
    }

    std::vector<std::vector<double>> xs;
    std::vector<std::vector<double>> gaps;
    // The passes and the deaths, each death with the patterns it does not
    // tell this one from.
    std::vector<std::pair<const Entry*, std::uint32_t>> runs;
};

void finish(
    ClickPattern& pattern, Followed& followed, const std::vector<Entry>& entries, int sectionDeaths,
    const Config& config
) {
    for (std::size_t i = 0; i < pattern.clicks.size(); ++i) {
        ClickStat& stat = pattern.clicks[i];
        stat.samples = static_cast<int>(followed.xs[i].size());
        stat.typicalX = median(followed.xs[i]);
        stat.spreadX = spreadAround(stat.typicalX, followed.xs[i]);

        const int deaths = stat.deaths.total();
        stat.deathShare = sectionDeaths > 0 ? static_cast<double>(deaths) / sectionDeaths : 0;
        stat.killer = deaths >= config.killerMinDeaths && stat.deathShare >= config.killerShare;
    }

    for (std::size_t i = 0; i < pattern.links.size(); ++i) {
        ClickLink& link = pattern.links[i];
        link.gapSamples = static_cast<int>(followed.gaps[i].size());
        link.spreadGap = spreadAround(median(followed.gaps[i]), followed.gaps[i]);
        link.dependent = link.offGapDeaths >= config.chainMinDeaths && link.offGapDeaths * 2 >= link.inRangeDeaths;
        if (!link.dependent) continue;
        const int first = static_cast<int>(i);
        if (!pattern.chains.empty() && pattern.chains.back().last == first) {
            pattern.chains.back().last = first + 1;
        } else {
            pattern.chains.push_back({first, first + 1});
        }
    }

    // Entries of one section lie in one array in the order they were
    // played, so their addresses put them back in that order.
    std::sort(followed.runs.begin(), followed.runs.end(), [](const auto& a, const auto& b) {
        return std::less<const Entry*>()(a.first, b.first);
    });
    pattern.outcomes.reserve(followed.runs.size());
    for (const auto& [entry, sharedWith] : followed.runs) {
        pattern.outcomes.push_back({entry->passed, static_cast<int>(entry - entries.data()), sharedWith});
    }
}

SectionClicks analyzeSection(const std::vector<Entry>& entries, const Config& config) {
    SectionClicks result;
    std::vector<const Entry*> passes;
    std::vector<const Entry*> deaths;
    for (const Entry& entry : entries) (entry.passed ? passes : deaths).push_back(&entry);
    result.passes = static_cast<int>(passes.size());
    result.deaths = static_cast<int>(deaths.size());
    if (passes.empty() || result.passes < config.clickMinPasses) return result;

    const auto backward = std::count_if(passes.begin(), passes.end(), [](const Entry* pass) {
        return goesBackward(pass->inputs);
    });
    if (backward * 2 >= static_cast<std::ptrdiff_t>(passes.size())) {
        result.state = ClickState::Backward;
        return result;
    }

    // Passes with the same inputs in the same order, in order of first use.
    std::vector<std::vector<const Entry*>> groups;
    for (const Entry* pass : passes) {
        const auto group = std::find_if(groups.begin(), groups.end(), [&](const auto& members) {
            return sameInputs(members.front()->inputs, pass->inputs);
        });
        if (group == groups.end()) {
            groups.push_back({pass});
        } else {
            group->push_back(pass);
        }
    }
    std::stable_sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });

    const auto follow = [](const std::vector<const Entry*>& group) {
        Followed followed(group.front()->inputs.size());
        for (const Entry* pass : group) {
            followed.sample(*pass, pass->inputs.size());
            followed.runs.push_back({pass, 0});
        }
        return followed;
    };
    std::vector<Followed> followed;
    std::vector<const std::vector<const Entry*>*> others;
    for (const auto& group : groups) {
        if (static_cast<int>(group.size()) < std::max(1, config.clickPatternMinPasses)) {
            result.otherPasses += static_cast<int>(group.size());
            others.push_back(&group);
            continue;
        }
        result.patterns.push_back(describe(group));
        followed.push_back(follow(group));
    }
    if (result.patterns.empty()) {
        result.state = ClickState::NoPattern;
        return result;
    }
    result.state = ClickState::Ready;
    for (const auto* group : others) {
        result.otherPatterns.push_back(describe(*group));
        Followed alone = follow(*group);
        finish(result.otherPatterns.back(), alone, entries, result.deaths, config);
    }

    // The clicks each pattern has in common with every pattern of the
    // section: the patterns have their places first, then the other ones.
    const std::size_t count = result.patterns.size();
    const std::size_t places = count + result.otherPatterns.size();
    std::vector<std::vector<int>> shared(count, std::vector<int>(places, 0));
    for (std::size_t a = 0; a < count; ++a) {
        for (std::size_t b = 0; b < places; ++b) {
            if (a == b) continue;
            const ClickPattern& other = b < count ? result.patterns[b] : result.otherPatterns[b - count];
            shared[a][b] = sharedClicks(result.patterns[a], other);
        }
    }

    std::vector<Verdict> verdicts(count);
    std::vector<int> beaten(count);
    for (const Entry* death : deaths) {
        for (std::size_t i = 0; i < count; ++i) verdicts[i] = judge(result.patterns[i], *death);
        const auto compare = [&](std::size_t a, std::size_t b) {
            return belongs(verdicts[a], verdicts[b], shared[a][b]);
        };
        // Which of two patterns a death belongs to is settled with the
        // clicks those two share, so it is no order over all of them: a
        // third pattern can come before the one and after the other. The
        // death goes to the pattern that the fewest others come before,
        // whichever pair is looked at first, and of equals to the first,
        // which is the most used.
        std::fill(beaten.begin(), beaten.end(), 0);
        for (std::size_t a = 0; a < count; ++a) {
            for (std::size_t b = a + 1; b < count; ++b) {
                const int which = compare(a, b);
                if (which != 0) ++beaten[which > 0 ? b : a];
            }
        }
        const auto chosen = static_cast<std::size_t>(std::min_element(beaten.begin(), beaten.end()) - beaten.begin());
        const Verdict& verdict = verdicts[chosen];
        // The patterns the death does not tell the chosen one from: it ended
        // among the clicks the two have in common, or the other explains it
        // as well. No death is read against an other pattern. One explains
        // the death as well when the run made no input after the clicks the
        // two have in common.
        std::uint32_t sharedWith = 0;
        for (std::size_t i = 0; i < places && i < 32; ++i) {
            if (i == chosen) continue;
            const bool among = verdict.followed < shared[chosen][i];
            const bool asWell = i < count
                ? compare(i, chosen) == 0
                : death->inputs.size() == static_cast<std::size_t>(shared[chosen][i]);
            if (among || asWell) sharedWith |= std::uint32_t{1} << i;
        }

        ClickPattern& pattern = result.patterns[chosen];
        ++pattern.deaths;
        if (sharedWith != 0) ++pattern.sharedDeaths;
        followed[chosen].runs.push_back({death, sharedWith});
        followed[chosen].sample(*death, static_cast<std::size_t>(verdict.followed + (verdict.timed ? 1 : 0)));
        if (verdict.click < 0) {
            ++result.unattributed;
            continue;
        }
        pattern.clicks[static_cast<std::size_t>(verdict.click)].deaths.add(verdict.cause);

        if (!verdict.deviated && verdict.click >= 1) {
            const auto second = static_cast<std::size_t>(verdict.click);
            ClickLink& link = pattern.links[second - 1];
            const double gap = death->inputs[second].x - death->inputs[second - 1].x;
            ++link.inRangeDeaths;
            if (gap < link.lowGap || gap > link.highGap) ++link.offGapDeaths;
        }
    }

    for (std::size_t i = 0; i < result.patterns.size(); ++i) {
        finish(result.patterns[i], followed[i], entries, result.deaths, config);
    }
    return result;
}

// The inputs of a run that belong to one section it entered.
struct SectionInputs {
    int section = 0;
    std::size_t first = 0;
    std::size_t count = 0;
};

// A run's inputs by section, for the sections that `traversal` passed or
// died in. `boundaryPct` gives where a section starts.
template <class BoundaryPct>
std::vector<SectionInputs> bySection(
    Inputs inputs, const Traversal& traversal, int sectionCount, BoundaryPct&& boundaryPct
) {
    std::vector<SectionInputs> result;
    if (!traversal.entered()) return result;
    std::size_t next = 0;
    // An attempt that ran in to its first section played the stretch before
    // the anchor too; one that started on the anchor spawned within a
    // tolerance of it, and all it did belongs to the section.
    if (traversal.firstKind == EntryKind::RanIn) {
        const double from = boundaryPct(traversal.firstSection);
        while (next < inputs.size() && inputs[next].pct < from) ++next;
    }
    for (int section = traversal.firstSection; section < sectionCount; ++section) {
        const bool passed = section <= traversal.lastPassed;
        if (!passed && section != traversal.failed) break;

        const std::size_t first = next;
        const bool toTheEnd = !passed || section + 1 == sectionCount;
        const double to = boundaryPct(section + 1);
        while (next < inputs.size() && (toTheEnd || inputs[next].pct < to)) ++next;
        result.push_back({section, first, next - first});
    }
    return result;
}

} // namespace

std::vector<std::optional<ClickPlace>> placesOf(
    const ClickAnalysis& analysis, double startPct, std::span<const Click> inputs
) {
    std::vector<Anchor> anchors(analysis.sections.size());
    for (std::size_t i = 0; i < anchors.size(); ++i) anchors[i].pct = analysis.sections[i].fromPct;
    // How far the run got does not matter: an input is in the section that
    // the run was in when it made it.
    const Traversal traversal = classify(startPct, 100, 0, Outcome::Completed, anchors, analysis.tolerancePct);
    const auto boundaryPct = [&](int index) {
        return static_cast<std::size_t>(index) < anchors.size() ? anchors[static_cast<std::size_t>(index)].pct : 100.0;
    };

    std::vector<std::optional<ClickPlace>> places(inputs.size());
    for (const SectionInputs& own : bySection(inputs, traversal, static_cast<int>(anchors.size()), boundaryPct)) {
        for (std::size_t i = 0; i < own.count; ++i) {
            places[own.first + i] = {boundaryPct(own.section), static_cast<int>(i), inputs[own.first].x};
        }
    }
    return places;
}

ClickAnalysis analyzeClicks(
    const LevelLog& log, const ClickLog& clicks, const Analysis& analysis, const Config& config, const CaseKey* only
) {
    ClickAnalysis result;
    result.tolerancePct = config.anchorTolerancePct;
    if (only) result.ofCase = *only;
    const int sectionCount = analysis.sectionCount();
    if (sectionCount == 0) return result;

    // The newest track of an attempt is the one that counts.
    std::unordered_map<std::string_view, const ClickTrack*> tracks;
    tracks.reserve(clicks.tracks.size());
    for (const ClickTrack& track : clicks.tracks) tracks[track.attempt] = &track;

    std::vector<std::vector<Entry>> entries(static_cast<std::size_t>(sectionCount));
    for (const Attempt& attempt : log.attempts) {
        const bool taken = only
            ? attempt.counted(config.countFlagged) && attempt.onCase(*only, config.anchorTolerancePct)
            : attempt.countedInStatistics(config.countFlagged);
        if (attempt.id.empty() || !taken) continue;
        const auto found = tracks.find(attempt.id);
        if (found == tracks.end() || found->second->truncated) continue;

        const Traversal traversal = classify(
            attempt.startPct, attempt.endPct, attempt.pctResolution, attempt.outcome, analysis.anchors,
            config.anchorTolerancePct
        );
        const Inputs inputs = found->second->clicks;
        const auto boundaryPct = [&](int index) { return analysis.boundaryPct(index); };
        for (const SectionInputs& own : bySection(inputs, traversal, sectionCount, boundaryPct)) {
            Entry entry;
            entry.inputs = inputs.subspan(own.first, own.count);
            entry.passed = own.section <= traversal.lastPassed;
            if (!entry.passed) {
                entry.deathX = attempt.endX ? *attempt.endX : (inputs.empty() ? 0 : inputs.back().x);
            }
            entries[static_cast<std::size_t>(own.section)].push_back(entry);
        }
    }

    result.sections.reserve(static_cast<std::size_t>(sectionCount));
    for (int section = 0; section < sectionCount; ++section) {
        SectionClicks stats = analyzeSection(entries[static_cast<std::size_t>(section)], config);
        stats.section = section;
        stats.fromPct = analysis.boundaryPct(section);
        stats.toPct = analysis.boundaryPct(section + 1);

        for (std::size_t pattern = 0; pattern < stats.patterns.size(); ++pattern) {
            const auto& stat = stats.patterns[pattern].clicks;
            for (std::size_t click = 0; click < stat.size(); ++click) {
                if (stat[click].deaths.total() > 0) {
                    result.ranked.push_back({section, static_cast<int>(pattern), static_cast<int>(click)});
                }
            }
        }
        result.sections.push_back(std::move(stats));
    }
    std::stable_sort(result.ranked.begin(), result.ranked.end(), [&](const ClickRef& a, const ClickRef& b) {
        return result.at(a).deaths.total() > result.at(b).deaths.total();
    });
    return result;
}

} // namespace engram
