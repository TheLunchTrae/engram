# Engram Lab

Engram Lab is an optional add-on for Engram. It answers two questions that Engram's own statistics cannot:

- **How much room does this click have?** You play a part of a level once, and the lab plays your run back from the same checkpoint again and again, each time with one click a little earlier or later, and notes which replays survive. See [Measure a click](measure.md).
- **Which way through this section is the easiest for me?** Where you have passed a section in more than one way, the lab compares the click patterns and says which one to play. See [Compare click patterns](patterns.md).

## Install the lab

The lab is not installed with Engram. Open the installer with the round **E** button on the main menu, select **Install** beside **Engram Lab**, and restart the game. The installer never installs it by itself. If the lab needs a newer Engram than you have, the installer updates Engram with it and says so first.

## Where the lab works

The lab works in practice mode only, on a level that is not a platformer. To measure a click or compare click patterns, the level must also be [tracked](../engram/tracking.md) in Engram.

In practice mode, the pause menu has a round pink **L** button on the left, which opens the lab's panel. Outside practice mode the lab does not exist: its button is not in the pause menu, its key does nothing, and nothing is shown.

## What the lab does to the game

The lab is the only one of the three mods that makes inputs, and it makes them under these rules:

- **It never changes an input you make.** Your clicks reach the game exactly as you made them.
- **It plays inputs back only while you have armed it.** The lab is disarmed when you enter a level, and stays so until you select **Arm** or press its key. While it is armed, a label at the top of the screen says **Lab armed**, or **Lab playing back** during replays.
- **It stops the moment you take over.** If you click during a replay, the lab stops playing, lets go of the buttons it holds, and hands the level back to you. It also disarms when the level leaves practice mode and when you leave the level.
- **Its replays count for nothing.** Every attempt in which the lab played an input is left out of all of Engram's statistics. The panel's totals list them apart, as lab replays.

While it plays back, the lab restarts the level between replays. It pauses the game when it is done, and when it stops by itself because the run did not repeat, the level did something else, a replay began somewhere else or from another seed, you were hit and lived, or Engram could not mark a replay. The replays run at the game's normal speed: the lab changes no speed, physics or hitbox. On a level with random parts, the replays start from the seed of your run, so that they meet the same [case](../engram/seeds.md).

## The lab's panel

The panel has three views:

| View | Shows | Open it with |
| --- | --- | --- |
| Sweeps | What the lab is doing, its buttons, and the windows it found. | The pink **L** button. |
| Patterns | One section's click patterns, the verdict and its reason. | **Patterns** beside the panel's title. **Sweeps** switches back. |
| Cue tags | The clicks of the patterns on show, with what you time each by. | **Cue tags** in the Patterns view. **Back** leaves it. |

## Before you arm it

The lab measures only a run it can repeat exactly, and in which a wrong timing kills you. It does not arm while one of these options is on. It names the option in a notification, and in its panel when you arm from there:

- **Click Between Steps** in the game's options. Turn it off and restart the level.
- **Enable Physics Bypass** in Click Between Frames' settings.
- **Ignore Damage** in the game's options.

Click Between Frames itself can stay on: see [Click Between Frames](click-between-frames.md).

Turn off a mod menu's noclip as well, because with it every timing survives. The lab cannot see that setting, only that you were hit and lived. It then refuses the run, or stops in the middle of a sweep. A noclip that hides every hit from other mods goes unnoticed, and the windows are then far too wide.

Engram and the lab must come from the same release. If the lab says that they do not, open the installer and update both.
