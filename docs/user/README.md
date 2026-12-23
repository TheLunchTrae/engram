# Engram user guide

Engram watches how you practise a level, works out which parts of it you start from, and tells you which part to practise next. It never changes how the game plays: no input, physics, speed or hitbox is touched.

## Install

Engram needs Geometry Dash 2.2091 and Geode 6 on Windows.

Engram is not on the Geode index, so Geode neither installs nor updates it for you. The Engram Installer, a small mod of its own, does both.

1. Download `thelunchtrae.engram-installer.geode` from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest).
2. Put it in the `geode/mods` folder inside your Geometry Dash folder, and start the game.
3. The installer and Engram need the Node IDs mod. If Geode reports it as missing, install it from Geode's mod list and restart the game.
4. On the main menu, the installer asks whether to install Engram. Select **Install**.
5. When the download is done, select **Restart**. Engram appears in Geode's mod list.

To install Engram without the installer, download `thelunchtrae.engram.geode` from the [releases page](https://github.com/TheLunchTrae/engram/releases) and put it in the same folder. To update it, replace the file that is there.

## Updates

Each time the game starts, the installer asks GitHub which versions are out. When there is a newer Engram or a newer installer, it asks on the main menu whether to install it. An installed update is loaded the next time the game starts.

- **Not now** stops the question for that version. The next version asks again.
- The round **E** button in the bottom row of the main menu opens the installer at any time. It lists what is installed and what is available, with a button to install it.
- The installer asks nothing while you are in a level or on another page: the question waits for the main menu.
- The installer contacts GitHub only, for the list of releases and for the packages. A request names the installer and its version, and nothing about you or your game.
- The installer's settings are in Geode's mod list. With **Check for updates when the game starts** off, it goes online only when you open it. **Offer prereleases** adds test versions.
- After a Geometry Dash update, Engram and the installer do not load until versions made for it are out. Install that installer by hand, as in the steps above.

## Turn a mod off or remove it

Geode disables and uninstalls mods, and the installer goes along with what you choose there.

- In the installer's list, the **i** button next to an installed mod opens Geode's page for it, with **Disable**, **Enable** and **Uninstall**. Geode's own mod list has the same page.
- A mod you disable stays disabled. The installer still offers its updates, installs them when you say so, and does not turn the mod back on.
- A mod you uninstall stays uninstalled. The installer does not ask about it again by itself. The list keeps an **Install** button for it. The same goes for a mod whose file you delete from the `geode/mods` folder.
- If the game does not start, or crashes, with a mod installed, start it in Geode's safe mode: hold Shift while the game starts, or select **Restart in safe mode** in Geode's crash window. Safe mode loads no mods, the installer included, and Geode's mod list still works there. Disable or uninstall the mod in it, then start the game again.

## Turn tracking on for a level

Tracking is off for every level until you turn it on.

1. Open the level's page, or pause while playing it. The main levels and levels made in the editor have the button in the pause menu only.
2. Select the round **E** button on the left. It is grey while tracking is off and green while it is on.
3. Select **Track this level**.

While tracking is off, Engram records nothing for that level and shows nothing while you play it. If you turn tracking on in the pause menu, recording starts with your next respawn. If you turn it off, the attempt in progress is dropped.

## What Engram records

On a tracked level, every attempt is recorded, in normal mode, practice mode and from start positions:

- where it started and where it ended, as a percentage and as a position
- whether you died, completed the level, or the attempt ended another way (a restart, a checkpoint switch, leaving the level)
- the mode, the time, and which visit to the level it belonged to
- whether a speedhack or noclip was detected

In normal mode Engram only records. Nothing is drawn on screen.

## Anchors and sections

An **anchor** is a place you start attempts from. You do not declare anchors: Engram finds them. When at least three attempts start from the same place, that place becomes an anchor. It works the same way for start positions, practice checkpoints and checkpoints saved by other mods. The start of the level is always an anchor.

Two starts count as the same place when they are within three blocks of each other, so a checkpoint you place again a little earlier or later stays the same anchor.

Some anchors stay and some go away:

- An anchor stays for good once you have started from exactly the same spot in three separate visits to the level. A start position does that, and so does a checkpoint saved by a checkpoint mod.
- A practice checkpoint you place by hand almost always lands in a slightly different spot, and the game forgets it when you leave the level. Its anchor is there while you practise from it and goes away once you have played the level on more than three days since you last used it. Days you do not play the level do not count.

This keeps a level from filling up with every checkpoint you ever placed. When an anchor goes away, the two sections next to it become one, and their numbers are worked out again from the same attempts. Nothing is deleted.

A **section** is the part of the level between one anchor and the next. The last section ends at the end of the level.

Each attempt counts as a **pass** or a **fail** for every section it enters:

- It passes a section when it reaches the next anchor, or completes the level.
- It fails the section it dies in.
- Engram also notes whether the attempt started on the section's anchor or ran into the section from earlier in the level.

An attempt that starts between two anchors does not count for the section it started in. An attempt that ends without a death counts its passes and nothing else.

## The panel

The **E** button opens the panel. On a tracked level it shows, from top to bottom:

- **Schedule**, with arrows that switch between the four schedules. Each level remembers its own.
- What to practise next: the anchor to start from, where to play to, and the reason.
- One line of totals: anchors, attempts, attempts that were flagged, and imported runs.
- A table with one row per section. The highlighted rows are the ones the recommendation covers.

| Column | Meaning |
| --- | --- |
| # | The section's number, from the start of the level. |
| Section | Where it starts and ends. |
| State | New, Acquiring, Review or Maintenance. |
| Last 10 | Passes in your most recent attempts at the section. |
| Cold | Passes in your first attempts at the section on each day. |
| Attempts | Attempts at the section. A second number after `+` counts imported runs. |
| Learned in | How many attempts the section took to become acquired. |

Engram only recommends. You switch to the anchor yourself, with whatever you normally use: a start position, a practice checkpoint, or a checkpoint mod.

If Engram cannot open a level's record, the panel says so in place of the table, and nothing is recorded for that level until it can. If the totals show a number of attempts as **not saved**, those attempts could not be written and are not in any number. Check that the disk is not full and that no other program has the file open.

## Mastery states

| State | Meaning |
| --- | --- |
| New | No attempts yet. |
| Acquiring | You are learning it: fewer than 5 passes in any 10 attempts in a row. |
| Review | Acquired: you passed it 5 times within 10 attempts. A section stays acquired. |
| Maintenance | It sticks: on each of your two most recent practice days you passed at least 2 of your first 3 attempts, and you passed 8 of your last 10. |

The first attempts of a day are **cold**: you have not warmed up on the section yet, so they show what you kept from earlier days. A day with too few cold attempts to decide either way is skipped.

Every number in this table is a setting.

## Schedules

- **Blocked**: one section at a time, in level order. Stay on the first section that is not acquired; once all are acquired, on the first that is not in maintenance.
- **Interleaved review**: moves between sections. It favours sections with a low cold pass rate, sections you have not practised for a while, and sections near the end of the level. After three attempts in a row from one anchor it picks another.
- **Backward chain**: runs to the end of the level. You start from the last anchor; when 3 of your last 5 runs from there reach the end, the start moves back one anchor.
- **Growing windows**: every single section, then every pair of neighbouring sections, then every three, and so on up to the whole level. A window is done when you pass it once.

When a schedule has nothing left to ask for, it recommends full runs.

## The practice label

In practice mode on a tracked level, a small label in the bottom-left corner names the anchor to go to next, or tells you to stay where you are. It is never shown in normal mode. You can turn it off in the settings.

On a level with tens of thousands of recorded attempts the label can take a few attempts to follow what you just did. The panel is always up to date.

## Import earlier history

**Import history** brings in what you did on the level before Engram. It works once per level. If an import fails part way, you can run it again and nothing is imported twice.

- If Death Tracker has a file for the level, Engram reads it. Runs that Death Tracker stored with a time become attempts. Runs it stored only as a count are kept as totals. Runs it marked as cheated are skipped, and so are runs dated after Engram started recording the level, because Engram already has them.
- Otherwise Engram reads the death counts the game keeps itself. They have no times, so they are all kept as totals.

Totals help Engram find anchors and add to the attempt counts. They never count towards cold pass rates or mastery, because Engram cannot tell when they happened.

Import right after you turn tracking on. Counts that have no time cannot be told apart from attempts Engram recorded itself.

Death Tracker's history for levels made in the editor is not imported.

## Export

- **Export level** writes everything Engram knows about the level to one JSON file: settings, anchors, sections, ranges, the recommendation and every record.
- **Export session** does the same for one visit: the one you are in, or the most recent one when you export from the level page.
- **Open folder** opens Engram's folder. Exports are in `exports`, and each level's own record is in `levels`.

## Speedhack and noclip

Attempts made with a speedhack or with noclip are recorded with a flag and left out of the statistics. The panel's totals show how many attempts were flagged.

If the totals show flagged attempts that were clean, turn off **Detect speedhacks from frame timing** in the settings. To count flagged attempts anyway, turn on **Count speedhack and noclip attempts**.

## Settings

Engram's settings are in Geode's mod list.

- **Interface**: show or hide the practice label.
- **Recommendations**: the schedule new levels start with, and each schedule's numbers.
- **Anchors**: how close two starts must be to be one anchor, how many attempts make an anchor, how many visits keep an anchor for good, and how many days of play other anchors stay.
- **Mastery**: the numbers behind acquired and maintenance.
- **Flagged attempts**: whether flagged attempts count, and whether frame timing is used to detect speedhacks.

## Limits

- Platformer levels are not supported. The **E** button does not appear for them.
- A level made in the editor is known by its name. Renaming it starts a new record, and two editor levels with the same name share one.
- A copy of a level is a separate level with its own record.
- A place that only imported counts point to stays an anchor, because counts have no dates to judge it by.
- The mode of an attempt is the mode it started in.
