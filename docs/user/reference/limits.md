# Limits

What the mods do not do, and where their numbers stop being exact.

The mods are new. How the game behaves was read from its published bindings and from other mods, and not all of it has been tried in the game yet, on a Mac least of all. If something here does not match what you see, [report it](troubleshooting.md#report-a-problem).

## Levels

- Platformer levels are not supported. The **E** button does not appear for them, and the lab does not arm on them.
- A level made in the editor is known by its name. Renaming it starts a new record, and two editor levels with the same name share one.
- A copy of a level is a separate level with its own record.
- A level that is updated or edited keeps its record, with the attempts from before. [When a level changes](../engram/tracking.md#when-a-level-changes) says what that does and how to start over.

## Attempts and anchors

- The mode of an attempt is the mode it started in.
- A place that only imported counts point to stays an anchor, because counts have no dates to judge it by.
- Engram only recommends. It does not switch checkpoints or start positions for you.
- On a level with a few thousand recorded attempts or more, the practice label and the cues can be a few attempts behind the panel.

## Seeds

- Engram sets the seed in practice mode on a tracked level only, never in normal mode.
- A seed repeats a case only from the same starting point.
- A level that makes its own randomness from item counters, as Limbo does, follows no seed.
- Where your clicks decide when a random trigger fires, the same seed can give more than one case.
- Engram does not list the cases a level can have. You save the ones you meet.

## Clicks

- Click statistics measure a click by where the player was in the level. A part of a level that runs backward gets none.
- Past a time warp trigger, the song time recorded for a click drifts from what you hear.
- Two ways through a section that make the same presses and releases in the same order count as one click pattern, wherever the clicks are made.
- What Engram's own click statistics know about a click stays in whole steps, also when your clicks land inside steps with Click Between Frames. Only Engram Lab's sweep measures finer.

## Engram Lab

- The lab measures only a run that replays exactly. On a level with random triggers, it measures the case of your run and no other. A level that makes its own randomness, as Limbo does, follows no seed. The lab stops when a replay visibly does something else. When the level draws only after the moved click, a sweep can go through and mix two layouts, so do not rely on its windows there.
- A recorded run can be up to a minute long and must end before the level does.
- The lab notices noclip only by a hit that you live through. With a noclip that hides its hits, every window is too wide.
- A sweep finds one window around the timing you recorded. It does not find a second window further away.
- The pattern comparison rates what you have played, and its estimate is built from starting values that have not been tuned on real play. [What the comparison does not know](../lab/patterns.md#what-the-comparison-does-not-know) has the full list.

## The installer

- Engram is not on the Geode index, so the installer is installed by hand, once, and again after a Geometry Dash update.
- The installer reads the 100 most recent releases.
- An earlier beta cannot be gone back to: the beta site holds only the newest one.
- The installer does not disable, enable or uninstall mods. Geode does.
