#pragma once

#include "settings.hpp"

#include <Geode/Geode.hpp>
#include <Geode/fmod/fmod.hpp>

#include <engram/cues.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace engram::gd {

// A short tick, made here instead of loaded from a file, handed to the
// game's own mixer a little ahead of time so that it sounds on the sample it
// is due.
class TickSound {
public:
    TickSound() = default;
    ~TickSound() { this->release(); }
    TickSound(const TickSound&) = delete;
    TickSound& operator=(const TickSound&) = delete;

    // Plays the tick `delaySeconds` from now at `volume` from 0 to 1.
    void play(double delaySeconds, float volume);
    // Takes back every tick that was handed to the mixer and has not ended.
    void stop();
    void release();

private:
    // The mixer the sound was made on. A sound belongs to its mixer: when
    // the game has replaced the mixer, the sound is gone with it.
    FMOD::System* m_system = nullptr;
    FMOD::Sound* m_sound = nullptr;
    // The ticks handed to the mixer last. A tick is 20 ms long and is handed
    // over a fraction of a second ahead, so few are out at a time.
    std::array<FMOD::Channel*, 8> m_pending{};
    std::size_t m_nextPending = 0;
};

// The cue helper's part in the level: a thin line where each cue's click
// belongs, and a tick when the player gets there. The play layer owns one
// and uses it in practice mode only. It reads the player's position and
// changes nothing of the game's.
class CueHelper {
public:
    // Whether any cue is showing or waiting to tick.
    bool active() const { return !m_cues.empty(); }
    // The cues of the attempt that just spawned, in level order. Marker
    // lines are made on the layer's object layer the first time they are
    // needed, and reused from then on.
    void begin(GJBaseGameLayer* layer, std::vector<Cue> cues, const CueSettings& settings);
    // One frame of the attempt: `x` is the player's position and `speed`
    // how fast it advances, in units a second, 0 when not known.
    void update(double x, double speed);
    // No tick sounds for the rest of the attempt, one already handed to the
    // mixer included. The markers stay.
    void silence();
    // Hides every marker, forgets the cues and takes back pending ticks.
    void clear();

private:
    std::vector<Cue> m_cues;
    std::vector<geode::Ref<cocos2d::CCLayerColor>> m_markers;
    std::size_t m_nextTick = 0;
    CueSettings m_settings;
    TickSound m_tick;
};

} // namespace engram::gd
