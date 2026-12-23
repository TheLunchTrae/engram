#pragma once

#include "lab/session.hpp"

#include <engram/patterns.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace engram::lab::test {

inline ClickKind press(int player = 1) {
    return {true, 1, player};
}

inline ClickKind release(int player = 1) {
    return {false, 1, player};
}

// A recording `steps` long in which x advances one unit a step and every
// input is logged at the x of its step.
inline Recording recordingOf(std::vector<Input> inputs, int steps) {
    Recording recording;
    for (int step = 0; step <= steps; ++step) recording.frames.push_back({static_cast<float>(step), 0, 0, 0});
    for (const Input& input : inputs) {
        Click click;
        click.kind = input.kind;
        click.x = input.step;
        click.pct = input.step;
        click.speed = 240;
        recording.clicks.push_back(click);
    }
    recording.inputs = std::move(inputs);
    return recording;
}

// Runs a sweep to its end. `passes` says whether the run with the given
// shifts survives; a run that survives had each click at its recorded x plus
// its shift.
inline void runSweep(Sweep& sweep, const Recording& recording, const std::function<bool(const Shifts&)>& passes) {
    while (const auto shifts = sweep.next(recording)) {
        std::vector<double> xs;
        for (std::size_t i = 0; i < sweep.target().clicks.size(); ++i) {
            const auto input = static_cast<std::size_t>(sweep.target().clicks[i]);
            xs.push_back(recording.clicks[input].x + (*shifts)[i]);
        }
        sweep.report(passes(*shifts) ? RunOutcome::Passed : RunOutcome::Died, xs);
    }
}

// A level in one line: x advances one unit a step, y climbs while the button
// is down and sinks to the floor while it is up, and a gate at an x kills a
// player whose y is outside it.
struct Gate {
    int x = 0;
    int low = 0;
    int high = 0;
};

// The game around a session, doing what the mod layer does: it reports
// respawns, steps, deaths and the player's inputs, applies the inputs the
// session hands back, and carries out its requests between steps.
struct Bench {
    Session session;
    std::vector<Gate> gates;
    int spawnX = 0;
    // The game applies the player's inputs after the step's hook has run
    // instead of before it.
    bool lateInputs = false;
    // Called at each respawn with the attempt's number, to change the level
    // under the session's feet.
    std::function<void(Bench&, int)> onSpawn;
    // Called before each step of a replay with the step's number.
    std::function<void(Bench&, int)> duringReplay;
    // Engram has no click track for the replays.
    bool loseTracks = false;
    // Changes what Engram logged of a replay before the session reads it.
    std::function<void(ClickTrack&)> spoilTrack;
    // The game runs this many steps between two looks at the session's
    // requests, as it does at a low frame rate.
    int stepsPerFrame = 1;

    int x = 0;
    int y = 0;
    bool down = false;
    bool dead = false;
    int steps = 0;
    int attempts = 0;
    int playbackAttempts = 0;
    // Whether Engram was asked to mark the attempt in progress, and how many
    // inputs the session applied in an attempt that was not marked.
    bool marked = false;
    int unmarkedInputs = 0;
    bool paused = false;
    // Frames until the game respawns a dead player by itself. A restart in
    // between does not call it off.
    int respawnIn = 0;
    // What Engram logs of the attempt in progress, and every finished
    // attempt's inputs.
    ClickTrack track;
    std::vector<ClickTrack> tracks;

    Frame frame() const { return {static_cast<float>(x), static_cast<float>(y), 0, 0}; }

    void apply(const ClickKind& kind) {
        Click click;
        click.kind = kind;
        click.x = x;
        click.pct = x;
        click.speed = 240;
        track.clicks.push_back(click);
        if (kind.player == 1 && kind.button == 1) down = kind.push;
    }

    // An input the session makes, as opposed to the player.
    void inject(const ClickKind& kind) {
        if (!marked) ++unmarkedInputs;
        this->apply(kind);
    }

    void applyAll(std::span<const Input> inputs) {
        for (const Input& input : inputs) this->inject(input.kind);
    }

    void letGo() {
        const Releases releases = session.takeReleases();
        for (std::size_t i = 0; i < releases.count; ++i) this->inject(releases.kinds[i]);
    }

    void own(const ClickKind& kind) {
        session.ownInput(kind);
        this->letGo();
        this->apply(kind);
    }

    // What the mod layer does once a step's inputs are applied.
    void settle() {
        if (session.wantsTrack()) {
            ClickTrack logged = track;
            if (spoilTrack) spoilTrack(logged);
            session.runTrack(loseTracks ? nullptr : &logged);
        }
        this->letGo();
    }

    void die() {
        dead = true;
        respawnIn = 3;
        session.died();
        this->letGo();
    }

    void respawn() {
        if (attempts > 0) tracks.push_back(track);
        track = {};
        x = spawnX;
        y = 0;
        down = false;
        dead = false;
        steps = 0;
        marked = false;
        ++attempts;
        if (onSpawn) onSpawn(*this, attempts);
        session.spawned(this->frame());
        if (session.playing()) ++playbackAttempts;
    }

    void step(const std::vector<ClickKind>& inputs = {}) {
        if (duringReplay && session.playing()) duringReplay(*this, steps);
        if (!lateInputs) {
            for (const ClickKind& kind : inputs) this->own(kind);
        }
        if (session.takeMark()) marked = true;
        this->applyAll(session.beforeStep());
        this->settle();
        this->applyAll(session.afterStep(this->frame()));
        this->settle();
        if (lateInputs) {
            for (const ClickKind& kind : inputs) this->own(kind);
        }

        ++steps;
        if (dead) return;
        ++x;
        y = down ? y + 1 : (y > 0 ? y - 1 : 0);
        for (const Gate& gate : gates) {
            if (gate.x == x && (y < gate.low || y > gate.high)) {
                this->die();
                return;
            }
        }
    }

    // The player's own run from a respawn: `script` gives the step each
    // input is made in.
    void play(const std::vector<Input>& script, int length) {
        this->respawn();
        for (int at = 0; at < length; ++at) {
            std::vector<ClickKind> inputs;
            for (const Input& input : script) {
                if (input.step == at) inputs.push_back(input.kind);
            }
            this->step(inputs);
        }
    }

    // One frame of the game: it carries out the session's requests, then
    // steps.
    void tick() {
        if (session.takeReset()) this->respawn();
        if (respawnIn > 0 && --respawnIn == 0) this->respawn();
        if (session.takePause()) {
            paused = true;
            return;
        }
        for (int i = 0; i < stepsPerFrame; ++i) this->step();
    }

    // Lets the lab play until it stops or pauses the game.
    void replay(int limit = 200'000) {
        for (int frames = 0; frames < limit && session.playing() && !paused; ++frames) this->tick();
        if (session.takePause()) paused = true;
    }
};

// The timings the session hands over, as Engram receives them. `kept` is
// Engram's answer.
inline std::vector<LabTiming> handOver(Session& session, std::int64_t nowMs = 0, bool kept = true) {
    std::vector<LabTiming> received;
    session.handOver(nowMs, [&](std::vector<LabTiming> timings) {
        received = std::move(timings);
        return kept;
    });
    return received;
}

// An analysis with one ready section holding one pattern of `clicks`.
inline ClickAnalysis analysisOf(std::vector<ClickStat> clicks, std::vector<ClickChain> chains = {}) {
    ClickPattern pattern;
    pattern.clicks = std::move(clicks);
    pattern.chains = std::move(chains);
    SectionClicks section;
    section.state = ClickState::Ready;
    section.patterns.push_back(std::move(pattern));
    ClickAnalysis analysis;
    analysis.sections.push_back(std::move(section));
    return analysis;
}

// Engram's click of this kind, surviving from `lowX` to `highX`.
inline ClickStat stat(const ClickKind& kind, double lowX, double highX, bool killer = false, int deaths = 0) {
    ClickStat click;
    click.kind = kind;
    click.lowX = lowX;
    click.highX = highX;
    click.centreX = (lowX + highX) / 2;
    click.killer = killer;
    click.deaths.late = deaths;
    return click;
}

} // namespace engram::lab::test
