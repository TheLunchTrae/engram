# Prior art

Four mods cover ground near Engram's. Each was read at the commit named here. What may be reused depends on its license.

| Mod | License | Read at | Reuse |
| --- | --- | --- | --- |
| [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) | MIT | `2b00fe5` | Ideas and thresholds, with attribution in [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md). |
| [blitztrainer](https://github.com/phoenixd123/blitztrainer) | MIT | `ef2e87f` | Ideas. No code is reused. |
| [Practice Checkpoint Permanence](https://github.com/Kevadroz/PracticeCheckpointPermanence) | GPL-3.0 | `244bb6f` | None. Read for behavior only. |
| [Death Tracker](https://github.com/abb2k/death-tracker) | None | `653bb35` | None. Read for its save format only. |

A mod with no license grants no permission to copy, and GPL-3.0 code cannot go into an MIT mod. For those two, Engram's code is written from a description of behavior and of a file format, never from their source text.

The installer follows the idea of Mega Hack's in-game installer: a small mod installed by hand that fetches the real one. That installer's source is not public, and nothing of it was read. How a package is replaced while the game runs was read in the Geode loader's own updater (Boost Software License 1.0, SDK 6.1.0); the installer calls Geode's public functions and copies no code from it.

## Blitzkrieg and blitztrainer

Both split a level at start positions and work through stages: stage *k* is every run of *k* neighbouring sections, sliding by one, and the last stage is the whole level. A range is done after one pass in Blitzkrieg, and after a configurable number in blitztrainer, one by default.

Engram's growing-windows schedule is this progression over discovered anchors instead of declared start positions, with `windowPasses` as the pass count.

Both read the spawn position after `PlayLayer::resetLevel` and detect a death by hooking `PlayLayer::destroyPlayer` at first priority and testing `m_isDead` after the original. Engram does the same.

From Blitzkrieg specifically:

- **Noclip detection**: `destroyPlayer` returning with the player alive, for an object other than the first one seen in the attempt, outside the end animation.
- **Speedhack detection**: game time against real time over a window of 12 to 30 frames, relative to the level's time warp, with a soft tolerance of 0.05, a hard tolerance of 0.15, four violations to decide, and a reset after a stall of 0.2 seconds.
- **A cost to avoid**: writing a whole save file at every death causes stutter. Engram appends one line to an open file.

## Practice Checkpoint Permanence

PCP keeps practice checkpoints across sessions. What matters to Engram is how its respawns look from outside:

- A respawn runs through the game's own `resetLevel` with a real checkpoint, so the spawn position is final when `resetLevel` returns.
- Integrated Normal Mode toggles practice mode before the reset, so the mode read after the reset is right.
- Switching checkpoints can reset the level with no death, several times in a row and while paused, and one of its paths resets twice. Engram's recorder drops respawns with no movement for this reason.
- It rewrites the attempt counter and clears the game's checkpoint array, so neither says anything reliable about where a spawn came from.

[Checkpoint mod API](checkpoint-mod-api.md) describes what PCP would need to expose for Engram to switch checkpoints.

## Death Tracker

Death Tracker counts deaths per percent and per run. Engram imports its history; [Formats](formats.md) describes the files as confirmed from its source.

It has no API, so the files are parsed directly. A change to its save format would need a matching change to Engram's importer.
