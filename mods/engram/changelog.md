# v0.2.0

- Runs on macOS, on Apple Silicon and on Intel, as well as on Windows.
- Mastery and schedules: a practice day starts at 5 in the morning, so the attempts of a visit past midnight are not the next day's cold attempts. Interleaved review reads the cold rate of recent days and comes back to every section within a visit. The backward chain asks for 6 of the last 10 runs. Maintenance and a stable run are kept with one pass fewer than they take, Blocked comes back to an acquired section that stopped passing, and its reason shows what was judged. Imported runs are not cold attempts and do not count toward **Learned in**.
- Click log: on tracked levels, every press and release of practice and start-position attempts is logged with its step, timestamp, position, percent and song time. Normal-mode attempts log clicks when the setting is on.
- Click statistics: per section, passes are grouped into click patterns, and each click gets its surviving range, typical timing, spread, bias and share of deaths. The panel ranks killer clicks, and chains of clicks that depend on each other are flagged.
- Cue helper: in practice mode, a marker line and a tick at killer clicks, fading as the section's pass rate rises.
- History import: reads every file that Death Tracker has for a level, falls back to the game's own counts when Death Tracker has nothing, skips only runs from when Engram was recording, and says why when nothing can be imported.
- An interface for Engram Lab, and lab timings for the cue helper.
- For Engram Lab's pattern comparison: a death past the clicks two patterns share goes to the pattern whose click was mistimed, and cue tags are kept with the lab's timings.
- A lab timing says how finely its window is known, so that a window Engram Lab measured inside steps with Click Between Frames counts for what it is.
- A lab timing found on one case of a random level is kept for that case, and the cue helper leaves it out.
- The export carries click statistics, cues, lab timings and every click with its song time.
- Seed options: in practice mode on a tracked level, every attempt can start from a new random seed, from a kept seed, or from a case saved under a name for its starting point. The panel has a Seeds page for them. Attempts on a kept seed or a saved case count toward anchors and toward no statistic.
- Says in the panel when the file of tracked levels could not be read or understood, and never saves over a level's lab timings and cue tags that it could not take in.
- The log notes which version of a level an attempt was made on, and the panel's totals name the attempts from another version.
- Requires the Engram Installer, which installs Engram and keeps its version in step with Engram Lab's.

# v0.1.0

- First version: per-level tracking, discovered anchors, section statistics and mastery, four schedules, a panel on the level page and pause menu, a practice-mode label, one-time history import and JSON export.
