# Glossary

The words this guide and the mods use, each with the page that explains it.

## Engram

- **Tracked level**: a level you turned tracking on for. An untracked level is never recorded. See [Tracking](../engram/tracking.md).
- **Attempt**: one run of a level, from a spawn to a death, a completion or another end.
- **Mode**: how you were playing when the attempt started: normal, practice or start position.
- **Visit**: one stay in a level, from entering it to leaving it.
- **Anchor**: a place you start attempts from, found from your attempts. See [Anchors and sections](../engram/anchors.md).
- **Section**: the part of the level between one anchor and the next.
- **Range**: two or more neighboring sections taken as one stretch.
- **Pass** and **fail**: an attempt passes a section when it reaches the section's end, and fails the section it dies in. See [Passes and fails](../engram/anchors.md#passes-and-fails).
- **Practice day**: a day that starts at 5 in the morning, so that a visit past midnight stays on one day. See [Cold attempts](../engram/mastery.md#cold-attempts).
- **Day of play**: a practice day on which you made at least one attempt on the level.
- **Cold attempt**: one of your first attempts at a section on a practice day. See [Mastery states](../engram/mastery.md#cold-attempts).
- **Acquired**: a section you passed 5 times within 10 attempts in a row. It stays acquired.
- **Mastery state**: New, Acquiring, Review or Maintenance.
- **Schedule**: the rule that picks what to practice next: blocked, interleaved review, backward chain or growing windows. See [Schedules](../engram/schedules.md).
- **Recommendation**: the anchor to start from next and where to play to, with a reason.
- **Flagged attempt**: an attempt made with a speedhack or noclip. It is recorded and left out of the statistics.
- **Imported run**: a run from before Engram, read from Death Tracker or from the game. A **total** is a count of such runs with no times. See [Import and export](../engram/history.md).
- **Seed**: the number the game makes a level's random picks from. See [Seeds](../engram/seeds.md).
- **Case**: what a level's randomness does on an attempt: a starting point together with a seed. A **saved case** is one you gave a name.
- **Fixed seed**: a kept seed, a saved case's, or the one Engram Lab holds for its replays. An attempt on one counts toward anchors only.

## Clicks

- **Click**: one press or release of a button.
- **Click pattern**: the passes of a section in which each player made the same clicks in the same order.
- **Surviving range**: for a click of a pattern, the span of places it was made at in passes.
- **Typical timing**: where you usually make a click. It is early or late against the middle of the surviving range once deaths show both ends of the range, and until then against the middle one of your surviving timings.
- **Spread**: how much your timing of a click varies.
- **Killer click**: a click that a set share of a section's latest deaths is put down to. See [Killer clicks](../engram/killer-clicks.md).
- **Chain**: neighboring clicks in which the later one only works at the right distance from the earlier one.
- **Cue**: the marker line and the tick that the [cue helper](../engram/cue-helper.md) gives a killer click in practice mode.

## Engram Lab

- **Armed**: the lab is recording your runs and may play inputs back. It is disarmed until you arm it, and armed only in practice mode. See [Engram Lab](../lab/index.md).
- **Step**: the game's own time unit, 240 to the second at normal speed.
- **Recording**: a run of your own, from a respawn to the moment you started a sweep.
- **Replay**: one attempt in which the lab plays a recording back, unchanged or with clicks moved.
- **Sweep**: the replays that find which timings of one click, or of the clicks of a chain together, still pass. See [Measure a click](../lab/measure.md).
- **Window**: how far early and how far late a click still works.
- **Room**: the stretch of time in which a click works: a sweep's window, or the surviving range where a death marks an end of it.
- **Estimate**: the chance that a click pattern passes, worked out from the room and spread of its clicks, their number, and how fast they come. See [Compare click patterns](../lab/patterns.md).
- **Cue tag**: your own note on what you time a click by: something you see, something you hear, or neither.

## The installer

- **Package**: a mod's `.geode` file. It is the same file for Windows and macOS.
- **Release**: a published version of one mod, on GitHub.
- **Beta**: a build of a mod from its newest code, ahead of the next release, with a version such as `v0.2.1-beta.57`. See [Betas](../installer/betas.md).
- **Set**: the packages the installer installs together, so that every mod finds the versions it needs of the others. See [Updates](../installer/updates.md#mods-are-installed-together).
- **Go back**: install an earlier version of a mod than the one installed. See [Go back to an earlier version](../installer/versions.md).
