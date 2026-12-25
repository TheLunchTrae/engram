#pragma once

namespace engram::gd {

// Shows, hides or rewrites the practice label of the level being played. The
// play layer does this itself at every spawn; the panel calls it each time
// it rebuilds, because the game is paused then and no spawn follows until
// the player resumes.
void refreshPracticeLabel();

// For the moments outside the play layer's own hooks at which the seed of
// the level being played stops being Engram's to set: the pause menu's way
// out of practice mode, and tracking about to be turned off. Ends the lab's
// hold on the seed and leaves no fixed seed behind, as the play layer's hook
// on togglePracticeMode does. It reads the mode itself and writes nothing
// outside practice mode or on an untracked level.
void endSeedWork();

} // namespace engram::gd
