# Mastery states

Every section has a mastery state. It answers two questions: can you do the section at all, and can you still do it tomorrow without warming up?

| State | Meaning |
| --- | --- |
| New | No attempts yet. |
| Acquiring | You are learning it: you have not yet passed it 5 times within 10 attempts in a row. |
| Review | Acquired: you passed it 5 times within 10 attempts in a row. |
| Maintenance | It sticks: on each of your two most recent practice days you passed at least 2 of your first 3 attempts, and you passed 8 of your last 10. It stays while at least 7 of your last 10 pass. |

Every number in this table is a [setting](../reference/settings.md#mastery).

## Acquired

A section is **acquired** the first time 5 passes fall within 10 attempts in a row. From then on it stays acquired, whatever happens later: a bad day moves a section from Maintenance back to Review, never back to Acquiring.

Acquired means that you have had one good stretch. On a section you pass one time in five, a few hundred attempts are enough for such a stretch to turn up by luck, so the state says that you have done it, not that you can do it now. The [Blocked](schedules.md#blocked) schedule therefore also looks at your latest attempts before it moves on.

The **Learned in** column of the [panel](panel.md) shows how many attempts that took. A section you acquired on your 23rd attempt shows 23.

## Cold attempts

The first attempts at a section on a day are **cold**: you have not warmed up on the section yet, so they show what you kept from earlier days. By default the first 3 attempts of each practice day are the cold ones. The **Cold** column of the panel counts passes among all of them.

A pass rate over your latest attempts can hide that a section is gone again every morning. The cold pass rate shows it.

A **practice day** starts at 5 in the morning, by the clock of the place you were playing in. A visit that runs past midnight is therefore still the same day: the attempts you make after midnight, warmed up, are not taken for the next day's cold attempts, and your first attempts the next evening are.

- A visit that is still going at 5 in the morning has its attempts from then on counted for the new day.
- A second visit later on the same day has no cold attempts of its own, however long the break before it.

## Maintenance

A section is in **Maintenance** while three things hold:

- It is acquired.
- **It holds cold.** On each of your two most recent practice days that can be judged, at least 2 of the section's cold attempts passed.
- **It holds warm.** At least 8 of your last 10 attempts at it passed.

A section leaves Maintenance for **Review** in two ways:

- The most recent day that can be judged did not hold cold.
- Fewer than 7 of your last 10 attempts passed.

The bar to stay is one pass lower than the bar to get in: 7 of 10 keeps a section in Maintenance and does not put it there. Without that, a section you pass about 8 times in 10 would change state every few attempts, and so would what the Blocked schedule asks for. A section back in Review needs 8 of 10 again.

A day can be judged as soon as its cold attempts cannot change the answer. With 2 passes needed out of 3:

| Cold attempts of the day | The day |
| --- | --- |
| Pass, pass | Counts as held. The third attempt cannot change it. |
| Fail, fail | Counts as not held. |
| Pass, fail, pass | Counts as held. |
| Pass | Too few attempts to decide either way. The day is skipped. |

A skipped day neither helps nor hurts: Engram looks at the two most recent days that can be judged.

## What does not count

- [Imported totals](history.md#import-earlier-history) have no times, so they never count toward the cold pass rate or a mastery state.
- Imported runs that have a time count as attempts: toward the **Attempts** and **Last 10** columns, and toward the days you practiced. They are never cold attempts, and they do not make a section acquired or count toward **Learned in**. The source timed only some of the runs of a day. Death Tracker, for one, times your runs from a start position and only counts your deaths from 0%. A run it timed can look like the first of its day, or like one of ten in a row, when dozens of runs it did not time came before it or in between. A section that only has imported runs is therefore **Acquiring** until your own attempts acquire it, and has no cold days until you have played it on two days.
- [Flagged attempts](tracking.md#speedhack-and-noclip) are left out unless you choose to count them.
- Attempts in which Engram Lab played inputs back are always left out.

## How the states are used

The **Blocked** schedule works on the first section that is not acquired or has stopped passing, and once every section is past that, on the first that is not in Maintenance. The cue helper and the other schedules use passes and pass rates directly. [Schedules](schedules.md) has the details.
