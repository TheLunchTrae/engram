#pragma once

#include <optional>

namespace engram {

// Tells noclip from the hits a player lives through anyway. The first object
// to hit the player in an attempt is forgiven for the whole attempt: the game
// hits the player once itself, to see whether they die. The rule follows
// Blitzkrieg (MIT, see THIRD_PARTY_NOTICES.md). Objects are told apart by
// address only.
class HitWatch {
public:
    // For every spawn.
    void reset() { m_first.reset(); }

    // The player was hit by `object` and lived. `harmless` is what else the
    // mod knows to be no hit at all. True when it shows noclip.
    bool survived(const void* object, bool harmless) {
        if (!m_first) m_first = object;
        return object != *m_first && !harmless;
    }

private:
    std::optional<const void*> m_first;
};

} // namespace engram
