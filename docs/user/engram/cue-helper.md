# The cue helper

In practice mode, the cue helper marks each [killer click](killer-clicks.md) in the level, so that you can see and hear where the click belongs.

- **A marker line.** A thin vertical line stands in the level at the click's place. It is white for a press and orange for a release.
- **A tick.** A short tick plays at the moment you reach the line. Within two blocks after a speed portal it can be up to 10 milliseconds off, and more after a portal that skips speeds. The line is exact everywhere.

The cue helper exists only in practice mode on a tracked level. It never changes an input: you still make every click yourself.

## Where a cue stands

A section has cues once it has [click statistics](killer-clicks.md#open-the-click-list), for the killer clicks of the pattern you use most there.

A cue stands at the middle of the range you survived in, once you have died on both sides of the click. Until then it stands at the middle one of the timings you survived with. When [Engram Lab](../lab/measure.md) has measured the click, the cue stands at the timing the lab recommends, and the click's row in the click list says "cue from the lab".

## The cues fade as you improve

The cues are for learning a timing, not for keeping it. A section's cues show on fewer attempts as its pass rate over your latest attempts rises:

| Pass rate of the section | Attempts with cues |
| --- | --- |
| 30% or lower | Every attempt |
| 55% | Every second attempt |
| 80% or higher | None |

In between, the share falls in a straight line, and the attempts with cues are spread evenly among the others. If the pass rate drops again, the cues come back.

## If the tick sounds off the click

How long a sound takes to reach your ears depends on your computer and your audio device. If the tick sounds early or late against the line, move it with **Tick offset (ms)** in the settings: a negative value plays it earlier.

## Settings

All of these are under **Cue helper** in Engram's [settings](../reference/settings.md#cue-helper).

| Setting | What it does |
| --- | --- |
| **Show a marker line at killer clicks** | Turns the line on or off. |
| **Play a tick at killer clicks** | Turns the tick on or off. |
| **Cues: fade from pass rate (%)** | Cues show on every attempt while the pass rate is at or below this. |
| **Cues: gone at pass rate (%)** | Cues show on no attempt from this pass rate. |
| **Tick offset (ms)** | Moves the tick against the click. |
| **Tick volume (%)** | How loud the tick is. |

What makes a click a killer click is set under **Clicks**.

## If no cue shows

- The level is not tracked, or you are not in practice mode.
- The section has no click statistics yet, or no click of it is a killer click.
- The section's pass rate is at or above the rate at which cues are gone.
- The killer click belongs to a pattern other than the one you use most in the section.
- Both the line and the tick are turned off in the settings.
