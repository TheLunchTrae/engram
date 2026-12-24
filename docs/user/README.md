# Engram user guide

Engram watches how you practise a level, works out which parts of it you start from, and tells you which part to practise next. In practice mode it also logs your clicks, shows which of them kill you, and can mark where a click belongs. It never changes how the game plays: none of your inputs and no physics, speed or hitbox is touched.

Engram Lab is a separate add-on that replays your own practice runs to measure how much room a click has, and compares the different ways you click through a section to say which is the easiest for you. It is described [at the end of this guide](#engram-lab).

## Install

Engram needs Geometry Dash 2.2091 and Geode 6, on Windows or on a Mac.

Engram is not on the Geode index, so Geode neither installs nor updates it for you. The Engram Installer, a small mod of its own, does both, and Engram needs it: without the installer, Engram and Engram Lab do not load.

1. Download `thelunchtrae.engram-installer.geode` from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest).
2. Put it in the `geode/mods` folder inside your Geometry Dash folder, and start the game. On a Mac the folder is inside the application: in Finder, Control-click Geometry Dash, select **Show Package Contents**, and open `Contents/geode/mods`.
3. The installer and Engram need the Node IDs mod. If Geode reports it as missing, install it from Geode's mod list and restart the game.
4. On the main menu, the installer asks whether to install Engram. Select **Install**.
5. When the download is done, select **Restart**. Engram appears in Geode's mod list.

The installer is the only file you put in the folder by hand. It picks versions of the mods that work together, which a file you copy in yourself may not.

## Updates

Each time the game starts, the installer asks GitHub which versions are out. When there is a newer version of a mod you have, it asks on the main menu whether to install it. An installed update is loaded the next time the game starts.

- **Not now** stops the question for that version. The next version asks again.
- The round **E** button in the bottom row of the main menu opens the installer at any time. It lists what is installed and what is available, with a button to install it.
- The mods need certain versions of each other. When an update needs a newer version of another mod, the installer installs both together, and tells you everything that will change before it starts. If one download fails, nothing is installed, and **Try again** starts over.
- The installer asks nothing while you are in a level or on another page: the question waits for the main menu.
- The installer contacts GitHub only, for the list of releases and for the packages, unless you turn [betas](#betas) on. A request names the installer and its version, and nothing about you or your game.
- The installer's settings are in Geode's mod list. With **Check for updates when the game starts** off, it goes online only once you open it.
- After a Geometry Dash update, Engram and the installer do not load until versions made for it are out. Install that installer by hand, as in the steps above.

## Go back to an earlier version

If a new version gives you trouble, you can go back to an earlier one.

1. Open the installer with the **E** button on the main menu.
2. Select **Versions** in the mod's row. The button is there when the mod has other versions to offer.
3. Select **Go back** beside the version you want, read what will change, and select **Install**.
4. Restart the game.

- If another mod needs the newer version, the installer takes it back too, and says so first. Going back with Engram can take Engram Lab back with it.
- The installer does not ask you to update to the version you left. That version stays in the list, and the version after it asks as usual.
- An earlier version may not read everything a newer one saved, and the installer warns you before it goes back. Attempts and clicks that the earlier version cannot read are kept, and count again after you update. Your choice of tracked levels is different: if the earlier version cannot read it, Engram sets the file aside as `levels.json.corrupt` in its save folder and starts with no level tracked.

## Betas

A beta is the newest state of the mods, built each time their code changes. It has what the next release will have, earlier and less tested.

To get betas, open the Engram Installer's settings in Geode's mod list and turn on **Install betas**. It is off unless you turn it on.

- The installer then offers the newest beta of every mod you have, the installer itself included, and installs them together. It does not add a mod you have not installed.
- A beta has a version such as `v0.2.1-beta.57`. The number after `beta` goes up with every build.
- Betas come from `engram.traejks.dev`, a site of the Engram project, and not from GitHub's releases. The installer asks that site only while **Install betas** is on. It checks each package against the checksum the site publishes, which catches a damaged download. That checksum comes from the same site as the package, so the installer also asks GitHub whether the Engram repository has a record of building a file with that checksum, and installs a beta only when it has one. Someone who took over the site or its address, and not the repository, so cannot have a package of their own installed. A release is checked against a checksum that GitHub publishes.
- When you turn **Install betas** off, the installer offers to take each mod back to its latest release. **Not now** keeps the betas you have. A mod that has no release yet keeps its beta, and so do the mods it needs, until you uninstall it.
- Only the newest beta is kept on the site. To leave a beta that gives you trouble, turn **Install betas** off and go back to the releases.
- If a beta of the installer itself gives you trouble, replace `thelunchtrae.engram-installer.geode` in `geode/mods` with the one from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest). Then turn **Install betas** off, answer **Not now** if the installer offers its beta again, and go back to the releases with the other mods. Until you do, they do not load, because a beta needs the installer's beta.

## If Engram does not load

Geode's mod list says why a mod did not load. For Engram it is nearly always the installer.

- **The installer is missing.** Geode says that Engram needs another mod, and shows an error where that mod would be, because Geode cannot fetch the installer. Install it by hand, as in [Install](#install), and restart the game.
- **The installer is disabled.** Open the installer's page in Geode's mod list, select **Enable**, and restart the game.
- **The installer is too old for your Engram.** The installer still runs. Open it with the **E** button, update it, and restart the game.
- **The game does not start any more.** Start it in Geode's safe mode: hold Shift while the game starts, or on Windows select **Restart in safe mode** in Geode's crash window. Safe mode loads no mods. In Geode's mod list, uninstall the mod that causes it, or replace `thelunchtrae.engram-installer.geode` in `geode/mods` with the one from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest). Then start the game again. Your Engram data stays where it is through all of this.

## Turn a mod off or remove it

Geode disables and uninstalls mods, and the installer goes along with what you choose there.

- In the installer's list, the **i** button next to an installed mod opens Geode's page for it, with **Disable**, **Enable** and **Uninstall**. Geode's own mod list has the same page.
- A mod you disable stays disabled. The installer still offers its updates, installs them when you say so, and does not turn the mod back on.
- A mod you uninstall stays uninstalled. The installer does not ask about it again by itself. The list keeps an **Install** button for it. The same goes for a mod whose file you delete from the `geode/mods` folder.
- Engram needs the installer, and Engram Lab needs Engram. When you disable the installer, Geode tells you first that Engram will not load, and the lab does not load without Engram. Without the installer, disabled or uninstalled, they stay off until it is back. Your Engram data is not touched.
- If the game does not start, or crashes, with a mod installed, start it in Geode's safe mode: hold Shift while the game starts, or on Windows select **Restart in safe mode** in Geode's crash window. Safe mode loads no mods, the installer included, and Geode's mod list still works there. Disable or uninstall the mod in it, then start the game again.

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

In practice mode and from start positions, Engram also records every press and release: the button, when it happened, where the player was, and where the song stood. In normal mode from the start of the level it records clicks only if you turn on **Log clicks in normal mode**.

In normal mode Engram only records. Nothing is drawn on screen and no sound is played. The same holds from a start position while practice mode is off.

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
- One line of totals: anchors, attempts, attempts that were flagged, imported runs, and Engram Lab's replays. Replays are not among the attempts.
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

## Killer clicks

The **Clicks** button beside the panel's title switches the table to your clicks, and **Sections** switches back. The button is there on the level page, and in the pause menu in practice mode and from a start position. It is not there while you play in normal mode.

A section gets click statistics once you have passed it 20 times with your clicks recorded. Engram then knows, for each click of the section, the range you survived in. For every death it looks for the first click outside that range, and failing that takes the last click before the death. It also counts clicks you left out and clicks you added.

The list has one row for each click that deaths are put down to, with the most deaths first:

| Column | Meaning |
| --- | --- |
| # | The rank. |
| Section | The section the click is in. |
| Click | The click's number in the section, and whether it is a press or a release. |
| At | Where in the level it is. |
| Deaths | Deaths put down to this click, and their share of the section's deaths. |
| Typical | Whether you usually make the click early or late, against the middle of the timings you survived with. |
| Spread | How much your timing of the click varies. |

The second line of a row says what the deaths were: early, late, missing, extra, or within your surviving range. It also gives the width of that range, and says when the click belongs to a **chain**: clicks in a row where the later one only works if it follows the earlier one at the right distance.

A click with 15% of a section's deaths or more, and at least three deaths, is a **killer click**. Its row is tinted.

If you play a section with different click orders, for example with and without an extra tap, Engram keeps them apart as patterns and judges each death against the pattern it follows the longest. Engram Lab can [compare the patterns](#compare-click-patterns) and say which one to play.

## The cue helper

In practice mode, Engram marks each killer click with a thin vertical line in the level and plays a short tick when you reach it. The line is white for a press and orange for a release. It stands at the middle of the timings you survived with, or at the timing Engram Lab recommends when the lab has measured the click.

The cues fade as you improve. While you pass the section in 30% of your recent attempts or fewer, every attempt has them. From 80% on, none has. In between, a shrinking share of attempts has them.

The cue helper does not exist outside practice mode. You can turn the line and the tick off separately, move the tick earlier or later if it sounds off the click, and change the fade in the settings.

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

In practice mode on a tracked level, a small label in the bottom-left corner names the anchor to go to next, or tells you to stay where you are. It is never shown outside practice mode. You can turn it off in the settings.

On a level with tens of thousands of recorded attempts the label can take a few attempts to follow what you just did. The panel is always up to date.

## Import earlier history

**Import history** brings in what you did on the level before Engram. It works once per level. If an import fails part way, you can run it again and nothing is imported twice.

- If Death Tracker has a file for the level, Engram reads it. Runs that Death Tracker stored with a time become attempts. Runs it stored only as a count are kept as totals. Runs it marked as cheated are skipped, and so are runs dated after Engram started recording the level, because Engram already has them.
- Otherwise Engram reads the death counts the game keeps itself. They have no times, so they are all kept as totals.

Totals help Engram find anchors and add to the attempt counts. They never count towards cold pass rates or mastery, because Engram cannot tell when they happened.

Import right after you turn tracking on. Counts that have no time cannot be told apart from attempts Engram recorded itself.

Death Tracker's history for levels made in the editor is not imported.

## Export

- **Export level** writes everything Engram knows about the level to one JSON file: settings, anchors, sections, ranges, the recommendation, click statistics and every record. Each recorded click carries the song time it happened at, so you can lay your clicks against the music in another program.
- **Export session** does the same for one visit: the one you are in, or the most recent one when you export from the level page.
- **Open folder** opens Engram's folder. Exports are in `exports`, and each level's own record is in `levels`.

## Speedhack and noclip

Attempts made with a speedhack or with noclip are recorded with a flag and left out of the statistics. The panel's totals show how many attempts were flagged.

If the totals show flagged attempts that were clean, turn off **Detect speedhacks from frame timing** in the settings. To count flagged attempts anyway, turn on **Count speedhack and noclip attempts**.

## Settings

Engram's settings are in Geode's mod list.

- **Interface**: show or hide the practice label.
- **Clicks**: whether clicks are logged in normal mode, how many passes a section needs before its click statistics show, and what makes a click a killer click.
- **Cue helper**: the marker line and the tick, the pass rates between which the cues fade, and the tick's offset and volume.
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
- Click statistics measure a click by where the player was in the level. A part of a level that runs backwards gets none.
- Past a time warp trigger, the song time recorded for a click drifts from what you hear.

## Engram Lab

Engram Lab measures how much room a click has. You play a part of a level once, and the lab plays your run back from the same checkpoint again and again, each time with one click a little earlier or later, and notes which replays survive. With that it also [compares the ways you click through a section](#compare-click-patterns).

The lab works in practice mode only, on a tracked level that is not a platformer. Outside practice mode it does not exist: its button is not in the pause menu, its key does nothing, and nothing is shown.

The lab never changes an input you make. It plays inputs back only while you have armed it, and it stops the moment you click during a replay or the level leaves practice mode. Attempts the lab plays in are left out of every statistic.

### Install the lab

The lab is not installed with Engram. Open the installer with the **E** button on the main menu, select **Install** beside **Engram Lab**, and restart the game. The installer never installs it by itself. If the lab needs a newer Engram than you have, the installer updates Engram with it and says so first.

### Measure a click

1. Turn off **Click Between Steps** in the game's options. The lab refuses a run it cannot repeat exactly, and it does not arm while that option is on. Click Between Frames can stay on: see [With Click Between Frames](#with-click-between-frames).
2. In practice mode, pause and select the pink **L** button, then **Arm**. You can also set a key for this in the lab's settings. While the lab is armed, **Lab armed** shows at the top of the screen.
3. Respawn at your checkpoint and play the part you want to test without dying. Do not place checkpoints on the way, and stop before the end of the level.
4. A little after the part, pause, open the lab again and choose what to measure:
   - **Sweep flagged clicks** takes the chains and killer clicks that Engram has found in the part you played.
   - **Sweep every click** takes each press and release of your run in turn.
5. The game resumes and plays your run back by itself. First it repeats the run unchanged, twice, to check that the level replays the same way. Then it tries the clicks at other timings. The label at the top says how far it is.
6. When it is done, the game pauses. Select **L** again: the lab's panel lists each click with its **window**: how far early and late the click still works, and the timing with the most room on both sides.

Replays run at the game's normal speed, so a long part or a wide window takes a while. To stop early, pause and select **Stop**, or just click while a replay is running: the lab hands the level back to you.

A **step** is the game's own time unit, 240 to the second at normal speed, a little over 4 milliseconds. Without Click Between Frames the game applies every click on a step, so the lab moves clicks by whole steps and shows windows in steps. Clicks of a chain are moved together, and the lab reports the timings that leave every click of the chain the most room at once.

### With Click Between Frames

Click Between Frames lets a click land anywhere inside a step, and the lab works with it. It records where inside its step each of your clicks landed and plays it back at exactly that point. A sweep first moves a click by whole steps. Then it moves the click by parts of a step around each end of its window, to find where the window ends to about half a millisecond. Such a window is shown in milliseconds, as in **3.1 ms early to 1.0 ms late**, and takes a few replays more.

The lab follows Click Between Frames' own settings:

| Setting of Click Between Frames | The lab |
| --- | --- |
| Its normal mode | Measures windows finer than a step. |
| **Click on Steps** | Works as without the mod, in whole steps. |
| **Disable CBF** | Works as without the mod, in whole steps. |
| **Enable Physics Bypass** | Does not arm, and tells you to turn the setting off. With it a run does not repeat. |

Some things stay in whole steps with Click Between Frames on:

- A click in the first frame after a respawn or after you resume from a pause. Click Between Frames itself applies those on a step.
- A click that the game buffers, such as a cube's jump that you press in the air before the landing. Where inside its step such a click lands makes no difference to the game. A window that ends on such a click stays in whole steps too.
- An end of a window that no death marks, because the window reaches as far as the lab looked.
- What Engram's own click statistics know about a click. Only the lab's sweep measures finer.

If the lab says that your run did not replay the same way twice, record it again. If that keeps happening, turn on **Click on Steps** in Click Between Frames' settings, and the lab measures in whole steps.

Engram's cue helper uses the lab's timings from then on: its line and tick move to the timing the lab recommends.

### Compare click patterns

Many parts of a level can be played in more than one way: one long hold or two taps, three slow clicks or six fast ones. Each way you have passed a section with is a **click pattern**. The lab compares them and tells you which is the easiest for you to hit consistently. It only compares patterns you have played yourself. To try a new one, pass the section with it a few times in practice mode.

Pause in practice mode, select the pink **L** button, then **Patterns** beside the panel's title. You do not have to arm the lab for this, and nothing is played back. The view shows one section at a time, and the arrows at the bottom go to the next section that has more than one pattern.

The top of the view gives the verdict and the reason:

| Verdict | Meaning |
| --- | --- |
| **Play pattern 2 (confident)** | You have played both enough, and you pass this one clearly more often. |
| **Play pattern 2 (leaning)** | It looks easier, from fewer attempts or from the estimate alone. More play can still change it. |
| **Close call** | You have played both enough and pass them about as often. Play the one you like. |
| **Too early to tell** | There is not enough to go on yet. The lab names no winner on a handful of attempts. |

The reason is one line, such as "Less room, but you hit it more consistently", "Fewer clicks to get right: 3 against 7", or "You pass it more often: 41 of the last 50 against 30 of the last 50".

Under it, each pattern has a row with what the verdict is made of:

- **Passes**: how many of your latest attempts on the pattern passed. Only the part where the two patterns differ counts. A death before they part belongs to neither.
- **Estimate**: the chance of passing that part, worked out from the points below. It stands in while you have few attempts, and your real pass rate takes over as attempts come in: with about 30 attempts on each pattern, only your pass rates decide.
- **Clicks**: every click is one more thing to get right, so more clicks lower the estimate by themselves.
- **Presses a second**: fast clicking costs consistency even when each click has room. A pattern loses for every press a second above what you find comfortable.
- **Tightest click**: its **room**, the stretch of time in which the click works, and your **spread**, how much your timing of it varies. A narrow click that you place within a few milliseconds beats a roomy click that you scatter.

A pattern you have passed only once or twice is listed as a **new pattern**. It has no pass rate yet, and the lab says nothing for or against it until it has your timings or a sweep for each of its clicks.

Under each of the other patterns the lab says what would settle the comparison: about how many more attempts on which pattern, or a sweep. A click's room is only measured once the lab has swept it. Before that the lab goes by where your deaths show the room ends. A click that no death is put down to has no known end, and the lab takes it as one you nearly always make. A click that you place where it has worked before and still die after counts as hard, whatever its room. To measure a new pattern, [record a run](#measure-a-click) on it and select **Sweep every click**.

The comparison is fair to a pattern you have only just started. A pattern you have played 500 times has had practice that one with 40 attempts has not, so the lab also looks at how the older one did in its own first 40 attempts. The older pattern has to be ahead both ways to be recommended. When it is ahead now and was not clearly ahead after as little practice, the verdict is **Too early to tell** and the lab asks for more attempts on the newer one. The same goes for a newer pattern that is level with the older one already and well ahead of where the older one was after as little practice: it may still be improving. A newer pattern that you already pass clearly more often is recommended as it is.

#### Cue tags

What makes a click easy is often its cue: an object that lines up, or a beat in the song. The lab cannot see or hear the level, so it does not guess. A good cue shows in your spread, and your spread is what the lab measures.

You can tell the lab what you time a click by. Select **Cue tags** in the Patterns view, move to a click with the arrows, and select **Cue** to change its tag: **visual** for something you see, **audio** for something you hear, **none** when you time it by feel. A tag changes what the lab assumes about a click while it has few of your timings: a click with a cue is assumed to be easier to place, one without a cue harder. Once the lab has around 20 of your own timings for the click, they count and the tag hardly matters.

A tag belongs to a click by its position in the pattern. When the part itself changes, because a checkpoint or start position that you practise from comes into it or goes out of use, the clicks after that point lose their tags. Set them again. In a part where you click freely, as when flying a ship, look over the tags after such a change: a click can show the tag you gave its neighbour.

When a click falls on the beat that your own clicks keep through the level, the list says so and suggests an audio cue. This is the rhythm of your clicks, not the song itself: the lab cannot hear the song, but in a level built on its music the two are the same. The suggestion changes nothing until you tag the click.

#### What the comparison does not know

- It rates what you have played. It cannot say that a way you never tried would be better.
- Two patterns differ in their clicks: how many there are, which button they are on, or whether you come into the section already holding. Two ways through a section that use the same clicks at other moments count as one pattern, with a wide room and a wide spread, and are not compared.
- The estimate can be well off your real pass rate. It counts for less with every attempt, and for nothing once you have about 30 attempts on each pattern.
- Where two patterns start with the same clicks, those clicks are left out, even if one pattern needs them placed more exactly.
- The estimate assumes that you aim at the middle of a click's room. If you are early or late by habit, the cue helper is the tool for that.
- The numbers the estimate is built from, such as how much a tag counts or what each press a second costs, are starting values that have not been tuned on real play.

### When the lab refuses

- **The run did not replay the same way twice.** The level has something random in it, or an option or a mod changes when inputs are applied. The lab measures nothing on a run it cannot repeat.
- **A replay did not respawn where the recording began.** A checkpoint changed during the run. Turn off automatic checkpoints.
- **A replay reached the end of the level.** Record a run that ends before the level does.
- **A button was already down when the run began.** Respawn with every button up.
- **Engram's click log does not match the recorded run.** Turn tracking on for the level in Engram.
- **Not trusted** beside a result means that a replay went wrong before the moved click was even reached. Such a result is shown and not passed on to Engram.
- **Engram did not save it** beside a result means that Engram could not store the timings. The cue helper uses them until you leave the level or turn tracking off, and your own after that. Sweep again to send them again.

### Settings

- **Arm or disarm the lab**: the key.
- **Steps to try for one click** and **Steps to try for chained clicks**: how far the lab moves clicks. A window that reaches this far is shown as "or more".
- **Replays for one sweep**: where a sweep gives up and reports what it has.
- **Comfortable presses a second**: the fastest you can keep pressing without losing consistency. Patterns that ask for more lose for it when they are compared. A short burst counts from one and a half times this rate.
- **Strain penalty (%)**: how much a pattern loses for being faster than that. 100 is the lab's own weight, and 0 turns the penalty off.
