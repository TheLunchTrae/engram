#pragma once

#include <lab/session.hpp>

#include <Geode/Geode.hpp>

#include <string>

namespace engram::lab::gd {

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
