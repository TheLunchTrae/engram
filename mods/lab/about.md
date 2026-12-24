# Engram Lab

Finds out how much room a click has, by replaying your own practice run with the click moved, and tells you which of the ways you click through a section is the easiest for you.

Engram Lab is an add-on for Engram and works in practice mode only.

- **Arm it** from the pause menu or with a key. While it is armed, a label in the level says so.
- **Record a run.** Respawn at a checkpoint and play the part you want to test without dying.
- **Sweep.** Pause and choose the clicks Engram flags, or every click. The lab first replays your run unchanged, twice, and refuses a level that does not replay the same way. Then it replays the run with one click a step earlier or later at a time, and with chained clicks moved together, and notes which replays survive.
- **Click Between Frames.** With it on, the lab plays each click back at the point inside its step where you made it, and measures windows to about half a millisecond.
- **Results.** Each click gets its window and a recommended timing. Engram's cue helper places its marker and tick there.
- **Patterns.** Where you have passed a section in more than one way, the lab compares the click patterns: the room of each click against how much your timing varies, the number of clicks, how fast they come, and your real pass rates once you have enough attempts. It says which to play, why, how sure it is, and what would settle a close call.

The lab never changes your own inputs, physics, speed or hitboxes. It plays inputs back only while it is armed in practice mode, and every attempt it plays in is left out of Engram's statistics. In normal mode it does not exist.
