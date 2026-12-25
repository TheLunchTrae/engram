# The panel

The panel is where Engram shows what it knows about a level. Open it with the round **E** button on the level's page or in the pause menu.

On a level with tracking off, the panel has only the **Track this level** switch. On a tracked level it shows, from top to bottom:

- **Track this level**, the switch that turns tracking on and off.
- **Schedule**, with arrows that switch between the four [schedules](schedules.md). Each level remembers its own.
- **What to practice next**: the anchor to start from, where to play to, and under it the reason. For example, "Start at 47% (anchor 3 of 5) and play to 71%."
- **One line of totals.**
- **The section table**, or your clicks after you select **Clicks**. **Seeds** shows the level's [seed options](seeds.md) in place of everything below the schedule.
- **Import history**, **Export level**, **Export session** and **Open folder**. [Import and export](history.md) covers all four.

Engram only recommends. You switch to the anchor yourself, with whatever you normally use: a start position, a practice checkpoint, or a checkpoint mod.

## The totals

The totals read, for example, "5 anchors    312 attempts    4 flagged (not counted)    18 on a fixed seed    120 imported runs    36 lab replays".

| Part | Meaning |
| --- | --- |
| anchors | The anchors the level has, the level start included. |
| attempts | The attempts Engram recorded itself. |
| flagged | Attempts made with a [speedhack or noclip](tracking.md#speedhack-and-noclip). They are not counted unless you choose so in the settings. |
| imported runs | Runs that [Import history](history.md#import-earlier-history) brought in. |
| lab replays | Attempts in which Engram Lab played your inputs back. They are never among the attempts and count toward nothing. |
| on a fixed seed | Attempts on a [kept seed or a saved case](seeds.md#what-these-attempts-count-for). They are among the attempts, and count toward anchors only. |
| on another version | Attempts from before the level was [updated](tracking.md#when-a-level-changes). They are among the attempts and count like any other. |
| not saved | Attempts that could not be written to the level's record. See [Troubleshooting](../reference/troubleshooting.md#the-totals-show-attempts-as-not-saved). |

A part with nothing to show is left out.

## The section table

The table has one row for each section. The highlighted rows are the ones the recommendation covers.

| Column | Meaning |
| --- | --- |
| # | The section's number, from the start of the level. |
| Section | Where it starts and ends. |
| State | New, Acquiring, Review or Maintenance. See [Mastery states](mastery.md). |
| Last 10 | Passes among your most recent attempts at the section, as in 7/10. |
| Cold | Passes among your first attempts at the section on each [practice day](mastery.md#cold-attempts). Imported runs are not among them. |
| Attempts | Attempts at the section, with the imported runs that have a time. A second number after `+` counts [imported totals](history.md#what-imported-totals-count-for), which have none. |
| Learned in | How many of your own attempts the section took to become acquired. Imported runs are not counted. A dash while it is not. |

An attempt is "at" a section when it entered it and then passed or failed it. [Passes and fails](anchors.md#passes-and-fails) has the rules.

The **Last 10** column is named after the setting **Maintenance: recent attempts**, so it reads **Last 20** if you set that to 20.

## The click list

**Clicks** beside the panel's title switches the table to your clicks, and **Sections** switches back. The button is there on the level page, and in the pause menu in practice mode and from a start position. It is not there while you play in normal mode.

[Killer clicks](killer-clicks.md) explains the list.

## The seeds page

**Seeds** beside the panel's title shows what Engram does with the seed of the level's random triggers in practice mode, and the cases you saved. The button is there on the level page, and in the pause menu in practice mode. It is not there while you play in any other mode.

[Seeds](seeds.md) explains the page.

## When the panel shows a message instead

- **"Tracking is off for this level."** Engram records and shows nothing for the level until you select **Track this level**.
- **"Engram could not open its log for this level, so nothing is being logged."** See [Troubleshooting](../reference/troubleshooting.md#the-panel-says-that-engram-could-not-open-its-log).
- **"The log could not be analyzed."** Engram read the record and could not work out the sections. Geode's log has the details.
