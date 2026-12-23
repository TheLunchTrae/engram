#pragma once

namespace engram::gd {

// Shows, hides or rewrites the practice label of the level being played. The
// play layer does this itself at every spawn; the panel calls it each time
// it rebuilds, because the game is paused then and no spawn follows until
// the player resumes.
void refreshPracticeLabel();

} // namespace engram::gd
