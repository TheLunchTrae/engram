#include "lab/recording.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace engram::lab {

namespace {

constexpr std::size_t kButtons = 6;     // three buttons for each of two players

bool known(const ClickKind& kind) {
    return kind.button >= 1 && kind.button <= 3 && kind.player >= 1 && kind.player <= 2;
}

std::size_t buttonOf(const ClickKind& kind) {
    return static_cast<std::size_t>((kind.player - 1) * 3 + (kind.button - 1));
}

// Where one input of a planned run is.
struct Spot {
    Place place = Place::OnStep;
    int step = 0;
    // How much of the step has passed, for an input inside one.
    double offset = 0;
    bool moved = false;
};

// Whether `next`, which the recording applies after `last`, would be applied
// before it. Which of an input on a step and one inside the same step comes
// first is known only as the recording has them, so a moved one keeps a
// whole step's distance.
bool passes(const Spot& last, const Spot& next) {
    if (last.place != next.place) return (last.moved || next.moved) && next.step <= last.step;
    if (next.step != last.step) return next.step < last.step;
    return next.place == Place::InStep && next.offset < last.offset;
}

} // namespace

Refusal timingOf(const GameSetup& setup, Timing& out) {
    out = Timing::OnSteps;
    if (setup.ignoreDamage) return Refusal::IgnoreDamage;
    // The bypass changes how many steps a frame has, whether or not Click
    // Between Frames itself is disabled.
    if (setup.cbfLoaded && setup.cbfPhysicsBypass) return Refusal::PhysicsBypass;
    if (setup.clickBetweenSteps) return Refusal::ClickBetweenSteps;
    if (setup.cbfLoaded && !setup.cbfDisabled && !setup.cbfClickOnSteps) {
        if (!setup.stepHooks) return Refusal::NoStepHooks;
        out = Timing::InSteps;
    }
    return Refusal::None;
}

Refusal makeRecording(
    Timing timing, std::vector<Input> inputs, std::vector<Frame> frames, int firstUpdate, const ClickTrack& track,
    Recording& out
) {
    if (frames.size() < 2) return Refusal::NotRecording;
    if (inputs.empty()) return Refusal::NoInputs;
    if (track.truncated || track.clicks.size() != inputs.size()) return Refusal::TrackMismatch;

    std::array<bool, kButtons> seen{};
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const ClickKind& kind = inputs[i].kind;
        if (!known(kind) || track.clicks[i].kind != kind) return Refusal::TrackMismatch;
        if (!seen[buttonOf(kind)] && !kind.push) return Refusal::HeldAtStart;
        seen[buttonOf(kind)] = true;
        // Nothing would apply it inside a step again.
        if (timing == Timing::OnSteps && inputs[i].place == Place::InStep) return Refusal::TimingChanged;
    }

    out.timing = timing;
    out.inputs = std::move(inputs);
    out.clicks = track.clicks;
    out.frames = std::move(frames);
    out.firstUpdate = firstUpdate;
    return Refusal::None;
}

Move plan(
    const Recording& recording, std::span<const int> clicks, std::span<const int> shifts, Schedule& out
) {
    const std::size_t count = recording.inputs.size();
    const int units = recording.unitsInStep();

    std::vector<Spot> spots(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Input& input = recording.inputs[i];
        Spot& spot = spots[i];
        spot.place = input.place;
        spot.step = input.step;
        if (input.place != Place::InStep) continue;
        // The inputs inside one step follow each other in the recording.
        const bool follows = i > 0 && spots[i - 1].place == Place::InStep && spots[i - 1].step == input.step;
        spot.offset = std::clamp((follows ? spots[i - 1].offset : 0.0) + (input.split ? input.before : 0.0), 0.0, 1.0);
    }

    // The steps whose inputs inside them are not the recording's any more.
    std::array<int, 2 * 3> changed{};
    std::size_t changes = 0;
    for (std::size_t i = 0; i < clicks.size() && i < shifts.size(); ++i) {
        if (clicks[i] < 0 || static_cast<std::size_t>(clicks[i]) >= count) return Move::Blocked;
        if (shifts[i] == 0) continue;
        Spot& spot = spots[static_cast<std::size_t>(clicks[i])];
        // Rounded down, so that what is left of the shift is forward.
        int steps = shifts[i] / units;
        int rest = shifts[i] % units;
        if (rest < 0) {
            rest += units;
            --steps;
        }
        if (spot.place == Place::OnStep) {
            if (rest != 0) return Move::Blocked;
        } else {
            if (changes < changed.size()) changed[changes++] = spot.step;
            spot.offset += static_cast<double>(rest) / units;
            if (spot.offset >= 1) {
                spot.offset -= 1;
                ++steps;
            }
            if (changes < changed.size()) changed[changes++] = spot.step + steps;
        }
        spot.step += steps;
        spot.moved = true;
    }

    bool outside = false;
    std::array<const Spot*, kButtons> last{};
    for (std::size_t i = 0; i < count; ++i) {
        const Spot& spot = spots[i];
        const int first = spot.place == Place::InStep ? recording.firstUpdate : 0;
        if (spot.step < first || spot.step > recording.steps()) outside = true;
        const Spot*& before = last[buttonOf(recording.inputs[i].kind)];
        if (before && passes(*before, spot)) return Move::Blocked;
        before = &spot;
    }
    if (outside) return Move::OutsideRecording;

    out.onStep.clear();
    out.inStep.clear();
    for (std::size_t i = 0; i < count; ++i) {
        const Planned planned{recording.inputs[i].kind, spots[i].step, static_cast<int>(i), 0, 0};
        (spots[i].place == Place::InStep ? out.inStep : out.onStep).push_back(planned);
    }
    // Inputs at one place keep the order they were recorded in.
    const auto offsetOf = [&](const Planned& planned) { return spots[static_cast<std::size_t>(planned.source)].offset; };
    std::stable_sort(out.onStep.begin(), out.onStep.end(), [](const Planned& a, const Planned& b) {
        return a.step < b.step;
    });
    std::stable_sort(out.inStep.begin(), out.inStep.end(), [&](const Planned& a, const Planned& b) {
        return a.step != b.step ? a.step < b.step : offsetOf(a) < offsetOf(b);
    });

    // The shares of each step that has inputs inside it.
    for (std::size_t from = 0; from < out.inStep.size();) {
        std::size_t to = from + 1;
        while (to < out.inStep.size() && out.inStep[to].step == out.inStep[from].step) ++to;

        const int step = out.inStep[from].step;
        const std::span<const int> touched(changed.data(), changes);
        bool recorded = std::find(touched.begin(), touched.end(), step) == touched.end();
        for (std::size_t i = from; recorded && i < to; ++i) {
            recorded = recording.inputs[static_cast<std::size_t>(out.inStep[i].source)].split;
        }
        if (recorded) {
            // The step as it was recorded: the parts are the recording's.
            for (std::size_t i = from; i < to; ++i) {
                const Input& input = recording.inputs[static_cast<std::size_t>(out.inStep[i].source)];
                out.inStep[i].before = input.before;
                out.inStep[i].after = input.after;
            }
        } else {
            // The parts Click Between Frames would make for inputs at these
            // places.
            double elapsed = 0;
            for (std::size_t i = from; i < to; ++i) {
                const double offset = spots[static_cast<std::size_t>(out.inStep[i].source)].offset;
                out.inStep[i].before = std::clamp(offset - elapsed, kLeastShare, 1.0);
                elapsed = offset;
            }
            out.inStep[to - 1].after = std::max(kLeastShare, 1.0 - elapsed);
        }
        from = to;
    }
    return Move::Possible;
}

} // namespace engram::lab
