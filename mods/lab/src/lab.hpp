#pragma once

#include <lab/compare.hpp>
#include <lab/rhythm.hpp>
#include <lab/session.hpp>

#include <Geode/Geode.hpp>

#include <optional>
#include <string>
#include <vector>

namespace engram::lab::gd {

// What the panel shows of the level's click patterns.
struct PatternBoard {
    ClickAnalysis analysis;
    // The lab's timings that Engram keeps for the level.
    std::vector<LabTiming> timings;
    // One for each section the player has passed in more than one way, in
    // level order.
    std::vector<Comparison> comparisons;
    // The beat the player's clicks keep, if they keep one.
    std::optional<Beat> beat;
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
    // available.
    void toggle();
    // Starts the sweeps from the run in progress. Returns what to tell the
    // player when it does not start, and nothing when it does.
    std::string start(Scope scope);
    // Ends the replays and stays armed.
    void stopPlayback();
    void disarm();

    // The level's click patterns, compared afresh from what Engram keeps.
    // It reads and plays nothing back, so it needs no armed lab. The search
    // for the beat takes time in proportion to the level's length, tens of
    // milliseconds for two minutes of level, so the panel asks once for
    // each time it shows the patterns.
    PatternBoard comparePatterns() const;
    // Has Engram keep the player's cue tag for click number `click` of the
    // `clicks` of a pattern of the board, and compares the board's patterns
    // again with the tags as they are then. Returns what to tell the player
    // when the tag is not kept, and nothing when it is.
    std::string tagCue(PatternBoard& board, std::vector<ClickStat> clicks, int click, CueSense sense) const;

    // From the hooks.
    void beforeReset();
    void spawned();
    void betweenFrames();
    void beforeStep();
    void afterStep();
    void input(bool down, int button, bool isPlayer1);
    void enterDestroy() { ++m_destroying; }
    void leaveDestroy();

private:
    Frame frame() const;
    bool dead() const;
    void noteDeath();
    void apply(std::span<const Input> inputs);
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

    // An input the lab is applying, as opposed to one of the player's.
    bool m_injecting = false;
    // The game is restarting the level, and lets go of buttons itself.
    bool m_resetting = false;
    bool m_deathSeen = false;
    int m_destroying = 0;
};

} // namespace engram::lab::gd
