# Import and export

Engram can bring in what you did on a level before you tracked it, and write out everything it knows about a level. Both are buttons at the bottom of the [panel](panel.md).

## Import earlier history

**Import history** brings in what you did on the level before Engram. It works once per level: afterwards the button reads **History imported**. If an import fails part way, you can run it again and nothing is imported twice.

Engram reads one of two sources:

- **Death Tracker.** If Death Tracker has a file for the level, Engram reads it. Runs that Death Tracker stored with a time become attempts. Runs it stored only as a count are kept as totals. Runs it marked as cheated are skipped, and so are runs dated after Engram started recording the level, because Engram already has them.
- **Geometry Dash.** Otherwise Engram reads the death counts the game keeps itself. They have no times, so they are all kept as totals.

When the import is done, a message says how many attempts and counted runs came in and what was skipped.

### What imported totals count for

A **total** is a count of runs with no times, such as "14 deaths at 63% from 47%".

| Totals count towards | Totals do not count towards |
| --- | --- |
| Finding [anchors](anchors.md) | The **Last 10** pass rate |
| The number after `+` in the **Attempts** column | The **Cold** pass rate |
| The imported runs in the panel's totals | [Mastery states](mastery.md) and what a section was **Learned in** |

Engram cannot tell when a total happened, and every number on the right depends on the order or the day of your attempts.

### Things to know before you import

- **Import right after you turn tracking on.** Death counts that have no time cannot be told apart from attempts Engram recorded itself, so an import after weeks of tracking can count the same runs twice.
- Imported history is in whole percents: a start at 47% can be anywhere from 47% up to 48%. It joins an anchor that lies in that percent or within three blocks of it.
- A place that only imported totals point to stays an anchor for good, because totals have no dates to judge it by. Death Tracker also counts practice runs, so an old practice checkpoint in its history can become an anchor.
- Death Tracker counts a manual restart as a death unless you told it otherwise, and its files do not say which deaths those were.
- Death Tracker's history for levels made in the editor is not imported.

## Export

- **Export level** writes everything Engram knows about the level to one JSON file: settings, anchors, sections, ranges, the recommendation, click statistics and every record. Each recorded click carries the song time it happened at, so you can lay your clicks against the music in another program.
- **Export session** does the same for one visit: the one you are in, or the most recent one when you export from the level page.

A notification names the file, as in "Saved exports/12345678/level-…json". Engram does not read an export back: it is for you and for other tools.

## Where your data is

**Open folder** in the panel opens Engram's data folder. Without the game, it is here:

- **Windows:** `%LOCALAPPDATA%\GeometryDash\geode\mods\thelunchtrae.engram`
- **macOS:** `~/Library/Application Support/GeometryDash/geode/mods/thelunchtrae.engram`

| In the folder | Contents |
| --- | --- |
| `levels.json` | Which levels are tracked, and each level's schedule. |
| `levels/<level>/attempts.jsonl` | One level's attempts, one line for each. |
| `levels/<level>/clicks.jsonl` | One level's recorded clicks. |
| `levels/<level>/lab.json` | The timings Engram Lab measured for the level, and your cue tags. |
| `exports/<level>/` | Your exports of the level. |

`<level>` is the level's ID for an online level, `main-` and the number for a main level, and `editor-` with the level's name and a short code for a level made in the editor.

The attempt and click files are plain text, and Engram only ever adds lines to them. To back a level up, copy its folder while the game is closed.

## What happens to your data

- **Turning tracking off** keeps the level's record. Engram goes on from it when you turn tracking back on.
- **Disabling Engram** in Geode keeps its data.
- **Uninstalling Engram** is done in Geode. If Geode offers to delete the mod's saved data as well, decline to keep your records.
- **Going back to an earlier version** keeps attempts and clicks, also ones the earlier version cannot read. [Go back to an earlier version](../installer/versions.md) says what else can happen.
