#include "lab/recording.hpp"

#include <algorithm>
#include <array>
#include <numeric>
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

} // namespace

Refusal makeRecording(
    std::vector<Input> inputs, std::vector<Frame> frames, const ClickTrack& track, Recording& out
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
    }

    out.inputs = std::move(inputs);
    out.clicks = track.clicks;
    out.frames = std::move(frames);
    return Refusal::None;
}

bool plan(
    const Recording& recording, std::span<const int> clicks, std::span<const int> shifts, Schedule& out
) {
    const std::size_t count = recording.inputs.size();
    out.inputs = recording.inputs;
    for (std::size_t i = 0; i < clicks.size() && i < shifts.size(); ++i) {
        if (clicks[i] < 0 || static_cast<std::size_t>(clicks[i]) >= count) return false;
        out.inputs[static_cast<std::size_t>(clicks[i])].step += shifts[i];
    }

    std::array<int, kButtons> last{};
    for (const Input& input : out.inputs) {
        if (input.step < 0 || input.step > recording.steps()) return false;
        int& before = last[buttonOf(input.kind)];
        if (input.step < before) return false;
        before = input.step;
    }

    // Inputs of one step keep the order they were recorded in.
    std::vector<int> order(count);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return out.inputs[static_cast<std::size_t>(a)].step < out.inputs[static_cast<std::size_t>(b)].step;
    });
    std::vector<Input> sorted(count);
    out.position.assign(count, 0);
    for (std::size_t at = 0; at < count; ++at) {
        const auto source = static_cast<std::size_t>(order[at]);
        sorted[at] = out.inputs[source];
        out.position[source] = static_cast<int>(at);
    }
    out.inputs = std::move(sorted);
    return true;
}

} // namespace engram::lab
