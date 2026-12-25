#pragma once

namespace engram::gd {

// Shows, hides or rewrites the practice label of the level being played. The
// play layer does this itself at every spawn; the panel calls it each time
// it rebuilds, because the game is paused then and no spawn follows until
// the player resumes.
void refreshPracticeLabel();

// For a hook outside the play layer that sees practice mode about to be left
// while the game is still in it: ends the lab's hold on the seed and leaves
// no fixed seed behind, as the play layer's own hook on togglePracticeMode
// does. It reads the mode itself and writes nothing outside practice mode.
void leavingPracticeMode();

} // namespace engram::gd
