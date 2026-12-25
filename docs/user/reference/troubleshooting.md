# Troubleshooting

Find what you see in the headings below. Where a fix needs Geode's log, the log files are in the `geode/logs` folder, beside Geode's `mods` folder.

## Loading and installing

### Engram does not load

Geode's mod list says why a mod did not load. For Engram it is nearly always the installer.

- **The installer is missing.** Geode says that Engram needs another mod, and shows an error where that mod would be, because Geode cannot fetch the installer. Install it by hand, as in [Install](../get-started/install.md), and restart the game.
- **The installer is disabled.** Open the installer's page in Geode's mod list, select **Enable**, and restart the game.
- **The installer is too old for your Engram.** The installer still runs. Open it with the **E** button on the main menu, update it, and restart the game.
- **Node IDs is missing.** Engram and Engram Lab need the Node IDs mod. Install it from Geode's mod list and restart the game.
- **Geometry Dash was updated.** The mods are built for one version of the game and do not load on another. Install the installer made for your version by hand, once it is out.

### Engram Lab does not load

The lab needs Engram, at a version that fits. Open the installer and install what it offers: it updates the two together.

If the lab says in a level that Engram and Engram Lab are not from the same release, do the same.

### The game does not start

Start it in Geode's safe mode, which loads no mods:

- **Windows:** hold Shift while the game starts and confirm when Geode asks, or select **Restart in safe mode** in Geode's crash window.
- **macOS:** hold Shift while the game starts and confirm when Geode asks.

In Geode's mod list, uninstall the mod that causes it, or replace `thelunchtrae.engram-installer.geode` in Geode's `mods` folder with the one from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest). Then start the game again. Safe mode and the installer leave your Engram data where it is. If you uninstall Engram itself and Geode offers to delete the mod's saved data, decline.

### The installer does not ask or cannot check

| What you see | What to do |
| --- | --- |
| No question on the main menu | The installer asks once each time the game starts, only with **Check for updates when the game starts** on, and only about a version you have not declined. Open it with the **E** button: the list always shows what is available. |
| "Could not check for new versions. No answer came. Check the connection." | The installer could not reach GitHub. Check the connection and select **Check again**. |
| "GitHub is limiting requests from this network. Try again later." | GitHub answers a limited number of requests an hour from one network. Wait and select **Check again**. |
| "Could not read the betas." | The beta site did not answer or its list could not be read. The releases are still offered. |

### An install fails

When one download of a set fails, nothing of the set is installed. The row says why, and **Try again** starts over.

| The row says | What to do |
| --- | --- |
| No answer came. Check the connection. | Check the connection and select **Try again**. |
| The file was not found. | The version was replaced while you were looking at it, as happens when a newer beta comes out. Select **Check again**. |
| The download is not complete. | Select **Try again**. |
| The download does not match the published checksum. | The installer deleted the download. Select **Try again**, and [report it](#report-a-problem) if it stays. |
| It is made for another version of the game or of Geode. | The version does not fit your Geometry Dash or your Geode. The installer offers the newest version that may fit instead, when there is one. Otherwise update Geode, or pick another version of the mod under **Versions**. |
| GitHub has no record of this build. | The installer installs a beta only when GitHub has a record of its build. Select **Check again**, and [report it](#report-a-problem) if it stays. |
| Part of the set is in place. Restart the game to see what is installed. | An install failed, and the installer could not put everything back as it was. Restart the game, open the installer, and install what it offers. |

A notification that says "Nothing was installed. Look at the list and try again." means that what is installed or published changed between your looking and your selecting, or that a check was still running. Select the button again once the list has settled.

### My tracked levels are gone after going back a version

An earlier version of Engram that cannot read the newer file of tracked levels sets it aside as `levels.json.corrupt` in Engram's [data folder](../engram/history.md#where-your-data-is) and starts with no level tracked. Your attempts and clicks are still there. Turn tracking on again for each level.

Updating Engram again does not bring the earlier choices back by itself. To get them back, update Engram, close the game, and rename `levels.json.corrupt` to `levels.json` in the data folder, in place of the file that is there. If the folder has more than one such file, as in `levels.json.corrupt.2`, take the newest.

## Buttons and the panel

### The E button is missing

- The level is a platformer level. Engram does not support those.
- The main levels and levels made in the editor have no level page with the button. Pause while playing the level: the button is in the pause menu.
- Engram is not loaded. See [Engram does not load](#engram-does-not-load).

### The panel says that Engram could not read or understand levels.json

`levels.json` holds which levels are tracked, so tracking is off for every level. What Engram recorded is still there.

- **Could not read.** Another program had the file open, or the disk did not answer. Engram leaves the file alone. Restart the game, and the levels are tracked again.
- **Could not understand.** The file was damaged, or a later version of Engram wrote it. It is kept beside the new one as `levels.json.corrupt` in the [data folder](../engram/history.md#where-your-data-is). Turn tracking on again for each level you play. If you went back a version, see [My tracked levels are gone](#my-tracked-levels-are-gone-after-going-back-a-version).

The panel says so only until you close the game. If every level is untracked and the data folder has a `levels.json.corrupt`, the second of the two is the likely reason.

### The panel says that Engram could not open its log

Engram could not read or open the level's record, so nothing is recorded for the level until it can. Turn **Track this level** off and on to try again. If it keeps happening, check that the disk is not full and that no other program has a file in Engram's [data folder](../engram/history.md#where-your-data-is) open. Geode's log has the details.

### The totals show attempts as not saved

Those attempts could not be written and are not in any number. Check that the disk is not full and that no other program has the level's files open. The attempts after them are recorded as usual.

### "This choice could not be saved and lasts until the game closes"

Engram could not write its file of tracked levels and schedules. Your choice holds until you close the game. Check that the disk is not full and that `levels.json` in Engram's data folder is not open in another program, then restart the game.

### Clean attempts are flagged

Turn off **Detect speedhacks from frame timing** in Engram's [settings](settings.md#flagged-attempts). Engram then detects no speedhack, and attempts made with one count like any other. Attempts that are flagged already stay flagged: to count them, turn on **Count speedhack and noclip attempts**.

## Anchors and recommendations

### A place I practice from is not an anchor

- A place needs three attempts that start there.
- An attempt that you leave without moving does not count as an attempt.
- The places must be within three blocks of each other to count as one. If you place a checkpoint by hand in a slightly different spot each time, raise **Anchor merge distance (blocks)**.

### An anchor went away

An anchor from a checkpoint you placed by hand goes away once you have played the level on more than three days since you last started from it. Its attempts are kept, and the anchor comes back when you start from that place again. To keep such anchors longer, raise **Days of play a new anchor stays**. See [Anchors that stay and anchors that go](../engram/anchors.md#anchors-that-stay-and-anchors-that-go).

### The level has too many anchors

Raise **Visits that keep an anchor**, so that fewer hand-placed checkpoints stay for good, or lower **Days of play a new anchor stays**, so that the others go away sooner.

### The practice label is behind or missing

The label shows in practice mode on a tracked level only, and only while **Show next anchor in practice mode** is on. On a level with a few thousand recorded attempts or more it can take a few attempts to follow what you just did. The panel is always up to date.

### A kept seed or a saved case does not repeat the case

- The seed is set in practice mode on a tracked level only, and a saved case only for attempts that start from the case's starting point. The practice label ends in "kept seed" or in "case" and the name while one decides your attempt.
- Another mod with a seed option of its own may be setting the seed after Engram. Turn that option off.
- The level may not follow a seed there. [Where a seed cannot be relied on](../engram/seeds.md#where-a-seed-cannot-be-relied-on) lists the reasons.

### The seeds page says that it could not read or understand the seeds file

The level's `seeds.json` in Engram's data folder is damaged or cannot be opened. A file that Engram could not understand is kept beside it as `seeds.json.corrupt`, and the list starts empty. A file that it could not read is left alone, and what you choose on the page lasts until you leave the level. [Report a problem](#report-a-problem) with the file if you did not edit it yourself.

## Clicks and cues

### The Clicks button is not in the panel

The button is there on the level page, and in the pause menu in practice mode and from a start position. It is not there while you play in normal mode.

### A section has no click statistics

A section needs 20 passes with recorded clicks. Clicks are recorded in practice mode and from start positions, and in normal mode only with **Log clicks in normal mode** on. [When the list is empty](../engram/killer-clicks.md#when-the-list-is-empty) lists the other reasons.

### No cue shows, or the tick sounds off

See [If no cue shows](../engram/cue-helper.md#if-no-cue-shows) and [If the tick sounds off the click](../engram/cue-helper.md#if-the-tick-sounds-off-the-click).

## Engram Lab

### The L button is missing

The lab's button is in the pause menu in practice mode only, on a level that is not a platformer. If it is missing there, Engram Lab is not installed or did not load: see [Engram Lab does not load](#engram-lab-does-not-load).

### A level's lab timings and cue tags are gone

Engram could not read or understand the level's `lab.json` in its [data folder](../engram/history.md#where-your-data-is). Leave the level and enter it again: a file that could only not be read is taken in then, and until it is, Engram saves no timing and no tag over it. A file that Engram could not understand is kept beside the new one as `lab.json.corrupt`. Geode's log says which of the two it was.

### The lab does not arm, or stops

When the lab does not arm, a notification names the setting to change, and the lab's panel says why when you arm from it. See [Before you arm it](../lab/index.md#before-you-arm-it) and [Click Between Frames](../lab/click-between-frames.md).

When a sweep does not start, or stops, the panel says why. [When the lab refuses or stops](../lab/measure.md#when-the-lab-refuses-or-stops) lists the messages and what to do.

## Report a problem

If none of this helps, open an issue in the [repository on GitHub](https://github.com/TheLunchTrae/engram/issues). Say which versions of the three mods you have, whether you are on Windows or macOS, and what you did. Geode's log from that run helps.
