#include "lab/text.hpp"

#include <engram/text.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace engram::lab {

namespace {

std::string count(int number, std::string_view one, std::string_view many) {
    return std::to_string(number) + " " + std::string(number == 1 ? one : many);
}

std::string_view indicatorNotice(Notice notice) {
    switch (notice) {
        case Notice::None: return "";
        case Notice::Done: return "Done. The results are in the lab's panel";
        case Notice::NotReproduced: return "Stopped: the run did not repeat";
        case Notice::LayoutChanged: return "Stopped: the level itself changed";
        case Notice::SeedLost: return "Stopped: a replay lost the run's seed";
        case Notice::WrongStart: return "Stopped: a replay began elsewhere";
        case Notice::Interrupted: return "Stopped: you took over";
        case Notice::Restarted: return "Stopped: the level restarted";
        case Notice::NotFlagged: return "Stopped: Engram could not mark the replay";
        case Notice::LevelEnded: return "Stopped: a replay reached the level's end";
        case Notice::Noclip: return "Stopped: noclip is on";
    }
    return "";
}

std::string wholePct(double share) {
    return std::to_string(static_cast<int>(std::lround(std::clamp(share, 0.0, 1.0) * 100))) + "%";
}

std::string capitalized(std::string text) {
    if (text.empty() || text.front() < 'a' || text.front() > 'z') return text;
    text.front() = static_cast<char>(text.front() - 'a' + 'A');
    return text;
}

std::string lowered(std::string text) {
    if (text.empty() || text.front() < 'A' || text.front() > 'Z') return text;
    text.front() = static_cast<char>(text.front() - 'A' + 'a');
    return text;
}

// "41 of the last 50"
std::string passesOf(const Side& side) {
    return std::to_string(side.passed) + " of the last " + std::to_string(side.attempts);
}

// What a side has to show for itself where its pass rate is not known.
std::string practiceOf(const Side& side) {
    const std::string name = capitalized(patternName(side.which));
    if (!side.which.established) {
        return name + " has " + count(side.passes, "pass", "passes") + ", too few for its deaths to be read";
    }
    return name + " has " + count(side.attempts, "attempt that counts", "attempts that count");
}

// "25 ms of room", "104 ms of room or more"
std::string roomOf(const ClickRating& rating, const ClickStat& click) {
    if (rating.room == Room::Unmarked) return "no limit found yet";
    return formatSpan(rating.roomX, click.speed) + " of room" + (rating.open ? " or more" : "");
}

// What is known to less than a step is worth a tenth of a millisecond.
std::string preciseSpan(double distance, double speed) {
    const auto ms = toMs(std::abs(distance), speed);
    if (!ms) return formatSpan(distance, speed);
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f ms", *ms);
    return buffer;
}

bool lessRoom(const Side& side, const Side& other) {
    return side.leastRoomMs && other.leastRoomMs && *side.leastRoomMs < *other.leastRoomMs;
}

// What the estimate is for its favorite by, to follow the pattern's name or
// "it".
std::string advantage(const Duel& duel, const Favorite& favorite) {
    const Side& side = duel.of(favorite.which);
    const Side& other = duel.against(favorite.which);
    switch (favorite.part) {
        case Part::Timing:
            return lessRoom(side, other) ? "has less room, but you hit it more consistently"
                                         : "has clicks that are easier to time";
        case Part::Clicks:
            return "has fewer clicks to get right: " + std::to_string(side.totalClicks) + " against "
                + std::to_string(other.totalClicks);
        case Part::Strain:
        case Part::Burst: {
            const bool kept = favorite.part == Part::Strain;
            const auto rate = [&](const Side& rated) {
                return static_cast<int>(std::lround(kept ? rated.sustainedCps : rated.peakCps));
            };
            return std::string("is easier on the hand: ") + (kept ? "up to " : "bursts of up to ")
                + count(rate(side), "press", "presses") + " a second against " + std::to_string(rate(other));
        }
    }
    return "";
}

// What the leader gives up, to come before what it is ahead by.
std::string concession(const Duel& duel, const Favorite& favorite) {
    switch (favorite.part) {
        case Part::Timing: return lessRoom(duel.leader, duel.other) ? "Less room, but " : "Harder to time by the estimate, but ";
        case Part::Clicks: return "More clicks, but ";
        case Part::Strain:
        case Part::Burst: return "Faster, but ";
    }
    return "";
}

} // namespace

std::string indicatorText(const Progress& progress) {
    switch (progress.state) {
        case State::Disarmed: return "";
        case State::Armed:
            if (progress.notice != Notice::None) return "Lab armed\n" + std::string(indicatorNotice(progress.notice));
            return progress.recording ? "Lab armed\nRecording this run" : "Lab armed\nRecording starts at the next respawn";
        case State::Verifying: return "Lab playing back\nChecking that the run repeats";
        case State::Sweeping:
            return "Lab playing back\nSweep " + std::to_string(progress.target) + " of "
                + std::to_string(progress.targets) + ", replay " + std::to_string(progress.runs + 1);
    }
    return "";
}

std::string stateText(const Progress& progress) {
    switch (progress.state) {
        case State::Disarmed: return "The lab is disarmed.";
        case State::Armed:
            return progress.recording ? "The lab is armed. This run is being recorded."
                                      : "The lab is armed. Recording starts at the next respawn.";
        case State::Verifying: return "The lab is checking that your run repeats.";
        case State::Sweeping:
            return "The lab is on sweep " + std::to_string(progress.target) + " of "
                + std::to_string(progress.targets) + ".";
    }
    return "";
}

std::string_view noticeText(Notice notice, Timing timing) {
    switch (notice) {
        case Notice::None: return "";
        case Notice::Done: return "The sweeps are finished.";
        case Notice::NotReproduced:
            if (timing == Timing::InSteps) {
                return "The run did not replay the same way twice with its inputs inside steps, so nothing was "
                       "swept. Record again. If it happens again, turn on Click on Steps in Click Between "
                       "Frames' settings: the lab then replays inputs on whole steps.";
            }
            return "The run did not replay the same way twice, so nothing was swept. A run under a mod that "
                   "changes physics or input timing does not repeat.";
        case Notice::LayoutChanged:
            return "The level did something else in a replay than in your run, although it started from the "
                   "same seed, so nothing was swept. A level that makes its own randomness does not repeat, "
                   "and neither does one whose seed another mod sets.";
        case Notice::SeedLost:
            return "A replay did not start from your run's seed, so the lab stopped. Check that the level is "
                   "tracked in Engram, and record again.";
        case Notice::WrongStart:
            return "A replay did not respawn where the recording began, so the lab stopped. Keep the same "
                   "checkpoint while the lab plays, and turn off automatic checkpoints.";
        case Notice::Interrupted:
            return "You made an input during playback, so the lab stopped and left the level to you.";
        case Notice::Restarted: return "The level restarted in the middle of a replay, so the lab stopped.";
        case Notice::NotFlagged:
            return "Engram could not mark a replay as a playback attempt, so the lab stopped.";
        case Notice::LevelEnded:
            return "A replay reached the end of the level, so the lab stopped. Record a run that ends before "
                   "the level does.";
        case Notice::Noclip:
            return "Noclip or the game's Ignore Damage is on. Every timing passes with it, so the lab stopped. "
                   "Turn it off and record again.";
    }
    return "";
}

std::string_view refusalText(Refusal refusal) {
    switch (refusal) {
        case Refusal::None: return "";
        case Refusal::NotRecording:
            return "No run is recorded yet. Respawn, play the part to test without dying, pause after it, "
                   "and start again.";
        case Refusal::NoInputs: return "The recorded run has no input to move.";
        case Refusal::HeldAtStart:
            return "A button was already down when the run began. Respawn with every button up and record "
                   "again.";
        case Refusal::TrackMismatch:
            return "Engram's click log does not match the recorded run. Check that the level is tracked in "
                   "Engram.";
        case Refusal::NothingFlagged:
            return "Engram flags no click in the recorded run. Sweep every click, or record a run through a "
                   "section with killer clicks.";
        case Refusal::PhysicsBypass:
            return "Click Between Frames' physics bypass changes how many steps a frame has, so a run does "
                   "not repeat. Turn off Enable Physics Bypass in Click Between Frames' settings.";
        case Refusal::ClickBetweenSteps:
            return "The lab cannot repeat a run made with the game's Click Between Steps. Turn it off in the "
                   "game's options and restart the level. Click Between Frames works with the lab.";
        case Refusal::NoStepHooks:
            return "The lab could not set up its hooks for Click Between Frames. Turn on Click on Steps in "
                   "Click Between Frames' settings, or disable it, and see the log.";
        case Refusal::TimingChanged:
            return "An input of this run landed inside a step, and inputs land on whole steps now. Respawn "
                   "and record again.";
        case Refusal::IgnoreDamage:
            return "With the game's Ignore Damage on, every timing passes, so there is nothing to measure. Turn "
                   "it off in the game's options, respawn and record again.";
        case Refusal::Noclip:
            return "Noclip or the game's Ignore Damage was on in this run. Every timing passes with it, so there "
                   "is nothing to measure. Turn it off, respawn and record again.";
    }
    return "";
}

std::string_view settingText(Refusal refusal) {
    switch (refusal) {
        case Refusal::PhysicsBypass: return "Turn off Enable Physics Bypass in Click Between Frames";
        case Refusal::ClickBetweenSteps: return "Turn off Click Between Steps in the game's options";
        case Refusal::NoStepHooks: return "Turn on Click on Steps in Click Between Frames";
        case Refusal::IgnoreDamage: return "Turn off Ignore Damage in the game's options";
        default: return "";
    }
}


std::vector<FindingText> describe(const Recording& recording, const Finding& finding) {
    std::vector<FindingText> lines;
    const SweepResult& result = finding.result;
    for (const ClickWindow& window : result.clicks) {
        const auto input = static_cast<std::size_t>(window.input);
        if (window.input < 0 || input >= recording.clicks.size()) continue;
        const Click& click = recording.clicks[input];

        FindingText text;
        text.title = clickName(click.kind) + " at " + formatPct(click.pct) + ": ";
        // Where a unit is finer than a step, a shift reads as the time the
        // player takes from the recorded x to the shifted one. The width is
        // read the same way, so the two agree also where a time warp changes
        // how long a step is.
        const auto shift = [&](int units, double x) -> std::string {
            if (units == 0) return "as recorded";
            const std::string by = result.unitsInStep > 1 ? preciseSpan(x - click.x, click.speed)
                                                          : count(std::abs(units), "step", "steps");
            return by + (units < 0 ? " early" : " late");
        };
        const std::string low = shift(window.low, window.lowX);
        const std::string high = shift(window.high, window.highX);
        if (window.low != window.high) {
            text.title += low + (window.lowOpen ? " or more" : "") + " to " + high + (window.highOpen ? " or more" : "")
                + ", best " + shift(window.best, window.x);
        } else if (window.lowOpen || window.highOpen) {
            text.title += low + ", "
                + (!window.highOpen ? "earlier" : !window.lowOpen ? "later" : "earlier and later") + " not known";
        } else {
            text.title += "only " + low;
        }

        const double width = window.highX - window.lowX;
        text.detail = "Window " + (window.fine ? preciseSpan(width, click.speed) : formatSpan(width, click.speed)) + ".";
        if (result.clicks.size() > 1) {
            text.detail += " Moved with " + count(static_cast<int>(result.clicks.size()) - 1, "other click", "other clicks")
                + ", all good within " + count(result.margin, "step", "steps") + ".";
        }
        if (!result.complete) text.detail += " The sweep stopped at its replay limit.";
        if (!result.trusted()) {
            text.detail += " Not trusted: " + count(result.untrustedRuns, "replay", "replays")
                + " left the run's course before the moved click or met another layout.";
        } else if (finding.handover == Handover::Sent) {
            text.detail += recording.ofCase() ? " Sent to Engram for this case only." : " Sent to Engram.";
        } else if (finding.handover == Handover::Refused) {
            text.detail += " Engram did not save it.";
        }
        lines.push_back(std::move(text));
    }
    return lines;
}

std::string caseInUseText(const SavedCase& used) {
    return "In use: every attempt that starts at " + formatPct(used.startPct) + " is on this case. Pass the section in "
           "more than one way, or sweep a run on it. Engram's Seeds page takes it out of use.";
}

std::string patternName(const Which& which) {
    return (which.established ? "pattern " : "new pattern ") + std::to_string(which.pattern + 1);
}

std::string verdictText(const Comparison& comparison) {
    switch (comparison.confidence) {
        case Confidence::TooEarly: return "Too early to tell";
        case Confidence::CloseCall:
            return comparison.broken ? "Close call, slightly for " + patternName(comparison.leading) : "Close call";
        case Confidence::Leaning: return "Play " + patternName(comparison.leading) + " (leaning)";
        case Confidence::Confident: return "Play " + patternName(comparison.leading) + " (confident)";
    }
    return "";
}

std::string reasonText(const Duel& duel) {
    const std::string leader = capitalized(patternName(duel.leader.which));
    const std::string other = patternName(duel.other.which);
    const std::string estimate = duel.favorite
        ? " By the estimate, " + patternName(duel.favorite->which) + " " + advantage(duel, *duel.favorite) + "."
        : "";
    if (duel.confidence == Confidence::TooEarly) {
        // The pattern with more practice, and the one with less.
        const bool leaderHasMore = duel.leader.practice > duel.other.practice;
        const std::string& more = leaderHasMore ? leader : other;
        const std::string less = patternName((leaderHasMore ? duel.other : duel.leader).which);
        if (duel.split == Split::AheadByPractice) {
            return capitalized(more) + " is ahead now. After as little practice as " + less
                + " has had, it was not clearly ahead of where " + less + " is.";
        }
        if (duel.split == Split::CatchingUp) {
            return capitalized(less) + " is well ahead of where " + lowered(more)
                + " was after as little practice, and the two are close now.";
        }
        return practiceOf(duel.leader) + ", and " + lowered(practiceOf(duel.other)) + "." + estimate;
    }
    if (duel.confidence == Confidence::CloseCall) {
        if (duel.broken()) {
            return "You pass both about as often, and " + lowered(leader) + " " + advantage(duel, *duel.favorite) + ".";
        }
        return leader + " passes " + passesOf(duel.leader) + ", and " + other + " " + passesOf(duel.other) + "." + estimate;
    }

    const std::string rates = passesOf(duel.leader) + " against " + passesOf(duel.other) + ".";
    if (duel.favorite && duel.favorite->which == duel.other.which) {
        return concession(duel, *duel.favorite) + "you pass it more often: " + rates;
    }
    const std::string gain =
        std::string("You pass it more often") + (duel.leader.practice < duel.other.practice ? " already, with less practice" : "")
        + ": " + rates;
    return duel.favorite ? gain + " By the estimate, it " + advantage(duel, *duel.favorite) + "." : gain;
}

std::string standingText(const Duel& duel) {
    if (duel.confidence < Confidence::Leaning) return reasonText(duel);
    return capitalized(patternName(duel.leader.which)) + " is ahead ("
        + (duel.confidence == Confidence::Confident ? "confident" : "leaning") + "). " + reasonText(duel);
}

std::string settleText(const Duel& duel) {
    if (duel.confidence == Confidence::Confident) return "";
    const std::string leader = patternName(duel.leader.which);
    const std::string other = patternName(duel.other.which);

    std::string text;
    if (duel.confidence == Confidence::CloseCall) {
        text += "No clear difference shows: play the one you prefer.";
    } else if (duel.apart) {
        text += "You played " + leader + " later, and may have got better at the section since. About "
            + count(duel.otherAttempts, "more attempt", "more attempts") + " on " + other + ", in turns with " + leader
            + ", would tell.";
    } else if (duel.leaderAttempts > 0 && duel.otherAttempts > 0) {
        text += "About " + std::to_string(duel.leaderAttempts) + " more attempts on " + leader + " and "
            + std::to_string(duel.otherAttempts) + " on " + other + " would be enough to judge by.";
    } else if (duel.leaderAttempts > 0 || duel.otherAttempts > 0) {
        const int attempts = std::max(duel.leaderAttempts, duel.otherAttempts);
        text += "About " + count(attempts, "more attempt", "more attempts") + " on "
            + (duel.leaderAttempts > 0 ? leader : other) + " would be enough to judge by.";
    } else {
        text += "The latest attempts on each decide: keep playing both.";
    }
    if (duel.sweepLeader && duel.sweepOther) {
        text += " A lab sweep of both patterns would measure the room of their clicks.";
    } else if (duel.sweepLeader || duel.sweepOther) {
        text += " A lab sweep of " + (duel.sweepLeader ? leader : other) + " would measure the room of its clicks.";
    }
    return text;
}

SideText describe(const ClickPattern& pattern, const Side& side) {
    SideText text;
    text.title = capitalized(patternName(side.which)) + ": ";
    if (!side.which.established) {
        text.title += "passed " + count(side.passes, "time", "times");
    } else if (side.attempts > 0) {
        text.title += "passes " + passesOf(side);
    } else {
        text.title += "no attempts that count yet";
    }
    // A part with no click of its own has nothing to estimate.
    if (!side.clicks.empty()) text.title += ", estimate " + wholePct(side.estimate);

    text.parts = count(side.totalClicks, "click", "clicks");
    if (side.sustainedCps > 0) {
        const int fastest = static_cast<int>(std::lround(side.sustainedCps));
        text.parts += ", up to " + count(fastest, "press", "presses") + " a second";
    }
    text.parts += ".";
    const auto hardest = static_cast<std::size_t>(std::max(0, side.hardest));
    if (side.hardest < 0 || hardest >= side.clicks.size()) {
        text.parts += " No click that the other pattern does not have.";
        return text;
    }
    const ClickRating& rating = side.clicks[hardest];
    const auto place = static_cast<std::size_t>(std::max(0, rating.click));
    if (place >= pattern.clicks.size()) return text;
    const ClickStat& click = pattern.clicks[place];
    // The second player's click begins with "P2", which keeps its capital.
    const std::string name = click.kind.player == 2 ? clickName(click.kind) : lowered(clickName(click.kind));
    text.parts += " Hardest click: " + name + " at " + formatPct(click.pct) + ", "
        + roomOf(rating, click)
        + ", spread " + formatSpan(rating.spreadX, click.speed);
    if (rating.cue != CueSense::Unset) text.parts += ", cue " + std::string(cueName(rating.cue));
    text.parts += ".";
    return text;
}

ClickText describe(const ClickPattern& pattern, const ClickRating& rating, bool onBeat) {
    ClickText text;
    const auto place = static_cast<std::size_t>(std::max(0, rating.click));
    if (place >= pattern.clicks.size()) return text;
    const ClickStat& click = pattern.clicks[place];

    text.title = clickName(click.kind) + " at " + formatPct(click.pct) + ": ";
    text.title += roomOf(rating, click);
    if (rating.room != Room::Unmarked) {
        if (rating.chained) text.title += " after the click before it";
        text.title += rating.room == Room::Sweep ? " (lab sweep)" : " (surviving range)";
    }
    text.title += ", spread " + formatSpan(rating.spreadX, click.speed);

    // No click is certain, whatever its chance rounds to.
    text.detail = "Goes right " + (rating.hit < 0.995 ? wholePct(rating.hit) : "over 99%") + " of the time. ";
    if (rating.cue == CueSense::Unset && onBeat) {
        text.detail += "On the beat your clicks keep: try an audio cue.";
    } else {
        text.detail += "Cue: " + std::string(cueName(rating.cue)) + ".";
    }
    return text;
}

std::string_view cueName(CueSense sense) {
    switch (sense) {
        case CueSense::Unset: return "not set";
        case CueSense::Visual: return "visual";
        case CueSense::Audio: return "audio";
        case CueSense::None: return "none";
    }
    return "not set";
}

} // namespace engram::lab
