# Prior art

Ten mods cover ground near Engram's and the lab's. Each was read at the commit named here. What may be reused depends on its license.

| Mod | License | Read at | Reuse |
| --- | --- | --- | --- |
| [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) | MIT | `2b00fe5` | Ideas and thresholds, with attribution in [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md). |
| [blitztrainer](https://github.com/phoenixd123/blitztrainer) | MIT | `ef2e87f` | Ideas. No code is reused. |
| [Practice Checkpoint Permanence](https://github.com/Kevadroz/PracticeCheckpointPermanence) | GPL-3.0 | `244bb6f` | None. Read for behavior only. |
| [Death Tracker](https://github.com/abb2k/death-tracker) | None | `653bb35` | None. Read for its save format only. |
| [Click Between Frames](https://github.com/theyareonit/Click-Between-Frames) | MIT | `5c393e4` | The lab's split of a step is derived from its hooks, with attribution in [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md). Engram reuses no code. |
| [gd-click-trainer](https://github.com/k1ri2o/gd-click-trainer) | None | `cc1625d` | None. Read for behavior only. |
| [SYNC](https://github.com/crankity/SYNC) | None | `b80cb06` | None. Read for behavior only. |
| [Frameing](https://github.com/Misanek2012/Frameing) | None | `78203ad` | None. Read for behavior only. |
| [Loom](https://github.com/mogyorokremhu/Loom) | MIT | `1d98ead` | None taken. Read for how a mod sets the game's random state. |
| [GD Mega Overlay](https://github.com/maxnut/GDMegaOverlay) | GPL-3.0 | `e68aad3` | None. Read for behavior only. |
| [GD-2.2081-Decompiled](https://github.com/iArtie/GD-2.2081-Decompiled) | None | `d08ca95` | None. A reconstruction of the game's code, read for what the game does at a respawn. |

A mod with no license grants no permission to copy, and GPL-3.0 code cannot go into an MIT mod. For those, the code here is written from a description of behavior and of a file format, never from their source text. Practice Checkpoint Permanence was read again at `f9adbde` for the lab.

The installer follows the idea of Mega Hack's in-game installer: a small mod installed by hand that fetches the real one. That installer's source is not public, and nothing of it was read. How a package is replaced while the game runs was read in the Geode loader's own updater (Boost Software License 1.0, SDK 6.1.0); the installer calls Geode's public functions and copies no code from it.

## Blitzkrieg and blitztrainer

Both split a level at start positions and work through stages: stage *k* is every run of *k* neighboring sections, sliding by one, and the last stage is the whole level. A range is done after one pass in Blitzkrieg, and after a configurable number in blitztrainer, one by default.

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

## Click Between Frames

Click Between Frames (version 1.5.2, for Geometry Dash 2.2091) applies inputs inside the game's steps. It is the reference for how the game times inputs, and the lab replays a run made with it:

- The game queues an input as a `PlayerButtonCommand` with a timestamp and applies the queue inside its step loop. Click Between Frames takes the queue over in a `getModifiedDelta` hook and builds a queue of its own from it: for each step of the frame, the inputs that landed in it, each with the share of the step since the input before it.
- In a hook on `PlayerObject::update` it then updates the players in those parts during the first player's update and applies each input itself, through `handleButton`, between two parts. With **Click on Steps** it applies them in a hook on `processCommands` instead, and with **Disable CBF** it leaves the queue to the game.
- With it installed, an input therefore reaches `handleButton` without passing `processQueuedButtons`. Engram logs such a click without a timestamp, and its position is where the mod applied it.
- It has no hook on `handleButton`, so an input the lab applies through that function is not seen by it, and it splits no step of a replay.
- While it is active it clears `m_clickBetweenSteps` and `m_clickOnSteps` on the play layer, and it puts them back from the game's variables `0177` and `0176` when **Disable CBF** is turned on.

Engram takes nothing from its source: it reads the queue in a hook of its own on `processQueuedButtons`, which Click Between Frames does not use. The lab's hooks that split a step for a replay are derived from Click Between Frames' `PlayerObject` hooks and its `Slerp2D` hook, under its MIT license, and the lab's core works out the parts of a step the way `buildStepQueue` does. [The lab](lab.md#inputs-inside-a-step) says what is taken and what must hold for it. `mods/lab/src/hooks/PlayerObject.cpp` carries the notice, and [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md) has it too.

## gd-click-trainer, SYNC and Frameing

Three mods that record and judge inputs. None has a license, so they were read for what the game does, and nothing in this repository follows their source.

- All three record the player's inputs in a hook on `GJBaseGameLayer::handleButton`, for Geometry Dash 2.2081 or 2.2091. That the game applies every live input through that function is what Engram's click log and the lab's recording rely on; [In-game checks](in-game-checks.md) confirms it for this build.
- gd-click-trainer and Frameing play inputs back by calling `handleButton` around `GJBaseGameLayer::processCommands`, which they treat as running once for each step. The lab counts steps the same way and confirms it in the game.
- Frameing replays an unchanged run before it changes anything and marks results it does not trust. The lab's verification and trust rules answer the same problem, and were designed from the requirement, in the core, with tests.
- SYNC notes that the game sends releases through `handleButton` while a level restarts. The lab ignores inputs between the start and the end of `resetLevel` for that reason, and Engram has no attempt open then. The input that the game [queues in the reset](architecture.md#click-logging) comes after it.
- Frameing supports Geometry Dash 2.2081 only.

## Loom, GD Mega Overlay and the seed

Two macro bots that make a level's random triggers repeat, read for [Engram's seed options](architecture.md#the-seed). Engram has no code of either: the three calls it makes are the game's own functions, and its rules for when it makes them are its own.

- Loom (version 0.6.2, for Geometry Dash 2.2091 on Windows and macOS) reads the state with `GameToolbox::getfast_srand` and writes it with `GameToolbox::fast_srand`. For an attempt from the level start it writes after `PlayLayer::resetLevel` has returned (`applySeedAtStart` in `src/Engine.cpp`). It keeps the state with each practice checkpoint when the checkpoint is made and writes it back after `PlayLayer::loadFromCheckpoint` (`src/Hooks.cpp`).
- GD Mega Overlay's macro bot, for Geometry Dash 2.204, sets the state at the same two moments: after `resetLevel` for an attempt from the start, and after `loadFromCheckpoint` from a value it kept with the checkpoint.
- Both keep the state with a checkpoint themselves, which says that the game's checkpoint does not bring it back. The bindings agree as far as they go: `CheckpointObject` and `GJGameState` have no member named as random state.
- Practice Checkpoint Permanence, at `f9adbde`, names none of the three functions and no seed. It uses C's `rand()`, another generator, to color checkpoints. A respawn at one of its checkpoints therefore leaves the state as the game left it, and nothing of PCP's writes it after Engram has.

Mega Hack's source is not public. Whether it writes the random state, and when, cannot be read. Two mods that both set the state at a respawn do not add up: the one whose hook on `resetLevel` runs last decides.

## Practice Checkpoint Permanence and the lab

Integrated Normal Mode switches a session between practice and normal mode in the middle of a level. It does so from a key or a button, between two frames, by calling `PlayLayer::togglePracticeMode` and then resetting the level. The lab disarms in a hook on that function, before the original runs, and checks the mode again on every step.

PCP's own hook on `PlayLayer::togglePracticeMode` carries a note that the game's build for Windows has the function inlined in `PauseLayer::onPracticeMode`, the pause menu's button into practice mode, and PCP hooks that function on Windows too. A hook on `togglePracticeMode` therefore does not see every change of mode. Nothing here rests on seeing one: the lab and Engram read `m_isPracticeMode` where they act ([Architecture](architecture.md#leaving-practice-mode)).
