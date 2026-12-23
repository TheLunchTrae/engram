#include "engram/patterns.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <string_view>
#include <unordered_map>

namespace engram {

std::string_view nameOf(ClickState state) {
    switch (state) {
        case ClickState::TooFewPasses: return "too_few_passes";
        case ClickState::Backwards: return "backwards";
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

// The median distance from `centre`, scaled so that it reads as a standard
// deviation when the values are normally distributed.
double spreadAround(double centre, const std::vector<double>& values) {
    std::vector<double> distances;
    distances.reserve(values.size());
    for (const double value : values) distances.push_back(std::abs(value - centre));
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
bool goesBackwards(Inputs inputs) {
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
};

bool nearer(double x, double to, double than) {
    return std::abs(x - to) < std::abs(x - than);
}

Verdict judge(const ClickPattern& pattern, const Entry& death) {
    const auto& clicks = pattern.clicks;
    const int count = static_cast<int>(clicks.size());
    const auto deviation = [](int at, int click, DeathCause cause, bool timed = false) {
        return Verdict{at, click, cause, true, timed};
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
            const bool skipped = next && input.kind == next->kind && nearer(input.x, next->centreX, due.centreX);
            return deviation(i, i, skipped ? DeathCause::Missing : DeathCause::Extra);
        }
        if (input.x < due.lowX) {
            // The click itself, early, unless the player makes the same kind
            // of input again where this click belongs rather than where the
            // pattern's next one of that kind does. Then the early input is
            // one too many, as in an extra tap inside a hold.
            const ClickStat* following = nullptr;
            for (int later = i + 1; later < count && !following; ++later) {
                const ClickStat& other = clicks[static_cast<std::size_t>(later)];
                if (other.kind == due.kind) following = &other;
            }
            bool stray = false;
            for (std::size_t again = static_cast<std::size_t>(i) + 1; again < death.inputs.size() && !stray; ++again) {
                const Click& repeat = death.inputs[again];
                stray = repeat.kind == due.kind
                    && (!following || nearer(repeat.x, due.centreX, following->centreX));
            }
            return stray ? deviation(i, i, DeathCause::Extra) : deviation(i, i, DeathCause::Early, true);
        }
        if (input.x > due.highX) {
            // With one button, presses and releases alternate, so a click
            // that was left out shows as the same kind of input arriving
            // where the pattern has its next one.
            for (int later = i + 1; later < count; ++later) {
                const ClickStat& other = clicks[static_cast<std::size_t>(later)];
                if (other.kind != due.kind) continue;
                if (nearer(input.x, other.centreX, due.centreX)) return deviation(i, i, DeathCause::Missing);
                break;
            }
            return deviation(i, i, DeathCause::Late, true);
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

// The passes' side of a pattern: every click's surviving range and the gaps
// between neighbours.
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
        stat.centreX = median(values);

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

void finish(ClickPattern& pattern, std::vector<std::vector<double>>& samples, int sectionDeaths, const Config& config) {
    for (std::size_t i = 0; i < pattern.clicks.size(); ++i) {
        ClickStat& stat = pattern.clicks[i];
        stat.samples = static_cast<int>(samples[i].size());
        stat.typicalX = median(samples[i]);
        stat.spreadX = spreadAround(stat.typicalX, samples[i]);

        const int deaths = stat.deaths.total();
        stat.deathShare = sectionDeaths > 0 ? static_cast<double>(deaths) / sectionDeaths : 0;
        stat.killer = deaths >= config.killerMinDeaths && stat.deathShare >= config.killerShare;
    }

    for (std::size_t i = 0; i < pattern.links.size(); ++i) {
        ClickLink& link = pattern.links[i];
        link.dependent = link.offGapDeaths >= config.chainMinDeaths && link.offGapDeaths * 2 >= link.inRangeDeaths;
        if (!link.dependent) continue;
        const int first = static_cast<int>(i);
        if (!pattern.chains.empty() && pattern.chains.back().last == first) {
            pattern.chains.back().last = first + 1;
        } else {
            pattern.chains.push_back({first, first + 1});
        }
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

    const auto backwards = std::count_if(passes.begin(), passes.end(), [](const Entry* pass) {
        return goesBackwards(pass->inputs);
    });
    if (backwards * 2 >= static_cast<std::ptrdiff_t>(passes.size())) {
        result.state = ClickState::Backwards;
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

    std::vector<std::vector<std::vector<double>>> samples;
    for (const auto& group : groups) {
        if (static_cast<int>(group.size()) < std::max(1, config.clickPatternMinPasses)) {
            result.otherPasses += static_cast<int>(group.size());
            continue;
        }
        result.patterns.push_back(describe(group));
        auto& patternSamples = samples.emplace_back(result.patterns.back().clicks.size());
        for (const Entry* pass : group) {
            for (std::size_t i = 0; i < pass->inputs.size(); ++i) patternSamples[i].push_back(pass->inputs[i].x);
        }
    }
    if (result.patterns.empty()) {
        result.state = ClickState::NoPattern;
        return result;
    }
    result.state = ClickState::Ready;

    for (const Entry* death : deaths) {
        // A death is read against the pattern it followed the longest.
        // Patterns come most used first, which settles a tie.
        std::size_t chosen = 0;
        Verdict verdict = judge(result.patterns.front(), *death);
        for (std::size_t i = 1; i < result.patterns.size(); ++i) {
            const Verdict other = judge(result.patterns[i], *death);
            if (other.followed > verdict.followed
                || (other.followed == verdict.followed && verdict.deviated && !other.deviated)) {
                chosen = i;
                verdict = other;
            }
        }

        ClickPattern& pattern = result.patterns[chosen];
        ++pattern.deaths;
        const int sampled = verdict.followed + (verdict.timed ? 1 : 0);
        for (int i = 0; i < sampled; ++i) {
            samples[chosen][static_cast<std::size_t>(i)].push_back(death->inputs[static_cast<std::size_t>(i)].x);
        }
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
        finish(result.patterns[i], samples[i], result.deaths, config);
    }
    return result;
}

} // namespace

ClickAnalysis analyzeClicks(
    const LevelLog& log, const ClickLog& clicks, const Analysis& analysis, const Config& config
) {
    ClickAnalysis result;
    const int sectionCount = analysis.sectionCount();
    if (sectionCount == 0) return result;

    // The newest track of an attempt is the one that counts.
    std::unordered_map<std::string_view, const ClickTrack*> tracks;
    tracks.reserve(clicks.tracks.size());
    for (const ClickTrack& track : clicks.tracks) tracks[track.attempt] = &track;

    std::vector<std::vector<Entry>> entries(static_cast<std::size_t>(sectionCount));
    for (const Attempt& attempt : log.attempts) {
        if (attempt.id.empty() || !attempt.counted(config.countFlagged)) continue;
        const auto found = tracks.find(attempt.id);
        if (found == tracks.end() || found->second->truncated) continue;

        const Traversal traversal = classify(
            attempt.startPct, attempt.endPct, attempt.pctResolution, attempt.outcome, analysis.anchors,
            config.anchorTolerancePct
        );
        if (!traversal.entered()) continue;

        const Inputs inputs = found->second->clicks;
        std::size_t next = 0;
        // An attempt that ran in to its first section played the stretch
        // before the anchor too; one that started on the anchor spawned
        // within a tolerance of it, and all it did belongs to the section.
        if (traversal.firstKind == EntryKind::RanIn) {
            const double from = analysis.boundaryPct(traversal.firstSection);
            while (next < inputs.size() && inputs[next].pct < from) ++next;
        }
        for (int section = traversal.firstSection; section < sectionCount; ++section) {
            const bool passed = section <= traversal.lastPassed;
            if (!passed && section != traversal.failed) break;

            const std::size_t first = next;
            const bool toTheEnd = !passed || section + 1 == sectionCount;
            const double to = analysis.boundaryPct(section + 1);
            while (next < inputs.size() && (toTheEnd || inputs[next].pct < to)) ++next;

            Entry entry;
            entry.inputs = inputs.subspan(first, next - first);
            entry.passed = passed;
            if (!passed) {
                entry.deathX = attempt.endX ? *attempt.endX : (inputs.empty() ? 0 : inputs.back().x);
            }
            entries[static_cast<std::size_t>(section)].push_back(entry);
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
