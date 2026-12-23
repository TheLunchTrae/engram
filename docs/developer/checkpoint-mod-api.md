# Checkpoint mod API

Engram recommends an anchor and the player switches to it. Switching by itself is out of scope, and it is also not possible today: the checkpoints a player practises from usually belong to [Practice Checkpoint Permanence](https://github.com/Kevadroz/PracticeCheckpointPermanence) (PCP), which has no public API. This page records what PCP would need to expose.

PCP is GPL-3.0. Its source was read to write this page, at version 2.0.0-prerelease.4; nothing from it is in Engram.

## How PCP works today

- All of its state lives in the private fields of its own `PlayLayer` hook: the list of persistent checkpoints, the index of the active one, and a ghost checkpoint.
- A persistent checkpoint has a position, a percent, a time, a name, and a flag for checkpoints that could not be fully restored.
- Switching the active checkpoint calls `togglePracticeMode` when its Integrated Normal Mode setting asks for it, and then, depending on its restart setting, `resetLevel`. A switch from the pause menu respawns the player immediately.
- A respawn goes through the game's own `resetLevel` and `loadFromCheckpoint`, with the persistent checkpoint appended to the game's checkpoint array for the duration.
- Nothing announces a change. Other mods cannot ask which checkpoint is active, cannot list checkpoints, and cannot request a switch.

Engram needs none of this to record attempts: it reads the spawn position after `resetLevel`, whatever placed the player there. It would need it to act.

## What automatic switching needs

### 1. List the checkpoints

For the level being played: each checkpoint's index, world position, percent, time, name, and whether it is fully restorable.

Engram would match its anchors to checkpoints by position, using the same tolerance that made the anchors.

### 2. Read the active checkpoint

The index of the active checkpoint, or none, and whether the next respawn uses it, the ghost checkpoint, or the level start.

Without this, Engram can only learn the answer after the respawn.

### 3. Request a switch

Switch to a checkpoint by index, or to the level start, with an explicit choice of whether to respawn now or at the next death.

- The request must be valid from the main thread outside PCP's own hooks, and must be refused, not queued, from inside `resetLevel` or `togglePracticeMode`.
- It must report failure: an index out of range, or a level that has no checkpoints loaded.
- It should go through the same path as the player's own switch, so that Integrated Normal Mode and the restart setting apply.

### 4. Announce changes

Events for: the active checkpoint changed, the checkpoint list changed (created, removed, reordered, loaded), and practice mode was switched by PCP.

Today there is no single place in PCP where these happen, so an event needs emitting at each.

## Shape

Geode 6 lets one mod export functions and events to others by string ID, with no link-time dependency: the consumer includes a small header, and the calls do nothing when the other mod is absent. That fits here. Engram would list PCP as an optional dependency and keep working as a recommender when PCP is missing or older.

A read-only first step is enough to be useful: with only the list and the active checkpoint, Engram can say "switch to checkpoint 4" instead of a percent.

## Constraints on Engram's side

Automatic switching moves the player, so it stays an explicit action the player triggers or enables. It never runs in normal mode from the level start.
