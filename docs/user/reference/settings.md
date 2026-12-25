# Settings

Each mod has its settings in Geode's mod list: open the list, select the mod, and open its settings. This page lists every setting by the name the game shows, with the value it has until you change it.

Two of Engram's settings decide what is recorded from then on: **Log clicks in normal mode** and **Detect speedhacks from frame timing**. Every other setting of Engram changes nothing that is recorded. Engram works its numbers out from the level's record each time, so a changed value applies to your whole record, and setting it back brings the earlier numbers back.

## Engram

### Interface

| Setting | Default | What it does |
| --- | --- | --- |
| **Show next anchor in practice mode** | On | Shows the [practice label](../engram/schedules.md#the-practice-label). |

### Recommendations

These belong to the [schedules](../engram/schedules.md).

| Setting | Default | What it does |
| --- | --- | --- |
| **Default schedule** | Blocked | The schedule a level uses until you pick one for it in the panel. |
| **Backward chain: passes to move back** | 6 | A run to the end is stable after this many passes in its recent attempts. It stays stable with one pass fewer. |
| **Backward chain: recent attempts** | 10 | How many recent attempts of a run to the end are looked at. |
| **Growing windows: passes per window** | 1 | Passes that finish one window. |
| **Interleaved review: attempts before moving on** | 3 | After this many attempts in a row from one anchor, interleaved review picks a different section. |
| **Interleaved review: weight of low cold rate** | 0.5 | How much a low cold pass rate on recent days raises a section's score. |
| **Interleaved review: weight of time since practice** | 0.3 | How much staleness raises a section's score, whether it comes from days or from attempts elsewhere. |
| **Interleaved review: weight of closeness to the end** | 0.2 | How much a place near the end of the level raises a section's score. |
| **Interleaved review: days until a section counts as half stale** | 2 | How fast a section goes stale between visits. Within a visit, a section is half stale again 6 attempts after you last played it, which is not a setting. |

### Anchors

These belong to [Anchors and sections](../engram/anchors.md).

| Setting | Default | What it does |
| --- | --- | --- |
| **Anchor merge distance (blocks)** | 3 | Attempts that start within this many blocks of each other belong to one anchor. |
| **Attempts that make an anchor** | 3 | A place becomes an anchor once this many attempts have started there. |
| **Visits that keep an anchor** | 3 | An anchor stays for good once you have started from exactly the same spot in this many separate visits to the level. Raise it if anchors from checkpoints you placed by hand pile up. |
| **Days of play a new anchor stays** | 3 | An anchor that is not kept for good goes away once you have played the level on more than this many days after you last started from it. |

### Mastery

These belong to [Mastery states](../engram/mastery.md).

| Setting | Default | What it does |
| --- | --- | --- |
| **Acquired: passes** | 5 | A section is acquired after this many passes within its recent attempts. Blocked asks for as many among the latest attempts before it moves on. |
| **Acquired: recent attempts** | 10 | How many attempts in a row those passes must fall within. |
| **Cold attempts per day** | 3 | How many of the first attempts at a section on a practice day are its cold attempts. |
| **Maintenance: cold passes per day** | 2 | How many of a day's cold attempts must pass for the day to count. |
| **Maintenance: days with enough cold passes** | 2 | How many of the most recent days must count. |
| **Maintenance: warm passes** | 8 | How many of the recent attempts must pass for a section to get into Maintenance. It stays there with one pass fewer. |
| **Maintenance: recent attempts** | 10 | How many recent attempts are looked at. The panel's **Last 10** column follows this number. If you set it below **Maintenance: warm passes**, Engram looks at that many attempts instead. |

### Clicks

These belong to [Killer clicks](../engram/killer-clicks.md).

| Setting | Default | What it does |
| --- | --- | --- |
| **Log clicks in normal mode** | Off | Records clicks in normal-mode attempts from the start of the level too. Clicks in practice mode and from start positions are always recorded. |
| **Passes before click statistics show** | 20 | A section shows no click statistics until this many of its passes have recorded clicks. |
| **Killer click: share of deaths (%)** | 15 | A click is a killer click when at least this share of its section's latest 50 deaths is put down to it. |
| **Killer click: deaths** | 3 | A killer click also needs at least this many of those deaths. Above 50, the latest deaths counted are this many. |

### Cue helper

These belong to [The cue helper](../engram/cue-helper.md).

| Setting | Default | What it does |
| --- | --- | --- |
| **Show a marker line at killer clicks** | On | Draws the line. |
| **Play a tick at killer clicks** | On | Plays the tick. |
| **Cues: fade from pass rate (%)** | 30 | Cues show on every attempt while the section's recent pass rate is at or below this. |
| **Cues: gone at pass rate (%)** | 80 | Cues show on fewer and fewer attempts as the pass rate rises, and on none from this rate. |
| **Tick offset (ms)** | 0 | Moves the tick against the click, by up to 200 milliseconds either way. A negative value plays it earlier. |
| **Tick volume (%)** | 60 | How loud the tick is. |

### Flagged attempts

These belong to [Speedhack and noclip](../engram/tracking.md#speedhack-and-noclip).

| Setting | Default | What it does |
| --- | --- | --- |
| **Count speedhack and noclip attempts** | Off | Lets flagged attempts count toward statistics and mastery. What was flagged stays flagged either way. |
| **Detect speedhacks from frame timing** | On | Compares game time with real time to spot speedhacks. Turn it off if clean attempts are flagged. With this off, no speedhack is detected, and attempts made with one count like any other. |

## Engram Lab

| Setting | Default | What it does |
| --- | --- | --- |
| **Arm or disarm the lab** | No key | The key that arms the lab in practice mode and disarms it again. It does nothing outside practice mode or on a platformer level. |
| **Steps to try for one click** | 12 | How far the lab moves a click on its own, in steps each way. A window that reaches this far is shown as "or more". |
| **Steps to try for chained clicks** | 4 | How far the lab moves each click of a chain. Two clicks at 4 steps can take up to 80 replays, and three up to 728, which is more than **Replays for one sweep** allows until you raise it. |
| **Replays for one sweep** | 300 | A sweep stops after this many replays and reports what it has. |
| **Comfortable presses a second** | 6 | The fastest you can keep pressing without losing consistency. See [Compare click patterns](../lab/patterns.md#settings). |
| **Strain penalty (%)** | 100 | How much a pattern loses for being faster than that. 0 turns the penalty off. |

The first four belong to [Measure a click](../lab/measure.md).

## Engram Installer

| Setting | Default | What it does |
| --- | --- | --- |
| **Check for updates when the game starts** | On | Asks GitHub for the list of releases each time the game starts. With it off, the installer goes online only once you open it. See [Updates](../installer/updates.md#what-goes-online). |
| **Install betas** | Off | Offers the latest builds of the mods before they are released. See [Betas](../installer/betas.md). |
