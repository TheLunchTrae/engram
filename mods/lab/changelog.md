# v0.1.0

- Runs on macOS, on Apple Silicon and on Intel, as well as on Windows.
- Records a practice run at step precision and replays it from its checkpoint.
- Replays the unchanged run twice before any sweep and refuses a level that does not repeat.
- Sweeps one click to find its window, and two or three chained clicks jointly to find the timings with the most room.
- Starts from the chains and killer clicks that Engram flags, and hands its timings to Engram's cue helper.
- Armed from the pause menu or a key, in practice mode only, with an in-level indicator.
- Compares the click patterns you have passed a section with and recommends the one that you pass most consistently, also at the same amount of practice. An estimate from each click's room against your spread, the number of clicks and the presses a second says why, and breaks a close call.
- Asks for two patterns to be played in turns before it is confident in the one you played later, because you may have got better at the section in the meantime.
- Cue tags: say whether you time a click by something you see or hear, which counts while the lab has few of your timings.
- Works on levels with random triggers: every replay starts from the seed of your run, and a replay in which the level does something else does not count. The Patterns view compares the click patterns of one saved case by itself, and puts a case in use.
- Does not arm with the game's Ignore Damage on, and stops when you are hit and live, because every timing passes with noclip.
- Works with Click Between Frames: records where inside its step each click landed, replays it there, and measures windows to an eighth of a step, about half a millisecond. It follows Click Between Frames' Click on Steps and Disable CBF, and does not arm with its physics bypass or the game's Click Between Steps on.
