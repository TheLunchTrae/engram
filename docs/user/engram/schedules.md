# Schedules

A **schedule** is the rule that picks what to practice next. Its answer is the **recommendation** at the top of the [panel](panel.md): the anchor to start from, where to play to, and the reason.

Engram has four schedules. The arrows beside **Schedule** in the panel switch between them, and each level remembers its own. A level starts on **Blocked** unless you change **Default schedule** in the [settings](../reference/settings.md#recommendations).

| Schedule | Use it to |
| --- | --- |
| [Blocked](#blocked) | Learn a level one section at a time. |
| [Interleaved review](#interleaved-review) | Keep sections you know from fading, by mixing them. |
| [Backward chain](#backward-chain) | Build a run to the end of the level, from the back. |
| [Growing windows](#growing-windows) | Join sections into longer and longer stretches. |

Engram only recommends. You go to the anchor yourself, and nothing stops you from practicing something else: every attempt counts wherever it starts.

When a schedule has nothing left to ask for, it recommends full runs from the start of the level.

## Blocked

One section at a time, in level order.

1. Blocked asks for the first section that is not [acquired](mastery.md#acquired). The reason reads "Section 3 is new." or "Section 3 is not acquired yet: it needs 5 passes in 10 attempts."
2. A section stays acquired for good, so Blocked also asks that 5 of its last 10 attempts passed. It comes back to an earlier section that has stopped doing that: "Section 2 is acquired, but only 3 of its last 10 attempts passed: it needs 5."
3. Once every section is past that, it asks for the first section that is not in [Maintenance](mastery.md#maintenance). The reason gives what was judged and what is needed, as in "Section 2 is acquired but not in maintenance: cold held on 1 of the last 2 judged days (2 needed), warm 7 of 10 (8 needed)."
4. Once every section is in Maintenance, it recommends full runs.

Blocked stays on a section until the section is done, however long that takes.

The cold part of that reason counts days, not attempts. A day that began with two failed attempts is judged as not held, and no pass later that day changes it: the section is back in Maintenance at the earliest after two more days that hold.

## Interleaved review

Interleaved review moves between sections. It gives every section a score and recommends the one with the highest. Three things raise a section's score:

- **A low cold pass rate on recent days.** A section you fail on your first attempts of the day needs the work. The rate is taken from the [cold attempts](mastery.md#cold-attempts) of your two most recent practice days that can be judged, the same days Maintenance looks at, so it follows what the section does now. A section with no such day counts as failing all of them.
- **How long ago you practiced it.** This is counted two ways, and the one that says "longer ago" wins. In days: a section counts as half stale after two days without an attempt, three quarters stale after four, and so on. In attempts: a section counts as half stale once you have made 6 attempts since you last played it, three quarters stale after 12. One attempt at a section makes it fresh, and it then goes stale again while you practice others. A section you have never attempted counts as fully stale.
- **Being near the end of the level.** A full run reaches the late sections last and least often.

The cold pass rate counts for half of the score, staleness for three tenths, and the position for two tenths. After three attempts in a row from one anchor, interleaved review leaves that section out and picks another. When two sections score the same, the later one wins.

The reason names the section and what stands out, as in "Section 3: cold 4 of 6 on recent days, last practiced 4.0 days ago." or "Section 1: cold 5 of 6 on recent days, last practiced 9 attempts ago."

### An example

| Section | Cold on recent days | Last practiced | Ends at | Score |
| --- | --- | --- | --- | --- |
| 1 | 5 of 6 | 3 attempts ago | 22% | 0.22 |
| 2 | 1 of 6 | A moment ago | 47% | 0.51 |
| 3 | 4 of 6 | 4 days ago | 100% | 0.59 |

Section 2 has the worst cold pass rate, and section 3 is still recommended: it has not been practiced for four days and it ends the level.

One attempt from section 3's anchor makes section 3 fresh. Its score falls to 0.37, and section 2 is next, with 0.54: the one attempt elsewhere has made it a little stale. After three attempts in a row from section 2's anchor, interleaved review leaves section 2 out for one attempt and asks for whichever of the others scores higher by then. A section that is not asked for goes staler with every attempt, so its score rises until its turn comes.

A section with a much lower cold pass rate than the others is still asked for most: three attempts in four at the most. The others share the rest.

The weights, the two days and the three attempts are settings.

## Backward chain

Backward chain builds a run to the end of the level, starting at the back.

1. It asks for runs from the last anchor to the end of the level.
2. A run becomes **stable** when 6 of your last 10 runs from that anchor reach the end. The start then moves back one anchor.
3. This repeats until the start is the start of the level. Then it recommends full runs.

The reason gives the count, as in "Runs from 71.0% to the end are not stable yet: 1 of the last 4, 6 needed." The 6 and the 10 are [settings](../reference/settings.md#recommendations).

The start can move forward again. A stable run stays stable while at least 5 of your last 10 runs from its anchor reach the end, one fewer than it took. When fewer do, the run is no longer stable and the chain asks for it again, which can move the start forward by more than one anchor. It needs 6 of 10 to become stable once more.

The chain keeps you at the anchor whose run you finish about as often as the rule asks, so some moving back and forth is part of it. Raise both settings for a calmer chain that asks for more before it moves.

A run counts for an anchor when it starts there or comes through it from an earlier anchor, and then either completes the level or dies on the way. A run that completes the level from 22% is therefore also a completed run from 47% and from 71%.

## Growing windows

Growing windows joins sections into longer stretches, in stages.

1. Stage 1 asks for every single section, in level order.
2. Stage 2 asks for every pair of neighboring sections: 1 and 2, then 2 and 3, and so on.
3. Each stage after that makes the window one section longer, up to the whole level.

A window is done when you pass it once, or as often as the [setting](../reference/settings.md#recommendations) **Growing windows: passes per window** says: you start at its first anchor, or come in from before it, and reach its end. The reason says where you are, as in "Stage 2 of 4: a window of 2 sections, passed 0 of 1 times."

A long run finishes every window inside it. A run from 0% that reaches 71% passes sections 1, 2 and 3, the pairs 1 and 2 and 2 and 3, and the window of all three.

This is the progression that [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) runs over start positions. Engram runs it over the anchors it finds.

## The practice label

In practice mode on a tracked level, a small label in the bottom-left corner gives the recommendation in short: "Engram: go to 47% (anchor 3 of 5)", or "Engram: stay at 47% (anchor 3 of 5)" when your last respawn was on that anchor already.

- The label is never shown outside practice mode.
- While a [kept seed or a saved case](seeds.md) decides your attempt, the label ends in "kept seed" or in "case" and the case's name.
- You can turn it off with **Show next anchor in practice mode** in the [settings](../reference/settings.md#interface).
- On a level with a few thousand recorded attempts or more, the label can take a few attempts to follow what you just did. The panel is always up to date.

## When anchors change

A recommendation is worked out from the anchors and attempts the level has at that moment. When an [anchor appears or goes away](anchors.md#anchors-that-stay-and-anchors-that-go), the sections change, and the schedule answers for the sections there are. A stage of growing windows or a step of the backward chain can therefore move when you start practicing from a checkpoint in a place Engram has not seen before.
