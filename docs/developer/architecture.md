# Architecture

This page describes Engram. [The installer](installer.md) and [the lab](lab.md) have pages of their own.

## Two layers

```text
game ──hooks──▶ Tracker ──▶ AttemptRecorder ──▶ attempts.jsonl, clicks.jsonl
                   │
                   ▼
        LevelLog ──▶ discoverAnchors ──▶ analyze ──▶ recommend ──▶ panel, practice label
        ClickLog ──────────────────────▶ analyzeClicks ──▶ planCues ──▶ panel, cue helper
```

- **The core** (`mods/engram/core/`) holds everything that can be computed from a log: reading and writing records, anchor clustering, statistics, mastery, scheduling, click patterns and click statistics, cue planning, the lab timings store, the seed options and saved cases, the importers, the export, the attempt recorder, the opt-in store, the speed monitor, the x speed measure and the short English texts. It uses the C++ standard library and nlohmann/json, and no Geode or Cocos type. Its tests run natively.
- **The mod layer** (`mods/engram/src/`) reads the game and draws the UI. It turns game events into calls on the core and core results into nodes. Logic that can be tested belongs in the core.

The core does not throw on input it cannot read: it returns an error, or skips the record and counts it. The mod layer still catches at each call into analysis, import and export, so that nothing escapes into the game's call stack.

## Hooks

Every hook calls the original with the arguments it received and returns what the original returned. None changes input, physics, speed or hitboxes. The game's random state is the one thing a hook writes, in practice mode on a tracked level: [The seed](#the-seed) says when.

| Hook | When | What Engram does |
| --- | --- | --- |
| `PlayLayer::init` | before the original | Creates the level's `Tracker`. The first spawn can happen inside the original. |
| `PlayLayer::resetLevel` | before the original | Ends an attempt still in progress at the player's position: as a death if the player is dead, as aborted otherwise. |
| `PlayLayer::resetLevel` | after the original | Reads the spawn position and the mode, gives the attempt its seed in practice mode when a seed option or the lab asks for one, and opens an attempt. Refreshes the practice label and picks the attempt's cues. |
| `PlayLayer::destroyPlayer` | around the original, outermost | Reads the position before; after, records a death if the player is dead, or flags noclip if a hit did not kill. Does nothing after if the level was reset inside the original. After a death it takes back the cue helper's pending ticks, and in practice mode it can analyze the log for the label and the cues. |
| `PlayLayer::levelComplete` | before the original | Records a completion. In practice mode it can analyze the log for the label and the cues. |
| `PlayLayer::onQuit` | before the original | Ends an attempt in progress the same way `resetLevel` does, and ends the seed work: the lab's hold, and in practice mode a fixed seed. |
| `PlayLayer::togglePracticeMode` | before the original | When practice mode is turned off: ends the seed work. |
| `PlayLayer::updateTimeWarp` | after the original | Remembers the level's time warp for the speed monitor. |
| `PlayLayer::postUpdate` | after the original | Samples frame timing and the x speed, tells the tracker where the player is, flags the game's own ignore-damage option, lets the cue helper tick, hides the label and the cues outside practice mode, and ends the lab's hold on the seed there. |
| `GJBaseGameLayer::processQueuedButtons` | before the original | On the play layer, while the attempt logs clicks: notes the timestamps of the queued inputs. |
| `GJBaseGameLayer::handleButton` | before the original | On the play layer: records the input when the attempt logs clicks. |
| `PauseLayer::customSetup` | after the original | Adds the Engram button to `left-button-menu`. |
| `PauseLayer::onNormalMode` | before the original | The pause menu's way out of practice mode: ends the seed work, as the hook on `togglePracticeMode` does. |
| `UILayer::handleAction` | before the original | On the game's action for turning practice mode on and off: ends the seed work when the level is in practice mode. |
| `LevelInfoLayer::init` | after the original | Adds the Engram button to `left-side-menu`. |

`destroyPlayer` runs at `Priority::First`, so the original and every other mod's hook have run by the time Engram looks at the result. A mod that prevents the death is therefore seen as "hit, not dead".

A mod that respawns the player, or leaves the level, from inside its own `destroyPlayer` hook does so before Engram's hook sees the result. `resetLevel` or `onQuit` then finds an open attempt and a dead player, and records the death. Back in `destroyPlayer`, a spawn counter shows that the attempt Engram was watching is over, and the hook leaves the new one alone.

In dual mode either player counts as dead: the second player's `m_isDead` is read while `m_gameState.m_isDualMode` is set. Both members are in the 2.2091 bindings. That the second player's flag is clear during a live attempt is not visible there; the dual-mode restart in [In-game checks](in-game-checks.md) confirms it.

The play layer can go away without `onQuit`. The tracker then ends an open attempt as aborted at the last position `postUpdate` reported.

The buttons keep no level and no page. A button looks for a `LevelInfoLayer` among its parents and takes that page's current level; without one it takes the level being played. It looks only while its parents are alive: when it has just been added to its menu during the layer's setup, when it comes on screen, when it is clicked, and when the panel reports a change while the button is still running. A running node is between `onEnter` and `onExit`, in the tree of the scene on screen. An open panel can keep a button alive after its page is gone, and such a button is left alone. Geode's `WeakRef` is not used to hold the page: its pool retains the object until some weak reference to it is checked, which would keep every visited level page alive. This is read from `WeakRefPool` in `loader/src/utils/cocos.cpp` of Geode SDK 6.1.0.

Platformer levels get no tracker and no button.

## The spawn position

The true spawn position is the player's position after `PlayLayer::resetLevel` returns. The game places the player there whatever the source: the level start, a start position, a vanilla practice checkpoint, or a checkpoint restored by another mod. Practice Checkpoint Permanence respawns through the game's own `resetLevel` and `loadFromCheckpoint` path with a real checkpoint object, so its spawns are final at the same point.

Engram reads `m_player1`'s x and `getCurrentPercent()` there. It infers nothing from the checkpoint array, the start position object or the attempt counter, which checkpoint mods rewrite.

`getCurrentPercent()` is the canonical coordinate. The game computes it from time for some levels and from x for others; reading the game's own value keeps Engram's percent equal to the one the player sees.

The mode is read at the same moment, at every spawn: practice if `m_isPracticeMode`, else start position if `m_isTestMode`, else normal. Practice Checkpoint Permanence's Integrated Normal Mode switches practice mode on or off before it resets the level, so the mode read after the reset is the mode of the new attempt.

## The attempt recorder

`AttemptRecorder` (core) holds the one attempt in progress.

```text
          begin()                die() / complete() / abort()
closed ──────────────▶ open ─────────────────────────────────▶ closed
                        │  discard()                             ▲
                        └────────────────────────────────────────┘
```

- `begin()` on an open attempt replaces it without a record. The mod always calls `abort()` first.
- `die()`, `complete()` and `abort()` on a closed recorder do nothing. A second `destroyPlayer` call for the other player, or a death during the end animation, leaves no second record.
- `abort()` writes a record only if the player moved at least half a unit in x. Switching checkpoints respawns the player without a run in between, and can do it several times in a row or twice for one switch; those respawns are not attempts.
- Flags set while open are cleared by the next `begin()`.

## Anchors

`discoverAnchors` clusters the start percents of all counted attempts and aggregates.

1. Equal starts are grouped, each group weighted by its number of attempts.
2. Groups are taken in order: exact values before whole-percent buckets, then starts used on enough separate occasions to make an anchor lasting before the others, then by weight, heaviest first.
3. A group joins the nearest existing cluster whose center is within the tolerance. Otherwise it becomes a new cluster, centered on itself.
4. A cluster is a candidate when its weight reaches the minimum support and its center lies more than the tolerance before the level end. The level start is a candidate from the beginning.
5. Every start is given to the candidate it snaps to, the way attempts are classified. A candidate is an anchor when those starts make it lasting or fresh. The level start is always an anchor.

A cluster's center is its most used start among those the player returned to, or its most used start when there is none: a real spawn point, never an average. Only a cluster of nothing but imported whole-percent runs is centered on the middle of its percent. A cluster is therefore at most two tolerances wide, and a trail of one-off checkpoints cannot chain two anchors together. The center can change when another start in the cluster becomes the most used one of its kind. A start position's anchor does not move onto a hand-placed checkpoint near it, however long one visit worked from that checkpoint: the checkpoint expires, and an anchor on its spot would then name a place where nothing spawns and change the result of every death between the two.

### Lasting and fresh

The rule rests on one difference. A start position and a saved checkpoint are expected to spawn the player at exactly the same place in every visit. A practice checkpoint placed by hand is forgotten when the player leaves the level, and the next one lands wherever the player happens to place it. That separates places the player returns to from places the player passed through once.

- A candidate is **lasting** when one exact start that snaps to it was used in `anchorMinSessions` separate sessions, 3 by default. Sessions, not days: a session is one visit however long it runs.
- Imported attempts all carry the session `imported`, so for them separate practice days stand in for sessions. Imported days and sessions are not added up, because an imported run and a session of the same day can be one visit.
- Imported counts have no dates at all, so `anchorMinAttempts` of them at one start make the candidate they snap to lasting. A whole-percent count cannot say where inside its percent it began: when a candidate within its reach is lasting by sessions or days, that is taken for the place, and the count keeps no other candidate. Death Tracker also counts practice runs, so an old practice checkpoint in its history can become a lasting anchor. An import happens once, so such anchors do not pile up.
- A candidate is **fresh** when no more than `anchorFreshDays` days of play, 3 by default, have followed its newest start. A day of play is a practice day with at least one counted attempt, so time away from the level expires nothing, and one attempt with a wrong clock costs one day. Days of play dated in the future count like any others until the calendar passes them: the analysis takes no clock, so that the same log always gives the same anchors.

A practice checkpoint is thus an anchor while the player works from it, and stops being one a few days of play later. Without this rule every checkpoint ever used three times would stay, and a level practiced for months would be cut into sections a fraction of a percent long.

Three sessions, not two, because two hand-placed checkpoints may land on exactly the same spot. If the game moves the player in fixed physics steps, a checkpoint can only be taken where a step left the player, and checkpoints of different visits then coincide by chance: often enough for two visits to matter over months of practice, rarely for three. The step grid is an assumption about the game, not confirmed in the bindings. The core test for scattered checkpoints places them on a grid of 240 positions per second of level, and the hand-placed checkpoint check in [In-game checks](in-game-checks.md) measures what the game does. A spot the player places a checkpoint on in many visits does become lasting in the end, which is what a place the player returns to should do.

On such a grid the rule slows the pile-up of anchors and does not end it. The test covers two months of a dozen scattered checkpoints a day on a one-minute level. Chance meetings of three visits grow with the cube of the number of checkpoints placed, faster on a shorter level, and faster again if checkpoints can only be taken at frame ends on a low frame rate. Raising **Visits that keep an anchor** slows it further. The rule counts sessions over the whole life of the log, so on a grid no setting ends it.

An anchor that goes away takes its section with it: the two sections it separated are analyzed as one, from the attempts that are still in the log. Starts that snapped to it can snap to a neighbor that stayed, which is why support is counted last.

Exact repetition is read from code and not yet seen in the game. In the 2.2091 bindings a checkpoint holds the player's position (`PlayerCheckpoint::m_position`) and is loaded through `PlayLayer::loadFromCheckpoint`, and a start position is an object of the level. Practice Checkpoint Permanence's source writes checkpoints to disk and loads them through that same function. Whether the position read after the respawn is equal to the last decimal and equal between visits, and how often hand-placed checkpoints coincide, shows only in the game: [In-game checks](in-game-checks.md) lists those checks, including whether the game's automatic checkpoints repeat between visits.

### Tolerance

Spawns from one start position or one checkpoint are expected to repeat exactly, as the section above explains. The tolerance therefore does not absorb noise. It absorbs a checkpoint that the player places again in roughly the same spot.

The setting is a distance in blocks, 3 by default (90 units, about 0.3 seconds at normal speed). The mod converts it to percent with the level's length: `blocks × 30 / m_levelLength × 100`. For a level whose percent is time-based this is the distance at the level's average speed. When no length is known, the core's default of 0.3 percent stands.

The game's counts, and Death Tracker's counts in whole percents, do not say where in the percent a run started. Such a start is a bucket one percent wide, and it joins an anchor when the anchor lies within the tolerance of the bucket. An imported run with an exact position is matched like any other start.

## Sections and entries

Sections are the spans between consecutive anchors, plus the span from the last anchor to 100.

`classify` turns one attempt into a traversal:

- A start that snaps to an anchor **started** that anchor's section. Any other start enters nothing until it crosses the next anchor, and **ran in** from there.
- Every section whose end the attempt reached is passed. The level end is reached only by a completion.
- A death fails the section it happened in. An aborted attempt fails nothing.

Counted attempts are replayed in time order. Each entry updates the section's tallies, and each traversal updates the tally of every range it covers.

## Statistics and mastery

Per section and per range:

- **Rolling**: the most recent `warmWindow` entries.
- **Cold**: the first `coldAttemptsPerDay` entries of the player's own on each practice day.
- **Recent cold**: the cold attempts of the most recent `coldDays` decided days, and how many of those days met the cold bar.
- **Attempts to criterion**: the count of the player's own entries at which `acquirePasses` passes first fit in `acquireWindow` consecutive ones. Reaching it once makes the span acquired for good.
- **Mastery**: new with no entries; acquiring until acquired; then maintenance or review. Maintenance is entered when the most recent `coldDays` decided days each have at least `coldPassesPerDay` cold passes and the rolling tally has at least `warmPasses` passes. It is left when the most recent decided day misses the cold bar, or when the rolling tally falls more than `kKeepSlack` passes under `warmPasses` or holds no pass.

A day is decided when its cold attempts can no longer change the answer: enough passes already, or too many fails. Undecided days are skipped.

Aggregates have no time. They add to anchor support and to a separate `imported` tally, and to nothing else. Flagged attempts are left out of everything unless `countFlagged` is set. Playback attempts, in which the lab played inputs back, are left out of everything whatever the setting. An attempt on a [fixed seed](#the-seed) counts toward its anchor and is left out of the tallies, the rates and mastery.

### Days, bars and imported attempts

A **practice day** is `practiceDay` in `types.cpp`: the day in the attempt's own time zone, starting at `kPracticeDayStartHour`, 05:00. Cold attempts, days practiced, an anchor's days of play and an imported start's occasions all use that one number. A day that started at midnight would give the cold attempts of the new day to a visit that runs past midnight, to attempts made warm right after 00:00, and leave none for the first attempts of the next evening. A fixed hour is the simplest rule that keeps one visit on one day. It is still a clock: a visit that runs past 05:00, or a second visit on the same day after a long break, is not judged as the break would have it.

Maintenance is read after every attempt, and a section whose pass rate sits at the warm bar would otherwise change state every few attempts. The bar to leave is therefore lower than the bar to enter. Which of the two holds between them depends on what came before, so `summarize` replays the entries in time order. Nothing is stored: the state is a function of the log, whatever order the file holds the attempts in.

An imported attempt is one of the runs its source timed, while the other runs of the same day came in as counts or not at all: Death Tracker times its runs from a start position and counts its deaths from 0%. Where it stood among the day's entries is therefore unknown, so it is no cold attempt and no step toward acquired. It counts toward the tallies, the rolling rate and the days practiced. A section with only imported entries is acquiring until the player's own entries acquire it.

## Schedules

`recommend` returns the anchor to start from, the boundary to reach, and a reason.

- **Blocked**: the first section that is not acquired or has fewer than `acquirePasses` passes in its last `acquireWindow` entries; then the first that is not in maintenance; then full runs. Acquired is for good and can be one lucky streak, which is why the first step also reads the latest entries.
- **Interleaved review**: the section with the highest weight of `weightCold × (1 − recent cold rate) + weightRecency × staleness + weightEnd × position`. Staleness is the larger of `1 − 0.5^(days since last practiced / recencyHalfLifeDays)` and `1 − 0.5^(attempts since last practiced / kRecencyHalfLifeAttempts)`, and position is the section's end percent. A section with no recent cold attempts counts as a cold rate of 0, and one never practiced as fully stale. The section the last `interleaveRun` starts were all on is skipped, and later sections win ties.
- **Backward chain**: the latest anchor whose run to 100 is not stable. A run becomes stable with `stablePasses` passes in its last `stableWindow` entries and stays stable until the passes fall more than `kKeepSlack` under that or none is left, replayed from the entries like maintenance.
- **Growing windows**: windows of one section, then two, and so on, each sliding by one section; the first window with fewer than `windowPasses` passes.

The current time is passed in, so the scheduler is a pure function of the log, the settings and the clock.

Three of these rules are shaped by what they do over a visit, not by one answer:

- Interleaved review counts staleness in attempts as well as in days, because within a visit one attempt makes a section fresh in days for good: the ranking then never moves, and the schedule asks for its top section three times and the second once, for the whole visit. With attempts, a section that is left alone rises until its turn comes. The cold rate is the recent one, so that a section that failed cold for a month and holds now gives way to one that started failing this week.
- The backward chain reads its verdict after every run, and the anchor it stands on is by its nature the one whose odds are near the bar. A window of 10 is quieter than one of 5, and the slack keeps a stable run stable through one bad window. With a slack of 2 a lucky streak on a weak anchor would hold too long: a run the player finishes 40% of the time would count as stable a third of the time.
- `kKeepSlack` and `kRecencyHalfLifeAttempts` are in `config.hpp` and are not settings.

## Flags

- **Noclip**: the game's ignore-damage option is on during the attempt, or `destroyPlayer` returns with the player alive for an object that is neither the first object of the attempt nor the game's anti-cheat spike, outside the end animation. The game calls `destroyPlayer` once per attempt with its anti-cheat spike and expects the player to live.
- **Speedhack**: `SpeedMonitor` compares game time with real time over a sliding window of frames, against the level's own time warp. Sampling starts once the player has moved five units from the spawn and stops while paused or dead. A stall longer than 0.2 seconds discards the window.

Both detectors follow Blitzkrieg's; see [Prior art](prior-art.md). A flag excludes an attempt from statistics, so the panel's totals name the number of flagged attempts.

## Click logging

On a tracked level every practice and start-position attempt logs its inputs, and a normal-mode attempt does when **Log clicks in normal mode** is on. The mode is the attempt's, read at the spawn. Logging reads the game and never changes an input.

The game queues an input with a timestamp and applies it later. `GJBaseGameLayer::queueButton` is inline on Windows, so there is nothing to hook where an input is queued. Engram reads where inputs are applied:

- `handleButton` is the record. The game calls it for each queued input from `processQueuedButtons`, and mods that deliver inputs themselves, such as Click Between Frames, call it too. The hook reads the click before the original runs, so the position is where the player was when the input arrived.
- `processQueuedButtons` only supplies timestamps. On the way in, the hook copies the queued `PlayerButtonCommand`s into a fixed array. Each `handleButton` call inside the original takes the timestamp of the first copied command with its button, direction and player that has not been taken. An input that reaches `handleButton` any other way has no timestamp.

Confirmed in the 2.2091 bindings: `PlayerButtonCommand` has `m_button`, `m_isPush`, `m_isPlayer2`, `m_step` and `m_timestamp`; the inline `queueButton` fills every member but `m_step`; `processQueuedButtons` and `handleButton` have addresses for Windows and for macOS. That the game applies live inputs through `handleButton` is how four other mods for 2.2081 and 2.2091 record them ([Prior art](prior-art.md)), and [In-game checks](in-game-checks.md) confirms it here.

**The game's own first input.** At the end of `PlayLayer::resetLevel` the game queues the state of the jump button, as the first player's and with a timestamp of 0, and applies it in the attempt's first step, before any input of the player's. While the player holds the button, with either player's key, it is a press, and the attempt begins with the hold. While the button is up it is a release (`kRespawnRelease` in the core), and it lets go of nothing. The same release can come once more before any other input, when a key is let go of that was down since before a restart from the pause menu, which makes the game forget the key. Neither is a click: the recorder leaves them out of the start of a track, and the reader leaves them out of a track in the log that begins with them. In a click pattern it would be a first click that the player never made, and it would set the runs that start in a section apart from the runs that come in.

This was read in a reconstruction of Geometry Dash 2.2081 ([Prior art](prior-art.md)) and seen in a click log made with 2.2091 on a Mac: each of its 136 attempts begins with that input, 115 with the release and 21 with the press. [In-game checks](in-game-checks.md#click-log) has the check for each platform.

A click records:

| Value | Source |
| --- | --- |
| Button, direction, player | The arguments of `handleButton`. |
| Step | `m_gameState.m_currentProgress`, the game's step counter. `m_step` of the queued command stays 0. |
| Timestamp | The command's `m_timestamp` minus the input clock at the spawn. Geode stamps inputs with the clock that `geode::utils::getInputTimestamp()` reads, which on Windows is the performance counter in seconds (`loader/src/platform/windows/util.cpp`, Geode SDK 6.1.0), and Engram reads the same clock when the attempt spawns. [Windows and macOS](#windows-and-macos) names the clock on a Mac. A result earlier than one second before the spawn, or later than a day after it, comes from another clock and is dropped. |
| x, y | The position of the player the input moves, which `playerMoved` (core) names: the second player for an input of the second player's key in a two-player level while dual mode is on, and the first player everywhere else. |
| Percent | `getCurrentPercent()`. |
| Song time | `m_gameState.m_levelTime` plus the level settings' `m_songOffset`. It is where the song stands at this point of the level, in every mode and with the music off. A time warp trigger moves the level's time and not the song, so past one the value drifts from what is heard. |
| x speed | `TravelSpeed` (core): the player's x over the last twelve frames of real time. It restarts at a spawn and after a stall. |

A click's player is the `isPlayer1` argument, which says whose key the input came from. That is not always the player the input moves, and the layer has a second player to read from in every level: `GJBaseGameLayer::removePlayer2` and `spawnPlayer2`, inline in the 2.2091 bindings, take `m_player2` out of the level and put it back at the first player's place without clearing the member, so outside dual mode its position is no player's.

What is confirmed about an input of the second player's key outside two-player dual mode: where Click Between Frames reads the devices itself, which is its input path for Linux (`src/windows.cpp`), it marks every input of a key bound to the second player as the second player's in every level, and hands it to `handleButton` like any other. The game's own `EditorUI::playerTouchBegan`, inline in the bindings, queues an input of the second player's outside dual mode. Not in the bindings, which have no body for `UILayer::handleAction` or `handleButton`: that the game's keyboard handling passes the second player's key on as such in a level without two-player mode, that `handleButton` then moves the first player, that in dual mode without two-player mode it moves both, and what the game's **Flip 2-Player Controls** option does to the argument. [In-game checks](in-game-checks.md) confirms these. Whatever they turn out to be, the position is never read from a second player that is not in the level.

`AttemptRecorder` gives every spawn an ID, the session and the spawn's number, and keeps the open attempt's clicks under it. When the attempt's record is written, its track is written to `clicks.jsonl` behind it. A track holds at most 20,000 clicks; the rest are dropped and the track is marked.

### Why clicks are timed in x

Click statistics compare the same click across runs, so they need a clock that reads the same in every run. The player's x is that clock:

- A click's x does not depend on where the attempt started. Steps since the spawn do: two attempts that count as starting on one anchor can spawn up to the anchor tolerance apart, and a run that entered the section running started somewhere else entirely.
- Sections move when anchors appear, merge or expire. A click's x stays; a count of steps since the section's start does not.
- The step counter restarts at a start position and continues from a checkpoint's value, so it is not even comparable between two attempts from different checkpoints.
- A speed portal or a time warp changes how much time a stretch of level takes, and leaves the stretch where it is. A window in x is the same window at any speed.

A distance in x becomes milliseconds through the x speed measured at the click. The step and the timestamp are logged for use outside the game and by the lab.

x is a clock only where it rises. A section in which x falls between clicks in half or more of its passes, as in reversed gameplay, gets no click statistics.

### Timestamps and Click Between Steps

A queued input's timestamp is finer than a step. With **Click Between Steps** off the game applies an input at a step, 240 a second at normal time. With it on, `shouldUseSubstepForButton` (inline in the bindings) splits a step in two when a queued input's timestamp falls in the step's second half, so inputs land on a grid of 480 a second. Click Between Frames replaces this with its own delivery at any fraction of a step.

Engram logs what the game applied: the step counter at that moment, the position, and the raw timestamp. Statistics use the position, which already reflects any sub-step delivery. [The lab](lab.md) says what this means for replaying.

## Click statistics

`analyzeClicks` (core) takes the attempts that count and have a whole click track. A playback attempt never counts, and neither does an attempt on a [fixed seed](#the-seed). Asked for one case, it takes that case's attempts instead and nothing else.

**Entries.** Each attempt is classified into sections as for pass rates. A section's inputs are the clicks whose percent lies in it. An attempt that started on the section's anchor spawned within a tolerance of it, so everything it did before the next anchor belongs to the section; an attempt that entered running leaves out what it did before the anchor.

**Patterns.** Passes in which each player made the same inputs in the same order, by button and direction, are one click pattern. The order between the two players says nothing: of two clicks made together, now the one comes first and now the other. A pattern has its clicks in the order of its first pass, and every other run's inputs are read at their places by player. A pattern that at least `clickPatternMinPasses` passes share is a reference; passes outside every reference are counted as other, and kept as other patterns with their passes and no deaths, for [the lab's comparison](lab.md#comparing-click-patterns). A section has statistics once `clickMinPasses` of its passes have a click track. Until then the panel shows nothing for it.

**Per click of a pattern**, over the passes: the range of x it survived in, its center, and the median percent, song time and x speed. The center is the middle of the range when deaths mark both of its ends, which takes an early death and a late or a missing one. Otherwise it is the median of the passes, because an end that no death marks is only where the player clicks. The median of the passes leans the way the player's habit does, so against it a late habit reads as a small one, and a cue there stands late. Over every run that reached the click on the pattern, passes and deaths: the median as the typical timing, and the median distance from it, scaled by 1.4826 to read as a standard deviation, as the spread. The bias is typical minus center: negative is early. It is a lower bound, because a click too late to be made at all is no sample. A run that died in the next section before any input there, with no click due yet, was killed by something it did in this one: it is neither a pass nor a sample here. Which click is due there is known once the next section has statistics, so until then such a run counts as a pass.

**Deaths.** A death is read against each pattern, input by input. Of two patterns, the one it keeps to longer comes first, when that is past the clicks the two share. It keeps to a pattern as long as each input is the click that is due, at most `kOutlyingSpreads` spreads outside its range: a run that was a little out on a shared click is still on the way it took where the two part. After that, the one it follows longer inside the ranges comes first, and of two it follows equally long, one that it never leaves comes before one that it leaves. Two patterns' **shared clicks** are their leading clicks of the same kind whose surviving ranges meet, each player's compared with the same player's. Past them, a pattern whose own click the stray input was, at another time, comes before one for which it was another input, and then the pattern whose click the input was nearer. A run that ended without its next click is read the same way, by how far past the click's range it ended: of a pattern that clicks early and one that clicks late, it was on the late one. Among the shared clicks, and where all of that is equal, the death does not say which of the two it is. Each pair is settled with the clicks those two share, so the pairs do not always line the patterns up in one order. The death belongs to the pattern that the fewest others come before, and of equals to the most used, so the answer does not depend on the order the patterns are looked at in.

Within its pattern, a death is put down to the first input that is no click of the pattern, or a click more than `kOutlyingSpreads` spreads outside its range:

| What the input is | Verdict |
| --- | --- |
| The click that is due, before its range | Early. If the player then makes the same kind of input inside the click's range, the early one is an extra input instead, as in an extra tap inside a hold. A whole tap made early is the click early, also when another press follows outside the range. Which of two such inputs the player meant is a guess: where ranges are wide or overlap, the later one can be the pattern's next click. |
| The click that is due, after its range | Late. If it is nearer the center of the pattern's next click of the same kind, the due click is missing instead: with one button, presses and releases alternate, so a click that was left out shows as its kind arriving where the next one belongs. |
| Another kind of input | Extra, or the due click is missing when the input is the pattern's next click and sits nearer that one's center. |
| An input after the pattern's last click | Extra, on the last click. |

When there is none, the death is put down to the click furthest outside its range, measured in its own spread, as early or late. When no input is more than `kSlightSpreads` spreads outside its range, it is put down to a missing click if the run ended past the range of the next click that was due, and when every input is in range, to the last input before the death, as in range. A death before any input, with no click overdue, is put down to no click.

The spread here is the standard deviation of the click's x in the passes. The range of `n` passes is narrower than what the player does: a harmless click of the next run lies outside it with chance `2 / (n + 1)`, so blaming the first click outside its range blames innocent clicks more often than the real one in a long section with few passes. In simulated runs in which one click in the middle of the section kills, the rule finds that click for 85% of the deaths at 12 inputs and 20 passes, against 57% for the first click outside its range, and for 70% against 22% at 30 inputs. `kOutlyingSpreads` is 1.25. From 1 to 2 the share of deaths put down to the real click rises by 4 to 8 points while the clicks vary independently. A smaller value blames innocent clicks. A larger one blames the clicks after the real one when a mistake throws the player off. The shared clicks, the ranges on show, cue tags and lab timings go by the ranges as they are.

**Runs.** A pattern keeps its passes and its deaths in the order they were played, each with its place among all of the section's runs. Each death carries the patterns it does not tell this one from: those it ended among the shared clicks of, and those that explain it as well. No death is read against an other pattern, and one explains a death as well when the run made no input after the clicks it shares with this pattern. The lab reads a pattern's pass rate against another pattern from the runs that tell the two apart. A pattern's shared deaths are its deaths that leave at least one other pattern open.

A click that passes make in two patterns has a row in each, and each pattern counts only the deaths that follow it. A section the player both starts in and runs into with a button held is the common case: the runs that come in holding begin with a release, the others with a press, and the two are different patterns. The click's deaths are then split between the two rows, and either share can stay under the killer threshold.

**Killer clicks.** A click's share of deaths is over the section's latest `killerWindow` deaths that have a click track, or `killerMinDeaths` when that is more. A click is a killer click when its share is at least `killerShare` and it has at least `killerMinDeaths` of those deaths. The panel ranks every click with one of them, most first, and shows their count, share and causes. Over the whole log, a click that the player has mastered would stay a killer click, and the one that kills now would need a sixth as many deaths to become one. 50 deaths are few enough for that, and enough that a share of 15% is no accident. Everything else covers the whole log, the ranges among it.

**Chains.** For two neighboring clicks, the gap is the x from the first to the second, and its range over the passes is kept with their correlation, and with its spread over every run that made both clicks, measured as a click's spread is. When a death has every input in range and its last input is the second click, the gap is compared with that range. Such deaths with a gap that no pass has are the evidence that the second click depends on the first: the link is dependent when there are at least `chainMinDeaths` of them and they are at least half of the in-range deaths at the second click. Dependent links that share a click form one chain.

## The cue helper

The cue helper exists in practice mode on a tracked level, and nowhere else. `planCues` (core) gives one cue per killer click of each ready section's most used pattern. A cue stands at the lab's timing for the click, and otherwise at the click's center.

`timingFor` (core) finds the lab's timing for a click of a pattern: the newest one of the same input that is for it. The click in the run the lab replayed has to be within 10 units of the click's surviving range, which is nearer than two clicks of one kind can be. It need not be inside: the replayed run ends where the player paused it, so inside a section it is no pass and never widens the range. A timing also has a **place**, as a cue tag has: the section it was found in, by its anchor, and the click's place among its player's inputs of the run there, which `placesOf` (core) counts the way click statistics do.

- **With a place in this section**, the timing is for the click at that place, in a pattern where that player's first click is within 10 units of the run's. Where ranges of neighboring clicks overlap, as in a ship part, only the place tells them apart. Where two patterns of a section press at one x and reach it by other clicks, each has its own timing.
- **Without one**, because the run began inside the section, or because another anchor has come or gone since, the timing is for the click whose center is nearest, and only when the window meets the click's range. In a ship part that can be a neighbor.

At each spawn in practice mode the play layer asks `cuesForAttempt` (core) for the cues of the attempt. A section's cues show on a share of attempts: all of them while the section's rolling pass rate is at most `cueFadeFrom`, none from `cueFadeTo`, and a share that falls in a straight line between. The attempts with cues are spread evenly by the spawn's number.

- **Marker.** A `CCLayerColor` one unit wide on the play layer's `m_objectLayer`, at the cue's x, white for a press and orange for a release. Markers are made the first time a cue shows and reused.
- **Tick.** A 20 ms sine burst that Engram synthesizes. Each frame the helper works out when the player reaches the next cue from the distance and the x speed, and `tickDelay` (core) says whether to hand the tick over and with what delay. It goes to the game's FMOD system once the player is at most 0.04 seconds away, or that much sooner when **Tick offset** moves the tick earlier; an offset that moves it later is added to the delay. The x speed is measured over the last twentieth of a second. A speed portal within either time puts the tick off, but only for a cue within 60 units after the portal, and by at most 10 ms when the portal leads to the next speed. A portal that skips speeds, or a **Tick offset** that has the tick handed over sooner, makes it more. Two frames at 60 FPS fit in the 0.04 seconds. After a frame longer than that, a tick can come late or, once the player has passed the cue, not at all. The channel starts paused, gets its start on the mixer's sample clock with `setDelay`, and is let go, so the tick starts on that sample at any frame rate. A tick that was handed over and has not sounded is taken back when the player dies, at the next spawn, and when the cues are cleared.

`postUpdate` clears the cues on the first frame where the level is not both tracked and in practice mode. Nothing of the cue helper is created in normal mode.

## The interface for other mods

`mods/engram/api/engram/api.hpp` is Engram's interface for [the lab](lab.md). It uses Geode's event exports, so the lab links nothing of Engram's mod and a call fails cleanly when Engram is not loaded. The lab's `mod.json` names Engram as a dependency, which makes Geode load Engram first and refuse the lab without it.

| Function | Direction | Content |
| --- | --- | --- |
| `version` | out | The interface version Engram was built with. |
| `clickAnalysis` | out | The level's sections with their click patterns, killer clicks and chains, and the tolerance the sections' anchors were found with. |
| `attemptClicks` | out | The click track of the attempt in progress, or of the attempt that ended last when none is. |
| `markPlayback` | in | Marks the attempt in progress as a playback attempt. |
| `submitTimings` | in | Timings the lab found. Engram stores them in `lab.json` and plans its cues with them. |
| `labTimings` | out | The timings Engram keeps for the level, those of one case included. `timingsOf` (core) gives the ones that go with an analysis. |
| `cueTags` | out | The cue tags the player gave the level's clicks, of every section. |
| `tagCue` | in | A cue tag for one click of a pattern's clicks, and where the pattern's section starts, in place of the tag the click has. Engram stores it in `lab.json`. |
| `attemptSeed` | out | The seed the attempt in progress started from, and what set it. |
| `attemptCase` | out | The case that attempt is on: where it started and its seed. |
| `holdSeed` | in | A seed for every coming attempt in practice mode, before the player's seed option, until it is released. |
| `releaseSeed` | in | Ends the hold. |
| `savedCases` | out | The level's saved cases. |
| `useCase` | in | Puts a saved case in use as the player's seed option, as **Use** on the seeds page does. |
| `caseInUse` | out | The saved case in use, if one is. |
| `caseClickAnalysis` | out | What `clickAnalysis` gives, from the attempts of one case alone. |

The types are the core's, passed by value, so both mods must be built from the same sources. The lab compares `version` with its own before it does anything else.

A **cue tag** is the player's note on what a click is timed by: something seen, something heard, or neither. Engram only keeps it. The lab reads the tags for its comparison, and the cue helper does not use them. A tag holds the position of its section's anchor when the click was tagged, in percent, the click's place among its player's clicks of the pattern, the surviving range the click had then, and the surviving range that the player's first click of the pattern had then.

The anchor says which section a tag belongs to, by the rule that says which anchor a start is from: a tag is one of a section's tags when the section starts within the tolerance of the tag's anchor position. `sectionTags` in `cues.cpp` is that rule, and the lab's comparison applies it with the tolerance that `clickAnalysis` passes along.

- An anchor is its cluster's most used start, so its position moves within the tolerance as starts come in. The tag stays with it.
- A section that starts further than the tolerance from a tag's anchor position starts at another anchor, and counts the places of its clicks from another click. The tag is for no click of it, even where a click of its kind stands at its place there with a range that meets its own, as in a ship part after a checkpoint that far on. That section's clicks are tagged by themselves.
- A new anchor inside a section splits it. The clicks before the new anchor keep their places and their tags. The clicks after it are in the section that starts there and show no tag. Their tags stay in the file and are theirs again once the new anchor is gone and the section is whole.
- While no anchor stands within the tolerance of a tag's anchor position, because the anchor is gone or has moved further than that, the tag is no section's: it stays in the file, and no click shows it. Once a section starts within the tolerance of that position, the tag is one of its tags again, and the rule for a section's tags says which click it is for. That is the click it was set on where the section's runs begin with the click they began with before, which they do when no click lies between the old start and the new one.

Within its section, a tag is for the click of its kind at its place of a pattern, where the click's surviving range meets the tag's and the player's first click there meets the tag's first range. Two patterns have a click in common where it is at the same place in both and its ranges meet, so they have its tag in common, and a range only widens as passes come in, so a tag stays its click's.

- A range alone does not say which click a tag is for: where the player's clicks are not tied to places, as in a ship part, the ranges of neighboring clicks of one kind come to overlap.
- A place alone does not say it either. A start belongs to an anchor when it is within the tolerance of the anchor's position, so starts on both sides of a click can be one anchor's, up to twice the tolerance apart. The runs from a checkpoint that is placed again past a click are then a pattern of the same section, and that pattern counts its places from a later click. The first click's range says where a pattern's places are counted from: a pattern whose first click is apart from the one the tag's pattern began with has other clicks at its places, and the tag is for none of them.
- Of several tags that are for a click, which patterns with a click in common can leave, the one set last is its tag.
- Tagging a click takes away every tag of its section that is for it first. That leaves the click with exactly the tag it was given and the pattern's other clicks with theirs. A tag that is taken away is gone for every click it was for, which can be the click at that place of another pattern.

The first click's range does not tell two patterns apart where their first clicks' ranges meet, as when both starts lie in one stretch of clicks that are not tied to places. A tag is then for the click of its kind that stands at its place in each of them. Anchors are further apart than the tolerance, and two of them can still stand within it of one tag's anchor position, one on each side, once that tag's own anchor has moved: the tag is then one of both sections' tags. [What the comparison cannot know](lab.md#what-the-comparison-cannot-know) says what a tag does in these cases, and how near the tolerance is against one press.

Linking the lab against Engram's mod was the alternative. It needs an import library at build time and makes the lab fail to load, without a message of its own, when the two packages do not match.

## The tracker

`Tracker` (mod layer) is one visit to a level. The play layer owns it.

- It creates the session ID, and reads the level's opt-in.
- With tracking on it holds an open `LogFile` (core): the level's log in memory and the file it mirrors. Each closed attempt is written to the file, and memory takes the record as the reader sees the written line, so the two hold the same records.
- An attempt whose write fails is counted, the panel shows the count as "not saved", and the next attempt is written normally. One case is not exact: a write that fails after the whole record and before its newline leaves a record on disk that is counted as not saved until the log is read again.
- `setTracking(false)` discards the attempt in progress and closes the file. `setTracking(true)` reads the log and opens the file; recording starts at the next spawn. If the log cannot be read or opened, tracking stays off and the panel says so instead of showing statistics, until the switch is turned off and on again.
- An import whose write fails and that cannot be read back closes the file in the middle of a visit, because memory can no longer be made to match it. The effect is the same: nothing more is recorded, the attempts that follow are not counted as "not saved", and the panel says that the log could not be opened.
- With tracking on it also holds the level's `ClickFile`, `LabNotes` and `SeedBook`. If the click log cannot be opened, attempts are logged without clicks for the visit. If the seeds file cannot be read or understood, the level has no saved case for the visit and the panel's seeds page says why. If the lab file cannot be, the level has no lab timing and no cue tag for the visit, and Geode's log says why.
- It holds the seed the lab asked for, and what the attempt in progress started from, for the panel, the label and the lab.
- `guidance()` analyzes the log and the click log for the panel, every time.
- The practice label's guidance is refreshed when the log has changed since the last analysis and that analysis lies at least 200 times its cost back, which keeps analysis for the label at about half a percent of play time. The cost is the smaller of the last two measurements, so one analysis the system held up does not set the pace. Analysis is linear in the log. A build with optimization takes 1 ms at about 600 attempts and 3 to 7 ms at 2,000, and 16 to 32 ms at 8,000, at 3 to 8 inputs a second. Four fifths of that and more is click statistics.
- The refresh runs right after a death or a completion is recorded in practice mode, when the player cannot act. A death that a mod turns into an instant respawn is recorded at that respawn, and the refresh runs there.
- Apart from that, a respawn refreshes the label's guidance when there is none yet; under the same rule as a death when the cost is a millisecond or less, so that it goes unnoticed; and otherwise only when the last analysis lies 1,000 times its cost back, which happens to a player who restarts by hand and never dies. From a few thousand attempts on, the label and the cues can therefore be a few attempts behind the panel.

On the level page there is no tracker. The panel reads the level's files and analyzes them directly. An import there opens a `LogFile` of its own for the one write.

## The practice label

The label is created the first time a tracked level is played in practice mode. `resetLevel` sets its text and shows it; `postUpdate` hides it on the first frame where the level is not both tracked and in practice mode, whichever path led there. The panel refreshes it each time the panel rebuilds, because the game is paused then and no frame runs. "Stay at" or "go to" is decided by where the attempt spawned, not by where the player is.

An attempt on a kept seed or a saved case's says so at the end of the label, with the case's name, so that a seed the player set is never in effect unseen. With the label turned off in the settings, the seeds page of the panel is where it shows.

## The seed

A level's random triggers pick by drawing from one generator that the game keeps. The generator's state when an attempt spawns is the attempt's **seed**, and a **case** is a starting point together with a seed: what the level's randomness does on an attempt from there. The same seed from another starting point is another case, because the draws in between are not made.

Engram can give an attempt its seed. It does so in practice mode on a tracked level, and the player's **seed option** for the level says what it gives:

| Option | What an attempt in practice mode starts from |
| --- | --- |
| Game's own | Whatever the game has. Engram writes nothing, except after a fixed seed. This is the default. |
| New every attempt | A new random seed, from a generator of Engram's own that the system seeds once. |
| Keep seed | The kept seed: the one the attempt in progress started from when the player chose the option. |
| Saved case | The seed of the case in use, for an attempt that starts within the anchor tolerance of the case's starting point. Any other attempt starts from whatever the game has. |

An attempt that is to start from whatever the game has never goes on from a fixed seed. When the last seed Engram wrote was a kept seed, a case's or the lab's, `SeedBook::plan` gives that attempt a new random seed. Without it, the attempts after the player goes back to **Game's own**, starts away from the case's starting point or ends a sweep could repeat the fixed case, and they would count in the statistics as cases the game dealt. The attempt's seed is logged as the game's own, because no option fixed it.

A saved case is bound to the percent its attempt started at, not to an anchor: anchors are found again at every analysis, and a place does not move. The seed of a case is not given to an attempt from another place, where it would be a case the player never saw.

The lab can ask for a seed too, through `holdSeed`: every coming attempt in practice mode then starts from that seed, whatever the player's option says, until the lab releases it, practice mode is left, tracking is turned off or the level is left. The hold ends at the latest on the first frame outside practice mode. A request outside practice mode is refused. The lab holds a seed for its replays, whose attempts are playback attempts.

### Where it happens

`SeedBook` (core) holds the level's option and saved cases and their file, and `SeedBook::plan` decides what an attempt gets from the mode, the start percent, the tolerance, the lab's seed, a new random number that is passed in, and whether the last seed written was a fixed one. It gives nothing outside practice mode, whoever asks.

`writeSeed` in `mods/engram/src/hooks/PlayLayer.cpp` is the only place where a mod of this repository writes the game's random state. It has two callers, both in practice mode on a tracked level:

- `seedAttempt` runs after the original `resetLevel` has returned, so nothing that the reset does to the state comes after it. It writes the planned seed, if there is one, and then reads the state back: that value is the attempt's seed, logged with what set it. Outside practice mode it returns before it reads or writes. It does no file access and no allocation beyond the case's name.
- `endSeedWork` runs when practice mode or the level is about to be left or tracking is about to be turned off, while the level is still tracked and in practice mode. It ends the lab's hold, and when the last seed Engram wrote was a fixed one, it writes a new random seed and says so in Geode's log. Whether the game seeds an attempt outside practice mode itself cannot be read in the bindings, and a state that a fixed seed decided must not be what a normal-mode attempt starts from.

Both callers read the mode themselves at the moment they act: `seedAttempt` takes it from `m_isPracticeMode` after the reset, as the attempt's own mode is taken, and `endSeedWork` reads `m_isPracticeMode` before it writes. The lab's seed is honored by `SeedBook::plan`, for an attempt in practice mode only, and `holdSeed` refuses outside practice mode. No hook on a way out of practice mode is needed for the rule that nothing is written outside it, and a way out that no hook sees cannot break it.

### Leaving practice mode

What a hook on a way out adds is promptness: the lab's hold ends at once, and `endSeedWork` can give the game a random seed back. A hook sees a way out only where the game calls the hooked function, and a build can inline a function into its caller ([Windows and macOS](#windows-and-macos)).

| Way out of practice mode | Nothing is written outside it | A fixed seed is not left behind |
| --- | --- | --- |
| The pause menu's button for normal mode | The mode is read at the respawn that follows. The lab's hold ends at the first frame or spawn outside practice mode, whatever led there. | The hook on `PauseLayer::onNormalMode`, before the original, and the hook on `PlayLayer::togglePracticeMode` where the game calls that function. Where both run, the second finds nothing to do. |
| The game's own key for practice mode, during play | The same. | The hook on `UILayer::handleAction` for `GJActionID::TogglePracticeMode`, before the original, and the hook on `PlayLayer::togglePracticeMode` where the game calls that function. A press that turns out not to leave practice mode gives the attempt in progress a new random seed, and the next attempt its own again. |
| A mod that calls `PlayLayer::togglePracticeMode`, as Practice Checkpoint Permanence's Integrated Normal Mode does | The same. | The hook on `PlayLayer::togglePracticeMode`, before the original. |
| Leaving the level, from the pause menu or the end screen | The tracker and its hold go with the play layer, and the next level's first spawn reads its own mode. | The hook on `PlayLayer::onQuit`, before the original. |
| Turning tracking off in the panel, in practice mode | Nothing is planned for an untracked level, and turning tracking off ends the lab's hold. | The panel calls `endSeedWork` before it turns tracking off. |
| A mod that clears `m_isPracticeMode` itself, or a play layer that goes away without `onQuit` | The mode is read at the respawn that follows. | Not covered. The fixed seed stays in the generator until the game or a seed option writes it again, because Engram writes nothing outside practice mode. |

Completing the level in practice mode, a restart from the pause menu and the pause menu's full restart are not ways out: the level stays in practice mode, the next attempt starts through `resetLevel`, and `seedAttempt` reads the mode there as at any respawn. If one of them does leave practice mode in the game without passing one of the hooks above, the respawn still reads the mode and writes nothing, and the fixed seed is left as in the table's last row. The bindings hold no body of `PauseLayer::onRestart`, `onRestartFull`, `PlayLayer::resetLevelFromStart` or `fullReset` to read it from.

Entering practice mode needs no hook. The attempt in progress then started outside practice mode and has no seed, and the first respawn in practice mode is where the option takes effect.

With tracking off there is no seed work at all, and on an untracked level the option cannot be set. The option is saved with the level, so it holds on the next visit, and the practice label and the seeds page say that it is on.

### Statistics

A **fixed seed** is one that Engram repeats: a kept seed, a saved case's, or the lab's. An attempt on one ran one case of the level, not the level as the game deals it, so `Attempt::countedInStatistics` leaves it out of the section tallies, the rolling and cold rates, mastery and the click statistics. It still started somewhere, which is what an anchor is about, so `Attempt::counted` takes it in for anchors. An attempt on a new random seed is the level as dealt and counts everywhere. The panel's totals name the number of attempts on a fixed seed.

What is left out is left out of everything that is worked out from entries: an hour on one case does not move the recommendation, and the first entries after it are that day's cold attempts although the player is warm. The cue helper's cues come from the statistics of the level as dealt, also during an attempt on a fixed seed.

`analyzeClicks` takes a case to give the click statistics of that case alone: the attempts that started within the tolerance of the case's starting point from exactly its seed, whatever set it, so that the game dealing the case by chance counts with the attempts that were given it. `ClickAnalysis::ofCase` says which case an analysis is of. The lab asks for this through `caseClickAnalysis`, and never has two cases in one comparison. A lab timing of one case is read only with the statistics of that case: the cue helper, whose statistics are of the level as dealt, uses none of them. Two seeds are one case only when they are the same number: the game's generator, as the bindings show it, never lets the bits above the low 31 reach a draw, but Engram does not rest on that.

### What is known, and how

Read in the bindings for 2.2091, at the commit that [`build.yml`](../../.github/workflows/build.yml) pins:

- `GameToolbox::fast_rand`, `fast_srand` and `getfast_srand` are inline on Windows, with their bodies in `bindings/2.2091/inline/GameToolbox.cpp`, and have addresses for macOS on Intel and on Apple Silicon. The Windows bodies read and write one 64-bit value at a fixed place in the game's own data. A call from a mod therefore reaches the game's generator on all three: on Windows the mod's copy of the body writes the game's variable, and on macOS the mod calls the game's function.
- `fast_rand` advances the state as `state × 214013 + 2531011` and returns bits 16 to 30 of the result.
- `RandTriggerGameObject::getRandomGroupID` draws once from it, and `GJBaseGameLayer::modifyObjectPhysics` draws for an advanced follow trigger. The cosmetic code whose bodies the bindings hold, such as the screen shake and the lightning flash, uses C's `rand()`, another generator, which Engram never touches.
- `GJBaseGameLayer` has `m_randomSeed`, `m_recordSeed` and `m_replayRandSeed`, and the bindings note that `m_recordSeed` is the seed at the last full reset. `CheckpointObject` and `GJGameState` have no member named as random state.
- The bindings hold no body of `PlayLayer::resetLevel` or `loadFromCheckpoint`. What the game does to the state at a respawn is not visible there.

Read in other mods, at the commits in [Prior art](prior-art.md#loom-gd-mega-overlay-and-the-seed):

- Loom, for 2.2091 on Windows and macOS, calls the same three functions, and writes the state after `resetLevel` has returned. That is the moment Engram uses.
- Loom and GD Mega Overlay keep the state with a practice checkpoint themselves and write it back after the checkpoint is loaded, so the game's checkpoint does not restore it.
- Practice Checkpoint Permanence does not read or write the state.

Not known from reading, and confirmed only by [the in-game checks](in-game-checks.md#seeds):

- That the game does not write the state between `resetLevel` returning and the attempt's first step. If it does, a seed Engram sets has no effect, and the checks show it at once.
- That the same seed from the same starting point gives the same case. It holds when every draw before the random part is made at a moment that the level and the starting point decide. A trigger that draws when the player touches something, or in an order that depends on where the player is, draws at a moment the player's clicks decide, and then one seed can give more than one case. The panel says so while a fixed seed is in use.
- What else draws from the generator. The bodies of most triggers are not in the bindings.
- Whether the game seeds an attempt itself at a full reset. The write in `endSeedWork` exists because this is not known.
- That the place the Windows bodies write to is the generator's state in this build. Loom's use of the same functions on Windows speaks for it.
- Which of the game's ways out of practice mode pass `PlayLayer::togglePracticeMode`. The bindings give the function an address on all three platforms, and addresses for `PauseLayer::onPracticeMode` and `onNormalMode`. Practice Checkpoint Permanence's source notes that the build for Windows has `togglePracticeMode` inlined in `PauseLayer::onPracticeMode`, the pause menu's way in, and hooks that function on Windows as well. Whether the same holds for `onNormalMode`, the way out, on any platform is not known, and neither is whether it holds for `UILayer::handleAction`, which handles the game's key for practice mode. That is why Engram hooks all three.

A level that makes its own randomness out of item counters, as Limbo does, draws nothing from the generator at the moment that matters, and no seed decides it.

Another mod that sets the state at a respawn and Engram do not add up: the hook on `resetLevel` that runs last decides. Loom does it while it replays with its seed option on, and Mega Hack's source cannot be read. The attempt's logged seed is what Engram read back after its own write, so a later write by another mod is not in it.

## Storage

Everything is under the mod's save directory. [Formats](formats.md) describes the files.

`levels.json`, `lab.json` and `seeds.json` hold what the player chose or what took a sweep to find, and each is rewritten whole. `takeIn` (core) reads all three by one rule: a file that is not understood is moved aside, and one that cannot be read or moved is never saved over.

A level's key is its ID for an online level, `main-<id>` for a main level, and `editor-<slug>-<hash>` of its name for an editor level, which has no ID of its own.

## Windows and macOS

The mods are the same code on Windows and on macOS. The game is not the same build: its functions are at other addresses, a function can be inlined in one build and not in the other, and its classes are laid out differently. The mods name the game's functions and members only through Geode's bindings, which hold both builds.

What the mods rely on was read for macOS in the bindings at the commit that [`build.yml`](../../.github/workflows/build.yml) pins, in the Geode loader's source (SDK 6.1.0), and in other mods at the commits that [Prior art](prior-art.md) names. Reading does not show what the game does: [In-game checks](in-game-checks.md#on-a-mac) lists what a person confirms on a Mac.

- **Hooks.** Every function that Engram, the lab and the installer hook has an address for Windows, for macOS on Intel and for macOS on Apple Silicon. An address does not show that the game calls the function everywhere, because a build can also inline it into a caller, and a hook misses such a call. Mods for 2.2091 that run on macOS hook most of the same functions there, with no other path for it: Blitzkrieg hooks `PlayLayer::init`, `resetLevel`, `destroyPlayer`, `levelComplete`, `updateTimeWarp` and `postUpdate`, `PauseLayer::customSetup` and `LevelInfoLayer::init`. Death Tracker hooks `GJBaseGameLayer::handleButton` and `MenuLayer::init`. Practice Checkpoint Permanence hooks `PlayLayer::togglePracticeMode`, as Engram and the lab do, and notes that the build for Windows has that function inlined in `PauseLayer::onPracticeMode` ([Leaving practice mode](#leaving-practice-mode)). Click Between Frames hooks `GJBaseGameLayer::update` and `processCommands`. None of them hooks `PlayLayer::onQuit`, `PauseLayer::onNormalMode` or `GJBaseGameLayer::processQueuedButtons`, so for these three nothing but the address speaks for macOS. Where the hook on `onQuit` does not run, an attempt that is open when the level is left is still closed, as `aborted`, when the play layer is destroyed, and the lab's state goes with the layer. Where the one on `processQueuedButtons` does not run, a click is logged without a timestamp. Where the one on `onNormalMode` does not run, the hook on `togglePracticeMode` is what is left for the pause menu's way out of practice mode.
- **Inlined functions.** `GJBaseGameLayer::queueButton` and `shouldUseSubstepForButton` and `GJGameLevel::isPlatformer` are inline on Windows and have addresses on macOS. `GJBaseGameLayer::getModifiedDelta` is inlined on macOS, which Click Between Frames works around. No mod here hooks any of the four. Two of the lab's hooks for Click Between Frames are compiled for Windows only, because Click Between Frames does its work on a ship's rotation there only ([Inputs inside a step](lab.md#inputs-inside-a-step)). All others are the same on both platforms.
- **Members.** For 2.2091 the bindings check the sizes of classes and the place of no member that the mods read, on either platform. For macOS they check among others `LevelSettingsObject`, `FMODAudioEngine` and `UILayer`, and for Intel also `PlayerObject`, `GJGameLevel` and `CheckpointObject`. They do not check `PlayLayer` or `GJBaseGameLayer` there, only for Windows and Android. The two builds for macOS compute for both the sizes that are checked for Android, where all but three of the classes that both platforms check have the size they have on macOS, and the mods read none of the three.
- **The input clock.** On macOS Geode stamps a key or mouse event with the event's own time, `NSEvent.timestamp`, and `getInputTimestamp()` returns `NSProcessInfo.systemUptime` (`loader/src/platform/mac/input.mm` and `util.mm`). Both count the seconds that the Mac has been awake since it started, so a click's timestamp minus the clock at the spawn is the time since the spawn, as on Windows.
- **Sound.** The cue helper calls the same FMOD functions on both platforms. How long a tick takes from the mixer to the ear is the machine's own, which **Tick offset** is for.
- **Files.** Every path comes from Geode. On macOS the mods folder is inside the application, `Geometry Dash.app/Contents/geode/mods`, and a mod's save folder is `~/Library/Application Support/GeometryDash/geode/mods/<mod ID>` (`loader/src/platform/mac/util.mm` and `loader/src/loader/Dirs.cpp`).
- **The standard library.** The mods are built for macOS 11 and later, which is Geode's own limit and is set in the root `CMakeLists.txt`. The standard library of macOS has `std::from_chars` for floating point only from macOS 26, so the build refuses it, and the Death Tracker importer reads a number without it.
