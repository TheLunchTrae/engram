# Formats

Engram writes three kinds of file under the mod's save directory (`<Geometry Dash save folder>/geode/mods/thelunchtrae.engram/`) and reads two kinds of earlier history.

```text
levels.json                          the per-level opt-in
levels/<level key>/attempts.jsonl    one level's attempt log
exports/<level key>/level-<local time>.json
exports/<level key>/session-<session id>.json
```

A session export is named after its session ID only when the ID is made of letters, digits and dashes. Any other ID, which can only come from an edited log, is replaced by the local time in the file name.

The installer writes no files of its own design: [The installer](installer.md) names the saved values it keeps, the fields it reads of a release, and the package file it writes.

A level key is the level's ID for an online level, `main-<id>` for a main level, and `editor-<slug>-<hash>` for an editor level, where the slug and the FNV-1a hash come from the level's name.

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
| `count` | 1 to 1,000,000,000 |
| `level_id` | any 64-bit integer |
| the counts of an `import` line | 0 to 2,147,483,647 |

The writer writes only lines its own reader accepts. `imported` is written for other readers; Engram derives it from `source`.

A log that exists and cannot be read to its end, or something in its place that is not a file, is not treated as an empty or a shorter log: nothing is recorded for the level until it can be read.

Lines are in the order they were written. Imported attempts are older than the lines before them; analysis sorts by time.

### `attempt`

```json
{"type":"attempt","v":1,"level_id":128,"session":"1766473200123-a3f9","t":1766473215500,"tz":60,
 "dur_ms":8421,"mode":"practice","start_x":12045.5,"start_pct":41.2034,"end_x":15230.25,
 "end_pct":52.1101,"outcome":"died","speedhack":false,"noclip":false,"source":"live",
 "imported":false,"pct_res":0,"level_len":29230.0}
```

| Field | Meaning |
| --- | --- |
| `level_id` | The game's level ID. 0 for an unpublished editor level. |
| `session` | The visit the attempt belongs to: `<Unix ms at level entry>-<4 hex digits>`. Imported attempts use `imported`. |
| `t` | Attempt start, milliseconds since the Unix epoch, UTC. |
| `tz` | Local offset from UTC at `t`, in minutes. Calendar days are computed from `t + tz`. |
| `dur_ms` | Real time from spawn to end. It includes time spent paused. |
| `mode` | `normal`, `practice`, `startpos`, or `unknown` for imported runs whose source does not say. Read at the spawn. |
| `start_x`, `end_x` | World x, two decimals. `null` for imported attempts. |
| `start_pct`, `end_pct` | The game's percent, four decimals. A completion ends at 100. |
| `outcome` | `died`, `completed` or `aborted`. |
| `speedhack`, `noclip` | Flags. A flagged attempt is left out of statistics unless the player chooses otherwise. |
| `source` | `live`, `death-tracker` or `gd-native`. |
| `imported` | `true` when `source` is not `live`. |
| `pct_res` | Width of the bucket the percents were rounded down into: 0 for exact values, 1 for whole percents. |
| `level_len` | The level's length in world units when known. Optional. |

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

A file that is read and is not an object with `v` equal to `1` and an object `levels` is renamed to `levels.json.corrupt`, or `levels.json.corrupt.2` and so on when that name is taken, and read as empty: nothing is tracked, and nothing in the file is overwritten. A file that cannot be read or renamed is left in place, and Engram saves no choices until the game is restarted.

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
| `attempts` | The attempt records, as in the log. |
| `aggregates`, `imports` | The other log records. Level exports only. |

A section or range has `first_section`, `last_section`, `from_pct`, `to_pct`, `mastery`, `attempts_to_criterion`, `last_practiced_ms`, `cold_days_met`, `days_practiced`, and the tallies `all`, `started`, `ran_in`, `rolling`, `cold` and `imported`, each with `passes` and `total`.

A session export uses the anchors of the whole log and the attempts of one session. Its statistics describe that session alone, so mastery in a session export is not the level's mastery.

## Imported history

History is imported once per level, from one source. Death Tracker ports the game's own counts into its files and writes its own data back over the game's fields, so the two describe the same runs and are never read together.

### Death Tracker

Confirmed against Death Tracker 3.1.5-beta.2 (`elohmrow.death_tracker`) by reading its source. It has no API.

- **Location**: `<save path>/<level key>/general.dt`. The save path is Death Tracker's `save-path-new` setting and defaults to `levels` in its save directory. Engram asks the loaded mod for the setting. When Death Tracker is not loaded, it reads the setting from `settings.json` in Death Tracker's save directory.
- **Level key**: the level ID; `-local` is appended for a main level, `-daily` for a daily or weekly level, and `-gauntlet` for a gauntlet level. Editor levels are keyed by an ID from another mod and are not imported.
- **Content**: minified JSON. `deaths` holds runs from 0 and `runs` holds runs from anywhere else. Each is `{"entries": [...]}`.

```json
{"endUnits": 71408325, "startUnits": 50012207, "deaths": 3, "occurrences": [
  {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}
```

- `startUnits` and `endUnits` are percents in millionths. `startUnits` is absent for runs from 0. A completed run has `endUnits` 100000000.
- `deaths` is the total count of that run. `occurrences` lists the part of it that has timestamps, in Unix seconds.
- A run from 0 has only `runEndTimestamp`, and it is the time the batch was saved, not the time of the death.
- An older layout stores `deaths` as `{"<percent>": count}` and `runs` as `{"<start>-<end>": count}`.

The session files under `sessions/` repeat what `general.dt` holds and are not read.

How Engram maps it:

| In the file | Becomes |
| --- | --- |
| An occurrence with `runStartTimestamp` | An attempt with mode `unknown`: the file does not separate start positions from practice. |
| An occurrence with `cheated: true` | Skipped and counted. |
| An occurrence dated in or after the second of Engram's first own attempt | Skipped and counted: Engram logged that run itself. |
| An occurrence that is not an object, or whose time is not a Unix time between 1970 and the year 3000 | Left in the entry's count, so it becomes part of an aggregate. |
| An entry whose percents or count are missing, not numbers or out of range | Skipped and counted as unreadable. |
| An occurrence with only `runEndTimestamp` | An aggregate: its order within the batch is unknown. |
| The rest of `deaths` beyond the listed occurrences | An aggregate. |
| An entry of the older layout | An aggregate in whole percents. |

Death Tracker counts a manual restart as a death unless told otherwise, and its files do not mark which deaths those were.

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

A session is `unixStart:deaths:runs:playtime:best`. `deaths` is a comma-separated list of percents in order, with repeats folded as `percent x count` (`57x3`). `runs` is a flat list of start and end pairs.

Everything is whole percents with no per-run time, so everything becomes aggregates. The totals and the session history describe the same runs: for each start and end pair Engram takes the larger of the two counts, never the sum. Runs from 0 are mode `normal`, others `startpos`.

The bindings name `m_completions` but hold no code that writes it, and no source available here shows whether the game also adds completions to `m_deathsPerPercent` as a 100 bucket. Engram takes the larger of `m_completions` and a 100 bucket if one exists. [In-game checks](in-game-checks.md) lists the check that settles it.
