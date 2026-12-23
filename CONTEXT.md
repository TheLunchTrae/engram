# Context

The words Engram uses, in the code, the files it writes and the docs.

- **Tracked level**: a level the player turned tracking on for. Tracking is off by default; an untracked level is never logged.
- **Attempt**: one run of a level, from a spawn to a death, a completion or an abort. An attempt has a mode, a start and an end position, and an outcome.
- **Mode**: how the game was being played when the attempt spawned: normal, practice or start position. Practice wins over start position. It is read at every spawn.
- **Outcome**: died, completed or aborted. An **aborted** attempt ended some other way: a manual restart, a checkpoint switch or leaving the level.
- **Percent**: the game's own progress measure for a position. Every calculation uses percent; world x is logged next to it.
- **Session**: one visit to a level, from entering it to leaving it. Every attempt carries its session's ID.
- **Anchor**: a place attempts start from, found by clustering the start positions of logged attempts. A start position, a practice checkpoint and a saved checkpoint all become anchors the same way. The level start is always an anchor.
- **Lasting anchor**: an anchor with one exact start used in enough separate sessions. It stays for good. Start positions and saved checkpoints become lasting; a practice checkpoint placed by hand rarely does.
- **Fresh anchor**: an anchor that is not lasting and was started from recently. It goes away a few days of play after its last start.
- **Day of play**: a calendar day with at least one counted attempt on the level.
- **Merge distance**: how close two starts must be to count as one anchor. Set in blocks; the core calls its percent form the **tolerance**.
- **Support**: the number of attempts that started on an anchor. A cluster of starts needs a minimum support to become an anchor.
- **Section**: the span from one anchor to the next, or from the last anchor to the level end.
- **Range**: two or more consecutive sections taken as one span.
- **Entry**: an attempt entering a section. It **started** there (spawned on the section's anchor) or **ran in** (was already running when it crossed the anchor). Each entry is a **pass** (reached the section's end) or a **fail** (died inside).
- **Rolling pass rate**: passes among a section's most recent entries.
- **Cold attempt**: one of the first entries of a section on a calendar day. The **cold pass rate** is the pass rate over cold attempts only.
- **Attempts to criterion**: the number of entries a section took to become acquired.
- **Mastery state**: new (no entries), acquiring (entries, not yet acquired), review (acquired) or maintenance (acquired, and cold and warm rates both hold).
- **Acquired**: a section reached its acquisition threshold once. It stays acquired.
- **Schedule**: the rule that picks what to practise next: blocked, interleaved review, backward chain or growing windows.
- **Recommendation**: the anchor to start from next and where to play to, with a reason.
- **Flagged attempt**: an attempt made with a speedhack or noclip. It is logged with the flag and left out of statistics unless the player chooses otherwise.
- **Imported record**: history from before Engram, read once per level from Death Tracker or from the game. An imported run with a timestamp is an attempt; one with only a count is an aggregate.
- **Aggregate**: an imported count of identical runs with no timestamps. Aggregates add to anchor support and to an imported tally of their own, never to pass rates, cold rates or mastery.
- **Resolution**: the width of the bucket a percent was rounded down into: 0 for exact values, 1 for whole-percent imported history.
- **Level key**: the name a level's files are stored under.
- **Core**: the library that holds every calculation. It has no Geode or Cocos types and runs natively on any host.
