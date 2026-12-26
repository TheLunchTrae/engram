# In-game checks

The game does not run in CI or in the Linux build container. The cores' behavior is covered by tests; everything on this page depends on the running game and needs a person with Geometry Dash 2.2091 and Geode 6, on Windows or on a Mac. The checks are written for Windows, and each platform needs its own pass: [On a Mac](#on-a-mac) says how to start there and what a Mac does not show for Windows. [The test pass](#the-test-pass) is the place to start: it covers the three mods in one sitting. The sections after it hold every check, for a change to one part and for looking into a failure.

## The test pass

Do the steps in order, once on Windows and once on a Mac. The most important ones come first, and each rests on the ones before it. The pass takes about an hour and a half on each platform.

**When a step fails**, note its number, what you saw, and the platform, and copy the files of its **Send** column before you go on: the log starts afresh with every start of the game. Then do what its **If it fails** column says. **Stop** means that the later steps would show nothing: send what you have. **Go on** means that the later steps still count.

Have ready:

- the packages of one build, all three mods from the same one: the beta set, or the `packages` artifact of a `Build` run ([Make a test build](README.md#make-a-test-build));
- **level A**: a short, easy level without random parts that you can pass, with a gap or a spike you jump over with room to spare;
- **level B**: a level with random triggers soon after a place you can start from. Boobawamba is one;
- the game's **Click Between Steps** off, Click Between Frames disabled, and noclip, speedhack and every macro bot off;
- on Windows, **Practice Checkpoint Permanence** disabled until step 17. On a Mac, leave it out if it does not load.

The files to send:

| Name | Where it is |
| --- | --- |
| Log | The newest file in `geode/logs`, in the game's folder on Windows and in `Contents/geode/logs` of the application on a Mac. |
| Level files | The folder of the level under `levels` in Engram's save folder: `%LOCALAPPDATA%\GeometryDash\geode\mods\thelunchtrae.engram` on Windows, `~/Library/Application Support/GeometryDash/geode/mods/thelunchtrae.engram` on a Mac. Send the whole folder: it has `attempts.jsonl`, `clicks.jsonl`, `lab.json` and `seeds.json`, as far as they exist. |
| `levels.json` | In Engram's save folder. |
| Crash log | The newest file in `geode/crashlogs`, beside `geode/logs`, if the game crashed. Send it with every other file of the step. |

### Part 1: the mods load and stay out of the way

| # | Do this | It passes when | Send | If it fails |
| --- | --- | --- | --- | --- |
| 1 | Put only the installer's package in `geode/mods`, with `geode.node-ids` not installed, and start the game. | The installer loads, and its round **E** button is on the main menu. | Log, crash log | Put all three packages and Node IDs in `geode/mods` by hand, and go on. If the mods still do not load, stop. |
| 2 | Turn **Install betas** on in the installer's settings, open its list, install Engram and the lab, install Node IDs from Geode's mod list, and select **Restart**. With a test build, put its other two packages in the folder by hand instead of installing them from the list. | The game starts again. Geode's mod list shows the three mods at one build's versions, without a problem. | Log, a picture of the installer's list | Install the packages by hand and go on. If Engram does not load, stop. If only the lab does not load, go on and skip parts 4 and 5. |
| 3 | On level A, select **E** on the level page, turn **Track this level** on, and play in normal mode: die three times, then pause. | The game plays as always. Nothing of the mods is on screen during play and on the end screen. The pause menu has **E** and no **L**. | Log, level files, crash log | Stop. |

### Part 2: Engram records

| # | Do this | It passes when | Send | If it fails |
| --- | --- | --- | --- | --- |
| 4 | Open `attempts.jsonl` of level A. | It has three lines with `"mode":"normal"`, and each `end_pct` is the percent you died at. | Log, level files, `levels.json` | Stop. |
| 5 | Turn practice mode on, place a checkpoint shortly before the gap, and die once. Then die five times from the checkpoint. | The last five lines have `"mode":"practice"` and the same `start_pct`, the checkpoint's percent. None has `speedhack` or `noclip` `true`. The practice label is in the bottom-left corner. | Log, level files | Stop when lines or the mode are wrong. Go on when only the label or a flag is. |
| 6 | From the checkpoint, tap five times, hold once, and die. Open `clicks.jsonl`. | Its last line has six presses and six releases, and their `x` rises. | Log, level files | Go on, but skip parts 4 and 5: the lab cannot start without it. |
| 7 | Turn practice mode off in the pause menu, and die once. Turn it on again, turn it off with the game's own key during play, and die once. | The label goes at once each time, and both attempts have `"mode":"normal"`. | Log, level files | Stop: nothing below may run outside practice mode. |

### Part 3: seeds, on level B

| # | Do this | It passes when | Send | If it fails |
| --- | --- | --- | --- | --- |
| 8 | Turn tracking on. In practice mode with a checkpoint before the random part, start ten attempts. | The cases differ, as without the mods. Every line with `"mode":"practice"` has a `seed`, and none has `seed_from`. | Log, level files | Stop on a crash. Otherwise go on. |
| 9 | While a case you know again is on screen, pause, open **E** > **Seeds**, and select **Keep seed**. Start five attempts. | All five deal that case, and the label ends in **kept seed**. | Log, level files | Skip steps 10 and 11 and part 5. |
| 10 | Turn practice mode off in the pause menu and start five attempts in normal mode. | The cases differ, the first one included. No normal-mode line has a `seed`. The log has the line **A fixed seed ends: the game has a new random seed**. | Log, level files | Send this first: it is the most serious failure of the pass. Turn **Game's own** on, and skip part 5. |
| 11 | Back in practice mode, place the checkpoint again, select **Game's own**, start two attempts, then save the case of the second as `one`, and the case of a later attempt as `two`. Select **Use** on `one` and start three attempts. | The kept case is gone after **Game's own**. With `one` in use, all three attempts deal it, and the label names it. | Log, level files | Go on. |

### Part 4: the lab, on level A

| # | Do this | It passes when | Send | If it fails |
| --- | --- | --- | --- | --- |
| 12 | In practice mode, place a checkpoint before the gap, pause, select **L**, then **Arm**. Respawn at the checkpoint, jump the gap, and pause while alive. Select **L** > **Sweep every click**, and let go of everything. | The level plays your run back by itself, two or three times as you played it, then with the click moved. The game pauses at the end, and the panel lists a press and a release with windows that fit the level. | Log, level files, a picture of the panel | Go on, but skip the rest of part 4 and part 5, when the lab says that the run did not repeat or that the level itself changed, or plays nothing. |
| 13 | Open `attempts.jsonl`. | Every replay's line has `"playback":true`. Attempts of your own have none. | Log, level files | Do not use the lab until this is fixed. Skip the rest of part 4 and part 5. |
| 14 | Record and sweep again, and press jump during a replay. | The lab stops at once with **Stopped: you took over**. Your press works, and no button stays down. | Log, level files | Go on. |
| 15 | Record a run with a hold of a second or more and sweep it. While a replay holds the button, turn practice mode off in the pause menu. Do it again with the game's own key during play. | The label is gone, and the icon does nothing by itself in normal mode. | Log, level files | Do not arm the lab outside a test until this is fixed. Go on. |

### Part 5: the lab on a random level, on level B

| # | Do this | It passes when | Send | If it fails |
| --- | --- | --- | --- | --- |
| 16 | In practice mode with **Game's own**, arm, place a checkpoint where you had it in step 11, respawn at it, play into the random part, and pause. Put the case `one` in use in **E** > **Seeds**, and sweep every click. Then select **Game's own** and respawn twice. | Every replay deals the case of your run, not `one`. The results say **Sent to Engram for this case only**. After the sweep, the cases differ again. | Log, level files, a picture of the panel | Go on. |

### Part 6: the rest

| # | Do this | It passes when | Send | If it fails |
| --- | --- | --- | --- | --- |
| 17 | Turn Click Between Frames on and restart the game. On level A, record and sweep a click as in step 12. If you use Practice Checkpoint Permanence, do the same from one of its checkpoints. | The sweep finishes, and the windows show tenths of a millisecond. | Log, level files, the two mods' versions | Go on. Turn Click Between Frames off for the next steps. |
| 18 | Turn on the cue helper's marker line and tick in Engram's settings. Play a section of level A until it has 20 passes and a few deaths at one click. | The **Clicks** view names the click. A line and a tick come at it in practice mode, and never in normal mode. | Log, level files | Go on. |
| 19 | Pass the same section in a second way a few times, then open **L** > **Patterns**. Look through every page of both panels. | The view compares the two ways. No text overlaps or leaves a panel. | Level files, a picture of the page | Go on. |
| 20 | In Engram's panel, select **Export level** and **Open folder**. | The folder opens and holds the file. | Log | Go on. |

After the pass, go through the sections below for whatever you use most. [Seeds](#seeds) and [Random levels and cases](#random-levels-and-cases) hold the facts about the game that the docs still name as not known.

To watch what is recorded, open `levels/<level key>/attempts.jsonl` in the mod's save folder (**Open folder** in the panel) and read the lines added last. [Formats](formats.md) explains the fields.

## On a Mac

The game for macOS is another build than the game for Windows: its functions are at other addresses, it inlines other functions, and its classes are laid out differently. [Architecture](architecture.md#windows-and-macos) says what was read for macOS. Nothing on this page is confirmed on a Mac until a person has checked it there.

### Set up

1. Install Geode 6 with Geode's installer for macOS, from [geode-sdk.org](https://geode-sdk.org/install), and start the game once.
2. Get the packages. A package is the same file for Windows and macOS. A `Build` run's `packages` artifact holds the three packages of one build ([Make a test build](README.md#make-a-test-build)). The newest beta of the installer is at `https://engram.traejks.dev/beta/<commit>/thelunchtrae.engram-installer.geode`, with the commit that `https://engram.traejks.dev/beta.json` names.
3. Open Geode's mods folder, which the rest of this page calls `geode/mods`: in Finder, Control-click the Geometry Dash application, select **Show Package Contents**, and open `Contents/geode/mods`. In Steam, **Manage** > **Browse local files** shows the application.
4. With a test build, put its three packages in the folder. With a beta, put the installer's package there, start the game, turn **Install betas** on in the installer's settings, and install Engram and the lab from the installer's list.
5. Install Node IDs from Geode's mod list if Geode reports it as missing, and restart the game.

A mod's save folder is `~/Library/Application Support/GeometryDash/geode/mods/<mod ID>`, and Geode's log is in `geode/logs` beside `geode/mods`.

### What to check first

Do [the test pass](#the-test-pass). For a Mac, its steps are the first proof that the addresses and the member offsets in the bindings are right: a hook that does not run or a member read from the wrong place shows as a step that fails without an error. Do step 12 with Click Between Frames disabled, as the list of things to have ready says: with it on, the lab plays inputs inside steps through hooks of its own, and a failure there could be either. Step 17 is the one that turns it on.

Three more checks are worth making there early:

- **Timestamps.** In [Click log](#click-log), `time_ms` shows whether the hook on `processQueuedButtons` runs and whether the game's inputs carry Geode's input clock on a Mac.
- **Clean play is not flagged.** The first check of [Flags](#flags), also on a display that refreshes at 120 Hz.
- **Safe mode.** [Safe mode](#safe-mode). Geode asks with a dialog of macOS that says the Shift key was held down.

### Checks that differ

- macOS keeps no program from writing to or replacing a file that another program has open. Skip the checks that lock a file from PowerShell, and **A package that cannot be replaced**.
- Geode has no crash window on a Mac, so safe mode starts only with Shift held.
- Close the game with Command+Q where a check says Alt+F4. The `hosts` file is `/etc/hosts`.

### What a Mac does not show for Windows

- **Facts about the game.** A check that confirms how the game behaves, such as that it applies inputs through `handleButton` or calls `processCommands` once a step, confirms it for the platform it ran on. So does every check that a hook runs or that a member is read from the right place. Note a result with its platform in the page that the check names.
- **Timing.** How late the tick is heard and which **Tick offset** suits, how evenly frames arrive, how close `time_ms` is to real time, and whether anything stalls are the machine's and the system's own. A window that a sweep measures, in steps, is for that platform's build of the game.
- **Files.** What happens when a file is locked, read-only or in use, and how a package is replaced while the game runs.
- **Geode's own parts**: the safe-mode dialog, the crash window, and the folders.

What the cores compute is the same on both: the same code builds for both, and CI runs its tests on Linux and on macOS.

## Loading

- Engram loads without an error in Geode's mod list, with `geode.node-ids` and the Engram Installer installed.
- Entering and leaving a level with tracking off creates no file under `levels/`, and no `levels.json`.

## Buttons and panel

- The level page shows the **E** button in the left column, and the pause menu shows it in the left menu, without overlapping other buttons. With other mods that add buttons there, the menus still lay out.
- The button is gray on an untracked level and green on a tracked one. It is absent on platformer levels.
- The button changes color as soon as tracking is switched in the panel, on the level page and in the pause menu. After turning tracking on in the pause menu and leaving the level, the level page's button is green.
- On the level page, after the game has updated the level to a newer version (**Update** on a level you have an old copy of), the button still opens the panel for that level and an import reads its counts.
- With tracking off, the panel shows the title, the **Track this level** check box, and a short note. Nothing else.
- With tracking on, the panel shows the schedule selector, the recommendation, the totals line, the section table and four buttons. No text overlaps or leaves the panel, including with long reasons and with twenty or more sections.
- The section list scrolls with the mouse wheel and by dragging, and starts at the top.
- The schedule arrows change the schedule, the recommendation changes with it, and the choice is still there after restarting the game.
- **A choice that cannot be saved**: make `levels.json` in the mod's save folder read-only on Windows, or the save folder itself on a Mac (`chmod a-w`, and `chmod u+w` afterward), where a new file can replace a read-only one. Then switch tracking and change the schedule. Each shows a warning that the choice lasts until the game closes, and the warning fits on screen.
- **Tracked levels that cannot be understood**: with the game closed, copy `levels.json` elsewhere and replace its content with the text `x`. Start the game and open the panel of a level that was tracked, on its page and then in its pause menu. Both say that Engram could not understand `levels.json` and kept it as `levels.json.corrupt`, and the text stays inside the panel. The folder holds that file, and Geode's log names it. Turn tracking on: the panel shows the level's record as before. An untracked level still shows the message, until the game is restarted. Nothing of it shows during play.
- **Tracked levels that cannot be read** (on Windows): with the game closed, hold `levels.json` open with no sharing, as below. Start the game and open a level's panel: it says that Engram could not read `levels.json`. Turning tracking on warns that the choice could not be saved. After `$f.Close()` and a restart, the tracked levels are as they were.
- Closing the panel with Esc in the pause menu closes the panel only, not the pause menu.
- Buttons respond after the panel has rebuilt itself (toggle tracking twice, then use the arrows).
- The four button captions fit their buttons, including **History imported** and **Export session**.
- The **State** column reads New, Acquiring, Review or Maintenance.
- **A log that cannot be opened**: before entering a tracked level, hold its `attempts.jsonl` open with no sharing, then enter the level. In PowerShell: `$f = [System.IO.File]::Open("<path>", 'Open', 'ReadWrite', 'None')`. The panel shows a note that the log could not be opened, in place of the table, and nothing is recorded. The level page's panel shows the same note. After `$f.Close()`, turning tracking off and on brings the table back.
- **A write that fails**: while a tracked level is being played, lock the file's bytes from PowerShell: `$f = [System.IO.File]::Open("<path>", 'Open', 'Read', 'ReadWrite'); $f.Lock(0, [long]::MaxValue)`. Die a few times. Nothing stalls, and the totals line shows the deaths as **not saved** in red. After `$f.Unlock(0, [long]::MaxValue); $f.Close()`, later attempts are recorded, and the file holds no line for an attempt that was shown as not saved.
- **A log that cannot be read to its end**: on a level whose log already holds attempts, with the same lock held, switch tracking off and on in the pause menu. The panel shows the note that the log could not be opened, not an empty table, and **Import history** is not offered. After the lock is released, switching tracking off and on brings the table back with every attempt.
- **An import that cannot be written or read back**: on a level that has history to import and whose log holds attempts and no import, with the same lock held, select **Import history** in the pause menu. The message says the history could not be written, and the panel then shows the note that the log could not be opened. After the lock is released and tracking is switched off and on, the import succeeds and no record is in the file twice.

## Recording

For each case, check the last line of `attempts.jsonl`.

- **Normal mode from 0**: `mode` is `normal`, `start_pct` is 0, `end_pct` is the percent shown at death, and `outcome` is `died`.
- **Completion**: `outcome` is `completed` and `end_pct` is 100, in normal mode, in practice mode and from a start position.
- **Start position**: `mode` is `startpos`. `start_pct` and `start_x` are the same on every attempt from that start position.
- **Vanilla practice checkpoint**: `mode` is `practice`. After dying and respawning at the same checkpoint, `start_pct` and `start_x` repeat exactly.
- **Practice Checkpoint Permanence checkpoint**: the same, for a saved checkpoint, a checkpoint loaded in a later session, and a checkpoint PCP marks as degraded.
- **PCP Integrated Normal Mode**: switching to a checkpoint records the next attempt as `practice`; switching back out records the next one as `normal`.
- **Restart** (the restart key or button) after moving: one line with `outcome` `aborted`, ending where the player was.
- **Switching checkpoints** several times in a row, in the pause menu and while playing, with PCP and with a start position switcher: no line for a switch during which the player did not move.
- **Leaving the level** mid-attempt: one `aborted` line. Leaving while dead adds no line.
- **The level's version**: `level_version` is in the line of an attempt on an online level. On a level you have an old copy of and have tracked attempts on, note it, select **Update** on the level's page, and play an attempt: the number is higher, and the panel's totals name the earlier attempts as **on another version**, before that attempt too. Note what the lines of a main level and of a level made in the editor have, and whether the number changes there after an edit and after an upload.
- **A level made in the editor**: track one whose name has capitals, spaces and punctuation, and die once. The line is in `levels/editor-<slug>-<hash>/attempts.jsonl`, with the slug that [Formats](formats.md) describes, and the level is still tracked after restarting the game.
- **Leaving for the editor**: on a tracked level made in the editor, pause mid-attempt and select the edit button. The log gains one `aborted` line, ending where the player was.
- **Closing the game** mid-attempt on a tracked level, with the window's close button and with Alt+F4: the game closes without a crash report. An `aborted` line for the attempt may or may not be there.
- **A mod that respawns at once** (an instant-respawn or fast-reset mod): each death is still one line with `outcome` `died`, not `aborted`, and the attempt after it has `noclip` `false`. The same holds in dual mode when the second player is the one that is hit.
- **A mod that leaves the level on death**, if you use one: the last line is `died`, not `aborted`.
- **Dual mode**: one line per death, not two. A restart by hand in dual mode, after an earlier death in which the second player was the one hit, is `aborted`, not `died`.
- **Enabling practice mode mid-attempt**: the attempt in progress keeps `mode` `normal`; the next one is `practice`.
- **Time-based percent**: on a level whose percentage follows time, `start_pct` and `end_pct` match the percent the game shows.
- **Session**: all attempts of one visit share a `session`; leaving and re-entering the level gives a new one.
- **Turning tracking on in the pause menu**: the attempt in progress is not recorded; the next respawn is. Turning it off stops recording at once and drops the attempt in progress.
- **No hitching**: no visible stall at death or respawn, including on a level with several thousand recorded attempts.
- **A very long log**: on a level with two or more anchors besides the level start, copy `attempts.jsonl` and `clicks.jsonl` onto themselves, each as many times, until `attempts.jsonl` holds 50,000 lines or more, and select **Interleaved review**, and practice the level. Entering the level and opening its panel on the level page take no more than about a second longer than with tracking off: note the time and the size of `clicks.jsonl`. A respawn does not stall. Die three times from the anchor the label names: within a few more deaths the label names another anchor, and on pause it matches the recommendation at the top of the panel. Repeat with an instant-respawn mod. Then keep starting from the anchor the label names and restarting by hand without dying: within a minute or two a restart shows another anchor on the label. Opening the panel can take a moment.

## Click log

For each case, play on a tracked level and read the last lines of `levels/<level key>/clicks.jsonl`. [Formats](formats.md) gives the order of a click's values.

- **Practice and start position**: every attempt that adds a line to `attempts.jsonl` adds a line to `clicks.jsonl` with the same ID, also an attempt without any input.
- **Normal mode**: an attempt from 0% adds no line to `clicks.jsonl` with **Log clicks in normal mode** off, and one with it on.
- **Every input is there**: tap five times and hold once in an attempt. The line holds six presses and six releases, in order, with `button` 1 and `player` 1. This confirms that the game applies live inputs through `handleButton`.
- **Platformer buttons do not apply**: press the keys bound to left and right during an attempt, with and without Click Between Frames. No click with `button` 2 or 3 is logged. In a two-player level with two-player mode on, the second player's inputs have `player` 2.
- **The second player's key outside two-player dual mode**: in a level without two-player mode, play an attempt with a key bound to the second player's jump, the Up arrow unless it was rebound. Note whether the clicks have `player` 1 or 2, and write it into [Architecture](architecture.md#click-logging). Either way their `x` and `y` are where the player was, as with the first player's key. The same holds in a dual part of that level, and in a two-player level before its first dual portal. Repeat with Click Between Frames.
- **Flip 2-Player Controls**: in a dual part of a two-player level, with the game's **Flip 2-Player Controls** option on, note which player's `y` a click of each key has. The click log reads the second player's position for the second player's key there; write the result into [Architecture](architecture.md#click-logging).
- **Step**: for two clicks about a second apart at normal speed, note the difference of their `step` values. It shows whether the counter advances by 1 or by 2 per step of 1/240 second; write the result into [Architecture](architecture.md#click-logging).
- **Timestamp**: `time_ms` is a number for keyboard and mouse inputs, rises through the attempt, and is close to the attempt's elapsed real time at each click. If it is `null` for every click, the game's inputs do not carry Geode's input clock, and the page says so.
- **Position**: `x` and `pct` of a click made at a recognizable spot match where the player was. A jump made as late as possible before a spike has an `x` just before the spike's.
- **Song time**: in normal mode, compare `song_ms` of a click made on a clear beat with that beat's time in the song file, for a level without a song offset and for one with an offset. Past a time warp trigger the value is expected to drift.
- **x speed**: `speed` is about 311.6 at normal speed and changes at a speed portal. It is 0 only for a click in the first frames after a spawn or a pause.
- **A held button at a respawn**: hold the jump button through a death and the respawn in practice mode, then release. The new attempt's track starts with a press at the attempt's start and then has the release. The track of an attempt with the button up at the respawn starts with your first press, not with a release. On a Mac the game sent both as [Architecture](architecture.md#click-logging) says. A track that starts with a release at the attempt's start means that the game begins an attempt in another way on that platform: note it there.
- **Click Between Steps on**: clicks are logged the same way, and `step` values can differ by one from a run with it off.
- **Click Between Frames installed**: clicks are logged, with `time_ms` `null`.
- **No stall**: nothing hitches at a death or a respawn after a long attempt with several hundred clicks.
- **A click log that cannot be opened**: hold `clicks.jsonl` open with no sharing before entering the level. Attempts are still recorded in `attempts.jsonl`, and the Geode log names the click log.

## Click statistics

- The panel has a **Clicks** button beside the title on the level page, and in the pause menu in practice mode and from a start position. It switches the list to clicks and back with **Sections**.
- With no section at 20 passes with logged clicks, the list says that statistics show once a section has enough passes.
- After 20 passes of one section with logged clicks and some deaths in it, the list shows a row for each click a death is put down to, most deaths first: section, the click's number and kind, percent, deaths with their share, typical timing as early or late, and spread. The second line names what the deaths were.
- A click that takes 15% of the section's latest 50 deaths or more, with at least three of them, is marked as a killer click and its row is tinted.
- **The click that kills**: pass a section of ten clicks or more 20 times, and die there about ten times at one jump that you know to be the hard one. Its row is first in the list. Note how many killer clicks it has beside that one.
- **A press that comes too late**: run into the obstacle of a jump without pressing, a few times. The jump's row says **missing or too late** for them.
- **A mastered click**: once 50 deaths of the section have followed the last one at a click, the click has no row.
- **Two players**: in two-player mode, pass a section at least 20 times in which both players tap together. The section has click statistics, and the list has one row for each player's click and no second pattern for the order the two came in.
- The rows fit the list at every row count, the list scrolls, and long second lines shrink instead of leaving the panel.
- **Passes before click statistics show**, **Killer click: share of deaths** and **Killer click: deaths** change the list the next time the panel opens.
- The level export has `click_sections`, `ranked_clicks`, `cues`, `lab_timings` and `click_tracks`, and each click in `click_tracks` has `song_ms`. A pattern in `click_sections` has `shared_deaths`, and each of its links has `spread_gap` and `gap_samples`. Once a click is tagged in the lab, the export has `cue_tags`.
- **A second pattern**: on a section with two ways through, pass it at least three times each way and die a few times on each. The click list's rows for the second way say **pattern 2**, and a death from mistiming a click that only the second way has is counted in that click's row, not in a row of the first way.

## Cue helper

- In practice mode on a tracked level with a killer click, a thin vertical line stands in the level at the click: white for a press, orange for a release. It scrolls with the level, crosses the whole screen at any camera zoom, and is above the level's objects.
- A tick sounds as the player reaches the line. With the game at 60 FPS and at a high frame rate the tick is equally on time. **Tick offset** moves it earlier and later, and **Tick volume** changes its loudness. At the offset's two ends, -200 and 200, every cue still ticks.
- **A speed portal before a cue**: with a cue 1 to 3 blocks behind a speed portal, the tick sounds as the player reaches the line, at 60 FPS and at a high frame rate, and on macOS too. Note where it is off by ear.
- A death just before a line leaves its tick out: no tick sounds between a death and the respawn.
- With **Tick offset** at 200, a restart by hand just before a line leaves its tick out too, and so does a death there with a mod that respawns at once. The next attempt's ticks sound on time.
- With **Show a marker line at killer clicks** off there is no line, and with **Play a tick at killer clicks** off there is no tick.
- **Fading**: with the section's **Last 10** at 3 of 10 or lower, every attempt shows the cues. At 5 or 6 of 10, about every second attempt does. At 8 of 10 or higher, none does.
- The cues disappear on leaving practice mode and on switching to normal mode through PCP, without waiting for a respawn, and on turning tracking off in the pause menu once the game resumes.
- A cue is silent and its line stays put after the player has passed it; a respawn before the line ticks again.
- With **Show next anchor in practice mode** off, a click that becomes a killer click during the visit still gets its line at a later respawn, without opening the panel.
- **Closing the game after a tick**: in practice mode on a level with a cue, let a tick sound, then close the game with the window's close button while the level is open. The game closes without a crash report. The tick's sound is released with the level, and this shows that the game's mixer is still there then.

## Nothing changes the game

- With the mod on and tracking on, a level plays the same: same physics, same speed, same deaths. A recorded macro or a known frame-perfect input still works, with click logging on and with cues showing.
- In normal mode on a tracked level, nothing of Engram is on screen during play: no label, no marker line, and no tick sounds. The pause menu has Engram's **E** button and nothing else of Engram's, and its panel has no **Clicks** button and no **Seeds** button. The end screen shows nothing of Engram.
- From a start position without practice mode, the same holds during play and on the end screen. The panel has the **Clicks** button there, and no **Seeds** button.

## Practice label

- In practice mode on a tracked level, the label is in the bottom-left corner, readable, and clear of the practice buttons and other mods' labels.
- It says **go to** an anchor, and **stay at** it once the attempt starts from that anchor. Opening and closing the panel while far from the spawn point does not change which of the two it says.
- It disappears on leaving practice mode and on switching to normal mode through PCP, without waiting for a respawn.
- Turning tracking off in the pause menu removes it at once: it is gone behind the pause menu, before resuming. Turning tracking on shows it the same way, and changing the schedule rewrites it to match the panel's recommendation.
- It is absent with **Show next anchor in practice mode** off.

## Seeds

These checks need a tracked level whose random triggers decide something you can see soon after a place you can start from. Boobawamba deals one of 3,840 cases near its start. Where a check fails, send the lines the attempts added to `attempts.jsonl`, the level's `seeds.json`, and Geode's log.

- **The page**: the panel has a **Seeds** button beside the title on the level page, and in the pause menu in practice mode. The page has the three options, two lines about what is in effect and about the attempt, a note, the name box with **Save case**, and the saved cases. Nothing overlaps or leaves the panel, with a note of two lines and with a name of 24 characters. **Sections** and **Clicks** lead back, and the buttons respond after the panel has rebuilt.
- **The game's own**: with **Game's own**, attempts from one starting point in practice mode deal different cases, as without the mod. Each line has a `seed` and no `seed_from`: Engram reads the generator's state at every respawn in practice mode on a tracked level, with any option, so this is also the first check, on each platform, that reading it does no harm. Note whether the seeds of attempts from the level start change from one to the next, and whether those of respawns at a checkpoint do: the game's own seeding is not known from the bindings, and [Architecture](architecture.md#what-is-known-and-how) wants the result.
- **Keep seed**: pause while the case you want is on screen, and select **Keep seed**. The practice label ends in **kept seed**. Each of the next ten attempts from the same starting point deals that case, after deaths at different places and after a restart from the pause menu. Their lines have the same `seed` and `"seed_from":"kept"`. This is the check that a seed written after `resetLevel` returns decides the attempt. It is also the check that the write reaches the game's generator: on Windows the state is at a place the bindings name, and on a Mac the mod calls the game's own functions at the addresses the bindings name, which differ between Apple Silicon and Intel.
- **From a checkpoint**: the same from a practice checkpoint that stands before the random part, and from a start position with practice mode on.
- **Another starting point**: with a seed kept, move the checkpoint past a random trigger. The label still ends in **kept seed**, and the case from the new place need not be the one from the old.
- **New every attempt**: the cases vary from attempt to attempt, the lines have `"seed_from":"fresh"`, and no two have the same `seed`.
- **Back to the game's own seed**: with **Keep seed** on, die before the first random part, select **Game's own**, and die there twice more. The line of the next attempt that starts has another `seed` than the kept one and no `seed_from`, and the kept case does not go on.
- **Saved cases**: in an attempt with one case on screen, type a name and select **Save case**: the case is listed with the attempt's starting percent and seed. Save a second case from another attempt at the same place. **Use** on the first: the label ends in **case** and the name, and every attempt from that place deals the first case, with `"seed_from":"case"` and `"case"` in its line. **Use** on the second deals the second. **In use** goes back to the game's own.
- **A case keeps to its starting point**: with a case in use, respawn at a checkpoint elsewhere in the level. The label has no ending, and the line has no `seed_from`.
- **Across visits**: with a case in use, leave the level, restart the game, enter the level, turn practice mode on, and respawn at the same start position or saved checkpoint. The page shows the case in use, and the attempt deals the same case as before the restart. So does the first attempt of a visit that starts in practice mode, where a checkpoint mod makes one: the game spawns that attempt while the level loads, and whether it seeds it afterward is not known.
- **Leaving practice mode from the pause menu**: with a seed kept, and again with a saved case in use, pause in practice mode and select the pause menu's button for normal mode. The attempt that follows is in normal mode: its line has `"mode":"normal"` and no `seed`, the practice label is gone, the pause menu's panel has no **Seeds** button, and the level's random part varies again from attempt to attempt. On the level page, the **Seeds** page still shows the option, which says that it is for practice mode. Geode's log has the line "A fixed seed ends: the game has a new random seed" once for each time. Do this on Windows and on a Mac: the builds differ in which of the game's functions the button passes ([Architecture](architecture.md#leaving-practice-mode)). Without the line, neither hook saw the button, and the fixed seed was left in the generator: report it with the platform.
- **Leaving practice mode with the game's own key**: the same, with the game's key for practice mode in place of the pause menu, during play. The key is in the game's keybinding options. Geode's log has the same line.
- **Turning tracking off**: with a seed kept, turn tracking off in the pause menu's panel. Geode's log has the same line, the label is gone, and after resuming, the attempts in practice mode deal varying cases and add no line to `attempts.jsonl`.
- **A full restart stays in practice mode**: with a seed kept, select the pause menu's full restart. The level is still in practice mode, the label still ends in **kept seed**, and the attempt deals the kept case from the level start if that is where the seed was kept. The same after completing the level in practice mode and restarting from the end screen.
- **Normal mode is the game's**: with a seed kept, leave practice mode from the pause menu and play ten attempts in normal mode. The cases vary, the first one included, and no line has a `seed`. Do it three times over, and compare the first normal-mode attempt of each: they differ. Geode's log has the line of the check above each time practice mode or the level was left. The same with a start position and practice mode off, and with the level left in practice mode and entered again in normal mode.
- **Practice Checkpoint Permanence**: **Keep seed** and a saved case repeat their case from a checkpoint that PCP saved, also after the game was restarted and PCP loaded the checkpoint. After a switch to normal mode with Integrated Normal Mode, the attempts deal varying cases and their lines have no `seed`.
- **Statistics**: ten attempts on a kept seed or a saved case raise no count in the section table and none in the click list, and the totals line says **10 on a fixed seed**. An anchor still forms at a place only they started from. Attempts under **New every attempt** raise the counts.
- **Names**: the box takes no character outside the allowed ones and no more than 24. Typing a space in it neither resumes the game nor closes the panel. A name that is taken, also in other capitals, and a name of spaces alone are refused with a message. **Delete** asks first and removes the case, and deleting the case in use goes back to the game's own.
- **Without an attempt**: on the level page, **Keep seed** and **Save case** say to start an attempt in practice mode first, and **Game's own**, **New every attempt**, **Use** and **Delete** work.
- **Nothing else changes**: on a level without random triggers, a known frame-perfect input still works with a seed kept and with **New every attempt**.
- **A seeds file that cannot be understood**: with the game closed, replace the level's `seeds.json` with the text `x`. In the level, the page's note says that the file was kept as `seeds.json.corrupt`, the list is empty, and the folder holds `seeds.json.corrupt` with the `x`. Saving a case then writes a new `seeds.json`.
- **A seeds file that cannot be read**: before entering the level, hold its `seeds.json` open with no sharing, as for the attempt log in [Buttons and panel](#buttons-and-panel). The page's note says that the file could not be read, an option still takes effect for the visit, a warning says that the choice could not be saved, and the file is unchanged after `$f.Close()`.
- **Another mod's seed option**: with a bot's or a mod menu's seed option on together with **Keep seed**, note which of the two decides the case. Neither result is a failure of Engram's: the two do not add up, and the user guide says to turn one off.

## Anchors and statistics

- Three attempts from one start position or checkpoint create an anchor at its percent; the panel's section table gains a row.
- A practice checkpoint placed again within three blocks of an earlier one joins the same anchor. One placed ten blocks away becomes its own anchor after three attempts.
- **Anchors that go away**: an anchor made from a hand-placed practice checkpoint in one visit is gone from the table once the level has been played on four later days without starting from it. An anchor from a start position, or from a PCP checkpoint used in three visits, is still there. A long practice session that runs past midnight does not make a hand-placed checkpoint's anchor stay.
- **Saved checkpoints repeat exactly across visits**: for a PCP checkpoint loaded in a later visit, and for a start position, `start_pct` equals the value from the earlier visit to all four decimals. The lasting-anchor rule depends on this.
- **Hand-placed checkpoints seldom repeat**: in five or more visits, place a practice checkpoint by hand at about the same spot, die, and die once more after respawning at it. Compare the `start_pct` and `start_x` values of the attempts that started at the checkpoint. Note whether any two are equal, and whether the differences between them are multiples of one small step. The default of three visits for a lasting anchor assumes that two equal values turn up now and then and three almost never; report what you see in [Architecture](architecture.md).
- **Checkpoints the game places by itself**: with the game's automatic checkpoints on, compare the `start_pct` values they produce in two visits. If they repeat to all four decimals, their anchors become lasting like saved checkpoints; note the result in [Architecture](architecture.md).
- **A visit past midnight is one day**: play a tracked section in a visit that begins before midnight and goes on after it. In `attempts.jsonl`, the attempts carry the `tz` of the system clock, in minutes east of UTC. The section's **Cold** column gains no attempt after midnight, and it gains up to three with the first attempts of a visit after 5 in the morning. The core computes the day from `t` and `tz`; only the game shows that `tz` is the system's offset on Windows and on a Mac.
- Passing a section raises its **Last 10** count; dying in it adds an attempt without a pass.
- Five passes in ten attempts move a section from acquiring to review.

## Flags

- **Clean play** on several levels, including one with a time warp trigger, one at high FPS or with a physics or TPS bypass mod if you use one, one with the game's **Smooth Fix** on and a frame rate cap, and after alt-tabbing: no line has `speedhack` or `noclip` set, and the totals line shows no flagged attempts.
- **Time warp at a checkpoint**: place a practice checkpoint inside a part slowed or sped up by a time warp trigger and play several attempts from it. None has `speedhack` set. The speed monitor expects the game to announce the restored time warp through `PlayLayer::updateTimeWarp`.
- **Speedhack** from a mod menu: attempts are recorded with `speedhack` `true`.
- **Noclip** from a mod menu: attempts that pass through an obstacle are recorded with `noclip` `true`.
- **The game's ignore-damage option**: attempts are recorded with `noclip` `true`.
- With **Detect speedhacks from frame timing** off, no attempt is flagged for speed.

## Import

- On a level with Death Tracker data: **Import history** names Death Tracker, and afterward the log holds `attempt` lines with `source` `death-tracker`, `aggregate` lines, and one `import` line. The counts in the message match the file.
- With Death Tracker's save path changed in its settings, the import still finds the file.
- On a level without Death Tracker data: the import names Geometry Dash and writes `aggregate` lines with `source` `gd-native`.
- **An empty Death Tracker file**: with Death Tracker 3.1.4, whose files never hold the game's counts, on a level that you played before Death Tracker was installed, entered once with it and left without dying, the import names Geometry Dash too.
- **Completions in the game's own data**: on a level you have completed, compare the imported `0` to `100` aggregate's `count` with the number of completions you know of. This settles how the game stores completed runs; see [Formats](formats.md).
- **Import history** works from the pause menu while the level is being played and from the level page; each ends with the lines in the file. These are two write paths.
- **An import that did not finish**: after an import, close the game and delete the `import` line of `attempts.jsonl`. **Import history** is offered again, names the same source as before, and adds an `import` line and no record that is already in the file. On a level imported from Geometry Dash that has a Death Tracker file by then, the prompt still names Geometry Dash. On a level imported from Death Tracker, delete the line once more, rename Death Tracker's `general.dt` for the level, and import from the level page without entering the level: the import says that Death Tracker's file is missing and writes nothing.
- After an import the button reads **History imported** and does nothing. It stays that way after restarting the game.
- The result message's **OK** button responds, and afterward the panel behind it has rebuilt: the section list scrolls and the buttons respond.
- On a level with no history, **Import history** says so without asking first, and the button stays available.
- **Runs Engram has**: track a level for one visit with Death Tracker installed, turn tracking off, wait more than five minutes, play a few runs from 0% and from a start position, turn tracking on, and import. The runs of the first visit are skipped and the message says how many. The runs from when tracking was off are in the log.
- **A level's other pages**: on a level that is in a gauntlet and that Death Tracker has runs of from its gauntlet page and from its own page, one import brings in the runs of both. The same holds for a daily level.

## Export

- **Export level** and **Export session** each write a JSON file under `exports/<level key>/` and show its name in a notification that fits on screen. The files parse as JSON and carry `schema_version` 1. An export of the level with the very long log of [Recording](#recording) also finishes, and is about two and a half times the size of its `clicks.jsonl`.
- **Export session** from the pause menu exports the current visit; from the level page it exports the latest one.
- **Open folder** opens the mod's save folder in Explorer, or in Finder on a Mac.

## Settings

- Every setting appears in Geode's settings page with a readable name.
- Changing **Anchor merge distance**, **Attempts that make an anchor**, **Visits that keep an anchor** or **Days of play a new anchor stays** changes the anchors the panel shows the next time it opens.

## Lab

These checks need Engram Lab installed, a tracked level, practice mode, and **Click Between Steps** off. To see what a replay did, read its line in `clicks.jsonl` and the attempt's line in `attempts.jsonl`.

### Click Between Frames

Nothing of the lab's work with Click Between Frames has been run in the game. These checks need Click Between Frames 1.5.2 installed and in its normal mode: **Disable CBF**, **Click on Steps** and **Enable Physics Bypass** off. The first group proves or breaks the approach, so make those first, and stop at the first one that fails: the checks after it mean nothing until it holds.

Verification is the instrument. It compares where both players are after every step with the recorded run, for exact equality, so **Checking that the run repeats** followed by sweeps means two replays that were the recorded run to the last bit. Every replay of a sweep is compared the same way up to its moved click, and a replay that differs there shows in the panel as **Not trusted**.

**Does a run repeat?**

- **The hooks are on**: with Click Between Frames loaded, Geode's log has no line of the lab's that a hook could not be turned on or made, and the lab arms.
- **Inputs are recorded inside steps**: record a cube run of a few seconds with five or more clicks made on the ground, not in the first frame after the respawn, and start **Sweep every click**. The level plays itself twice exactly as you played it, the sweeps start, and the panel shows at least one window to a tenth of a millisecond, as in **Window 4.7 ms**. When every window is a whole number of steps wide, a multiple of 4.2 ms, no input was recorded inside a step: the lab's hooks do not see Click Between Frames' updates, and nothing below can pass.
- **The same run, several times**: let that sweep finish. No click's line says **Not trusted**. Every replay of a later click repeated the run up to that click, so this is the same run replayed identically as many times as the sweep has replays.
- **The clicks land where you made them**: in `clicks.jsonl`, the `x` of each click in the two unchanged replays equals its `x` in the recorded run, digit for digit.
- **Ship**: the same with a run through a ship part with ten or more presses and releases. This is the check of the ship's rotation, which on Windows goes through the game's function at `0x84c80`. On a Mac the game's own path is used, and the check is of that.
- **Wave**: the same with a run through a wave part with ten or more presses and releases.
- **Dual**: the same with a run through a dual part, cube and ship, with clicks while both players are on screen.
- **Other game modes**: the same in ball, UFO, robot, spider and swing, one run each, and a run with a click on an orb and one on a dash orb.
- **A buffered click**: the same with a cube run in which you press in the air before a landing and keep holding, so that the jump is buffered. The run repeats, and that click's window is a whole number of steps wide, a multiple of 4.2 ms.
- **Slopes and moving platforms**: the same with clicks made while the cube is on a slope, and on a platform that a move trigger moves.
- **Frame rates**: record at 60 FPS and sweep at 60, then do the same at 144, at 240 and at 360 or the highest your monitor has. Then record at one frame rate, change it in the pause menu before you start the sweep, and sweep at another. Each run repeats: a replay does not depend on the frame rate.
- **Speed and time warp**: the same with a run through a speed portal, and through a time warp trigger. In a part that a time warp speeds up, the early and the late time of a line add up to its **Window**.
- **Each kind of checkpoint**: the same from a start position in practice mode, from a vanilla practice checkpoint, and from a Practice Checkpoint Permanence checkpoint.
- **After a death with a click in it**: die on a step that you click in, let the game respawn you, play the part and sweep it. The run repeats. If it does not, and does after a respawn from the pause menu, note it in [The lab](lab.md#inputs-inside-a-step): Click Between Frames keeps its state of the last split step across the respawn.

When a run does not repeat, the panel says that the run did not replay the same way twice with its inputs inside steps. Note the game mode and what the run had in it. That, and whether the first or the second unchanged replay left the course, says where the lab's split differs from Click Between Frames'.

**Is the window right?**

- **A window finer than a step**: record a single cube jump over a spike with room on both sides and sweep it. The panel shows the window in milliseconds to a tenth, with **Window** and a time that is not a multiple of 4.2 ms, and the recommended timing is the window's middle.
- **The ends are real**: note the window. Then play the jump yourself many times, and compare with the earliest and the latest `x` of your passes in `clicks.jsonl` and the `x` of your deaths: no pass lies outside the lab's `low_x` to `high_x` in `lab.json` by more than an eighth of a step's travel, and no death that the jump caused lies inside. This is the one check of the lab's split against Click Between Frames itself where the click is moved: verification only proves the split for clicks where you made them.
- **Replays**: a sweep of one click takes at most seven replays more than the same sweep with **Click on Steps** on.
- **A chain**: **Sweep flagged clicks** on a section with a flagged chain gives each click a window in milliseconds, and the recommended timings are whole steps from where you clicked.
- **A click in the first frame**: respawn with the button up and press within the first frame, then sweep. That click's window is a whole number of steps wide, shown in milliseconds.
- **The second player's key**: in a level without two-player mode, record a single cube jump over a spike made with a key bound to the second player's jump, the Up arrow unless it was rebound, and sweep it. The window is in milliseconds to a tenth, as it is for the same jump made with the first player's key.
- **The comparison**: after a sweep, the Patterns view's Cue tags list shows the swept click's room from the sweep, and `lab.json` has the timing with `"grain": 0.125`.

**Settings**

- **Click on Steps**: with it on, a run repeats and the panel's windows are in steps, as without the mod.
- **Disable CBF**: the same.
- **Enable Physics Bypass**: with it on, **Arm** shows the notice **Turn off Enable Physics Bypass in Click Between Frames** and the lab stays disarmed, also with **Disable CBF** on. The panel says the same in a sentence. With it turned on while the lab is armed, starting a sweep says so and nothing is played back.
- **Click on Steps turned on between the run and the sweep**: record a run in the normal mode, pause, turn on **Click on Steps** in Geode's settings, and start a sweep. The panel says that an input of the run landed inside a step, and nothing is played back.
- **The game's Click Between Steps** with **Disable CBF** on, or without Click Between Frames: **Arm** shows the notice **Turn off Click Between Steps in the game's options** and the lab stays disarmed.
- **Without Click Between Frames**, and with it installed and disabled in Geode: the lab works as before, and windows are in steps.

**The player's inputs**

- **Taking over inside a step**: click during a replay. The lab stops, the label reads **Stopped: you took over**, your click acts as a click, and no button stays down after you let go.
- **Normal play is untouched**: with the lab installed and disarmed, and with it armed and only recording, play a level with Click Between Frames on. It plays as it does without the lab installed: the lab's hooks only watch.
- **Playback attempts**: every attempt of a sweep has `playback` in `attempts.jsonl`, also one whose first input the lab applied inside the first step.

### Arming

- Engram Lab loads without an error in Geode's mod list. Without Engram installed, Geode reports the missing dependency and the lab does not load.
- In practice mode the pause menu shows the pink **L** button in the left menu, beside Engram's. The button opens the lab's panel, which says that the lab is disarmed.
- **Text stays in its box**: with nothing recorded, the panel's instructions wrap inside the dark list area. With a recorded run that has a click and in which Engram flags none, **Sweep flagged clicks** says so on two lines inside the dark box at the top, under the gold line.
- **Arm** arms the lab. After resuming, the label **Lab armed** is at the top of the screen in orange, clear of the progress bar, with **Recording starts at the next respawn** under it, and after a respawn **Recording this run**.
- The **Arm or disarm the lab** key, once set in Geode's settings, arms and disarms the lab while playing and while paused. The label appears and disappears with it.
- **Disarm** removes the label at once. Leaving the level and entering it again starts disarmed.
- With Engram and Engram Lab from different releases, arming shows a notice that the two are from different releases, which fits on screen, and the lab stays disarmed.
- **A platformer level** in practice mode: the pause menu has no **L** button, the key does nothing, and no label shows.

### Normal mode

- In normal mode the pause menu has no **L** button, the key does nothing, and no label shows, during play and on the end screen.
- From a start position without practice mode the same holds.
- **Leaving practice mode while armed**: arm the lab, then turn practice mode off in the pause menu. The label is gone when the game resumes, and nothing is played back.
- **Leaving practice mode while playback holds a button**, on Windows and on a Mac: record a run with a hold of a second or more, start a sweep, pause while a replay is holding the button, and turn practice mode off with the pause menu's button. The level restarts in normal mode without the label, and the icon does not jump or fly by itself. In `clicks.jsonl`, the line of the replay that was paused ends with a release, which the lab made before practice mode ended. A line that ends with the press means that neither `PauseLayer::onNormalMode` nor `PlayLayer::togglePracticeMode` reached the lab's hook: note the platform in [The lab](lab.md#when-the-lab-may-act).
- **The game's practice mode key while playback holds a button**, on Windows and on a Mac: the same, but turn practice mode off with the game's own key for it while the replay is holding, without pausing. The key is in the game's keybinding options. The result is the same.
- **Practice Checkpoint Permanence, Integrated Normal Mode**: start a sweep, and while a replay is running switch to normal mode with PCP's key. Playback stops at once, the label disappears, no button stays held, and the attempt that follows in normal mode is the player's alone: its line in `attempts.jsonl` has no `playback`, and its line in `clicks.jsonl`, with **Log clicks in normal mode** on, holds only inputs you made. This confirms that PCP leaves practice mode through `PlayLayer::togglePracticeMode`.

### Steps and recording

- **One call a step**: arm the lab, record a run with one click, and sweep every click. In `clicks.jsonl`, compare the `step` of a click moved one step later with the `step` of the same click in the recorded run. A difference of one unit of the game's step counter for each step moved confirms that `processCommands` runs once for each step. Note the result in [The lab](lab.md#steps).
- **Verification passes**: on a level without random triggers, record a run of a few seconds with several clicks from a checkpoint and sweep every click. The label reads **Lab playing back** in red with **Checking that the run repeats**, the level plays itself twice exactly as you played it, and the sweeps start. Note whether two or three unchanged replays ran: three means that the game applies inputs after `processCommands`, and the page says which.
- The same from a start position in practice mode, from a vanilla practice checkpoint, and from a Practice Checkpoint Permanence checkpoint, also one loaded in a later session and one PCP marks as degraded. For each, note in [The lab](lab.md#verification) whether the run repeats.
- **A run that cannot repeat**: with a mod that changes the physics rate during play, or with another checkpoint behavior that does not restore a run, start a sweep. The lab stops after the unchanged replays, pauses the game, and its panel says that the run did not replay the same way twice. Without such a mod, skip it.
- **Click Between Steps on**: **Arm** shows a notice that names the option, and the lab stays disarmed.
- **A button held at the respawn**: in a part where it matters whether the button is down at once, as in a ship, hold the jump button through the respawn, let go after about half a second, click once more, and pause. Let go of everything and select **Sweep every click**. The level plays itself with the button down from the start, and the panel lists the release first and no press at the run's start. Repeat from a checkpoint inside a dash orb's dash, holding through the respawn: the lab is expected to say that the run did not replay the same way. Note in [The lab](lab.md#the-games-first-input) what it does.
- **A press in the first frame**: press the jump button as nearly as you can with the respawn, but not before it, and sweep every click. The unchanged replays repeat the run.
- **An untracked level**: the panel says that Engram's click log does not match the recorded run.
- **Armed in the middle of an attempt, or after a death**: starting a sweep says that no run is recorded yet.
- **Dual mode**: a recorded run through a dual portal repeats.
- **No phantom inputs**: during a replay that you do not touch, the lab never stops with **Stopped: you took over**. This confirms that the game calls `handleButton` for inputs only, apart from its own first input of an attempt, which comes before the replay's.

### Sweeps

- **A known window**: record a single jump over a spike with room on both sides and sweep it. The window in the panel fits what the level allows, the recommended shift is its middle, and both ends are closed.
- **Sweep flagged clicks** on a run through a section with a killer click sweeps that click, and on a section with a flagged chain sweeps the chain's clicks together. Without a flagged click in the run, the panel says so.
- While replays run, the label counts them: **Sweep 1 of 3, replay 5**.
- A replay that dies respawns in the game's own time, and the next replay starts from the same checkpoint.
- When the sweeps are done, the game pauses, the label reads **Done. The results are in the lab's panel**, and the panel lists each click with its window in steps and in milliseconds.
- **A click right after the respawn**: record a run with a click made at once after the respawn, in a part with nothing to hit, and sweep it. The line reads **or more** on both sides and **best as recorded**.
- **The last step counts**: record a run that ends a moment before a spike that your last click clears, and sweep that click. A shift that hits the spike just after the recording's end may pass, and one that hits it within the recording does not: no window reaches a shift whose replay you saw die.
- **Stop** in the panel ends the replays and leaves the lab armed. **Disarm** ends them and removes the label.
- **Pausing during a replay**: pause in the middle of a replay, wait a few seconds, and resume. The replay goes on where it was, and the sweep ends with the same windows as one you did not pause. Note it in [The lab](lab.md#trust) if the lab stops or the replay counts as not trusted.
- **Taking over**: press the jump button during a replay. The lab stops, the label reads **Stopped: you took over**, your press acts as a press, and no button stays down after you let go.
- **Taking over during a hold**: record a run with a hold of a second or more, start a sweep, and press the jump button while a replay is holding. In `clicks.jsonl`, the replay's line has the lab's press, then a release at the `x` of your press, then your press. This confirms that the lab's hook on `handleButton` runs ahead of Engram's.
- **Taking over at the respawn**: hold the jump button down from just before a replay's respawn. The attempt that follows is yours: its line in `attempts.jsonl` has no `playback`.
- **Restarting during a replay** with the restart key stops the lab, and no button stays down in the attempt that follows.
- **The level's end**: record a run that ends shortly before the end of a short level, and sweep its last click late enough that a replay finishes the level. The lab stops, the label reads **Stopped: a replay reached the level's end**, the game's own end screen shows, and nothing restarts. This confirms `m_levelEndAnimationStarted` and `m_hasCompletedLevel`.
- **After the level's end**: finish a level in practice mode, restart it from the end screen, arm the lab, record a run and sweep it. The sweep runs, and the lab does not stop with **Stopped: a replay reached the level's end**. This confirms that a restart clears both members.
- **Automatic checkpoints** on, with one placed during the recorded run: the lab stops and says that a replay did not respawn where the recording began.
- No stall at a respawn between replays, and no visible slowdown while armed.

### Noclip

Record each run through a jump over a single spike, and sweep the jump. A shift that touches the spike must never pass.

- **Ignore Damage on before arming**: **Arm** shows the notice **Turn off Ignore Damage in the game's options** and the lab stays disarmed. Turned on between the run and the sweep, starting the sweep says the same.
- **Ignore Damage on during a sweep**: pause a replay, turn it on, and resume. The lab stops with **Stopped: noclip is on** and pauses the game.
- **Mega Hack's noclip during a sweep**: turn it on while a replay runs, and turn on nothing else. The first replay that touches the spike stops the lab with **Stopped: noclip is on**, and `lab.json` gets no timing. Then do it with noclip on from before the run: the run touches nothing, so the sweep starts, and stops in the same way. Then touch the spike in the run itself: starting the sweep says that noclip was on in the run. Do it with Mega Hack's noclip for both players, for one player only, and with any option it has that limits or counts noclip deaths. Repeat with any other mod menu you use.
- **If a replay goes through the spike and the lab goes on**, look at that replay's line in `attempts.jsonl`. With `"noclip":true`, Engram saw the hit and the lab's hook on `PlayLayer::destroyPlayer` did not, so another hook runs ahead of it. With `false`, either the mod keeps the game from calling the function, or the spike was the first object to hit the player in the attempt, which Engram forgives and the lab does not: put a second spike right behind the first and sweep again. Note the mod, its version and which it was in [The lab](lab.md#trust).
- **Clean runs are never refused**: without noclip, a sweep of 50 replays or more, also through slopes, orbs, portals and a dual part, never stops with **Stopped: noclip is on**, and no recorded run is refused for it. If one is, the game itself hits the player with an object that is not its anti-cheat spike.
- **Releases after a death**: in `clicks.jsonl`, the line of a replay that died while holding ends with a release. The lab's hook on `PlayLayer::destroyPlayer` then runs inside Engram's.

### Random levels and cases

These checks need a tracked level whose random triggers decide something soon after a place you can start from, such as Boobawamba. Where one fails, send the level's `attempts.jsonl`, `lab.json` and `seeds.json`, Geode's log, and what the lab's panel says.

- **Replays meet your case**: with Engram's **Game's own**, arm, respawn before the random part, play through it, and sweep a click that comes before it and one that comes after. Every replay deals the case of your run, and the lab finishes. The replays' lines in `attempts.jsonl` have your run's `seed`, `"seed_from":"lab"` and `"playback":true`. This confirms that the hold is there for the first replay as well as for the last.
- **Your seed option does not matter**: the same with **New every attempt**, and with a saved case: record a run on **Game's own**, pause, put a case with another seed in use, then sweep. After the sweep, the next respawn is on your own option again.
- **After the sweep**: with **Game's own**, the first respawn after a finished sweep has a new `seed`, and so has the first after a sweep that you stop by clicking. The case of the run does not go on.
- **For this case only**: the results say **Sent to Engram for this case only**, `lab.json` has them under `case_timings` with the run's seed, and the cue helper does not move to them. On a level without random triggers and with **Game's own**, the results say **Sent to Engram**. If they say **for this case only** there, something else than a random trigger was taken for a pick: note the level.
- **A second sweep**: on a level without random triggers, resume after a finished sweep, play on, and sweep again. The results say **Sent to Engram**, not **for this case only**.
- **Random delays**: on a level with a spawn trigger that has a range for its delay, sweep a run through it with **Game's own**. The results say **for this case only**. If the lab stops with **Stopped: the level itself changed**, the delay does not come from the seed: note it.
- **From a start position**: on a level with random triggers before a start position, start from it in practice mode without a checkpoint and sweep. Note whether any replay shows another layout than your run had.
- **Another layout is noticed**: turn on the seed option of a bot or a mod menu that sets a new seed at every attempt, if you have one, and sweep a run through the random part. The lab stops with **Stopped: the level itself changed** or **Stopped: a replay lost the run's seed**, and nothing is sent. This is the check that the hook on random triggers runs. Without such a mod, skip it and say so.
- **A level with its own randomness**: record a run on a level like Limbo from before its random part to after it, with **Sweep every click**. Note whether the lab stops, and whether replays that show another layout were counted: the lab does not promise either for a layout that is chosen after the moved click.
- **Sweep flagged clicks on a case**: with a saved case in use and 20 passes of a section on it, the clicks that are swept are those that your attempts on the case die at.
- **Patterns of a case**: with a saved case, the Patterns view has the button **All cases**. It goes through the saved cases and back, the title names the case, long names fit their button, and no button lies over another or over the arrows. **Use case** puts the case in use, says from where, and goes away. Engram's **Seeds** page then shows the case in use. On a level without a saved case, neither button is there.
- **Nothing outside practice mode**: with the lab armed in practice mode, switch to normal mode and play the random part ten times. The cases vary, and no line has a `seed`.
- **Frame rate**: on a level with many triggers, armed and not armed feel the same.

### Engram

- Every replay's line in `attempts.jsonl` has `playback` `true`. The attempt you play after the sweeps has none.
- After a sweep, the section's pass counts, **Last 10**, mastery state and click statistics in Engram's panel are the same as before it. The totals show the same number of attempts as before and name the replays apart, as **lab replays**.
- After a trusted sweep, `levels/<level key>/lab.json` holds a timing for each swept click, the result in the lab's panel says **Sent to Engram**, the click's row in Engram's click list says **cue from the lab**, and the cue helper's line stands at the recommended timing instead of the center of your own.
- **A run paused inside the section**: from a checkpoint or start position that is an anchor, record a run past a killer click and pause before the next anchor, with the click made a little earlier or later than you usually do. After the sweep, the click's row says **cue from the lab** all the same, its entry in `lab.json` has `anchor_pct`, `place` and `first_x`, and `place` is the click's number in the list less one. In `attempts.jsonl` the recorded run's `outcome` is `aborted`.
- **Presses close together**: in a ship part with a press every few blocks, sweep every click of a run that starts at an anchor, and sweep them again from another run. `lab.json` has one entry for each click with its own `place`, not one for a few of them, and the second sweep replaced the entries of the clicks made within 10 units of the first run's.
- **A run that begins inside a section**: record from a new checkpoint that is not an anchor yet, and sweep. The entries have no `anchor_pct`, `place` and `first_x` for the clicks before the next anchor.
- A sweep with an untrusted replay shows **Not trusted** in the lab's panel and adds nothing to `lab.json`.
- **A timing Engram cannot save**: put a folder named `lab.json` where the level's `lab.json` belongs and sweep a click. A notice says that Engram could not save the lab's timings, and the result in the lab's panel says **Engram did not save it**.

### Patterns

These checks need a tracked level with a section that has click statistics and that you have passed in two ways: for example one jump, and two short jumps in its place. [The lab](lab.md#comparing-click-patterns) says what each line means.

- The lab's panel has a **Patterns** button beside the title. It switches the panel to the patterns and back with **Sweeps**. Neither needs the lab armed, and opening Patterns starts no replay.
- **Nothing to compare**: on a level where no section has two patterns, the Patterns view says that no section has two click patterns yet. On an untracked level it says that Engram has no click statistics for the level.
- **Two patterns**: the top line names the section's percent range and the verdict, the sentence under it gives the reason, and the list has a row for each pattern: its passes out of its latest attempts, its estimate, its number of clicks, its presses a second, and its hardest click with room and spread. Rows and the note under a row stay inside the panel, long lines shrink or wrap, and the list scrolls.
- **Too early to tell**: with a second pattern that has only a few attempts, the verdict is **Too early to tell**, and the note under that pattern says about how many more attempts would be enough to judge by.
- **Real results win**: play both patterns for 30 attempts or more each, with one passing clearly more often. The verdict names that pattern, **(confident)**, and the reason gives both pass rates. With 30 attempts or more on each and about the same pass rate, the verdict begins with **Close call**, whatever the two estimates are.
- **A close call broken by the estimate**: where the two patterns pass as often and one has clearly fewer clicks or is much slower, the verdict is **Close call, slightly for** that pattern, and the reason says that you pass both about as often and names what it has. The reason's lines stay inside the panel at the top. Where the estimate is for the pattern you pass a little less, the verdict is **Close call** alone.
- **A fair comparison**: with one pattern played for hundreds of attempts and a second for about 50, where the first passes clearly more often now and passed no more often in its own first 50 attempts than the second does, the verdict is **Too early to tell**. The reason says that the first is ahead now and was not clearly ahead after as little practice as the second has had, and the note asks for more attempts on the second. With fewer than 10 attempts on the second pattern, the reason gives the attempts each pattern has and says nothing about practice.
- **A newer pattern that is ahead**: with the same two patterns and the second passing clearly more often than the first does now, the verdict names the second, whatever the first did in its early attempts.
- **A pattern passed only once or twice** is listed as **New pattern 1**, with **passed 2 times** in place of a pass rate and a note that suggests playing it or sweeping it. The verdict against it is **Too early to tell**, however good or bad its estimate is. Once every click of its part has a sweep, the reason also says what the estimate finds.
- **A sweep changes the estimate**: note a new pattern's estimate, record a run on it, run **Sweep every click**, respawn once so that the timings reach Engram, and open Patterns again. The swept clicks' room in the Cue tags view is from the sweep, the estimate has changed, and the view no longer suggests that sweep, also when you paused the recorded run before the section's end. A click whose window reached as far as the lab looked says **or more** after its room.
- **Patterns played one after the other**: play one pattern for 30 attempts or more, then only the other for 30, passing the second clearly more often. The verdict is **(leaning)**, and the note says that you played the second later and asks for about 10 more attempts on the first, in turns with the second. After 10 on each in turns the note no longer asks for them, and the verdict turns **(confident)** once the second is clearly ahead in those turns too.
- **The arrows** at the bottom step through the sections that have two patterns or more, and are absent when only one section has.
- **Cue tags** opens the list of the clicks that the patterns do not share, one row for each, with the first row highlighted. The arrows move the highlight, and the list scrolls to keep it in view. **Back** and the **Cue** button stand between the arrows and touch neither. The button reads **Cue: not set** and gives the highlighted click the next tag at each press: visual, audio, none, and not set again. The row's second line shows the tag.
- **The highlight follows the click**: on a section with two patterns where a tag changes the verdict or the order of the patterns, the highlight is still on the click that was tagged, and the next press of **Cue** changes the same click. On a section with three patterns or more, a tag can change which clicks are listed. The highlight is then on the tagged click if it is still listed, and on the first row if not.
- **Three patterns**: on a section with three patterns or more, where one is clearly the worst and the other two pass as often with 10 to 29 attempts each, the verdict is **Too early to tell** and names no pattern. Each note under a row stays inside its row at any length, and the rows below it move down.
- **A tag is kept**: tag a click, leave the level, enter it again and open Cue tags. The tag is there, and `levels/<level key>/lab.json` has it under `cue_tags`. A tag set back to not set has no entry in the file.
- **A lab file that cannot be understood**: with the game closed, copy a level's `lab.json` elsewhere and replace its content with the text `x`. Enter the level: Geode's log names `lab.json`, the folder holds `lab.json.corrupt` with the `x`, and Cue tags shows no tag. Tag a click: a new `lab.json` holds that tag. With the game closed, put the copy back: its tags and timings are there again.
- **A lab file that cannot be read** (on Windows): before entering a level, hold its `lab.json` open with no sharing, as for the attempt log in [Buttons and panel](#buttons-and-panel). Enter the level, run `$f.Close()`, and tag a click. A notice says that the tag could not be saved, and `lab.json` is unchanged. After leaving the level and entering it again, its tags are there.
- **A tag after more passes**: tag a click of a pattern with few passes, pass the section with that pattern several more times, and open Cue tags again. The click still has its tag, four presses of **Cue** bring it back to **Cue: not set**, and `lab.json` then has no entry for it.
- **A tag on a click two patterns have in common**: on a section with three patterns where two of them have a click in common that the third does not, tag that click in one of the two. Its row in the other shows the same tag, and `lab.json` has one entry for it, with `anchor_pct`, `place`, `low_x`, `high_x`, `first_low_x` and `first_high_x`. `anchor_pct` is the percent the section starts at, which the Cue tags view's top line shows to a tenth.
- **Tags on neighboring clicks**: in a ship part where the same two presses are made anywhere over a stretch, so that their ranges overlap, tag the first press visual and the second audio. Each row keeps its own tag, and taking the second one's tag away leaves the first one's. Tag the second again, pass the section several more times with the presses in other places, and open Cue tags again: each press still has its own tag.
- **A tag after a new anchor**: in a section with a jump and then a ship part where two presses are made anywhere over a stretch, tag both presses. Place a practice checkpoint between the jump and the ship part, further from the section's start than **Anchor merge distance (blocks)**, and start from it until the checkpoint is an anchor. In the section that starts there, both presses read **Cue: not set**, no other click of the ship part shows a tag, and tagging a press again keeps the tag. `lab.json` still has the first two entries, and the new one has the checkpoint's percent as `anchor_pct`.
- **A tag in a ship part after a checkpoint one press on**: the second checkpoint of this check has to be further from the first than **Anchor merge distance (blocks)**. At the default of 3 blocks, one press on is that far only when the presses come slower than 2.8, 3.5, 4.3, 5.2 and 6.4 a second at half, normal, double, triple and quadruple speed. So set the merge distance to 0.5 before the first step and back to 3 after the last, or leave it and place the second checkpoint more than 3 blocks on, which is two or three presses on at most rates. Each of the two sections needs click statistics before the Patterns view has it: 20 passes at the default of **Passes before click statistics show**, made in two ways. In a ship part where the presses are made anywhere over a stretch, so that their ranges overlap, open Cue tags for a section that starts at a checkpoint before the part or in it, tag a press, and note its entry in `lab.json`. The list has only the clicks that the patterns on show do not share, so only those can be tagged and checked. Place the second checkpoint after a press of the section and before the tagged press, and play from it until the Patterns view has a section that starts at its percent. Open Cue tags for that section: every row reads **Cue: not set**, and `lab.json` is unchanged. Tag a press there: `lab.json` has a second entry, with the second checkpoint's percent as `anchor_pct`, and the first entry is as it was. That last step is the proof. The rows that read **Cue: not set** are weaker evidence: with the second checkpoint far enough on, the first clicks of the two sections are apart, and the rows read the same whatever anchor the tag holds.
- **A checkpoint within the merge distance** is the same anchor, and what it shows is no failure of the check before this one. With the merge distance at 3 and a second checkpoint one press on and less than 3 blocks from the first, the Patterns view has one section for the two checkpoints, which starts at the one with more attempts: the runs from the second are a pattern of it that begins one press later. A row of that pattern can show the tag of the press before it, and changing the tag there changes it on both. Two checkpoints up to 6 blocks apart are one anchor in the same way when a start that is used more than either lies between them, within 3 blocks of each. The check before this one ends in this state when its two checkpoints are less than 3 blocks apart and the merge distance is back at 3. [What the comparison cannot know](lab.md#what-the-comparison-cannot-know) says why.
- **A tag after the anchor moves**: tag a click of a section that starts at a practice checkpoint. On a later visit, place the checkpoint again a block earlier or later, within **Anchor merge distance (blocks)** and with no click between the two places, and make more attempts from it than from the first one. The level export's `anchors` has the anchor at the new checkpoint's `pct`. The click still has its tag, and the `anchor_pct` in `lab.json` is the first checkpoint's until the click is tagged again, which puts the new one's in its place.
- **A tag does not wait**: on a level of two minutes or more with click statistics, opening Patterns can take a moment, and each press of **Cue** after that changes the tag without a pause.
- **A tag moves a thin estimate only**: tagging a click of a new pattern that has a sweep or a marked range changes that pattern's estimate in the Patterns view. Tagging a click with 20 samples or more changes it by a point or two at most.
- **The beat hint**: on a level whose clicks follow its song, an untagged click's second line reads **On the beat your clicks keep: try an audio cue.** for clicks on the beat and **Cue: not set.** for clicks off it. On a level with no steady rhythm no click has the hint.
- **Strain settings**: with **Strain penalty (%)** at 0, a fast pattern's estimate rises to what its room alone gives. Raising **Comfortable presses a second** above the pattern's rate does the same. Both take effect the next time Patterns opens.
- **Versions**: with Engram and Engram Lab from different releases, the Patterns view says that the two are not from the same release and has no **Cue tags** button.
- **Nothing during play**: with the panel closed, nothing of the comparison is on screen, and the lab's indicator shows only while the lab is armed.
- **Normal mode**: the pause menu has no **L** button, so there is no way to the Patterns view. `lab.json` does not change during play in normal mode.

## Installer

These need published releases to read: at least one of each mod, released in the order installer, Engram, lab. To see an update offered, install packages with lower versions than the newest releases, for example a test build made before the versions were raised. A test build's packages require each other, so install the three of one build together.

### Loading and the button

- With only `thelunchtrae.engram-installer.geode` in `geode/mods`, and no `geode.node-ids`, the installer loads without an error in Geode's mod list.
- The main menu shows the round **E** button in the bottom row, also without `geode.node-ids` installed. The row still lays out, also with other mods that add buttons to it.
- The button opens the list. The list shows a row for Engram, the installer and Engram Lab, each with its installed version or **Not installed**. The name and the buttons share the upper line of a row, and the status has the lower line to itself. No text overlaps or leaves the window, also with a long status such as a failure. The window fits on screen, also in a 4:3 window.
- In a level, in the pause menu and on the level page, the installer adds nothing.

### Engram requires the installer

- With Engram's package in `geode/mods` and no package of the installer, Engram does not load: its button is not on the level page. The main menu shows Geode's notification that there were errors, and Geode's mod list shows Engram with a problem titled **Missing dependencies** that asks to install a mod to use Engram. The row below that text shows an error in place of the installer, because Geode's server does not have it. With the lab installed too, the lab has a problem with the same title that asks to enable Engram.
- After putting the installer's package in the folder and restarting, Engram and the lab load, and Geode reports no problem.
- **Disable** on Geode's page for the installer names Engram as a mod that will fail to load, and asks first. It does not name the lab. After **Yes** and a restart, Engram does not load, and its problem asks to enable the installer. After enabling it there and restarting, Engram loads.
- With an installer older than Engram requires, Engram does not load and its problem asks to update the installer. The installer itself loads, its list offers its own update, and after **Update** and a restart Engram loads.
- With the installer's package replaced by a file that is not a package, such as an empty file with the same name, neither the installer nor Engram loads. After replacing the file with the installer's package from the latest release and restarting, both load.

### First install

- With Engram not installed, the main menu asks within a few seconds whether to install it, naming Engram and its newest version. The question fits on screen.
- **Install** opens the list. Engram's row counts up a download percentage, then says that the version is installed and asks for a restart. **Restart** appears.
- `geode/mods` then holds `thelunchtrae.engram.geode`, and no file whose name ends in `.part` or `.old`.
- **Restart** restarts the game. Engram is in Geode's mod list at the version that was offered, and works.
- Starting the game and entering a level before the answer arrives shows no question in the level. The question appears on the main menu after leaving the level.
- With an installer older than the newest Engram requires: the question lists Engram and the installer's update together, and after **Install** and a restart both are at the new versions and Engram loads.

### Updates

- With an older Engram installed, the main menu offers the newer version and names the installed one. After **Install** and a restart, Geode's mod list shows the newer version.
- With an older installer installed, the installer is offered the same way. After a restart, Geode's mod list shows the newer installer, and it still works.
- With both offered at once, the question lists both, and the list downloads one after the other.
- With everything up to date, the main menu asks nothing, and the list shows each version as installed with no **Update** button.
- Closing the list during a download and opening it again shows the download still running or finished.
- Pressing **Update** twice as fast as the mouse allows starts one download. No warning that nothing was installed appears.

### Sets

Use a release of Engram that requires a newer installer than the one installed, or a release of the lab that requires a newer Engram.

- **Update** in the row of the mod that requires the other one asks first. The question lists both changes, each with the version it replaces, and fits on screen. **Cancel** changes nothing.
- After **Install**, both rows show where they are: waiting to download, a percentage, then downloaded and waiting for the rest. Until the set has ended, a row has no button but **i**. Then both rows say that the version is installed and ask for a restart.
- After a restart, Geode's mod list shows both new versions and reports no problem.
- **Update** in the row of a mod that nothing else has to change with installs it without asking first.
- **A failure in the middle**: cut the connection while the second package downloads. Both rows say that the version could not be installed, one with the reason and the other naming the package that failed. The packages in `geode/mods` are the ones from before, with unchanged dates, and the folder has no `.part` or `.old` file. With the connection back, **Try again** asks first again and installs both.
- **A package that cannot be replaced**: hold the second mod's package in `geode/mods` open in a program that keeps Windows from replacing it, then install the set. Both rows say that the version could not be installed, and that a package in the mods folder could not be replaced. Both packages in `geode/mods` are the ones from before, and the folder has no `.part` or `.old` file. After closing the program, **Try again** installs both.
- **A version that does not fit**: with a Geode or a Geometry Dash older than the newest release of a mod is made for, and an earlier release that fits, select **Update** in the mod's row. The row says that the version is made for another version of the game or of Geode and that the earlier one is available, and the button installs that one. After a restart of the game, the row still offers the earlier one. The version that does not fit is still under **Versions**.
- **An uninstall in the middle**: select **Uninstall** on Geode's page for one of the two mods while the set downloads. The row of the uninstalled mod says that it was uninstalled while it downloaded, and the other row says that nothing was installed. `geode/mods` holds no package of the uninstalled mod and the unchanged package of the other.

### Going back

Use a mod with two or more releases.

- A row has a **Versions** button when the mod has a version to install other than the one its other button installs. A mod with nothing else published has none.
- **Versions** opens the mod's versions on top of the list: newest first, each named **Release** or **Beta**, without the installed version. An earlier version has **Go back**, a later one **Update**, and a mod that is not installed has **Install**. With more than five versions, **Older** and **Newer** turn the pages, and the page number is right.
- **Go back** asks first. The question names the mod, the version it goes back from and to, and warns that an earlier version may not read everything a newer one saved. After **Install**, the list of versions closes and the list shows the download.
- After a restart, Geode's mod list shows the earlier version. The main menu does not ask about the version that was left, also after another restart. The installer's list still offers it with **Update**.
- **Go back** once more, to a version before that one: after a restart, the main menu still does not ask about the newest version.
- With **Install betas** off and a mod on a beta: **Go back** to its latest release, restart, and **Go back** to the release before it. After a restart, the main menu does not ask about the latest release. After turning **Install betas** on and another restart, it does not ask about the beta that was left either, and asks once the next beta set is published.
- After a newer release than the one that was left is published, the main menu asks again.
- With a lab installed that requires the newer Engram: **Go back** on an earlier Engram lists both mods in its question, and after a restart both are at the earlier versions and load.
- With a lab installed that requires the newer Engram and has no earlier release: **Go back** on an earlier Engram shows a message that the lab has no earlier version that works and says to uninstall the lab first. Nothing is downloaded.
- **Go back** in the installer's own versions, to a release that the installed Engram still works with, replaces the installer's package while it runs. After a restart, Geode's mod list shows the earlier installer, the button is on the main menu, and Engram loads.
- **Go back** in the installer's own versions, to a release older than the installed Engram requires, lists Engram in its question too, and after a restart both are at earlier versions and load.
- After going back with Engram, the levels that were tracked are still tracked, and their attempts and click statistics are in the panel.

### Betas

These need a beta set on the beta site, which a push to `main` publishes.

- `https://engram.traejks.dev/beta.json` in a browser shows the list: the commit at the tip of `main`, and each mod with a version that ends in `-beta.` and a number. `https://engram.traejks.dev/beta/<commit>/thelunchtrae.engram.geode`, with the commit from the list, downloads a package.
- **Install betas** is in the installer's settings in Geode's mod list, and is off after a first install.
- With the setting off, the list offers releases only, also right after a new beta set is published.
- After turning the setting on and closing Geode's pages, the main menu asks nothing. The installer's list shows the beta as available for each mod, also for one that is not installed, without a restart of the game.
- At the next start, the main menu's question lists every installed mod with its beta, the installer included, and no mod that is not installed.
- After **Install** in the question, the rows download one after the other, and after a restart Geode's mod list shows the beta versions and reports no problem. Engram, the lab and the installer work.
- **A first install with betas on**: with only the installer installed and the setting on, the main menu offers Engram's beta together with the installer's. After **Install** and a restart, both are at their beta versions and Engram loads.
- **Update** in Engram's row while the installer is still on a release asks first and lists the betas of Engram and the installer. **Update** in the installer's own row installs its beta without asking first.
- **Turning the setting off in the middle**: select **Update** for a set of betas, and while it downloads, open the installer's page in Geode with **i** and turn **Install betas** off. Back in the list, no row is downloading, and no beta was installed: the packages in `geode/mods` are the ones from before, and the folder has no `.part` or `.old` file.
- After another push to `main` is published, the next start offers the newer set.
- With a branch's test build installed and the setting on, the list offers the betas of `main`, also when the number of the test build is the higher one. This holds for a branch that does not raise the mods' versions.
- **Without the beta site**: add a line to the `hosts` file that points `engram.traejks.dev` at `127.0.0.1`. With the setting on, **Check again** leaves a note in the list that the betas could not be read, and the list still shows the releases and offers no step back. With the setting off, **Check again** shows no such note. Remove the line afterward.
- **Without GitHub's answer about a beta**: with the setting on and a beta offered in the list, add a line to the `hosts` file that points `api.github.com` at `127.0.0.1`, and select **Update**. The row ends with a reason that can be read and a **Try again** button, without showing a percentage above 0. The packages in `geode/mods` are the ones from before, and the folder has no `.part` file. After removing the line, **Try again** installs the set.
- After turning the setting off, the installer's list shows each mod that has a beta with its latest release and a **Go back** button, without a restart of the game.
- At the next start, the main menu asks whether to go back to the releases, lists every mod that goes back, and has the warning about saved data. **Not now** keeps the betas, and the question does not come again, also after a restart. **Install** and a restart put the releases back, and Geode reports no problem.
- **A beta of the installer that is replaced by hand**: with the betas of all mods installed and the setting on, replace the installer's package in `geode/mods` with the one from the latest release, and start the game. Engram does not load, and Geode's mod list says that the installer needs an update. The main menu offers the installer's beta: answer **Not now**. After turning the setting off, **Go back** in Engram's row, and in the lab's when it is installed, and a restart, the mods load at their releases.
- With the setting off and a beta of a mod that has no release: the mod's row says that there is no release to go back to and has no **Go back** button. **Go back** in the row of a mod it requires shows a message that says to uninstall that mod first.
- After going back from the betas to the releases, the levels that were tracked are still tracked, and their attempts and click statistics are in the panel.

### Disabling and uninstalling in Geode

- In the list, each installed mod has an **i** button. It opens Geode's page for that mod, on top of the list, and the page works: its settings, **Disable** and **Uninstall**.
- A mod that is not installed has no **i** button.
- Geode's page for each mod ends with its **Licenses** section, and the license texts can be read to their end.
- After **Disable** on Geode's page for Engram, the list says within a second that Engram is disabled. After **Enable**, it says so no more.
- With Engram disabled and an older version of it installed, the update is offered and names Engram as disabled. After **Install** and a restart, Engram has the newer version and is still disabled in Geode's mod list.
- After **Uninstall** on Geode's page for Engram, the list shows Engram as not installed, with an **Install** button. After a restart of the game, the main menu does not ask about Engram, and the list still offers it.
- After installing Engram again from the list and restarting, Engram loads, and a later update is asked about on the main menu again.
- After **Update** in the list and **Uninstall** on Geode's page before the download ends, the row says that the mod was uninstalled while it downloaded, and `geode/mods` holds no package of it.

### Safe mode

- Starting the game with Shift held and answering **Yes** starts Geode's safe mode. The main menu has no installer button and asks nothing.
- In safe mode, Engram and the installer are in Geode's mod list and can be disabled and uninstalled there.
- After uninstalling Engram in safe mode and starting the game normally, the main menu does not ask about Engram.
- After disabling Engram in safe mode and starting the game normally, the list says that Engram is disabled.
- After uninstalling the installer in safe mode and starting the game normally, Engram does not load, and Geode's mod list says why. After putting the installer's package back and restarting, Engram loads with its data unchanged.

### A second package

- With the installer's package in `geode/mods` under another file name, such as `thelunchtrae.engram-installer (1).geode`, an update of the installer leaves one package of it in the folder, under that same file name, and no file whose name ends in `.part` or `.old`. After a restart, Geode's mod list shows the newer version and reports no problem.
- With Engram not installed when the game starts: after installing an older Engram package with Geode's button for installing a mod from a file, from a folder other than `geode/mods`, keeping the file when Geode asks, and selecting **Update** in the installer's list in the same run, the file in that other folder is unchanged and has no `.part` file next to it. After a restart, Geode's mod list shows the newer version.
- With Engram's package in `geode/mods` under another file name, such as `thelunchtrae.engram (1).geode`: after replacing Engram with an older package through Geode's button for installing a mod from a file, and selecting **Update** in the installer's list in the same run, `geode/mods` holds one package of Engram. After a restart, Geode's mod list shows the newer version and reports no problem.
- With Engram's package replaced by a file that is not a package, such as an empty file named `thelunchtrae.engram.geode`, the main menu offers Engram, and installing it and restarting loads Engram.
- With a file named `thelunchtrae.engram.geode.part` or `thelunchtrae.engram.geode.old` in `geode/mods` when the game starts, the file is gone once the main menu shows, and Engram loads as before.

### Declining

- **Not now** closes the question. After a restart of the game, the same version is not asked about again, and the list still offers it with an **Install** or **Update** button.
- After a newer release is published, the main menu asks again.
- With an update available, open Geode's mod list right after the game starts, before the question appears. Disconnect from the network, turn **Install betas** on in the installer's settings, and go back to the main menu: it asks about the update that the check at startup found.

### Without a connection

- Starting the game without a connection shows no question and no error on the main menu.
- The list then says that it could not check for new versions and why. With the connection back, **Check again** finds the releases.
- Cutting the connection during a download ends with a reason in the mod's row that can be read, and a **Try again** button. The package in `geode/mods` is unchanged.

### Settings

- With **Check for updates when the game starts** off, the main menu asks nothing, also when a newer release is out. Opening the list checks and finds it.
- With **Check for updates when the game starts** off and no check made yet, turning **Install betas** on or off makes no request. Opening the list checks.

### The lab

- With the installer and Engram installed and the lab not: the main menu does not offer the lab, at the first start and at later ones, with **Install betas** on and off. The installer's list shows **Engram Lab** as not installed with an **Install** button.
- After **Install** and a restart, the lab is in Geode's mod list. A newer release of the lab is then offered on the main menu like any update.
- **The lab next to a disabled Engram**: disable Engram on its page in Geode and install the lab. Its row says "Enable Engram to load it." After a restart without enabling Engram, the lab is not loaded and Geode says why. After enabling Engram, the row asks for a restart, and after it both load.
- With neither Engram nor the lab installed, **Install** in the lab's row asks first and lists Engram and the lab. After **Install** and a restart, both load.

### Releases

- The release of each mod on GitHub has the tag `<mod>-<version>`, the mod's name and version as its title, the mod's package, and the changelog section as its text.
- The text of a release of Engram ends with a **Requires** heading and a line that names the installer's ID and a requirement. A release of the lab has one that names Engram's ID. A release of the installer has no such heading.
- A release run for Engram while the installer has no release that meets Engram's requirement fails, names the installer, and tags nothing.
- The latest-release link leads to the installer's highest version, also right after a release of Engram.

### Publishing the site

These are checked on GitHub, not in the game.

- Once, before the first push to `main` that publishes: the repository's Pages settings have **GitHub Actions** as the source, the custom domain `engram.traejks.dev` with HTTPS enforced, and the `github-pages` environment allows deployments from `main`. The Actions settings allow `actions/upload-pages-artifact`, `actions/deploy-pages` and `actions/attest`.

- A push to `main` starts a `Build` run whose **Build records** and **Publish the site** jobs succeed. The beta site's list then names that push's commit, and the run's summary links the attestation of its packages.
- After that run, `https://engram.traejks.dev` shows the user guide's home page, the navigation leads to every page, and the search finds a word from a page. An address the site does not have, such as `https://engram.traejks.dev/nothing`, shows the guide's page for a page that is not found. `https://engram.traejks.dev/beta.json` shows the beta set's list.
- The guide's **Beta builds** page shows that list as a table: a row for each mod with its version and size, and above it the commit of the push. It does so when the page is opened by its address and when it is reached from another page of the guide. A package's link in the table downloads the package.
- `https://api.github.com/repos/TheLunchTrae/engram/attestations/sha256:<sha256>` in a browser, with a `sha256` from the beta site's list in place of `<sha256>`, shows a list with an attestation.
- A pull request's `Build` run has the **User guide** and **Site** jobs and skips **Build records** and **Publish the site**. The site is unchanged, and nothing is attested. A `Build` run started by hand, without a release, does the same.
- A pull request that links, in a page of `docs/user/`, to a page that is not there fails the **User guide** job. So does one that adds a page without adding it to `nav` in `docs/zensical.toml`.
- Running an earlier `Build` run of `main` again, or only its **Publish the site** job, publishes nothing: the job gives a notice that `main` has moved on, and the site is unchanged.
- Selecting **Re-run all jobs** on the newest `Build` run of `main`, after it published, publishes the site again.
- A release run skips **User guide**, **Site**, **Build records** and **Publish the site**, and its packages have versions without a suffix.
