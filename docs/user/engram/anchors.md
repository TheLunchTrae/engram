# Anchors and sections

An **anchor** is a place you start attempts from. A **section** is the part of the level between one anchor and the next. Engram finds both from your attempts: you do not declare them, and you need no start positions.

## How anchors are found

Every attempt has a start: the place where the player spawned. Engram reads it from the game right after the respawn, so it does not matter what put you there. A start position, a practice checkpoint and a checkpoint saved by another mod all count the same way.

Engram then looks at the starts of all your attempts on the level:

1. **Starts that are close together are one place.** A start belongs to a place when it is within three blocks of the start you used most there. Three blocks are about 0.3 seconds at normal speed, so a checkpoint you place again a little earlier or later stays the same anchor.
2. **A place needs three attempts.** When at least three attempts have started from a place, it can be an anchor.
3. **The anchor sits on the start you used most**, among those you came back to on separate visits if there are any. For your own attempts it is always a real spawn point, never an average of several. An anchor that only [imported](history.md) whole-percent totals point to sits in the middle of its percent, as in 47.5%.
4. **The place must be in use, or proven.** An anchor either [stays for good](#anchors-that-stay-and-anchors-that-go) or is there while you practice from it.

The start of the level is always an anchor.

All of these numbers are [settings](../reference/settings.md#anchors).

### An example

You practice a level with a start position at 22% and place practice checkpoints as you go.

| What you do | What Engram sees |
| --- | --- |
| Three attempts from the start position at 22% | An anchor at 22%. The level has two sections: 0% to 22%, and 22% to 100%. |
| A checkpoint at 47%, then five attempts from it | A second anchor at 47%. Three sections. |
| The next day, a checkpoint one block further on, and attempts from it | The same anchor: the two starts are within three blocks of each other. |
| One attempt from a checkpoint at 60% | No anchor. One attempt is not enough. |

## Anchors that stay and anchors that go

A level you practice for months would fill up with every checkpoint you ever placed. To prevent that, Engram tells places you return to from places you passed through once.

- **An anchor stays for good** once you have started from exactly the same spot in three separate visits to the level. A start position does that, and so does a checkpoint saved by a checkpoint mod: both put you on the same spot every time.
- **Any other anchor is there while you use it.** A practice checkpoint you place by hand almost always lands in a slightly different spot each time, and the game forgets it when you leave the level. Its anchor goes away once you have played the level on more than three days since you last started from it. Days on which you do not play the level do not count, so a break from the level expires nothing, and a visit that runs past midnight is one day, because a [practice day](mastery.md#cold-attempts) starts at 5 in the morning.

When an anchor goes away, the two sections next to it become one, and their numbers are worked out again from the same attempts. Nothing is deleted. If you start from that place again, the anchor comes back with its history.

If hand-placed checkpoints still pile up on a level, raise **Visits that keep an anchor**. If anchors go away sooner than you would like, raise **Days of play a new anchor stays**.

## Sections

The last section ends at the end of the level. With anchors at 0%, 22%, 47% and 71%, a level has four sections:

| Section | From | To |
| --- | --- | --- |
| 1 | 0% | 22% |
| 2 | 22% | 47% |
| 3 | 47% | 71% |
| 4 | 71% | 100% |

Sections are not fixed. When an anchor appears, a section is split in two. When one goes away, two sections join. Either way, every number is worked out again from the attempts themselves, so the record always fits the anchors you have.

## Passes and fails

Each attempt counts as a **pass** or a **fail** for every section it enters.

- An attempt **enters** a section by starting on the section's anchor, or by running into it from an earlier section.
- It **passes** a section when it reaches the next anchor. It passes the last section only by completing the level.
- It **fails** the section it dies in.

Three rules cover the rest:

- An attempt that starts between two anchors plays only part of that section, so it does not count for it. It counts for the sections after it, from the next anchor on.
- An attempt that ends without a death, such as a restart or leaving the level, counts its passes and nothing else. Giving up in a section is not a fail.
- Engram notes whether an attempt started on a section's anchor or ran into the section. Both count the same for the section's pass rate.

### An example

The level has the four sections above.

| Attempt | Section 1 | Section 2 | Section 3 | Section 4 |
| --- | --- | --- | --- | --- |
| From 0%, dies at 30% | Pass | Fail | | |
| From 22%, dies at 60% | | Pass | Fail | |
| From 47%, completes the level | | | Pass | Pass |
| From 30%, which is no anchor, dies at 80% | | Not counted | Pass | Fail |
| From 22%, restarted by hand at 50% | | Pass | | |

One normal-mode run from 0% that dies at 80% therefore says something about all four sections: three passes and a fail.

## Ranges

A **range** is two or more neighboring sections taken as one stretch, such as sections 2 to 4. An attempt counts for a range the way it does for a section: it must enter at the range's first anchor or come in from before it, and it passes by reaching the end of the range's last section. The [backward chain and growing windows schedules](schedules.md) work with ranges.
