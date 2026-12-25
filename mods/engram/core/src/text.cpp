#include "engram/text.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

namespace engram {

namespace {

std::string anchorName(const Analysis& analysis, const Recommendation& recommendation) {
    char buffer[64];
    std::snprintf(
        buffer, sizeof(buffer), "anchor %d of %d", recommendation.startAnchor + 1,
        static_cast<int>(analysis.anchors.size())
    );
    return buffer;
}

} // namespace

std::string formatPct(double pct) {
    double rounded = std::round(pct * 10.0) / 10.0;
    if (rounded == 0) rounded = 0;      // no "-0%" for a small negative value
    char buffer[32];
    if (rounded == std::floor(rounded)) {
        std::snprintf(buffer, sizeof(buffer), "%.0f%%", rounded);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.1f%%", rounded);
    }
    return buffer;
}

std::string_view masteryLabel(Mastery mastery) {
    switch (mastery) {
        case Mastery::New: return "New";
        case Mastery::Acquiring: return "Acquiring";
        case Mastery::Review: return "Review";
        case Mastery::Maintenance: return "Maintenance";
    }
    return "New";
}

std::string headline(const Analysis& analysis, const Recommendation& recommendation) {
    return "Start at " + formatPct(recommendation.startPct) + " (" + anchorName(analysis, recommendation)
        + ") and play to " + formatPct(recommendation.endPct) + ".";
}

std::string practiceLabel(
    const Analysis& analysis, const Recommendation& recommendation, double spawnPct, const Config& config,
    const AttemptSeed& seed
) {
    const auto here = snapToAnchor(analysis.anchors, spawnPct, 0, config.anchorTolerancePct);
    const bool onTarget = here && *here == recommendation.startAnchor;
    std::string text = std::string(onTarget ? "Engram: stay at " : "Engram: go to ")
        + formatPct(recommendation.startPct) + " (" + anchorName(analysis, recommendation) + ")";
    // The lab's replays have the lab's own indicator.
    if (seed.source == SeedSource::Kept) text += " - kept seed";
    if (seed.source == SeedSource::Case) text += " - case " + seed.caseName;
    return text;
}

std::string clickName(const ClickKind& kind) {
    std::string name = kind.push ? "press" : "release";
    if (kind.button == 2) name += " left";
    if (kind.button == 3) name += " right";
    if (kind.player == 2) return "P2 " + name;
    name[0] = kind.push ? 'P' : 'R';
    return name;
}

std::string formatSpan(double distance, double speed) {
    char buffer[48];
    if (const auto ms = toMs(std::abs(distance), speed)) {
        std::snprintf(buffer, sizeof(buffer), "%.0f ms", *ms);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.1f units", std::abs(distance));
    }
    return buffer;
}

std::string formatOffset(double distance, double speed) {
    // Half a millisecond where the speed is known, a twentieth of a unit
    // where it is not: what the text would round to nothing.
    const auto ms = toMs(distance, speed);
    if (ms ? std::abs(*ms) < 0.5 : std::abs(distance) < 0.05) return "On time";
    return formatSpan(distance, speed) + (distance < 0 ? " early" : " late");
}

std::string deathBreakdown(const DeathTally& deaths) {
    const std::pair<int, const char*> parts[] = {
        {deaths.late, "late"},
        {deaths.early, "early"},
        {deaths.missing, "missing or too late"},
        {deaths.extra, "extra"},
        {deaths.inRange, "in range"},
    };
    std::string text;
    for (const auto& [count, name] : parts) {
        if (count <= 0) continue;
        if (!text.empty()) text += ", ";
        text += std::to_string(count) + " " + name;
    }
    return text;
}

std::string totalsLine(
    const Analysis& analysis, const LevelLog& log, const Config& config, int levelVersion, int lost
) {
    int live = 0;
    int flagged = 0;
    int fixedSeed = 0;
    int otherVersion = 0;
    int replays = 0;
    std::int64_t imported = 0;
    for (const Attempt& attempt : log.attempts) {
        if (attempt.imported()) {
            ++imported;
        } else if (attempt.playback) {
            ++replays;
        } else {
            ++live;
            if (attempt.flagged()) ++flagged;
            if (attempt.seed.fixed()) ++fixedSeed;
            if (levelVersion > 0 && attempt.levelVersion && *attempt.levelVersion != levelVersion) ++otherVersion;
        }
    }
    for (const Aggregate& aggregate : log.aggregates) imported += aggregate.count;

    const auto counted = [](std::int64_t count, const char* one, const char* many) {
        return std::to_string(count) + " " + (count == 1 ? one : many);
    };
    const std::string gap = "    ";
    std::string text = counted(static_cast<std::int64_t>(analysis.anchors.size()), "anchor", "anchors") + gap
        + counted(live, "attempt", "attempts");
    if (flagged > 0) text += gap + std::to_string(flagged) + " flagged" + (config.countFlagged ? "" : " (not counted)");
    if (fixedSeed > 0) text += gap + std::to_string(fixedSeed) + " on a fixed seed";
    if (otherVersion > 0) text += gap + std::to_string(otherVersion) + " on another version";
    if (imported > 0) text += gap + counted(imported, "imported run", "imported runs");
    if (replays > 0) text += gap + counted(replays, "lab replay", "lab replays");
    if (lost > 0) text += gap + std::to_string(lost) + " not saved";
    return text;
}

std::string trackingOffNote(const PrefsStore& prefs) {
    if (!prefs.savable()) {
        return "Engram could not read levels.json, its file of tracked levels, so tracking is off for every "
               "level. What you turn on now lasts until the game closes. Restart the game to read the file "
               "again.";
    }
    if (prefs.movedAside()) {
        return "Engram could not understand levels.json, its file of tracked levels, and kept it beside "
               "the new one, with .corrupt after its name. Tracking is off for every level until you turn it on again. What was "
               "recorded is still there.";
    }
    return "Tracking is off for this level.\nEngram logs nothing and shows nothing while you play it.";
}

std::string_view seedOptionLabel(SeedOption option) {
    switch (option) {
        case SeedOption::Game: return "Game's own";
        case SeedOption::Fresh: return "New every attempt";
        case SeedOption::Kept: return "Keep seed";
        case SeedOption::Case: return "Saved case";
    }
    return "Game's own";
}

std::string seedOptionSummary(const SeedBook& book) {
    switch (book.option()) {
        case SeedOption::Game: break;
        case SeedOption::Fresh: return "Every attempt in practice mode starts from a new random seed.";
        case SeedOption::Kept:
            if (const auto kept = book.keptSeed()) {
                return "Every attempt in practice mode starts from seed " + seedText(*kept) + ".";
            }
            break;
        case SeedOption::Case:
            if (const SavedCase* selected = book.selectedCase()) {
                return "Attempts in practice mode that start at " + formatPct(selected->startPct)
                    + " start from the seed of \"" + selected->name + "\".";
            }
            break;
    }
    return "Engram leaves the seed to the game.";
}

std::string attemptSeedSummary(
    const SeedBook& book, const AttemptSeed* seed, double startPct, bool labHolds, double tolerancePct
) {
    if (labHolds) return "The lab sets the seed for its replays until it is done.";
    if (!seed) return "Start an attempt in practice mode to keep its seed or save it as a case.";
    if (!seed->state) return "This attempt started outside practice mode, so Engram did not read its seed.";

    std::string text = "This attempt started at " + formatPct(startPct) + " from seed " + seedText(*seed->state);
    switch (seed->source) {
        case SeedSource::Game: text += ", the game's own."; break;
        case SeedSource::Fresh: text += ", a new one."; break;
        case SeedSource::Kept: text += ", the kept one."; break;
        case SeedSource::Case: text += ", of \"" + seed->caseName + "\"."; break;
        case SeedSource::Lab: text += ", set by the lab."; break;
    }
    const SavedCase* selected = book.selectedCase();
    if (selected && std::abs(selected->startPct - startPct) > tolerancePct) {
        text += " The case is for starts at " + formatPct(selected->startPct) + ".";
    }
    return text;
}

std::string seedNote(const SeedBook& book) {
    if (!book.savable()) {
        return "Engram could not read this level's seeds file. What you choose here is not saved.";
    }
    if (book.movedAside()) {
        return "Engram could not understand this level's seeds.json and kept it beside the new one, with "
               ".corrupt after its name. The list starts empty.";
    }
    if (book.option() == SeedOption::Kept || book.option() == SeedOption::Case) {
        return "A seed repeats a case only from the same starting point, and may not where random triggers "
               "fire at moments your clicks decide. Attempts on a fixed seed count toward no section or click "
               "statistic.";
    }
    return "The seed decides what the level's random triggers pick. A level that makes its own randomness "
           "from item counters does not follow it.";
}

std::string describe(CaseError error) {
    switch (error) {
        case CaseError::None: break;
        case CaseError::NameEmpty: return "Give the case a name.";
        case CaseError::NameTooLong:
            return "A name has at most " + std::to_string(kMaxCaseName) + " characters.";
        case CaseError::NameCharacter:
            return "A name is made of letters, digits, spaces and - _ . , ' ( ) # + ! ? & :";
        case CaseError::NameTaken: return "This level already has a case of that name.";
        case CaseError::TooMany:
            return "A level keeps at most " + std::to_string(kMaxCases) + " cases. Delete one first.";
        case CaseError::BadStart: return "Engram does not know where this attempt started.";
    }
    return {};
}

} // namespace engram
