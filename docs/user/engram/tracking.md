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
- **Speedhack** is flagged when the game's clock runs faster or slower than real time for a stretch of frames. The level's own time warp triggers are allowed for. This is the only way Engram finds a speedhack.

If the totals show flagged attempts that were clean, turn off **Detect speedhacks from frame timing** in the [settings](../reference/settings.md#flagged-attempts). Engram then detects no speedhack at all, and attempts made with one count like any other. To count flagged attempts anyway, turn on **Count speedhack and noclip attempts**.

## Which level is which

- An online level is known by its ID. A copy of a level is a separate level with its own record.
- A level made in the editor is known by its name. Renaming it starts a new record, and two editor levels with the same name share one.

## When a level changes

A level keeps its record when its creator updates it, and a level made in the editor keeps it when you edit it. Engram does not start over by itself, because most updates move nothing you practice. After one that does, the old attempts still count:

- **A click that moved** is still measured against your old passes, so its [cue](cue-helper.md) can stand where the click was.
- **A level that got longer or shorter** puts every old attempt at the wrong place, because attempts are kept by percentage. [Anchors](anchors.md) and the recommendation can then name places where nothing starts.

The panel's totals say how many of your attempts were "on another version" of the level, so that an update does not go unnoticed. Attempts with no version on record are not among them, and edits of a level that you have not uploaded in between are not noticed.

To start over, close the game and move the level's folder out of `levels` in Engram's [data folder](history.md#where-your-data-is), to wherever you keep it as a backup. The level stays tracked and gets a new folder the next time you play it. The folder also holds the level's lab timings, cue tags and saved cases, which are about the old version too. Do not import history again afterward: it would bring back runs from before the update. A level made in the editor also starts over when you rename it.

## Where the record is kept

Each tracked level has a folder of its own in Engram's data folder, with one file for attempts and one for clicks. Engram only ever adds lines to them. [Import and export](history.md#where-your-data-is) says where the folder is and what is in it.
