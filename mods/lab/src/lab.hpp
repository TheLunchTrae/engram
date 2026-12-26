#pragma once

#include <engram/seeds.hpp>
#include <lab/compare.hpp>
#include <lab/rhythm.hpp>
#include <lab/session.hpp>

#include <Geode/Geode.hpp>

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace engram::lab::gd {

// Whether the hooks that record and replay inputs inside a step are on. They
// are on exactly while Click Between Frames is loaded.
bool stepHooksOn();

// A step whose update of the players the lab splits around a replay's
// inputs, as Click Between Frames splits one around the player's. These are
// what Click Between Frames keeps of such a step, kept the same way: until
// the game next updates the first player.
struct StepSplit {
    // The lab split this step's update.
    bool active = false;
    // The player was updated in parts. A player that buffers the step's
    // inputs is updated whole after them.
    bool first = false;
    bool second = false;
    // The split is in progress.
    bool midStep = false;
    // The last part a player was updated by.
    float lastPart = 0;
    // The time of a ship's rotation that is in progress, 0 outside one.
    float shipRotation = 0;
    // Where the players were when the update began.
    cocos2d::CCPoint firstFrom;
    cocos2d::CCPoint secondFrom;
};

// What the panel shows of the level's click patterns.
struct PatternBoard {
    ClickAnalysis analysis;
    // The lab's timings that Engram keeps for the level.
    std::vector<LabTiming> timings;
    // The saved case that all of this is of. Nothing for the level as the
    // game deals it.
    std::optional<SavedCase> ofCase;
    // One for each section the player has passed in more than one way, in
    // level order.
    std::vector<Comparison> comparisons;
    // The beat the player's clicks keep, if they keep one.
    std::optional<Beat> beat;
    // The cases the player saved for the level, and the name of the one in
    // use, empty for none.
    std::vector<SavedCase> cases;
    std::string caseInUse;
    // Why there is nothing to compare, as a sentence. Empty when there is.
    std::string message;
};

// The lab of one visit to a level: the session, and everything it needs from
// the game. The play layer owns it.
//
// The lab exists in practice mode only. Every way in checks the mode, and
// the one function that applies an input checks it again at that moment.
class Lab {
public:
    // The lab of `layer`, when `layer` is the level being played.
    static Lab* of(GJBaseGameLayer* layer);
    // The lab of the level being played.
    static Lab* active();

    explicit Lab(PlayLayer* layer);
    ~Lab();
    Lab(const Lab&) = delete;
    Lab& operator=(const Lab&) = delete;

    const Session& session() const { return m_session; }
    bool inPractice() const;
    // Whether the lab can be used here: in practice mode, on a level that is
    // not a platformer. Its button and its key are for nowhere else.
    bool available() const;

    // From the panel and the key. Does nothing where the lab is not
    // available. Returns what to tell the player when the lab does not arm,
    // and nothing when it arms or disarms.
    std::string toggle();
    // Starts the sweeps from the run in progress. Returns what to tell the
    // player when it does not start, and nothing when it does.
    std::string start(Scope scope);
    // Ends the replays and stays armed.
    void stopPlayback();
    void disarm();

    // The level's click patterns, compared afresh from what Engram keeps.
    // It reads and plays nothing back, so it needs no armed lab. The search
    // for the beat takes tens of milliseconds, so the panel asks once for
    // each time it shows the patterns. With the name of a saved case, the
    // patterns are of that case alone, and of the level as the game deals it
    // with an empty name or one that no case has.
    PatternBoard comparePatterns(const std::string& caseName) const;
    // Has Engram put a saved case in use. Returns what to tell the player.
    std::string useCase(const SavedCase& chosen) const;
    // Has Engram keep the player's cue tag for click number `click` of the
    // `clicks` of a pattern of the board, in the section that starts at
    // `anchorPct`, and compares the board's patterns again with the tags as
    // they are then. Returns what to tell the player when the tag is not
    // kept, and nothing when it is.
    std::string tagCue(
        PatternBoard& board, double anchorPct, std::vector<ClickStat> clicks, int click, CueSense sense
    ) const;

    // From the hooks.
    void beforeReset();
    void spawned();
    void betweenFrames();
    void beforeStep();
    void afterStep();
    void input(bool down, int button, bool isPlayer1);
    // Around the game's reaction to a hit by `object`. The first returns the
    // attempt that was hit, for the second.
    unsigned enterDestroy();
    void leaveDestroy(const GameObject* object, unsigned spawn);
    // A trigger spawns or toggles a group.
    void acted(std::uint64_t what);
    // A trigger is about to pick at random, or has, from this random state.
    void picked(int trigger, std::uint64_t state);
    // Whether the lab wants to hear of either.
    bool watching() const { return m_session.armed() && this->inPractice(); }

    // From the hooks on the players, which are on while Click Between
    // Frames is loaded.
    PlayLayer* layer() const { return m_layer; }
    // 1 or 2 for the level's players, and 0 for any other.
    int playerOf(const PlayerObject* player) const;
    StepSplit& split() { return m_split; }
    // Around the game's own update of the first player in a step.
    void updateBegan(float dt);
    void updateEnded();
    // A player is about to be updated by `dt`, by the game or by Click
    // Between Frames. Returns the inputs of a replay to apply inside this
    // update, which the caller then splits around them.
    std::span<const Planned> updating(int player, float dt);
    // Which players the caller moves in parts around those inputs.
    void splitting(bool first, bool second);
    // Applies one of those inputs, unless the replay it belongs to is over.
    void applyInStep(const Planned& input);

private:
    Frame frame() const;
    bool dead() const;
    void noteDeath();
    void noteNoclip();
    // Has Engram mark the attempt at hand before a replay's first input goes
    // into it, and lets the game apply its own first input of the attempt.
    // False when playback has stopped: Engram did not mark it, it began from
    // another seed, or the player holds the button.
    bool mark();
    // Ends Engram's hold on the recording's seed once no replay needs it.
    void releaseSeed();
    void apply(std::span<const Planned> inputs);
    void inject(const ClickKind& kind);
    void letGo();
    // What the session asks for once a step's inputs are applied: the click
    // track of a replay that passed, and the release of its buttons.
    void settle();
    void handOver();
    void refresh();

    PlayLayer* m_layer;
    Session m_session;
    geode::Ref<cocos2d::CCLabelBMFont> m_indicator;
    Progress m_shown;

    // Engram starts every attempt from the recording's seed for the lab.
    bool m_seedHeld = false;
    // An input the lab is applying, as opposed to one of the player's.
    bool m_injecting = false;
    // The game is restarting the level, and lets go of buttons itself.
    bool m_resetting = false;
    bool m_deathSeen = false;
    int m_destroying = 0;

    StepSplit m_split;
    // The inputs of the update being split. A respawn from inside the update
    // plans the next replay, so they are kept apart from the session's plan.
    std::vector<Planned> m_stepInputs;
    // Respawns counted, and the count when those inputs were handed out.
    unsigned m_spawns = 0;
    unsigned m_stepSpawn = 0;
};

} // namespace engram::lab::gd
