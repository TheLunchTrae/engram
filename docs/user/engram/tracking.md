# Tracking

Engram records a level only after you turn tracking on for it. Tracking is off for every level until you do.

## Turn tracking on or off

1. Open the level's page, or pause while playing the level. The main levels and levels made in the editor have the button in the pause menu only.
2. Select the round **E** button on the left. It is gray while tracking is off and green while it is on.
3. Select **Track this level**.

While tracking is off, Engram records nothing for that level and shows nothing while you play it. If you turn tracking on in the pause menu, recording starts with your next respawn. If you turn it off, the attempt in progress is dropped. Turning tracking off deletes nothing: the level's record stays, and Engram goes on from it when you turn tracking back on.

Platformer levels have no **E** button and cannot be tracked.

## What an attempt is

An **attempt** is one run, from a spawn to a death, a completion, or any other end. Every attempt on a tracked level is recorded, in normal mode, in practice mode and from start positions. In practice mode, each respawn at a checkpoint starts an attempt of its own.

For each attempt, Engram records:

- where it started and where it ended, as a percentage and as a position
- whether you died, completed the level, or the attempt ended another way, such as a restart, a checkpoint switch, or leaving the level
- the mode, the time, and which visit to the level it belonged to
- whether a speedhack or noclip was detected

A respawn that you leave again without moving, as when you step through checkpoints, is not an attempt.

The mode of an attempt is the mode it started in: normal, practice, or start position. Practice mode from a start position counts as practice.

## Clicks

In practice mode and from start positions, Engram also records every press and release: the button, when it happened, where the player was, and where the song stood. These are what [Killer clicks](killer-clicks.md) is worked out from.

In normal mode from the start of the level, Engram records clicks only if you turn on **Log clicks in normal mode** in the [settings](../reference/settings.md#clicks).

Recording a click reads the game and never changes an input.

## Outside practice mode

In normal mode Engram only records. Nothing is drawn on screen, no sound is played and no key is answered. The same holds from a start position while practice mode is off. The pause menu has the **E** button, which opens the panel.

In practice mode on a tracked level, Engram adds two things to the screen: the [practice label](schedules.md#the-practice-label) and the [cue helper](cue-helper.md)'s marker lines, with its tick as the only sound. You can turn each of them off.

Practice mode on a tracked level is also the only place where Engram sets anything in the game: the [seed](seeds.md) of the level's random triggers, and only once you choose a seed option. In normal mode the seed is the game's own.

## Speedhack and noclip

Attempts made with a speedhack or with noclip are recorded with a flag and left out of every statistic. The panel's totals show how many attempts were flagged.

- **Noclip** is flagged when the game's own ignore-damage option is on, or when the player is hit and lives. The first object to hit the player in an attempt does not count.
- **Speedhack** is flagged when the game's clock runs faster or slower than real time for a stretch of frames. The level's own time warp triggers are allowed for.

If the totals show flagged attempts that were clean, turn off **Detect speedhacks from frame timing** in the [settings](../reference/settings.md#flagged-attempts). To count flagged attempts anyway, turn on **Count speedhack and noclip attempts**.

## Which level is which

- An online level is known by its ID. A copy of a level is a separate level with its own record.
- A level made in the editor is known by its name. Renaming it starts a new record, and two editor levels with the same name share one.

## Where the record is kept

Each tracked level has a folder of its own in Engram's data folder, with one file for attempts and one for clicks. Engram only ever adds lines to them. [Import and export](history.md#where-your-data-is) says where the folder is and what is in it.
