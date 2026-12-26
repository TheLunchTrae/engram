# Formats

Engram writes six kinds of file under the mod's save directory (`<Geometry Dash save folder>/geode/mods/thelunchtrae.engram/`) and reads two kinds of earlier history.

```text
levels.json                          the per-level opt-in
levels/<level key>/attempts.jsonl    one level's attempt log
levels/<level key>/clicks.jsonl      one level's click log
levels/<level key>/lab.json          the lab's timings and the cue tags for one level
levels/<level key>/seeds.json        one level's seed option and saved cases
exports/<level key>/level-<local time>.json
exports/<level key>/session-<session id>.json
```

A session export is named after its session ID only when the ID is made of letters, digits and dashes. Any other ID, which can only come from an edited log, is replaced by the local time in the file name.

The installer writes no files of its own design: [The installer](installer.md) names the saved values it keeps, the fields it reads of a release and of the beta list, and the package files it writes.

## Going back to an earlier version

The installer can replace a mod with an earlier version: an earlier release, or the latest release in place of a beta. The earlier version then meets files that a later one wrote. Every release of Engram reads and writes the same form of each file here, the one this page describes, so today a step back loses nothing.

When a format's version is raised, an earlier Engram does this with a file of the later form:

| File | What an earlier version does |
| --- | --- |
| `attempts.jsonl`, `clicks.jsonl` | Skips and counts each line whose `v` it does not know, and never rewrites it. Those attempts are missing from its statistics and count again after an update. |
| `levels.json` | Renames the file to `levels.json.corrupt` and reads it as empty: no level is tracked. A later version reads the new `levels.json`, so the earlier choices come back only when the file is renamed back by hand. |
| `lab.json` | Renames the file to `lab.json.corrupt` and reads it as empty: the level has no lab timing and no cue tag. They come back only when the file is renamed back by hand, under a version that reads it. |
| `seeds.json` | Renames the file to `seeds.json.corrupt` and reads it as empty: the level has no saved case and the seed is the game's own. The cases come back only when the file is renamed back by hand, under a version that reads it. |
| An export | Is not read back by Engram. |

`levels.json`, `lab.json` and `seeds.json` are written whole from the fields a version knows (`prefs.cpp`, `cues.cpp` and `seeds.cpp` in Engram's core). A field that a later version adds without raising `v`, as `cue_tags` is in `lab.json`, is read as absent by a version from before it and is gone once that version saves the file.

A version from before the seed options does not know `seeds.json` and leaves it alone. It reads an attempt's `seed`, `seed_from` and `case` as absent, as it does every field it does not know, so it counts an attempt on a fixed seed in section and click statistics. The log keeps the fields, and the attempts are left out again after an update.

The installer cannot tell which case a step back is, so it warns before every one that an earlier version may not read everything a newer one saved. A change that raises `v` of `levels.json` says so in the mod's changelog.

A level key is the level's ID for an online level, `main-<id>` for a main level, and `editor-<slug>-<hash>` for an editor level, where the slug and the FNV-1a hash come from the level's name. The slug is the name's ASCII letters, in lowercase, and digits, with one hyphen for every run of other bytes, cut at 40 characters. The hash is of every byte of the name. A key is ASCII whatever the name holds and whatever locale the game runs under: it names a folder and an entry of `levels.json`.

## The attempt log

`attempts.jsonl` is [JSON Lines](https://jsonlines.org): one JSON object per line, UTF-8, only ever appended. Every object carries `type` and `v`, the log version, which is `1`.

The writer does not buffer: each record, or each block of import records, goes to the file in one write. If a write fails or the file ends in a line without a newline, the writer starts its next record on a new line, so a torn write costs one line and the records after it are read normally.

A reader skips a line it cannot use, counts it, and never rewrites it. A line is skipped when it is not an object, when `type` or `v` is missing, when `v` is not the integer `1`, when the type is unknown, when a required field is missing, or when a field that is present has the wrong JSON type or a value outside its range. A field set to `null` counts as absent. The required fields are `start_pct`, `end_pct` and `outcome`, plus `t` for an attempt, `count` for an aggregate and `source` for an import.

| Field | Range |
| --- | --- |
| `start_pct`, `end_pct`, `pct_res` | 0 to 100 |
| `t`, `dur_ms` | 0 to the year 3000, in milliseconds |
| `tz` | −1440 to 1440 |
| `start_x`, `end_x` | −10¹² to 10¹² |
| `level_len` | 0 to 10¹² |
| `level_version` | 1 to 2,147,483,647 |
| `count` | 1 to 1,000,000,000 |
| `level_id` | any 64-bit integer |
| the counts of an `import` line | 0 to 2,147,483,647 |
| `seed` | a string of decimal digits, 0 to 18,446,744,073,709,551,615 |

A seed is a string and not a number, here and in every file, because it is a 64-bit value and a reader that keeps numbers as doubles rounds one above 2⁵³.

The writer writes only lines its own reader accepts. `imported` is written for other readers; Engram derives it from `source`.

A log that exists and cannot be read to its end, or something in its place that is not a file, is not treated as an empty or a shorter log: nothing is recorded for the level until it can be read.

Lines are in the order they were written. Imported attempts are older than the lines before them; analysis sorts by time.

### `attempt`

```json
{"type":"attempt","v":1,"level_id":128,"id":"1766473200123-a3f9-12","session":"1766473200123-a3f9",
 "t":1766473215500,"tz":60,"dur_ms":8421,"mode":"practice","start_x":12045.5,"start_pct":41.2034,
 "end_x":15230.25,"end_pct":52.1101,"outcome":"died","speedhack":false,"noclip":false,
 "source":"live","imported":false,"pct_res":0,"level_len":29230.0,"level_version":3}
```

| Field | Meaning |
| --- | --- |
| `level_id` | The game's level ID. 0 for an unpublished editor level. |
| `id` | The attempt's own name: its session, a dash, and the number of the spawn within the session, counted from 1. The attempt's click track carries the same name. Optional: imported attempts have none. |
| `session` | The visit the attempt belongs to: `<Unix ms at level entry>-<4 hex digits>`. Imported attempts use `imported`. |
| `t` | Attempt start, milliseconds since the Unix epoch, UTC. |
| `tz` | Local offset from UTC at `t`, in minutes. Practice days are computed from `t + tz`. |
| `dur_ms` | Real time from spawn to end. It includes time spent paused. |
| `mode` | `normal`, `practice`, `startpos`, or `unknown` for imported runs whose source does not say. Read at the spawn. |
| `start_x`, `end_x` | World x, two decimals. `null` for imported attempts. |
| `start_pct`, `end_pct` | The game's percent, four decimals. A completion ends at 100. |
| `outcome` | `died`, `completed` or `aborted`. |
| `speedhack`, `noclip` | Flags. A flagged attempt is left out of statistics unless the player chooses otherwise. |
| `playback` | `true` when Engram Lab played inputs back during the attempt. Written only when true. Such an attempt counts toward no anchor and no statistic, whatever the player chose for flagged attempts. |
| `seed` | The seed the attempt started from: the state of the game's random generator at the spawn, after anything Engram set, as a string of decimal digits. Written for an attempt in practice mode, the only mode Engram reads the state in. Optional. |
| `seed_from` | What set the seed: `fresh`, `kept`, `case` or `lab` when Engram did, for the player's seed option or for the lab's replays. Absent, or `game`, when it is the game's own; a line with any other value is skipped. An attempt with `kept`, `case` or `lab` is on a fixed seed: it counts toward its anchor and toward no section or click statistic ([Architecture](architecture.md#the-seed)). |
| `case` | The name of the saved case, when `seed_from` is `case`. |
| `source` | `live`, `death-tracker` or `gd-native`. |
| `imported` | `true` when `source` is not `live`. |
| `pct_res` | Width of the bucket the percents were rounded down into: 0 for exact values, 1 for whole percents. |
| `level_len` | The level's length in world units when known. Optional. |
| `level_version` | The version of the level that was played: the game's own number for it, `GJGameLevel::m_levelVersion`. Absent when the game has none, as 0 says, and in records of a source that does not say. See [below](#the-levels-version). |

#### The level's version

A level key does not change when the level does, so one log can hold attempts at two versions of a level. The percents of the two do not name the same places when the length changed, and their x do not when a click's place moved. `level_version` tells the attempts apart. Nothing leaves any out by it: an update that moved nothing would take a good record away. The panel's totals name the attempts whose version is known and is not the level's own.

What is known about `m_levelVersion`, from the 2.2091 bindings: the game asks its server for a level's death data by the level's ID and version, `GJGameLevel::levelWasAltered` raises it by one when a level that had been uploaded is changed in the editor, and `EditLevelLayer::onTest` discards a saved platformer run that has another version than the level. It does not change with every edit, so two layouts of a level under construction can carry the same number. That an update from the level page raises it is not in the bindings: [In-game checks](in-game-checks.md#recording) confirms it.

### `aggregate`

A count of identical imported runs with no timestamps.

```json
{"type":"aggregate","v":1,"level_id":128,"mode":"normal","start_pct":0,"end_pct":57,
 "outcome":"died","count":212,"source":"gd-native","imported":true,"pct_res":1}
```

### `import`

Written once, as the last line of a history import. Its presence blocks another import for the level.

```json
{"type":"import","v":1,"source":"death-tracker","t":1766473300000,"attempts":132,"aggregates":57,
 "aggregate_runs":5310,"skipped_cheated":3,"skipped_overlap":12,"skipped_invalid":0,"note":"general.dt"}
```

The counts describe what the import produced and what it left out: cheated runs, runs Engram had already logged itself, and entries it could not read.

An import is one write: its attempts, its aggregates and then the marker. If the write fails part way the marker is missing, so the import can be run again. The second run leaves out the records the log already holds, one for one: two identical runs are two records. An attempt is the same record whatever its `tz`, and an aggregate whatever its `count`, because the local offset is worked out at each run and a count can have grown. A second run reads the source the first one began with, so a log never holds imported records of both sources. An import whose marker the reader would refuse is not written at all.

## The click log

`clicks.jsonl` holds the inputs of the attempts that log clicks: one line per attempt, written when the attempt's record is written to the attempt log. It is JSON Lines with the attempt log's rules: only ever appended, each line one unbuffered write, and a line the reader cannot use is counted and skipped. The log version `v` is `1`.

```json
{"type":"clicks","v":1,"attempt":"1766473200123-a3f9-12","clicks":[
 [4812,1,1,1,20050.125,12045.5,315.25,43.3712,20413.4,311.58],
 [4840,0,1,1,null,12081.86,341.5,43.5021,20530.1,311.58]]}
```

`attempt` is the `id` of the attempt the inputs belong to. An attempt that logs clicks and has no inputs still has a line, with an empty `clicks`. `truncated` is `true` when the attempt had more than 20,000 inputs and the rest are missing; it is written only when true, and such a track is left out of click statistics.

An attempt's track does not have the release that [the game itself begins an attempt with](architecture.md#click-logging) while the jump button is up. A line whose first click is a release of button 1 by player 1 is read without that click.

The log is read whole on the main thread, when a tracked level is entered and when its panel is opened on the level page, so its reader is quick with the lines that Engram writes: `PlainLine` in `clicks.cpp` reads a line spelled exactly as `encodeLine` spells it, without a JSON document. Any other line goes through the JSON parser, by the same rules. On a shared 4-core Linux machine, 20,000 attempts of 49 inputs (63 MB) took about 0.25 seconds to read, and 50,000 of them (158 MB) about 0.7 seconds.

Each click is an array of ten values, in the order the game applied the inputs:

| Index | Value | Range |
| --- | --- | --- |
| 0 | `step`: the game's step counter, `m_gameState.m_currentProgress`, when the input was applied. It restarts at a level start and a start position and continues from a checkpoint's value. | 0 to 4,294,967,295, an integer |
| 1 | `push`: 1 for a press, 0 for a release. | 0 or 1 |
| 2 | `button`: the game's button number. 1 is jump, 2 is left, 3 is right. | 1 to 3 |
| 3 | `player`: 1 or 2, the player whose key the input came from. | 1 or 2 |
| 4 | `time_ms`: the input's own timestamp, in milliseconds since the attempt's spawn, three decimals. `null` when the input did not reach the game through its input queue, or when its timestamp is earlier than one second before the spawn or later than a day after it. | −10¹⁰ to 10¹⁰, or `null` |
| 5, 6 | `x`, `y`: where the player that the input moves was, three decimals. [Architecture](architecture.md#click-logging) says which player that is. | −10¹² to 10¹² |
| 7 | `pct`: the game's percent, five decimals. | 0 to 100 |
| 8 | `song_ms`: where the level's song stands at this point of the level, one decimal. It is the level's own time plus the song offset of the level's settings, so it is the same in every mode, whether or not music plays. | −10¹⁰ to 10¹⁰ |
| 9 | `speed`: how fast x was advancing, in units per second of real time, two decimals. 0 when not known. | 0 to 10⁷ |

A line is skipped when `type` is not `clicks`, `v` is not `1`, `attempt` is missing or empty, `clicks` is not an array of at most 20,000 arrays, `truncated` is there and is neither a boolean nor `null`, or any click has another length, a value of the wrong JSON type, or a value outside its range. The writer brings a value read from the game into its range before writing: a value that is not a number becomes 0, and a timestamp outside its range becomes `null`.

A click track whose attempt is not in the attempt log is ignored. The attempt record is written first, so a crash between the two writes leaves an attempt without a track, which click statistics leave out.

## The lab timings file

`lab.json` holds the click timings that Engram Lab found for a level, and the cue tags the player gave its clicks in the lab's panel. It is rewritten whole, through a temporary file, on every change.

```json
{
  "v": 1,
  "timings": [
    { "push": true, "button": 1, "player": 1, "anchor_pct": 39.5, "place": 2, "first_x": 11872.4,
      "baseline_x": 12045.5, "x": 12043.2, "low_x": 12039.3, "high_x": 12047.1,
      "low_open": false, "high_open": true, "grain": 0.125, "clicks": 2,
      "time_ms": 1766473300000 }
  ],
  "case_timings": [
    { "push": true, "button": 1, "player": 1, "anchor_pct": 39.5, "place": 2, "first_x": 11872.4,
      "baseline_x": 12045.5, "x": 12044.1, "low_x": 12041.0, "high_x": 12047.1,
      "low_open": false, "high_open": false, "grain": 0.125, "clicks": 1,
      "time_ms": 1766473400000, "case_start_pct": 39.5, "case_seed": "8712345678901234567" }
  ],
  "cue_tags": [
    { "push": true, "button": 1, "player": 1, "anchor_pct": 39.5, "place": 2,
      "low_x": 12039.3, "high_x": 12047.1, "first_low_x": 11871.0, "first_high_x": 11874.6,
      "cue": "audio" }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `push`, `button`, `player` | The input, as in the click log. |
| `anchor_pct`, `place`, `first_x` | Which click of the level the timing is for, with `baseline_x`: the percent of the anchor that the click's section started at, the click's place among its player's inputs of the replayed run in that section, counted from 0, and where the first of those inputs was. All three are absent when the run began inside the section. |
| `baseline_x` | Where the click was in the run the lab replayed. |
| `x` | Where the lab recommends the click. |
| `low_x`, `high_x` | The window: the replayed run still passed with the click earlier or later, down to `low_x` and up to `high_x`. |
| `low_open`, `high_open` | Whether that end of the window is open: the lab did not look further, and the click may pass there. |
| `grain` | The share of a step that the window's ends are known to: `1` for a window found in whole steps, and `0.125` for one whose ends the lab found inside steps ([The lab](lab.md#inside-a-step)). The click passes for that much of a step beyond the width from `low_x` to `high_x`. |
| `clicks` | How many clicks the lab moved together to find the timing: 1 for a click on its own. |
| `time_ms` | When the lab found it, milliseconds since the Unix epoch. |

`case_timings` is there once the lab has found a timing of one case ([The lab](lab.md#one-case-at-a-time)). An entry has the fields of a timing and the case: where its attempts start as `case_start_pct`, in percent, and the seed as `case_seed`, in digits, as in the attempt log. The list is apart from `timings` so that a version that does not know of cases takes none of them for a timing of the whole level. An entry without a case that can be read, or with a start outside 0 to 100, is left out.

`cue_tags` is there once the player has tagged a click. A tag has the input as `push`, `button` and `player`, the position of its section's anchor when the click was tagged as `anchor_pct`, in percent, the click's place among its player's clicks of the pattern as `place`, counted from 0, the click's surviving range when it was tagged as `low_x` and `high_x`, the surviving range of the player's first click there then as `first_low_x` and `first_high_x`, and `cue`: `visual`, `audio` or `none`, what the player times the click by. The anchor says which section the tag belongs to, and the place and the two ranges say which click of that section it is for ([Architecture](architecture.md#the-interface-for-other-mods)). A new tag replaces every tag that is for the click, and a click whose tag the player takes away has no entry. A tag stays in the file while no section starts within the anchor tolerance of its `anchor_pct`, and no click has it then. A file is not taken in, as below, when a tag in it lacks a field, holds a value of the wrong type or a number that is not finite, names a button other than 1 to 3 or a player other than 1 or 2, has an `anchor_pct` outside 0 to 100, has a `place` outside 0 to 100,000, has `low_x` above `high_x` or `first_low_x` above `first_high_x`, or has a `cue` that is not one of the three. Engram refuses to store such a tag.

The lab does not find the player's tags again, so the file is treated as `seeds.json` is. One that is read and is not an object with `v` equal to `1`, an array `timings` and, where they are there, arrays `case_timings` and `cue_tags`, or that holds a tag this version would not have written, is renamed to `lab.json.corrupt`, or `lab.json.corrupt.2` and so on when that name is taken, and read as empty. One that cannot be read, or cannot be renamed, is left in place, and nothing is saved over it until the level is entered again or its tracking is switched on again. Geode's log names the file in both cases.

A new timing replaces an earlier one for the same click: the same input of the same case with a `baseline_x` within 10 units, at the same `place` in a section that starts within the anchor tolerance, with a `first_x` within 10 units. A timing without a place replaces only one without a place. [Architecture](architecture.md#the-cue-helper) says which click a timing is read for. An entry is left out when it lacks a field, holds a value of the wrong type or a number that is not finite, names a button other than 1 to 3 or a player other than 1 or 2, has `low_x` above `high_x`, has a `grain` that is not above 0 and at most 1, has `clicks` outside 1 to 1,000, or has only some of `anchor_pct`, `place` and `first_x`, an `anchor_pct` outside 0 to 100, or a `place` outside 0 to 100,000. Engram refuses to store a timing it would leave out when reading.

## The seeds file

`seeds.json` holds a level's seed option and its saved cases. It is rewritten whole, through a temporary file, on every change the player makes on the panel's seeds page.

```json
{
  "v": 1,
  "option": "case",
  "case": "Left path",
  "cases": [
    { "name": "Left path", "start_pct": 12.5, "seed": "1766473200123" },
    { "name": "Right path", "start_pct": 12.5, "seed": "18446744073709551557" }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `option` | What Engram does with the seed of an attempt in practice mode: `game` for nothing, `fresh` for a new random seed at every attempt, `kept` for the seed in `kept`, `case` for the seed of the case named in `case`. |
| `kept` | The kept seed, as a string of decimal digits. There while `option` is `kept`. |
| `case` | The name of the case in use. There while `option` is `case`. |
| `cases` | The saved cases, in the order they were saved, at most 64. |
| `name` | A case's name: 1 to 24 characters out of letters, digits, spaces and ``- _ . , ' ( ) # + ! ? & :``, with no space at either end and no two in a row. No two cases have names that differ only in the case of their letters. |
| `start_pct` | Where the attempt the seed was taken from started, in percent. The case's seed is given only to attempts that start within the anchor tolerance of it. |
| `seed` | The case's seed, as a string of decimal digits. |

A missing file is a level with the game's own seed and no saved case. The cases cannot be found again, so the file is never read as a shorter list:

- A file that is read and is not an object with `v` equal to `1` and an array `cases`, or that holds a case this version would not have written, is renamed to `seeds.json.corrupt`, or `seeds.json.corrupt.2` and so on when that name is taken, and read as empty. The panel says so.
- A file that cannot be read, or cannot be renamed, is left in place, and nothing is saved for the level until it is entered again. The panel says so.
- An `option` that is missing, is not one of the four, or names a seed or a case that the file does not hold is read as `game`, and the cases are kept.

## The opt-in file

`levels.json` holds what the player chose per level. It is rewritten whole, through a temporary file, on every change.

```json
{
  "v": 1,
  "levels": {
    "128": { "tracked": true, "scheduler": "interleaved", "name": "Level name" }
  }
}
```

A level with no entry, or with `tracked` not `true`, is not tracked. `scheduler` is `blocked`, `interleaved`, `backward-chain` or `growing-windows`, and is absent until the player picks one.

A file that is read and is not an object with `v` equal to `1` and an object `levels` is renamed to `levels.json.corrupt`, or `levels.json.corrupt.2` and so on when that name is taken, and read as empty: nothing is tracked, and nothing in the file is overwritten. A file that cannot be read or renamed is left in place, and Engram saves no choices until the game is restarted. In both cases Geode's log names the file, and for the rest of that run of the game the panel says so on every level that is not tracked, in place of the note that tracking is off.

## The export schema

Exports are single JSON documents with `"schema": "engram.export"` and `"schema_version": 1`. The version changes when a field changes meaning or is removed; added fields do not change it.

| Field | Meaning |
| --- | --- |
| `kind` | `level` or `session`. |
| `generated_at_ms`, `mod_version` | When and by which version. |
| `level` | `id`, `key`, `name`. |
| `session` | The session ID. Session exports only. |
| `config` | The thresholds the statistics were computed with. |
| `anchors` | `index`, `pct`, `x`, `support`, `level_start`. |
| `sections` | One entry per section; see below. |
| `ranges` | The same for every range of two or more sections that has entries or imported runs. |
| `recommendation` | `mode`, `start_anchor`, `end_boundary`, `start_pct`, `end_pct`, `complete`, `reason`. Level exports only. |
| `click_sections` | Click statistics, one entry per section; see below. Level exports only. |
| `ranked_clicks` | Every click a death is put down to, most deaths first: `section`, `pattern`, `click`, `deaths`, `killer`. Level exports only. |
| `cues` | Where the cue helper marks killer clicks: `push`, `button`, `player`, `section`, `x`, `from_lab`. Level exports only. |
| `lab_timings` | The timings of the lab timings file, those of one case with their `case_start_pct` and `case_seed`. Level exports only. |
| `cue_tags` | The cue tags of the lab timings file. Level exports only. |
| `saved_cases` | The saved cases of the seeds file: `name`, `start_pct`, `seed`. Level exports only. |
| `attempts` | The attempt records, as in the log, with `level_version`, `seed`, `seed_from` and `case` where the log has them. |
| `click_tracks` | The click tracks of the exported attempts; see below. |
| `aggregates`, `imports` | The other log records. Level exports only. |

A section or range has `first_section`, `last_section`, `from_pct`, `to_pct`, `mastery`, `attempts_to_criterion`, `last_practiced_ms`, `cold_days_met`, `days_practiced`, and the tallies `all`, `started`, `ran_in`, `rolling`, `cold`, `recent_cold`, `recent_cold_days` and `imported`, each with `passes` and `total`. `recent_cold` holds the cold attempts of the most recent days that could be judged, as many days as `cold_days` says, and `recent_cold_days` how many of those days held. Imported attempts are in `all`, `started`, `ran_in` and `rolling`, and are left out of `cold`, of the numbers worked out from it and of `attempts_to_criterion`.

A session export uses the anchors of the whole log and the attempts of one session. Its statistics describe that session alone, so mastery in a session export is not the level's mastery. Click statistics need more passes than one session has, so a session export has the session's click tracks and no click statistics.

### Click statistics

An entry of `click_sections` has `section`, `from_pct`, `to_pct`, `state`, `passes`, `deaths`, `unattributed_deaths`, `other_passes` and `patterns`. `passes` and `deaths` count the section's entries that have a click track. `state` is `too_few_passes`, `backwards`, `no_pattern` or `ready`, and `patterns` is empty unless it is `ready`. [Architecture](architecture.md#click-statistics) says how each value is computed.

A pattern has `passes`, `deaths`, `shared_deaths`, `clicks`, `links` and `chains`. `shared_deaths` counts the deaths that do not tell the pattern from another one. A click of a pattern has:

| Field | Meaning |
| --- | --- |
| `index` | The click's place in the pattern, from 0. |
| `push`, `button`, `player` | The input. |
| `pct`, `song_ms`, `speed` | The click's median percent, song time and x speed over the pattern's passes. |
| `low_x`, `high_x` | The range of x the click has in passes. |
| `centre_x` | The middle of that range when deaths mark both of its ends, and otherwise the median x in passes. |
| `typical_x`, `spread_x`, `samples` | The median x over every run that got as far as the click on the pattern, the spread around it, and how many runs that is. |
| `bias_x` | `typical_x` minus `centre_x`. Negative is early. |
| `window_ms`, `spread_ms`, `bias_ms` | The range's width, the spread and the bias as times at `speed`. `null` when the speed is not known. |
| `deaths` | `total`, `early`, `late`, `missing`, `extra`, `in_range`. |
| `latest_deaths` | The same of the section's latest deaths alone, as many as `killer_window` in `config`, or `killer_min_deaths` when that is more. |
| `death_share` | `latest_deaths.total` over the number of those latest deaths. |
| `killer` | Whether the click is a killer click. |

A link joins clicks `first` and `second`, which are neighbors. It has `low_gap` and `high_gap`, the range of the x between the two in passes; `correlation`, of the two clicks' x over the passes; `spread_gap` and `gap_samples`, the spread of that x over every run that made both clicks and how many runs that is; `in_range_deaths` and `off_gap_deaths`; and `dependent`. A chain has `first` and `last`, the indexes of its first and last click.

An entry of `click_tracks` has `attempt`, `truncated` and `clicks`. Each click has the values of the click log under their names: `step`, `push` (a boolean here), `button`, `player`, `time_ms`, `x`, `y`, `pct`, `song_ms` and `speed`. `song_ms` is what matches a click against the level's music outside the game. The click tracks are nearly all of a long export, so each one is a single line, and the rest of the document is indented.

## Imported history

History is imported once per level, from one source. Death Tracker's files and the game's own counts describe many of the same runs, and nothing in either says which, so they are never added up:

- Death Tracker's releases up to 3.1.4 do not read the game's counts, so runs from before it was installed are only in the game's fields.
- The 3.1.5 betas port the game's counts into Death Tracker's file when its window is opened on the level, and write Death Tracker's data back over the game's fields.
- Whether the game rounds its percents the way Death Tracker's exact ones are cut to whole percents is not known, so a difference per percent could count a run twice.

Death Tracker's files win when they hold anything to import. Otherwise the game's counts are read, because Death Tracker creates an empty file as soon as a level is entered. There are two exceptions. When the files hold something and none of it could be read, nothing is imported, because an import is done once and would lock out what a later version of Engram may read. An import that did not finish is finished from the source it began with.

### Death Tracker

Confirmed against Death Tracker 3.1.4 and 3.1.5-beta.2 (`elohmrow.death_tracker`) by reading its source. It has no API.

- **Location**: `<save path>/<level key>/general.dt`. The save path is Death Tracker's `save-path-new` setting and defaults to `levels` in its save directory. Engram asks the loaded mod for the setting. When Death Tracker is not loaded, it reads the setting from `settings.json` in Death Tracker's save directory.
- **Level key**: the level ID; `-local` is appended for a main level, `-daily` for a daily or weekly level, and `-gauntlet` for a gauntlet level. Editor levels are keyed by an ID from another mod and are not imported. A run is in the file of the page the level was opened from, and Engram files all of them under one level key, so it reads every one of an online level's three files that exists.
- **Linked levels**: Death Tracker can show the history of several levels as one. Each keeps its own file, and Engram reads the files of the level at hand only.
- **Content**: minified JSON. `deaths` holds runs from 0 outside practice mode. `runs` holds runs from anywhere else, and the practice runs and cheated runs from 0, with a `startUnits` of 0. Each is `{"entries": [...]}`.

```json
{"endUnits": 71408325, "startUnits": 50012207, "deaths": 3, "occurrences": [
  {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}
```

- `startUnits` and `endUnits` are percents in millionths. `startUnits` is absent in `deaths`. A completed run has `endUnits` 100000000.
- `deaths` is the total count of that run. `occurrences` lists the part of it that has timestamps, in Unix seconds.
- A run in `deaths` has only `runEndTimestamp`, and it is the time the batch was saved, not the time of the death: the next pause, or when the level is completed or left.
- An older layout stores `deaths` as `{"<percent>": count}` and `runs` as `{"<start>-<end>": count}`.

The session files under `sessions/` repeat what `general.dt` holds and are not read.

How Engram maps it:

| In the file | Becomes |
| --- | --- |
| An occurrence with `runStartTimestamp` | An attempt with mode `unknown`: the file does not separate start positions from practice. |
| An occurrence with `cheated: true` | Skipped and counted. |
| An occurrence that started during one of Engram's own attempts, from the second the attempt started | Skipped and counted: Engram was recording. |
| An occurrence with no start time that was saved during one of Engram's own attempts, or up to five minutes after its end | Skipped and counted. A death from 0 can be saved most of a run later, when tracking is turned off in the pause that saves it. |
| An occurrence that is not an object, or whose time is not a Unix time between 1970 and the year 3000 | Left in the entry's count, so it becomes part of an aggregate. |
| An entry whose percents or count are missing, not numbers or out of range | Skipped and counted as unreadable. |
| `deaths` or `runs` in another shape, or a file with neither | Counted as unreadable. |
| An occurrence with only `runEndTimestamp` | An aggregate: its order within the batch is unknown. |
| The rest of `deaths` beyond the listed occurrences | An aggregate. |
| An entry of the older layout | An aggregate in whole percents. |

Death Tracker counts a manual restart as a death unless told otherwise, and its files do not mark which deaths those were. The 3.1.5 betas also store a run when the level is left during an attempt, with that attempt's start and the end of the attempt before it. Nothing tells such a run from a real one, unless its start is past its end, which counts it as unreadable.

### Geometry Dash

Confirmed against the 2.2091 bindings and against Death Tracker's code that reads and writes the same fields. These are members of `GJGameLevel`:

| Member | Content |
| --- | --- |
| `m_deathsPerPercent` | `percent,count,percent,count,...`: deaths from 0. |
| `m_startPosDeathCounts` | `start,end,count,...`: runs from start positions. |
| `m_sessionLog` | Past sessions, joined by `\|`. Stored compressed in `m_compressedSessionLog`. |
| `m_currentSessionAttempts` | The open session's deaths from 0. |
| `m_startPosAttemptHistory` | The open session's start-position runs. |
| `m_completions` | A count of completions. |

The game keeps a level's daily or weekly copy and its gauntlet copy as levels of their own (`m_dailyLevels` and `m_gauntletLevels` of `GameLevelManager`), so these are the counts of the page the import is started from.

A session is `unixStart:deaths:runs:playtime:best`. `deaths` is a comma-separated list of percents in order, with repeats folded as `percent x count` (`57x3`). `runs` is a flat list of start and end pairs.

Everything is whole percents with no per-run time, so everything becomes aggregates. The totals and the session history describe the same runs: for each start and end pair Engram takes the larger of the two counts, never the sum. Runs from 0 are mode `normal`, others `startpos`.

The bindings name `m_completions` but hold no code that writes it, and no source available here shows whether the game also adds completions to `m_deathsPerPercent` as a 100 bucket. Engram takes the larger of `m_completions` and a 100 bucket if one exists. [In-game checks](in-game-checks.md) lists the check that settles it.
