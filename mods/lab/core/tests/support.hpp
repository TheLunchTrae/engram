#pragma once

#include "lab/session.hpp"

#include <engram/patterns.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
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

// An input inside a step, which the update was split around: `before` of
// the step passed between the input before it in the step, or the step's
// start, and this one, and `after` of it followed when it is the step's
// last.
inline Input inside(const ClickKind& kind, int step, double before, double after = 0) {
    return {kind, step, Place::InStep, true, before, after};
}

// A recording `steps` long in which x advances one unit a step and every
// input is logged at the x it was applied at. One with an input inside a
// step has its inputs inside steps.
inline Recording recordingOf(std::vector<Input> inputs, int steps) {
    Recording recording;
    for (int step = 0; step <= steps; ++step) recording.frames.push_back({static_cast<float>(step), 0, 0, 0});
    double passed = 0;
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const Input& input = inputs[i];
        const bool follows = i > 0 && inputs[i - 1].place == Place::InStep && inputs[i - 1].step == input.step;
        passed = input.place == Place::InStep ? (follows ? passed : 0) + input.before : 0;
        if (input.place == Place::InStep) recording.timing = Timing::InSteps;
        Click click;
        click.kind = input.kind;
        click.x = input.step + passed;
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
        std::vector<Landing> landings;
        for (std::size_t i = 0; i < sweep.target().clicks.size(); ++i) {
            const auto input = static_cast<std::size_t>(sweep.target().clicks[i]);
            landings.push_back(
                {recording.clicks[input].x + static_cast<double>((*shifts)[i]) / recording.unitsInStep()}
            );
        }
        sweep.report(passes(*shifts) ? RunOutcome::Passed : RunOutcome::Died, landings);
    }
}

// A level in one line: x advances one unit a step, y climbs while the button
// is down and sinks to the floor while it is up, and a gate at an x kills a
// player whose y is outside it.
struct Gate {
    int x = 0;
    double low = 0;
    double high = 0;
};

// What the game moves a player by in one step's update.
inline constexpr float kWholeUpdate = 0.25f;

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
    // How the player's inputs reach the game, as the mod layer reads it.
    Timing timing = Timing::OnSteps;
    // The game updates the players before a step's hook instead of after
    // it.
    bool updateFirst = false;
    // The player buffers inputs: Click Between Frames applies an input
    // inside a step before one whole update instead of splitting it. Always,
    // or from this x on.
    bool buffering = false;
    int bufferingFrom = std::numeric_limits<int>::max();
    // Dual mode in which the first player buffers and only the second is
    // moved in parts. The second is then the player this level moves.
    bool secondInParts = false;
    // A two-player level in dual mode, where the second player's key moves
    // the second player alone.
    bool twoPlayerDual = false;
    // The key that moves this level's player.
    int key = 1;
    // The game leaves out the player's update in this step of a replay.
    int stallAt = -1;
    // What the run starts from, and what Engram reads of a replay's start
    // instead of the same seed.
    RunSeed seed{{0, 5}, false};
    std::optional<std::uint64_t> replaySeed;
    // What the level does by itself before each step, in a run and in a
    // replay.
    std::function<void(Bench&)> level;
    // The game's random state.
    std::uint64_t random = 0;

    int x = 0;
    float y = 0;
    // How much of the update in progress has moved the player.
    double passed = 0;
    // Every part the player was moved by, in order, in the attempt in
    // progress and in each finished one.
    std::vector<float> parts;
    std::vector<std::vector<float>> allParts;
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

    Frame frame() const { return {static_cast<float>(x), y, 0, 0}; }

    void apply(const ClickKind& kind) {
        Click click;
        click.kind = kind;
        click.x = x + passed;
        click.pct = x;
        click.speed = 240;
        track.clicks.push_back(click);
        if (kind.player == key && kind.button == 1) down = kind.push;
    }

    // An input the session makes, as opposed to the player.
    void inject(const ClickKind& kind) {
        if (!marked) ++unmarkedInputs;
        this->apply(kind);
    }

    // Engram marks the attempt and says what it started from.
    void mark() {
        if (!session.takeMark()) return;
        marked = true;
        session.seeded(replaySeed ? replaySeed : seed.key.seed);
    }

    // A random trigger picks, the way the game's generator does, and
    // toggles the group it picked.
    void pick(int trigger) {
        session.picked(trigger, random);
        random = random * 214013 + 2531011;
        session.acted((random >> 16) & 1);
    }

    void applyAll(std::span<const Planned> inputs) {
        for (const Planned& input : inputs) this->inject(input.kind);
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
        if (attempts > 0) {
            tracks.push_back(track);
            allParts.push_back(parts);
        }
        track = {};
        parts.clear();
        x = spawnX;
        y = 0;
        down = false;
        dead = false;
        steps = 0;
        random = session.playing() && replaySeed ? *replaySeed : seed.key.seed;
        marked = false;
        ++attempts;
        if (onSpawn) onSpawn(*this, attempts);
        session.spawned(this->frame());
        if (session.playing()) ++playbackAttempts;
    }

    // Moves the player by a part of a step's update.
    void move(float by) {
        parts.push_back(by);
        passed += by / kWholeUpdate;
        y = down ? y + by / kWholeUpdate : std::max(0.0f, y - by / kWholeUpdate);
    }

    bool buffers() const { return buffering || x >= bufferingFrom; }

    // What the lab's hook does with an update of the first player by `by`
    // that reaches it: it moves the players in parts around the replay's
    // inputs for this update, or gives a player that buffers them the
    // inputs first.
    void arrive(float by) {
        const std::span<const Planned> mine = session.updating(1, by);
        if (mine.empty()) {
            this->move(by);
            return;
        }
        const bool inParts = !this->buffers();
        session.splitting(inParts && !secondInParts, inParts && secondInParts, twoPlayerDual);
        if (!inParts) {
            for (const Planned& input : mine) this->inject(input.kind);
            this->move(by);
            return;
        }
        for (const Planned& input : mine) {
            this->move(partOf(by, input.before));
            this->inject(input.kind);
        }
        this->move(partOf(by, mine.back().after));
    }

    // The game's update of the player in one step, with the inputs the
    // player makes inside it. It does what the game, Click Between Frames
    // and the lab's hooks around the update do between them.
    void update(const std::vector<Input>& own) {
        this->mark();
        session.updateBegan(kWholeUpdate);
        passed = 0;
        if (own.empty() || this->buffers()) {
            // The update arrives whole, after the inputs of a player that
            // buffers them.
            for (const Input& input : own) this->own(input.kind);
            this->arrive(kWholeUpdate);
        } else if (secondInParts) {
            // Click Between Frames moves the second player in parts around
            // the inputs, and the first by the whole update before the
            // second's last part.
            const auto part = [&](double share) {
                const float by = partOf(kWholeUpdate, share);
                session.updating(2, by);
                this->move(by);
            };
            for (const Input& input : own) {
                part(input.before);
                this->own(input.kind);
            }
            session.updating(1, kWholeUpdate);
            part(own.back().after);
        } else {
            // Click Between Frames splits the update around the inputs, and
            // each part reaches the lab's hook.
            for (const Input& input : own) {
                this->arrive(partOf(kWholeUpdate, input.before));
                this->own(input.kind);
            }
            this->arrive(partOf(kWholeUpdate, own.back().after));
        }
        session.updateEnded();
        passed = 0;
    }

    // What the game does to the player between two steps' hooks.
    void work(const std::vector<Input>& inputs) {
        if (dead) return;
        if (session.playing() && steps == stallAt + (updateFirst ? 0 : 1)) return;
        std::vector<Input> own;
        for (const Input& input : inputs) {
            if (input.place == Place::InStep) own.push_back(input);
        }
        this->update(own);
        ++x;
        for (const Gate& gate : gates) {
            if (gate.x == x && (y < gate.low || y > gate.high)) {
                this->die();
                return;
            }
        }
    }

    // One step, with the inputs the player makes in it: between steps, or
    // inside the step's update.
    void step(const std::vector<Input>& inputs = {}) {
        if (duringReplay && session.playing()) duringReplay(*this, steps);
        if (level && !dead) level(*this);
        if (updateFirst) this->work(inputs);
        const auto onStep = [&] {
            for (const Input& input : inputs) {
                if (input.place == Place::OnStep) this->own(input.kind);
            }
        };
        if (!lateInputs) onStep();
        this->mark();
        this->applyAll(session.beforeStep());
        this->settle();
        this->applyAll(session.afterStep(this->frame()));
        this->settle();
        if (lateInputs) onStep();

        ++steps;
        if (!updateFirst) this->work(inputs);
    }

    // The player's own run from a respawn: `script` gives the count of
    // steps each input is made at.
    void play(const std::vector<Input>& script, int length) {
        this->respawn();
        for (int at = 0; at < length; ++at) {
            std::vector<Input> inputs;
            for (const Input& input : script) {
                // The update at a count of steps follows the step that
                // reached it.
                const int made = input.place == Place::InStep && !updateFirst ? input.step - 1 : input.step;
                if (made == at) inputs.push_back(input);
            }
            this->step(inputs);
        }
    }

    Refusal start(Scope scope = Scope::Every, const Limits& limits = {}, const ClickAnalysis& analysis = {}) {
        return session.start(track, analysis, scope, limits, timing, seed);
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

// A timing of a click that was at `baselineX`, with the window from `lowX` to
// `highX` around `x`, known to a whole step.
inline LabTiming windowOf(const ClickKind& kind, double baselineX, double x, double lowX, double highX) {
    LabTiming timing;
    timing.kind = kind;
    timing.baselineX = baselineX;
    timing.x = x;
    timing.lowX = lowX;
    timing.highX = highX;
    return timing;
}

// Engram's click of this kind, surviving from `lowX` to `highX`.
inline ClickStat stat(const ClickKind& kind, double lowX, double highX, bool killer = false, int deaths = 0) {
    ClickStat click;
    click.kind = kind;
    click.lowX = lowX;
    click.highX = highX;
    click.centerX = (lowX + highX) / 2;
    click.killer = killer;
    click.deaths.late = deaths;
    click.latestDeaths = click.deaths;
    return click;
}

} // namespace engram::lab::test
