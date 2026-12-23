#include "lab/text.hpp"

#include <engram/text.hpp>

#include <cmath>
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
        case Notice::WrongStart: return "Stopped: a replay began elsewhere";
        case Notice::Interrupted: return "Stopped: you took over";
        case Notice::Restarted: return "Stopped: the level restarted";
        case Notice::NotFlagged: return "Stopped: Engram could not mark the replay";
        case Notice::LevelEnded: return "Stopped: a replay reached the level's end";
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

std::string_view noticeText(Notice notice) {
    switch (notice) {
        case Notice::None: return "";
        case Notice::Done: return "The sweeps are finished.";
        case Notice::NotReproduced:
            return "The run did not replay the same way twice, so nothing was swept. Turn off Click Between "
                   "Steps and mods that change input timing, such as Click Between Frames, and record again.";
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
    }
    return "";
}

std::string shiftText(int steps) {
    if (steps == 0) return "as recorded";
    return count(std::abs(steps), "step", "steps") + (steps < 0 ? " early" : " late");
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
        if (window.low == window.high) {
            text.title += "only " + shiftText(window.low);
        } else {
            text.title += shiftText(window.low) + (window.lowOpen ? " or more" : "") + " to "
                + shiftText(window.high) + (window.highOpen ? " or more" : "") + ", best " + shiftText(window.best);
        }

        text.detail = "Window " + formatSpan(std::abs(window.highX - window.lowX), click.speed) + ".";
        if (result.clicks.size() > 1) {
            text.detail += " Moved with " + count(static_cast<int>(result.clicks.size()) - 1, "other click", "other clicks")
                + ", all good within " + count(result.margin, "step", "steps") + ".";
        }
        if (!result.complete) text.detail += " The sweep stopped at its replay limit.";
        if (!result.trusted()) {
            text.detail += " Not trusted: " + count(result.untrustedRuns, "replay", "replays")
                + " left the run's course before the moved click.";
        } else if (finding.handover == Handover::Sent) {
            text.detail += " Sent to Engram.";
        } else if (finding.handover == Handover::Refused) {
            text.detail += " Engram did not save it.";
        }
        lines.push_back(std::move(text));
    }
    return lines;
}

} // namespace engram::lab
