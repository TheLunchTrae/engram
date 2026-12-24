# Your first level

This page takes you from a fresh install to your first recommendation. It takes one practice session on a level you are learning.

## 1. Turn tracking on

Tracking is off for every level until you turn it on.

1. Open the level's page, or pause while playing the level. The main levels and levels made in the editor have the button in the pause menu only.
2. Select the round **E** button on the left. It is grey while tracking is off and green while it is on.
3. Select **Track this level**.

From here on, Engram records every attempt on this level: where it started, where it ended, and how it ended. [Tracking](../engram/tracking.md) lists everything that is recorded.

If you have played the level before, select **Import history** in the panel once. It brings in the deaths that Death Tracker or the game itself counted, so Engram does not start from nothing. [Import and export](../engram/history.md) explains what an import can and cannot tell.

## 2. Practise the way you always do

Play the level in practice mode, from start positions, or in normal mode. You do not set anything up for Engram.

- Each time you respawn at a checkpoint or a start position, that is an attempt that started there.
- Once three attempts have started from the same place, the place becomes an **anchor**. The start of the level is always one.
- The part of the level between one anchor and the next is a **section**. An attempt passes a section when it reaches the next anchor, and fails the section it dies in.

So after a few minutes with two or three checkpoints, the level has a handful of sections, each with its own count of passes and fails. [Anchors and sections](../engram/anchors.md) has the details, including why a checkpoint you place by hand does not stay an anchor for good.

In practice mode, a small label in the bottom-left corner names the anchor to go to next. It is the short form of what the panel says.

## 3. Read the panel

Pause and select the **E** button. The panel shows, from top to bottom:

- **Schedule**: the rule that picks what to practise next. A level starts on **Blocked**, which works through the sections in level order.
- **What to practise next**, in gold: for example, "Start at 47% (anchor 3 of 5) and play to 71%." The line under it gives the reason, such as "Section 3 is not acquired yet: it needs 5 passes in 10 attempts."
- **Totals**: how many anchors and attempts the level has.
- **One row for each section**, with its state, its pass rate over your last 10 attempts, and its pass rate over your first attempts of each day.

A section's **State** says how well you know it:

| State | In short |
| --- | --- |
| New | You have not attempted it. |
| Acquiring | You are learning it. |
| Review | You have passed it 5 times within 10 attempts. |
| Maintenance | It sticks: you pass it on your first attempts of the day, too. |

[The panel](../engram/panel.md) explains every column, and [Mastery states](../engram/mastery.md) explains the states.

## 4. Follow the recommendation

Go to the anchor the panel names and play to where it says. Engram only recommends: you switch to the anchor yourself, with a start position, a practice checkpoint or a checkpoint mod, whichever you normally use.

As your attempts come in, the recommendation moves on. When a section's state reaches Review, **Blocked** takes you to the next section that is not there yet.

## What comes next

- **Try another schedule.** The arrows beside **Schedule** switch between four of them. [Schedules](../engram/schedules.md) says what each is good for.
- **Look at your clicks.** After you have passed a section 20 times in practice mode or from a start position, **Clicks** in the panel ranks the clicks that kill you there. See [Killer clicks](../engram/killer-clicks.md).
- **Let the cue helper mark a click.** In practice mode, a thin line and a tick mark where a killer click belongs. See [The cue helper](../engram/cue-helper.md).
- **Measure a click.** Engram Lab replays your own run to find how early and how late a click still works. See [Engram Lab](../lab/index.md).
