# Mastery states

Every section has a mastery state. It answers two questions: can you do the section at all, and can you still do it tomorrow without warming up?

| State | Meaning |
| --- | --- |
| New | No attempts yet. |
| Acquiring | You are learning it: you have not yet passed it 5 times within 10 attempts in a row. |
| Review | Acquired: you passed it 5 times within 10 attempts in a row. |
| Maintenance | It sticks: on each of your two most recent practice days you passed at least 2 of your first 3 attempts, and you passed 8 of your last 10. |

Every number in this table is a [setting](../reference/settings.md#mastery).

## Acquired

A section is **acquired** the first time 5 passes fall within 10 attempts in a row. From then on it stays acquired, whatever happens later: a bad day moves a section from Maintenance back to Review, never back to Acquiring.

The **Learned in** column of the [panel](panel.md) shows how many attempts that took. A section you acquired on your 23rd attempt shows 23.

## Cold attempts

The first attempts at a section on a day are **cold**: you have not warmed up on the section yet, so they show what you kept from earlier days. By default the first 3 attempts of each calendar day are the cold ones. The **Cold** column of the panel counts passes among all of them.

A pass rate over your latest attempts can hide that a section is gone again every morning. The cold pass rate shows it.

## Maintenance

A section is in **Maintenance** while three things hold:

- It is acquired.
- **It holds cold.** On each of your two most recent practice days that can be judged, at least 2 of the section's cold attempts passed.
- **It holds warm.** At least 8 of your last 10 attempts at it passed.

When either rate drops, the section is back in **Review** until both hold again.

A day can be judged as soon as its cold attempts cannot change the answer. With 2 passes needed out of 3:

| Cold attempts of the day | The day |
| --- | --- |
| Pass, pass | Counts as held. The third attempt cannot change it. |
| Fail, fail | Counts as not held. |
| Pass, fail, pass | Counts as held. |
| Pass | Too few attempts to decide either way. The day is skipped. |

A skipped day neither helps nor hurts: Engram looks at the two most recent days that can be judged.

## What does not count

- [Imported totals](history.md#import-earlier-history) have no times, so they never count towards the cold pass rate or a mastery state.
- [Flagged attempts](tracking.md#speedhack-and-noclip) are left out unless you choose to count them.
- Attempts in which Engram Lab played inputs back are always left out.

## How the states are used

The **Blocked** schedule works on the first section that is not acquired, and once every section is acquired, on the first that is not in Maintenance. The cue helper and the other schedules use passes and pass rates directly. [Schedules](schedules.md) has the details.
