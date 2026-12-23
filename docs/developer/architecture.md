# Architecture

## Two layers

```text
game ──hooks──▶ Tracker ──▶ AttemptRecorder ──▶ attempts.jsonl
                   │
                   ▼
        LevelLog ──▶ discoverAnchors ──▶ analyze ──▶ recommend ──▶ panel, practice label
```

- **The core** (`core/`) holds everything that can be computed from a log: reading and writing records, anchor clustering, statistics, mastery, scheduling, the importers, the export, the attempt recorder, the opt-in store, the speed monitor and the short English texts. It uses the C++ standard library and nlohmann/json, and no Geode or Cocos type. Its tests run natively.
- **The mod layer** (`src/`) reads the game and draws the UI. It turns game events into calls on the core and core results into nodes. Logic that can be tested belongs in the core.

The core does not throw on input it cannot read: it returns an error, or skips the record and counts it. The mod layer still catches at each call into analysis, import and export, so that nothing escapes into the game's call stack.

## Hooks

Every hook calls the original with the arguments it received and returns what the original returned. None changes input, physics, speed or hitboxes.

| Hook | When | What Engram does |
| --- | --- | --- |
| `PlayLayer::init` | before the original | Creates the level's `Tracker`. The first spawn can happen inside the original. |
| `PlayLayer::resetLevel` | before the original | Ends an attempt still in progress as aborted, at the player's position. |
| `PlayLayer::resetLevel` | after the original | Reads the spawn position and the mode and opens an attempt. Refreshes the practice label. |
| `PlayLayer::destroyPlayer` | around the original, outermost | Reads the position before; after, records a death if the player is dead, or flags noclip if a hit did not kill. |
| `PlayLayer::levelComplete` | before the original | Records a completion. |
| `PlayLayer::onQuit` | before the original | Ends an attempt in progress as aborted. |
| `PlayLayer::updateTimeWarp` | after the original | Remembers the level's time warp for the speed monitor. |
| `PlayLayer::postUpdate` | after the original | Samples frame timing, flags the game's own ignore-damage option, hides the label outside practice mode. |
| `PauseLayer::customSetup` | after the original | Adds the Engram button to `left-button-menu`. |
| `LevelInfoLayer::init` | after the original | Adds the Engram button to `left-side-menu`. |

`destroyPlayer` runs at `Priority::First`, so the original and every other mod's hook have run by the time Engram looks at the result. A mod that prevents the death is therefore seen as "hit, not dead".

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
2. Groups are taken in order: exact values before whole-percent buckets, then by weight, heaviest first.
3. A group joins the nearest existing cluster whose centre is within the tolerance. Otherwise it becomes a new cluster, centred on itself.
4. A cluster is an anchor when its weight reaches the minimum support and it lies before the level end. The level start is a cluster from the beginning and always an anchor.

Centres are real spawn points and are never moved, so a cluster is at most two tolerances wide and a trail of one-off checkpoints cannot chain two anchors together.

### Tolerance

Spawns from one start position or one checkpoint repeat exactly: restoring a checkpoint is deterministic. The tolerance therefore does not absorb noise. It absorbs a checkpoint that the player places again in roughly the same spot.

The setting is a distance in blocks, 3 by default (90 units, about 0.3 seconds at normal speed). The mod converts it to percent with the level's length: `blocks × 30 / m_levelLength × 100`. For a level whose percent is time-based this is the distance at the level's average speed. When no length is known, the core's default of 0.3 percent stands.

Imported history is in whole percents. Such a start is a bucket one percent wide, and it joins an anchor when the anchor lies within the tolerance of the bucket.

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
- **Cold**: the first `coldAttemptsPerDay` entries of each calendar day, in the attempt's own time zone.
- **Attempts to criterion**: the entry count at which `acquirePasses` passes first fit in `acquireWindow` consecutive entries. Reaching it once makes the span acquired for good.
- **Mastery**: new with no entries; acquiring until acquired; maintenance while acquired, the most recent `coldDays` decided days each have at least `coldPassesPerDay` cold passes, and the rolling tally has at least `warmPasses` passes; review otherwise.

A day is decided when its cold attempts can no longer change the answer: enough passes already, or too many fails. Undecided days are skipped.

Aggregates have no time. They add to anchor support and to a separate `imported` tally, and to nothing else. Flagged attempts are left out of everything unless `countFlagged` is set.

## Schedules

`recommend` returns the anchor to start from, the boundary to reach, and a reason.

- **Blocked**: the first section that is not acquired; then the first that is not in maintenance; then full runs.
- **Interleaved review**: the section with the highest weight of `weightCold × (1 − cold rate) + weightRecency × staleness + weightEnd × position`. Staleness is `1 − 0.5^(days since last practised / recencyHalfLifeDays)`, and position is the section's end percent. A section with no cold attempts counts as a cold rate of 0, and one never practised as fully stale. The section the last `interleaveRun` starts were all on is skipped, and later sections win ties.
- **Backward chain**: the latest anchor whose run to 100 has fewer than `stablePasses` passes in its last `stableWindow` entries.
- **Growing windows**: windows of one section, then two, and so on, each sliding by one section; the first window with fewer than `windowPasses` passes.

The current time is passed in, so the scheduler is a pure function of the log, the settings and the clock.

## Flags

- **Noclip**: the game's ignore-damage option is on during the attempt, or `destroyPlayer` returns with the player alive for an object that is neither the first object of the attempt nor the game's anti-cheat spike, outside the end animation. The game calls `destroyPlayer` once per attempt with its anti-cheat spike and expects the player to live.
- **Speedhack**: `SpeedMonitor` compares game time with real time over a sliding window of frames, against the level's own time warp. Sampling starts once the player has moved five units from the spawn and stops while paused or dead. A stall longer than 0.2 seconds discards the window.

Both detectors follow Blitzkrieg's; see [Prior art](prior-art.md). A flag excludes an attempt from statistics, so the panel's totals name the number of flagged attempts.

## The tracker

`Tracker` (mod layer) is one visit to a level. The play layer owns it.

- It creates the session ID, and reads the level's opt-in.
- With tracking on it holds the level's log in memory and an open `LogWriter`. Each closed attempt is appended to the file, flushed, and added to the in-memory log.
- `setTracking(false)` discards the attempt in progress and closes the file. `setTracking(true)` reads the log and opens the file; recording starts at the next spawn.
- `guidance()` analyses the in-memory log for the panel. `guidanceForLabel()` does the same for the practice label at each respawn, but no more often than once a second or 200 times the cost of the last analysis, whichever is longer.

On the level page there is no tracker. The panel reads the log file and analyses it directly.

## The practice label

The label is created the first time a tracked level is played in practice mode. `resetLevel` sets its text and shows it; `postUpdate` hides it on the first frame where the level is not both tracked and in practice mode, whichever path led there.

## Storage

Everything is under the mod's save directory. [Formats](formats.md) describes the files.

A level's key is its ID for an online level, `main-<id>` for a main level, and `editor-<slug>-<hash>` of its name for an editor level, which has no ID of its own.
