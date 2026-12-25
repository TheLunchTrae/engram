# Killer clicks

A section's pass rate says that a section gives you trouble. The click list says where in it: which press or release your deaths come from, and whether you make it early or late.

## Open the click list

**Clicks** beside the [panel](panel.md)'s title switches the table to your clicks, and **Sections** switches back. The button is there on the level page, and in the pause menu in practice mode and from a start position. It is not there while you play in normal mode.

Clicks are recorded in practice mode and from start positions, and in normal mode only if you turn that on. See [Tracking](tracking.md#clicks).

A section gets click statistics once you have passed it 20 times with your clicks recorded, unless you change **Passes before click statistics show** in the [settings](../reference/settings.md#clicks). Until then the list says how many sections are still short of that.

## The list

The list has one row for each click that deaths are put down to, with the most deaths first. It is about the section's latest 50 deaths, so a click you have mastered leaves the list as you go on, and the one that stops you now comes up.

| Column | Meaning |
| --- | --- |
| # | The rank. |
| Section | The section the click is in. |
| Click | The click's number in the section, and whether it is a press or a release. |
| At | Where in the level it is. |
| Deaths | How many of the section's latest deaths are put down to this click, and their share of those deaths, as in 7 (14%). |
| Typical | Whether you usually make the click early or late, against the middle of the range you survived in. **On time** when there is no difference worth naming. |
| Spread | How much your timing of the click varies. |

The second line of a row says what the deaths were: late, early, missing or too late, extra, or in range. It also gives the width of the range you survived within, and says when the click is a killer click, when it belongs to a [chain](#chains), and when its cue comes from Engram Lab.

A click with 15% of a section's latest deaths or more, and at least three of them, is a **killer click**. Its row is tinted. Both numbers are [settings](../reference/settings.md#clicks). If you ask for more than 50 deaths there, the list looks back over that many.

## How a death is put down to a click

Engram works from your passes, because a pass shows clicks that worked.

1. **Passes show how you click the section.** Passes that make the same presses and releases in the same order form a **click pattern**. If you play a section in two ways, for example with and without an extra tap, you have two patterns, and Engram keeps them apart. In two-player mode only each player's own order counts: which of two clicks made together came first does not matter.
2. **Each click gets a surviving range.** For every click of a pattern, Engram notes where the player was when you made it, in each pass. The earliest and the latest of those places are the ends of the range you survived in. A run that dies right after the next anchor, before any click is due there, is left out: its last click may be what killed it. This works once the next section has enough passes for a click list of its own.
3. **Each death is read against the pattern it follows the longest**, click by click. The first click that is wrong or far out of its range gets the death:

    | Verdict | The click |
    | --- | --- |
    | Early | Came before its surviving range. |
    | Late | Came after its surviving range. |
    | Missing or too late | Never came. Either you left it out, or the run was dead before you made it. |
    | Extra | Is one the pattern does not have. |
    | In range | Every click was where it has worked before. The death goes to the last click before it. |

    No two runs are the same, so with few passes most runs have a click or two a little outside its range that did no harm. When every click is right or only a little out, the death goes to the one that is furthest out for how much you vary it.

4. **A click's share is its deaths out of the section's**, over the latest 50. Only deaths with recorded clicks count.

With 20 passes the list is usually right about the click that stops you, and the counts are still rough, most of all in a section of many clicks. They settle as you pass the section more often.

Engram measures a click by where the player was in the level, not by the time since the respawn. A place in the level is the same whether you started on the section's anchor or ran in from further back, and at any speed. The list shows distances as milliseconds, worked out from the player's speed at the click.

## Reading a row

- **Typical** is your aim. "12 ms early" means that you usually make the click 12 milliseconds before the middle of the range you survived in. Compare it with the deaths on the second line: an early habit with early deaths says to make the click later.
- **Typical is a lower bound**: your real habit can be larger. A click so late that the run was already dead is not recorded, so it does not count toward it. And until you have died on both sides of a click, Engram does not know where the range ends. It then compares with the middle one of your surviving timings, which lean the same way as your habit.
- **Spread** is your consistency. A wide spread on a click with a narrow surviving range means deaths on both sides.
- **In range** deaths happened although the click was where it has worked before. Either the click needs a tighter timing than your passes have shown so far, or it depends on the click before it. See [Chains](#chains). Engram Lab can [measure the real window](../lab/measure.md).
- **Missing or too late** deaths have no click to show. At an obstacle that you jump late, you are dead before the press, and the record looks the same as if you had left it out. With late deaths beside them, take them for late ones too.
- **Extra** is a tap too many.

## Chains

Some clicks cannot be judged one by one. In a **chain**, a later click only works when it follows the earlier one at the right distance: both can be inside their own surviving ranges, and the run still dies because the gap between them was wrong.

Engram flags two neighboring clicks as a chain when at least three deaths had both clicks in range with a gap between them that no pass has, and those are at least half of the in-range deaths at the second click. A row says "chain of clicks 3 to 4" when its click belongs to one.

For a chain, practice the clicks together. Engram Lab sweeps the clicks of a chain together for the same reason.

## More than one pattern

When a section has more than one click pattern, each pattern has rows of its own, and a row of any pattern but the most used one is marked, as in "pattern 2". A click that two patterns share has a row in each, and each pattern counts only the deaths that follow it.

This matters for a section that you both start in and run into with the button held. The runs that come in holding begin with a release, the others with a press, and the two are different patterns. The deaths at one click are then split between two rows, and either share can stay under the killer click threshold.

Engram Lab can [compare the patterns](../lab/patterns.md) and say which one to play.

## When the list is empty

The last two lines of this table also show under a list that has rows.

| The list says | Meaning |
| --- | --- |
| "Click statistics show once a section has enough passes with logged clicks." | No section has click statistics yet. None has 20 passes with recorded clicks, or the ones that have are named in the last line of this table. Passes in normal mode count only with **Log clicks in normal mode** on. |
| "No death is put down to a click yet." | A section has click statistics, and no click of it has a death so far. |
| "2 of 5 sections have fewer than 20 passes with logged clicks." | Those sections show nothing yet. |
| "1 section has no click pattern to measure." | No three passes of the section share a pattern, or the section runs backward. |

## What click statistics cannot do

- A part of a level that runs backward gets no click statistics, because a place in the level does not say when a click was made there.
- Past a time warp trigger, the song time recorded for a click drifts from what you hear.
- Engram cannot know which pattern you meant. A death is judged against the pattern your clicks followed.
