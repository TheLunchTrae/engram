# Engram

Engram is a practice trainer for Geometry Dash, built as a [Geode](https://geode-sdk.org) mod. It is loosely inspired by [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) and more dynamic: it needs no start positions, because it works out a level's sections from where you start your attempts, and it helps you identify the clicks and sections that give you trouble.

Engram never changes how the game plays: none of your inputs and no physics, speed or hitbox is touched. The one thing it can set is the seed of a level's random triggers, in practice mode only and only when you ask for it.

## What Engram does

- **Finds your sections.** A place you start attempts from again and again becomes an [anchor](engram/anchors.md), whether it is a start position, a practice checkpoint or a checkpoint that another mod saved. The parts of the level between anchors are your sections. You declare nothing.
- **Measures what sticks.** Each section has a pass rate over your latest attempts, a cold pass rate over your first attempts of each day, and a [mastery state](engram/mastery.md) that says how well you know it.
- **Says what to practice next.** Four [schedules](engram/schedules.md) pick the anchor to start from and where to play to, and give the reason.
- **Shows the clicks that kill you.** In practice mode and from start positions, Engram logs every press and release. It ranks the [clicks your deaths are put down to](engram/killer-clicks.md), and says whether you make each one early or late.
- **Marks where a click belongs.** In practice mode, the [cue helper](engram/cue-helper.md) draws a thin line and plays a tick at a killer click. The cues fade as you improve.
- **Repeats a random case.** On a level with random triggers, Engram can [keep the seed](engram/seeds.md) in practice mode, so that you practice one case until you know it, or deal you a new one at every attempt.
- **Keeps your data yours.** Attempts and clicks are plain text files on your computer, and you can [export](engram/history.md) a level's record as JSON.

Tracking is off for every level until you turn it on. Outside practice mode, Engram draws nothing during play and plays no sound.

## The three mods

| Mod | What it is |
| --- | --- |
| **Engram** | The trainer: tracking, anchors and sections, mastery, schedules, killer clicks and the cue helper. |
| **Engram Lab** | An optional add-on. It [replays your own practice runs](lab/index.md) to measure how much room a click has, and compares the ways you click through a section to say which is the easiest for you. |
| **Engram Installer** | A small mod that you install by hand. It [installs the other two](installer/updates.md), keeps their versions together, and can go back to an earlier version. Engram needs it to load. |

## Where to start

1. [Install](get-started/install.md) the installer and let it install Engram.
2. Follow [Your first level](get-started/first-level.md): turn tracking on, practice, and read what the panel says.

After that, each page of this guide covers one topic. The pages under **Practice with Engram** follow the order in which a level's record fills up: tracking, anchors, the panel, mastery, schedules, and then clicks. [Seeds](engram/seeds.md) is for levels with random parts.

## What you need

- Geometry Dash 2.2091.
- [Geode](https://geode-sdk.org/install) 6, version 6.1 or later.
- Windows, or macOS on Apple Silicon or Intel. The mods are the same on both, and this guide says where a step differs.

Platformer levels are not supported. [Limits](reference/limits.md) lists what else Engram does not do.

## Source and license

Engram is open source under the MIT License. [Licenses](reference/licenses.md) has the notices of the other work in it and in this site. The code, the release downloads and the developer documentation are in the [repository on GitHub](https://github.com/TheLunchTrae/engram).
