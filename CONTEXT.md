# Context

The words this repository uses, in the code, the files the mods write and the docs.

## Engram

- **Tracked level**: a level the player turned tracking on for. Tracking is off by default; an untracked level is never logged.
- **Attempt**: one run of a level, from a spawn to a death, a completion or an abort. An attempt has a mode, a start and an end position, and an outcome.
- **Mode**: how the game was being played when the attempt spawned: normal, practice or start position. Practice wins over start position. It is read at every spawn.
- **Outcome**: died, completed or aborted. An **aborted** attempt ended some other way: a manual restart, a checkpoint switch or leaving the level.
- **Percent**: the game's own progress measure for a position. Every calculation uses percent; world x is logged next to it.
- **Session**: one visit to a level, from entering it to leaving it. Every attempt carries its session's ID.
- **Anchor**: a place attempts start from, found by clustering the start positions of logged attempts. A start position, a practice checkpoint and a saved checkpoint all become anchors the same way. The level start is always an anchor.
- **Lasting anchor**: an anchor with one exact start used in enough separate sessions. It stays for good. Start positions and saved checkpoints become lasting; a practice checkpoint placed by hand rarely does.
- **Fresh anchor**: an anchor that is not lasting and was started from recently. It goes away a few days of play after its last start.
- **Practice day**: the day an attempt belongs to. It starts at 05:00 in the attempt's own local time, so a visit that runs past midnight stays on one day.
- **Day of play**: a practice day with at least one counted attempt on the level.
- **Merge distance**: how close two starts must be to count as one anchor. Set in blocks; the core calls its percent form the **tolerance**.
- **Support**: the number of attempts that started on an anchor. A cluster of starts needs a minimum support to become an anchor.
- **Section**: the span from one anchor to the next, or from the last anchor to the level end.
- **Range**: two or more consecutive sections taken as one span.
- **Entry**: an attempt entering a section. It **started** there (spawned on the section's anchor) or **ran in** (was already running when it crossed the anchor). Each entry is a **pass** (reached the section's end) or a **fail** (died inside).
- **Rolling pass rate**: passes among a section's most recent entries.
- **Cold attempt**: one of the first entries of a section on a practice day. The **cold pass rate** is the pass rate over cold attempts only. An imported attempt is never a cold attempt.
- **Attempts to criterion**: the number of the player's own entries a section took to become acquired. Imported attempts are not among them.
- **Mastery state**: new (no entries), acquiring (entries, not yet acquired), review (acquired) or maintenance (acquired, and cold and warm rates both hold). Maintenance is entered at the warm bar and kept until the warm rate falls more than one pass under it.
- **Acquired**: a section reached its acquisition threshold once. It stays acquired.
- **Schedule**: the rule that picks what to practice next: blocked, interleaved review, backward chain or growing windows.
- **Recommendation**: the anchor to start from next and where to play to, with a reason.
- **Flagged attempt**: an attempt made with a speedhack or noclip. It is logged with the flag and left out of statistics unless the player chooses otherwise.
- **Playback attempt**: an attempt in which the lab played an input back. It is logged with the mark and counts toward no anchor and no statistic, whatever the player chooses.
- **Seed**: the state of the game's random generator when an attempt spawns. A level's random triggers draw from that generator, so the seed decides what they pick.
- **Case**: what a level's randomness does on an attempt, as far as a seed decides it: a starting point together with a seed. The same seed from another starting point is another case.
- **Seed option**: what Engram does with the seed of an attempt in practice mode on a tracked level: nothing, which leaves the game's own and is the default; a new random seed at every attempt; the **kept seed**; or the seed of the saved case in use.
- **Saved case**: a case the player saved under a name. It applies to attempts that start within the tolerance of its starting point.
- **Fixed seed**: a seed that Engram repeats from attempt to attempt: a kept seed, a saved case's, or the one the lab holds for its replays. An attempt on a fixed seed counts toward its anchor and toward no section or click statistic.
- **Click**: one press or release of a button, as the game applied it. Its **kind** is the button, the player, and whether it went down or up.
- **Click track**: every click of one attempt, in order. The **click log** holds a level's click tracks.
- **Click pattern**: the passes of a section in which each player made the same clicks in the same order.
- **Shared clicks**: the leading clicks two patterns of a section have in common: the same kind, with surviving ranges that meet. A death among them is a **shared death**: it does not say which pattern the player was on.
- **Surviving range**: for a click of a pattern, the span of x it was at in passes. Its **center** is the middle of the range where deaths mark both of its ends, and the median of the passes otherwise. Where the player usually clicks is the **typical timing**, and its difference from the center is the **bias**, early or late. How much the player's timing of the click varies is its **spread**.
- **Killer click**: a click that a set share of a section's latest deaths is put down to.
- **Chain**: neighboring clicks of a pattern in which the later click's success depends on where the earlier one was.
- **Cue**: the marker line and the tick the cue helper gives a killer click in practice mode.
- **Cue tag**: the player's own note on what a click is timed by: something seen, something heard, or neither. It belongs to the section it was set in, by that section's anchor. It is not a cue of the cue helper, and no mod works it out.
- **Lab timing**: what the lab found for one click: the x it recommends and the window around it, with the click's place in its section, which says which click it is for.
- **Case timing**: a lab timing of one case: the replayed run was on a fixed seed, or the level picked at random in it. It counts for that case's click statistics only.
- **Imported record**: history from before Engram, read once per level from Death Tracker or from the game. An imported run with a timestamp is an attempt; one with only a count is an aggregate.
- **Aggregate**: an imported count of identical runs with no timestamps. Aggregates add to anchor support and to an imported tally of their own, never to pass rates, cold rates or mastery.
- **Resolution**: the width of the bucket a percent was rounded down into: 0 for exact values, 1 for whole-percent imported history.
- **Level key**: the name a level's files are stored under.
- **Level version**: the game's own number for the version of a level, which an update raises. The level key stays the same.
- **Core**: the library that holds every calculation. It has no Geode or Cocos types and runs natively on any host.

## The lab

- **Armed**: the lab is watching the player's runs and may play inputs back. It is disarmed until the player arms it, and armed only in practice mode.
- **Step**: one pass of the game's simulation. The lab counts steps from the respawn and records the step of every input.
- **Place**: where in a step an input is applied: between two steps, where the game applies inputs, or inside a step, where Click Between Frames does.
- **Part**: one of the pieces that a step's update of the players is split into around the inputs inside the step. Its **share** is the part divided by the whole update.
- **Recording**: a run of the player's own, from a respawn to the moment it was captured: its inputs with their steps and places, and where the players were after every step.
- **Pick**: one thing the level chose at random in a run: the trigger that chose, and the random state that decided it.
- **Activity**: the groups that the level's triggers have spawned or toggled since the respawn, in order. With the picks, it is how the lab tells that a replay met another **layout** than the recorded run.
- **Replay**: one attempt in which the lab plays a recording back, unchanged or with clicks moved.
- **Verification**: the unchanged replays before any sweep. The recording must take the same course twice, step for step.
- **Shift**: how far a click is moved in a replay: negative is earlier. It is counted in **units**: whole steps, or eighths of a step in a recording with inputs inside steps.
- **Sweep**: the replays that find which shifts of one click, or of the clicks of a chain together, still pass.
- **Window**: the shifts a click passes with. An end is closed where the next shift dies or the click would pass another of its own button, and **open** otherwise, as where the recording starts or ends. A window is **fine** when its ends were found inside steps, at places where the click was not buffered.
- **Grain**: the share of a step that a lab timing's window is known to: 1, or an eighth for a fine window.
- **Margin**: in a joint sweep, how many steps every click can be off its recommended shift at once.
- **Untrusted**: a replay that left the recording's course before a moved click could have had an effect. A sweep with such a replay gives an untrusted result, which Engram is not given.
- **Room**: the length of x, or the time, in which a click passes: a sweep's window, or the surviving range where a death marks an end of it.
- **Side**: one pattern in a comparison with another: the clicks it has after the shared clicks, and the runs that tell it from the other pattern.
- **Estimate**: the chance that a side passes, worked out from the room and spread of its clicks, their number, and the strain of its fastest second. It is **measured** when every click of the side has a sweep or enough samples.
- **Strain**: what fast clicking costs: the presses a second a side asks for above the rate the player finds comfortable.
- **Matched practice**: two patterns read at the same amount of practice: each one's attempts up to the number the less practiced one has.
- **Split**: a duel that practice leaves open: the more practiced pattern is ahead only by now, or the less practiced one is even with it already and ahead of where the other was after as little practice.
- **Duel**: two patterns compared by their pass rates. Its **confidence** is too early to tell, close call, leaning or confident.
- **Favorite**: the pattern of a duel that the estimate is for, and the part it is ahead by. It explains a verdict, and it **breaks** a close call for the pattern that is ahead by a hair: a preference, not a recommendation.
- **Leading pattern**: the pattern of a section that loses to the fewest others. It is recommended when it leans ahead of every pattern with enough runs to judge.
- **New pattern**: a pattern with too few passes for Engram to read deaths against. It has an estimate and no pass rate.

## The workspace and the installer

- **Mod**: one Geode mod of this repository, in its own directory under `mods/`. Each has a core and a mod layer.
- **Package**: a mod's `.geode` file, named after the mod's ID. It is what a build makes, a release holds and Geode loads. A published package holds the mod's binaries for Windows and for macOS.
- **Release**: one published version of one mod: a GitHub release with the tag `<mod's directory>-<version>` and the mod's package. Its version has no suffix.
- **Beta**: a build of a mod from the main branch, with a version such as `v0.2.1-beta.57`. It is never a release.
- **Test build**: a build of the mods from a pull request or a run by hand, with versions such as `v0.2.1-alpha.57`, which come before every beta of the same numbers. It is on no site: a tester installs it by hand.
- **Beta set**: the betas of every mod from one commit, published together on the **beta site**. The site holds one set at a time.
- **User guide**: the docs for players, in `docs/user/`. It is published as a site at the beta site's address, in one deployment with the beta set.
- **Build record**: an attestation that the repository holds on GitHub for a package: a signed statement, made by the `Build` workflow, that a run of it built a file with the package's SHA-256. Every package of a beta set has one, and the installer installs a beta only when GitHub lists one for it.
- **Installer**: the mod that installs the mods of this repository, from their releases or the beta set, and keeps their versions together. Engram requires it.
- **Catalog**: the installer's list of the mods it looks after, itself included. A mod in it is **installed by default** when the game offers it by itself while it is missing.
- **Requirement**: what one mod needs of another: at least a version, within the same major number. It is the dependency in the mod's `mod.json`, and Geode loads the mod only while it is met.
- **Check**: one reading of the repository's list of releases and, while betas are on, of the beta set's list.
- **Offer**: the package the installer would install for a mod: the newest one that is newer than the installed version, or, with betas off and a beta installed, the newest release. An unfit version is passed over.
- **Set**: the packages the installer installs together so that every requirement between the mods is met afterward. It is installed whole or not at all.
- **Blocked offer**: an offer with no set, because a requirement between the mods has no published version that meets it.
- **Go back**: install an earlier version of a mod than the one installed. Mods that require the newer version go back with it.
- **Startup offer**: an offer the game brings up by itself on the main menu, for a mod that is installed or installed by default.
- **Declined version**: a version the player turned down or went back from. It is not brought up again, alone or with another mod's offer, and can still be installed from the list. Only a newer release, or a newer beta for a beta, is brought up.
- **Unfit version**: a version whose package was found not to fit the running game or Geode. It is not offered or brought into a set until either is another version, and can still be asked for from the list of versions.
- **Withdrawn set**: a set with a mod that the player uninstalled after asking for it. Nothing of it is installed.
- **Removed mod**: a mod that was installed and that the player took out. It is not brought up again, whatever its version, and can still be installed from the list.
- **Disabled mod**: a mod the player turned off in Geode. Its updates are offered, and installing one leaves it disabled.
