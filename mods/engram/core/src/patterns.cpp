#include "engram/patterns.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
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

namespace {

std::size_t playerIndex(const ClickKind& kind) {
    return kind.player == 2 ? 1 : 0;
}

} // namespace

int sharedClicks(const ClickPattern& a, const ClickPattern& b) {
    // Each player's clicks of the two patterns, side by side: which player
    // came first says nothing.
    std::array<std::vector<const ClickStat*>, 2> ones;
    std::array<std::vector<const ClickStat*>, 2> others;
    std::array<std::size_t, 2> compared{};
    const std::size_t most = std::min(a.clicks.size(), b.clicks.size());
    std::size_t count = 0;
    for (std::size_t i = 0; i < most; ++i) {
        ones[playerIndex(a.clicks[i].kind)].push_back(&a.clicks[i]);
        others[playerIndex(b.clicks[i].kind)].push_back(&b.clicks[i]);
        for (std::size_t player = 0; player < 2; ++player) {
            for (; compared[player] < std::min(ones[player].size(), others[player].size()); ++compared[player]) {
                const ClickStat& one = *ones[player][compared[player]];
                const ClickStat& other = *others[player][compared[player]];
                if (one.kind != other.kind || one.lowX > other.highX || other.lowX > one.highX) {
                    return static_cast<int>(count);
                }
            }
        }
        if (ones[0].size() == others[0].size()) count = i + 1;
    }
    return static_cast<int>(count);
}

ClickOrder orderOf(std::span<const ClickStat> clicks, std::size_t click) {
    ClickOrder order;
    bool found = false;
    for (std::size_t i = 0; i < click; ++i) {
        if (clicks[i].kind.player != clicks[click].kind.player) continue;
        if (!found) order.first = i;
        found = true;
        ++order.place;
    }
    if (!found) order.first = click;
    return order;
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
    std::size_t attempt = 0;        // in the log
    // A pass that ended with a death in the section right after this one.
    bool diedNext = false;
};

// Reorders `values`. 0 for none.
double median(std::vector<double>& values) {
    if (values.empty()) return 0;
    const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::nth_element(values.begin(), middle, values.end());
    if (values.size() % 2 == 1) return *middle;
    return (*std::max_element(values.begin(), middle) + *middle) / 2;
}

double standardDeviation(const std::vector<double>& values) {
    if (values.size() < 2) return 0;
    const auto count = static_cast<double>(values.size());
    double mean = 0;
    for (const double value : values) mean += value / count;
    double squares = 0;
    for (const double value : values) squares += (value - mean) * (value - mean);
    return std::sqrt(squares / (count - 1));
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

// A run's inputs as a word, each player's in their own order. Two players'
// clicks have no order between them: of two that belong together, now the
// one comes first and now the other.
std::string wordOf(Inputs inputs) {
    std::string word;
    word.reserve(inputs.size() + 1);
    const auto add = [&](std::size_t player) {
        for (const Click& click : inputs) {
            if (playerIndex(click.kind) != player) continue;
            word += static_cast<char>(2 * click.kind.button + (click.kind.push ? 1 : 0));
        }
    };
    add(0);
    word += '\0';
    add(1);
    return word;
}

// The places of a pattern's clicks by player: where in the pattern the next
// input of each player belongs.
class Places {
public:
    // `inputs` in the order the pattern has them.
    explicit Places(Inputs inputs) : m_next(inputs.size(), -1) {
        for (std::size_t i = 0; i < inputs.size(); ++i) {
            const std::size_t player = playerIndex(inputs[i].kind);
            const int place = static_cast<int>(i);
            if (m_last[player] < 0) {
                m_first[player] = place;
            } else {
                m_next[static_cast<std::size_t>(m_last[player])] = place;
            }
            m_last[player] = place;
        }
    }

    std::size_t count() const { return m_next.size(); }
    // The place of each player's first click, and -1 for a player who makes
    // none.
    const std::array<int, 2>& first() const { return m_first; }
    // The place of the same player's click after the one at `place`, or -1.
    int after(int place) const { return m_next[static_cast<std::size_t>(place)]; }
    int last(std::size_t player) const { return m_last[player]; }

    // Puts `inputs`, which follow the pattern, at their places. A place no
    // input was made for is left null.
    void lay(Inputs inputs, std::span<const Click*> places) const {
        std::fill(places.begin(), places.end(), nullptr);
        std::array<int, 2> due = m_first;
        for (const Click& input : inputs) {
            int& at = due[playerIndex(input.kind)];
            places[static_cast<std::size_t>(at)] = &input;
            at = this->after(at);
        }
    }

private:
    std::vector<int> m_next;
    std::array<int, 2> m_first{-1, -1};
    std::array<int, 2> m_last{-1, -1};
};

// x falls by more than rounding somewhere in the run of inputs.
bool goesBackward(Inputs inputs) {
    constexpr double kSlack = 0.5;
    for (std::size_t i = 1; i < inputs.size(); ++i) {
        if (inputs[i].x < inputs[i - 1].x - kSlack) return true;
    }
    return false;
}

// What one of a run's inputs, or the end of a run that never made its next
// one, is against the click that was due.
struct Deviation {
    DeathCause cause = DeathCause::InRange;
    // It is the click itself at another time, so it is a sample of where the
    // player clicks.
    bool timed = false;
    // How far outside the click's surviving range it was, for the click
    // itself at another time and for the end of the run.
    double off = 0;
};

// How well a run that died fits a pattern: the inputs that followed the
// pattern no more than `kOutlyingSpreads` outside its ranges, those that did
// inside them, whether the run then left them, and what it did there.
struct Fit {
    int kept = 0;
    int followed = 0;
    bool left = false;
    Deviation deviation;
};

// What a death is put down to: a click of the pattern, or -1 for none.
struct Blame {
    int click = -1;
    DeathCause cause = DeathCause::InRange;
    // How many of the run's inputs are the pattern's clicks, in range or not.
    std::size_t made = 0;
};

// How far outside its surviving range a click has to be, in spreads of the
// passes' timings, to answer for a death whatever came after it. The range
// of a few passes is narrower than what the player does: at 20 passes one
// click in ten of a run that goes well lies outside its own.
constexpr double kOutlyingSpreads = 1.25;

// Up to here outside its range, a click does not answer for a death whose
// next click was overdue.
constexpr double kSlightSpreads = 0.25;

// The least spread taken for a click, in x: about what clicks spread by that
// all land in one step.
constexpr double kLeastSpread = 0.4;

bool nearer(double x, double to, double than) {
    return std::abs(x - to) < std::abs(x - than);
}

// A pattern that deaths are read against, with what its passes and the
// deaths did.
struct Reference {
    // `inputs` in the order the pattern has them.
    explicit Reference(Inputs inputs)
        : places(inputs), xs(inputs.size()), gaps(inputs.empty() ? 0 : inputs.size() - 1), laid(inputs.size()) {}

    // The first `count` inputs of `entry` are the pattern's clicks.
    void sample(const Entry& entry, std::size_t count) {
        places.lay(entry.inputs.first(count), laid);
        for (std::size_t i = 0; i < laid.size(); ++i) {
            if (!laid[i]) continue;
            xs[i].push_back(laid[i]->x);
            if (i > 0 && laid[i - 1]) gaps[i - 1].push_back(laid[i]->x - laid[i - 1]->x);
        }
    }

    Places places;
    // How much each click varies over the passes, at least `kLeastSpread`.
    std::vector<double> spreads;
    // Where each click was, and how far each was from the click before it,
    // over every run on the pattern.
    std::vector<std::vector<double>> xs;
    std::vector<std::vector<double>> gaps;
    // The passes and the deaths, each death with the patterns it does not
    // tell this one from.
    std::vector<std::pair<const Entry*, std::uint32_t>> runs;
    // The clicks of the run sampled last, by place.
    std::vector<const Click*> laid;
};

// What input number `at` of `inputs` is against the pattern's click at
// `place`, which it is outside the range of or another input than.
Deviation deviationOf(const ClickPattern& pattern, const Places& places, int place, Inputs inputs, std::size_t at) {
    const auto clickAt = [&](int which) -> const ClickStat& { return pattern.clicks[static_cast<std::size_t>(which)]; };
    const Click& input = inputs[at];
    const ClickStat& click = clickAt(place);
    const int after = places.after(place);
    if (input.kind != click.kind) {
        // The wrong input here is the next click when it sits where that one
        // belongs: the click that was due never came.
        const bool skipped = after >= 0 && input.kind == clickAt(after).kind
            && nearer(input.x, clickAt(after).centerX, click.centerX);
        return {skipped ? DeathCause::Missing : DeathCause::Extra};
    }
    if (input.x < click.lowX) {
        // The click itself, early, unless the player then makes the same
        // kind of input inside the click's range. The early one is then
        // taken for an input too many, as in an extra tap inside a hold.
        // Which of two such inputs was meant cannot be told from the log:
        // the one in the range is the better guess.
        const Inputs rest = inputs.subspan(at + 1);
        const bool stray = std::any_of(rest.begin(), rest.end(), [&](const Click& repeat) {
            return repeat.kind == click.kind && repeat.x >= click.lowX && repeat.x <= click.highX;
        });
        if (stray) return {DeathCause::Extra};
        return {DeathCause::Early, true, click.lowX - input.x};
    }
    // With one button, presses and releases alternate, so a click that was
    // left out shows as the same kind of input arriving where the pattern has
    // its next one.
    int later = after;
    while (later >= 0 && clickAt(later).kind != click.kind) later = places.after(later);
    if (later >= 0 && nearer(input.x, clickAt(later).centerX, click.centerX)) return {DeathCause::Missing};
    return {DeathCause::Late, true, input.x - click.highX};
}

// How far outside the surviving range of click number `place` an input is, in
// spreads of the click. 0 or less inside it.
double outsideBy(const ClickPattern& pattern, const Reference& reference, int place, const Click& input) {
    const auto at = static_cast<std::size_t>(place);
    const ClickStat& click = pattern.clicks[at];
    return std::max(click.lowX - input.x, input.x - click.highX) / reference.spreads[at];
}

// The next click of a pattern, when the run ended past where it ever
// survived, or -1. `due` is each player's next click.
int overdueOf(const ClickPattern& pattern, const std::array<int, 2>& due, double deathX) {
    int overdue = -1;
    for (const int place : due) {
        if (place < 0 || !(deathX > pattern.clicks[static_cast<std::size_t>(place)].highX)) continue;
        if (overdue < 0 || place < overdue) overdue = place;
    }
    return overdue;
}

Fit fitOf(const ClickPattern& pattern, const Reference& reference, const Entry& death) {
    const Places& places = reference.places;
    std::array<int, 2> due = places.first();
    Fit fit;
    const auto leave = [&](const Deviation& deviation) {
        if (fit.left) return;
        fit.left = true;
        fit.followed = fit.kept;
        fit.deviation = deviation;
    };
    for (; fit.kept < static_cast<int>(death.inputs.size()); ++fit.kept) {
        const auto at = static_cast<std::size_t>(fit.kept);
        const Click& input = death.inputs[at];
        int& place = due[playerIndex(input.kind)];
        // Past the player's last click every input is one too many.
        if (place < 0) {
            leave({DeathCause::Extra});
            return fit;
        }
        const bool other = input.kind != pattern.clicks[static_cast<std::size_t>(place)].kind;
        const double off = outsideBy(pattern, reference, place, input);
        if (other || off > 0) leave(deviationOf(pattern, places, place, death.inputs, at));
        if (other || off > kOutlyingSpreads) return fit;
        place = places.after(place);
    }
    if (fit.left) return fit;
    fit.followed = fit.kept;
    const int overdue = overdueOf(pattern, due, death.deathX);
    if (overdue >= 0) {
        leave({DeathCause::Missing, false, death.deathX - pattern.clicks[static_cast<std::size_t>(overdue)].highX});
    }
    return fit;
}

// The first click far outside its range answers for a death. With none, it is
// the click furthest outside its range for how much it varies, unless that is
// next to nothing and another was overdue, and then the last click before the
// death.
Blame blameOf(const ClickPattern& pattern, const Reference& reference, const Entry& death) {
    const Places& places = reference.places;
    std::array<int, 2> due = places.first();
    Blame blame;
    double furthest = 0;
    for (; blame.made < death.inputs.size(); ++blame.made) {
        const Click& input = death.inputs[blame.made];
        const std::size_t player = playerIndex(input.kind);
        const int place = due[player];
        if (place < 0) {
            const int last = static_cast<int>(pattern.clicks.size()) - 1;
            return {places.last(player) >= 0 ? places.last(player) : last, DeathCause::Extra, blame.made};
        }

        const ClickStat& click = pattern.clicks[static_cast<std::size_t>(place)];
        const double off = outsideBy(pattern, reference, place, input);
        if (input.kind != click.kind || off > kOutlyingSpreads) {
            const Deviation deviation = deviationOf(pattern, places, place, death.inputs, blame.made);
            return {place, deviation.cause, blame.made + (deviation.timed ? 1 : 0)};
        }
        if (off > furthest) {
            furthest = off;
            blame.click = place;
            blame.cause = input.x < click.lowX ? DeathCause::Early : DeathCause::Late;
        }
        if (furthest == 0) blame.click = place;
        due[player] = places.after(place);
    }
    const int overdue = overdueOf(pattern, due, death.deathX);
    if (furthest <= kSlightSpreads && overdue >= 0) {
        blame.click = overdue;
        blame.cause = DeathCause::Missing;
    }
    return blame;
}

// Which of two patterns a death belongs to, from how it fits each: positive
// for the first, negative for the second, 0 when the death does not say. The
// pattern it kept to further, past the clicks that the two have in common,
// then the one it followed further inside the ranges, then the one it never
// left, then the one whose own click the stray input was, then the one whose
// click that input, or the end of a run that never made one, was nearer.
// `shared` is how many leading clicks the two patterns have in common: a death
// that ended among them says nothing.
int belongs(const Fit& a, const Fit& b, int shared) {
    if (a.kept != b.kept && std::max(a.kept, b.kept) > shared) return a.kept > b.kept ? 1 : -1;
    if (a.followed != b.followed) return a.followed > b.followed ? 1 : -1;
    if (a.left != b.left) return a.left ? -1 : 1;
    if (!a.left || a.followed < shared) return 0;
    if (a.deviation.timed != b.deviation.timed) return a.deviation.timed ? 1 : -1;
    if (a.deviation.off != b.deviation.off) return a.deviation.off < b.deviation.off ? 1 : -1;
    return 0;
}

// The passes' side of a pattern: every click's surviving range and the gaps
// between neighbors, in the pattern and in `reference`.
ClickPattern describe(const std::vector<const Entry*>& passes, Reference& reference) {
    ClickPattern pattern;
    pattern.passes = static_cast<int>(passes.size());
    const std::size_t count = reference.places.count();
    pattern.clicks.resize(count);
    pattern.links.resize(count > 0 ? count - 1 : 0);

    std::vector<const Click*> made(count * passes.size());
    for (std::size_t pass = 0; pass < passes.size(); ++pass) {
        reference.sample(*passes[pass], count);
        const auto row = made.begin() + static_cast<std::ptrdiff_t>(pass * count);
        std::copy(reference.laid.begin(), reference.laid.end(), row);
        reference.runs.push_back({passes[pass], 0});
    }

    std::vector<double> values;
    const auto medianOf = [&](std::size_t click, auto&& value) {
        values.clear();
        for (std::size_t pass = 0; pass < passes.size(); ++pass) values.push_back(value(*made[pass * count + click]));
        return median(values);
    };
    for (std::size_t i = 0; i < count; ++i) {
        const std::vector<double>& xs = reference.xs[i];
        ClickStat& stat = pattern.clicks[i];
        stat.kind = made[i]->kind;
        const auto [low, high] = std::minmax_element(xs.begin(), xs.end());
        stat.lowX = *low;
        stat.highX = *high;
        reference.spreads.push_back(std::max(standardDeviation(xs), kLeastSpread));

        if (i > 0) {
            ClickLink& link = pattern.links[i - 1];
            const auto [lowGap, highGap] =
                std::minmax_element(reference.gaps[i - 1].begin(), reference.gaps[i - 1].end());
            link.lowGap = *lowGap;
            link.highGap = *highGap;
            link.correlation = correlation(reference.xs[i - 1], xs);
        }

        stat.centerX = medianOf(i, [](const Click& click) { return click.x; });
        stat.pct = medianOf(i, [](const Click& click) { return click.pct; });
        stat.songMs = medianOf(i, [](const Click& click) { return click.songMs; });
        values.clear();
        for (std::size_t pass = 0; pass < passes.size(); ++pass) {
            const double speed = made[pass * count + i]->speed;
            if (speed > 0) values.push_back(speed);
        }
        stat.speed = median(values);
    }
    return pattern;
}

// `latestDeaths` is how many of the section's deaths the killer share is
// over.
void finish(
    ClickPattern& pattern, Reference& reference, const std::vector<Entry>& entries, int latestDeaths,
    const Config& config
) {
    for (std::size_t i = 0; i < pattern.clicks.size(); ++i) {
        ClickStat& stat = pattern.clicks[i];
        stat.samples = static_cast<int>(reference.xs[i].size());
        stat.typicalX = median(reference.xs[i]);
        stat.spreadX = spreadAround(stat.typicalX, reference.xs[i]);
        // Dead before a late click is made, a run counts as one without it.
        const bool endsMarked = stat.deaths.early > 0 && stat.deaths.late + stat.deaths.missing > 0;
        if (endsMarked) stat.centerX = (stat.lowX + stat.highX) / 2;

        const int deaths = stat.latestDeaths.total();
        stat.deathShare = latestDeaths > 0 ? static_cast<double>(deaths) / latestDeaths : 0;
        stat.killer = deaths >= config.killerMinDeaths && stat.deathShare >= config.killerShare;
    }

    for (std::size_t i = 0; i < pattern.links.size(); ++i) {
        ClickLink& link = pattern.links[i];
        link.gapSamples = static_cast<int>(reference.gaps[i].size());
        link.spreadGap = spreadAround(median(reference.gaps[i]), reference.gaps[i]);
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
    std::sort(reference.runs.begin(), reference.runs.end(), [](const auto& a, const auto& b) {
        return std::less<const Entry*>()(a.first, b.first);
    });
    pattern.outcomes.reserve(reference.runs.size());
    for (const auto& [entry, sharedWith] : reference.runs) {
        pattern.outcomes.push_back({entry->passed, static_cast<int>(entry - entries.data()), sharedWith});
    }
}

// Adds the attempts that died before any input in the section, with no click
// due yet, to `unanswered`.
SectionClicks analyzeSection(
    const std::vector<Entry>& entries, const Config& config, std::vector<std::size_t>& unanswered
) {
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

    // Passes on the same pattern, in order of first use.
    std::vector<std::vector<const Entry*>> groups;
    std::unordered_map<std::string, std::size_t> groupOf;
    for (const Entry* pass : passes) {
        const auto [group, added] = groupOf.try_emplace(wordOf(pass->inputs), groups.size());
        if (added) groups.emplace_back();
        groups[group->second].push_back(pass);
    }
    std::stable_sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });

    const int latestDeaths = std::min(result.deaths, std::max(config.killerWindow, config.killerMinDeaths));
    std::vector<Reference> references;
    std::vector<const std::vector<const Entry*>*> others;
    for (const auto& group : groups) {
        if (static_cast<int>(group.size()) < std::max(1, config.clickPatternMinPasses)) {
            result.otherPasses += static_cast<int>(group.size());
            others.push_back(&group);
            continue;
        }
        references.emplace_back(group.front()->inputs);
        result.patterns.push_back(describe(group, references.back()));
    }
    if (result.patterns.empty()) {
        result.state = ClickState::NoPattern;
        return result;
    }
    result.state = ClickState::Ready;
    for (const auto* group : others) {
        Reference alone(group->front()->inputs);
        result.otherPatterns.push_back(describe(*group, alone));
        finish(result.otherPatterns.back(), alone, entries, latestDeaths, config);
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

    std::vector<Fit> fits(count);
    std::vector<int> beaten(count);
    for (std::size_t number = 0; number < deaths.size(); ++number) {
        const Entry* death = deaths[number];
        for (std::size_t i = 0; i < count; ++i) fits[i] = fitOf(result.patterns[i], references[i], *death);
        const auto compare = [&](std::size_t a, std::size_t b) {
            return belongs(fits[a], fits[b], shared[a][b]);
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
        // The patterns the death does not tell the chosen one from: it ended
        // among the clicks the two have in common, or the other explains it
        // as well. No death is read against an other pattern. One explains
        // the death as well when the run made no input after the clicks the
        // two have in common.
        std::uint32_t sharedWith = 0;
        for (std::size_t i = 0; i < places && i < 32; ++i) {
            if (i == chosen) continue;
            const int common = shared[chosen][i];
            const bool among = fits[chosen].kept < common
                || (fits[chosen].followed < common && death->inputs.size() <= static_cast<std::size_t>(common));
            const bool asWell = i < count
                ? compare(i, chosen) == 0
                : death->inputs.size() == static_cast<std::size_t>(common);
            if (among || asWell) sharedWith |= std::uint32_t{1} << i;
        }

        ClickPattern& pattern = result.patterns[chosen];
        ++pattern.deaths;
        if (sharedWith != 0) ++pattern.sharedDeaths;
        Reference& reference = references[chosen];
        reference.runs.push_back({death, sharedWith});
        const Blame blame = blameOf(pattern, reference, *death);
        reference.sample(*death, blame.made);
        if (blame.click < 0) {
            ++result.unattributed;
            if (death->inputs.empty()) unanswered.push_back(death->attempt);
            continue;
        }
        const auto second = static_cast<std::size_t>(blame.click);
        ClickStat& blamed = pattern.clicks[second];
        blamed.deaths.add(blame.cause);
        const bool latest = deaths.size() - number <= static_cast<std::size_t>(latestDeaths);
        if (latest) blamed.latestDeaths.add(blame.cause);

        if (blame.cause == DeathCause::InRange && second >= 1 && reference.laid[second - 1]) {
            ClickLink& link = pattern.links[second - 1];
            const double gap = reference.laid[second]->x - reference.laid[second - 1]->x;
            ++link.inRangeDeaths;
            if (gap < link.lowGap || gap > link.highGap) ++link.offGapDeaths;
        }
    }

    for (std::size_t i = 0; i < result.patterns.size(); ++i) {
        finish(result.patterns[i], references[i], entries, latestDeaths, config);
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
        std::array<ClickPlace, 2> next;
        for (std::size_t i = own.first; i < own.first + own.count; ++i) {
            ClickPlace& place = next[playerIndex(inputs[i].kind)];
            if (place.place == 0) place = {boundaryPct(own.section), 0, inputs[i].x};
            places[i] = place;
            ++place.place;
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
    for (std::size_t number = 0; number < log.attempts.size(); ++number) {
        const Attempt& attempt = log.attempts[number];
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
            entry.attempt = number;
            entry.diedNext = entry.passed && own.section + 1 == traversal.failed;
            if (!entry.passed) {
                entry.deathX = attempt.endX ? *attempt.endX : (inputs.empty() ? 0 : inputs.back().x);
            }
            entries[static_cast<std::size_t>(own.section)].push_back(entry);
        }
    }

    // From the last section to the first: a run that got into a section and
    // died before any click was due there was killed by what it did before.
    // It says nothing of where the clicks of the section before survive.
    result.sections.resize(static_cast<std::size_t>(sectionCount));
    std::vector<std::size_t> unanswered;
    for (int section = sectionCount - 1; section >= 0; --section) {
        std::vector<Entry>& own = entries[static_cast<std::size_t>(section)];
        std::erase_if(own, [&](const Entry& entry) {
            return entry.diedNext && std::binary_search(unanswered.begin(), unanswered.end(), entry.attempt);
        });
        unanswered.clear();
        SectionClicks& stats = result.sections[static_cast<std::size_t>(section)];
        stats = analyzeSection(own, config, unanswered);
        stats.section = section;
        stats.fromPct = analysis.boundaryPct(section);
        stats.toPct = analysis.boundaryPct(section + 1);
    }

    for (const SectionClicks& section : result.sections) {
        for (std::size_t pattern = 0; pattern < section.patterns.size(); ++pattern) {
            const auto& stat = section.patterns[pattern].clicks;
            for (std::size_t click = 0; click < stat.size(); ++click) {
                if (stat[click].latestDeaths.total() > 0) {
                    result.ranked.push_back({section.section, static_cast<int>(pattern), static_cast<int>(click)});
                }
            }
        }
    }
    std::stable_sort(result.ranked.begin(), result.ranked.end(), [&](const ClickRef& a, const ClickRef& b) {
        return result.at(a).latestDeaths.total() > result.at(b).latestDeaths.total();
    });
    return result;
}

} // namespace engram
