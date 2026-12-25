# Compare click patterns

Many parts of a level can be played in more than one way: one long hold or two taps, three slow clicks or six fast ones. Each way you have passed a section with is a **click pattern**. The lab compares them and tells you which is the easiest for you to hit consistently.

The lab only compares patterns you have played yourself. To try another one, pass the section with it a few times in practice mode.

## Open the comparison

Pause in practice mode, select the pink **L** button, then **Patterns** beside the panel's title. You do not have to arm the lab for this, and nothing is played back.

The view shows one section at a time, and the arrows at the bottom go to the next section that has more than one pattern. If no section has two patterns yet, the view says so.

A section is compared once Engram has [click statistics](../engram/killer-clicks.md) for it: 20 passes with recorded clicks, unless you change **Passes before click statistics show**. Until then the view counts it as having no two patterns. The lab compares up to six patterns of a section. On a level that is not tracked in Engram, the view says that Engram has no click statistics for the level.

## Compare on one case of a random level

On a level with random parts, a pattern that works for one [case](../engram/seeds.md) can be no use for another. When the level has saved cases, the view has a button that says **All cases**. Select it to go through your saved cases: **Case: left path** shows the patterns from your attempts on that case alone, with the lab's timings for that case alone. Cases are never mixed in one comparison.

- **All cases** is the level as the game deals it. Attempts on a kept seed or a saved case are not in it.
- **Use case** puts the case on show in use, as **Use** on Engram's Seeds page does. Every attempt that starts at the case's starting point is then on that case, from the next respawn on.

To find a pattern for a case, put it in use and pass the section in more than one way. A case needs its own 20 passes before its patterns show, and a [sweep](measure.md#levels-with-random-parts) on the case measures its clicks.

## The verdict

The top of the view gives the verdict and the reason:

| Verdict | Meaning |
| --- | --- |
| **Play pattern 2 (confident)** | You have played both enough, and you pass this one clearly more often. |
| **Play pattern 2 (leaning)** | You pass it more often, from fewer attempts, by a lead that is not yet sure, or only since you last played the other one. More play can still change it. |
| **Close call, slightly for pattern 2** | You have played both enough and pass them about as often. The lab's estimate prefers this one, which is a hint and no more. |
| **Close call** | You have played both enough and pass them about as often. Play the one you like. |
| **Too early to tell** | There is not enough to go on yet. The lab names no winner on a handful of attempts. |

Your pass rates decide the verdict. The estimate breaks a close call and says what makes a pattern easier or harder. The line under the verdict has both:

- "You pass it more often: 41 of the last 50 against 30 of the last 50. By the estimate, it has fewer clicks to get right: 3 against 7."
- "Less room, but you pass it more often: 41 of the last 50 against 30 of the last 50." You time a narrow click well, perhaps because it has a good cue.
- "You pass both about as often, and pattern 2 has fewer clicks to get right: 3 against 7."
- "You pass both about as often, and pattern 2 is easier on the hand: up to 3 presses a second against 9."

With three patterns or more, the lab recommends one only when it is ahead of every other one you have at least 10 attempts on.

## What each pattern's row shows

Under the verdict, each pattern has a row with what the verdict is made of:

- **Passes**: how many of your latest attempts on the pattern passed. Only the part where the two patterns differ counts. A death before they part belongs to neither.
- **Estimate**: the chance of passing that part, worked out from the points below. Use it to see what makes a pattern hard. Your real pass rates decide between two patterns.
- **Clicks**: every click is one more thing to get right, so more clicks lower the estimate by themselves.
- **Presses a second**: fast clicking costs consistency even when each click has room, so every press a second above what you find comfortable lowers the estimate.
- **Hardest click**: the click most likely to go wrong, with its **room**, the stretch of time in which the click works, and your **spread**, how much your timing of it varies. A narrow click that you place within a few milliseconds is easier than a roomy click that you scatter. **No limit found yet** means that no death shows where the room ends, and **or more** that a sweep did not find the end on one side.

A pattern you have passed only once or twice is listed as a **new pattern**. It has no pass rate yet, so the verdict on it is **Too early to tell**. Once every click of it has a sweep, the lab says what its estimate has for or against it.

Under each of the other patterns the lab says how many more attempts it needs on which pattern to judge the two, and where a sweep would show it more. Enough attempts bring a verdict, which can be that the two are a close call.

## How the lab compares

**It compares only where the patterns differ.** Two patterns often begin with the same clicks. Up to the point where they part, a run on one is the same run as on the other, so those clicks say nothing about which is easier, and a death among them counts for neither pattern.

**Your pass rates decide.** The lab reads your latest 50 attempts on each pattern. It names a pattern from 10 attempts on each, and says **confident** from 30 at the earliest.

**An estimate says why.** For the part that differs, the lab also estimates the chance of passing from three things:

- *Timing.* For each click, the lab sets its room against your spread: how likely is it that a timing as scattered as yours lands inside the room?
- *The number of clicks.* Each click has a small chance of going wrong for a reason that is not its timing.
- *Strain.* Each press a second above the rate you find comfortable costs a little, and so does a short burst.

A cue you can rely on, clicks you can keep up with, and room to be off by a little all show in your pass rate already. That is why the estimate never overrules it. When you pass two patterns about as often, the estimate settles which one to try first, as long as it does not point to the one you pass a little less.

**It asks how sure the difference is.** The verdict names a pattern when the lead is more than a small one. Between two patterns that are nearly as easy as each other, a lead can still be luck, and the verdict can change as you play on. Little is lost then, whichever you play.

### Where a click's room comes from

A click's room is only measured once the lab has swept it. Before that the lab goes by where your deaths show the room ends.

- A click that no death is put down to has no known end, and the lab takes it as one you nearly always make.
- A click that you place where it has worked before and still die after counts as hard, whatever its room. So does one that you often die without making.

To measure a new pattern, [record a run](measure.md) on it and select **Sweep every click**. The lab keeps a sweep for the pattern it was made on. Another pattern that clicks at the same spot after other clicks needs its own.

### A fair comparison

The comparison is fair to a pattern you have only just started. A pattern you have played 500 times has had practice that one with 40 attempts has not, so the lab also looks at how the older one did in its own first 40 attempts.

- The older pattern has to be ahead both ways to be recommended.
- When it is ahead now and was not clearly ahead after as little practice, the verdict is **Too early to tell** and the lab asks for more attempts on the newer one.
- The same goes for a newer pattern that is even with the older one already and well ahead of where the older one was after as little practice: it may still be improving.
- A newer pattern that you already pass clearly more often is recommended with less practice.

When you get better at a section, you pass it more often whichever way you play it. If you switch from one pattern to another, the second has that on its side. So the lab is **confident** in the pattern you played later only when you have also gone back to the other one, for at least 10 attempts, and still pass the later one clearly more often. Until then it leans, and asks for attempts on the other pattern in turns with this one. The fairest way to compare two patterns is to play them in turns.

## Cue tags

What makes a click easy is often its cue: an object that lines up, or a beat in the song. The lab cannot see or hear the level, so it does not guess. A good cue shows in your spread, and your spread is what the lab measures.

You can tell the lab what you time a click by. Select **Cue tags** in the Patterns view, move to a click with the arrows, and select the **Cue** button, which shows the click's tag, to change it. Each press moves on to the next tag: **visual** for something you see, **audio** for something you hear, **none** when you time it by feel, and **not set**, which removes the tag.

A tag changes what the lab assumes about a click while it has few of your timings: a click with a cue is assumed to be easier to place, one without a cue harder. Once the lab has around 20 of your own timings for the click, they count and the tag hardly matters.

A cue tag is your own note. It is not a cue of Engram's [cue helper](../engram/cue-helper.md), and the cue helper does not use it.

### When tags move

A tag belongs to a click by its position in the pattern, and to the [section](../engram/anchors.md) it was set in: the one that starts at the same anchor.

- **A new anchor in the section.** When a checkpoint or start position inside the section becomes an anchor, the clicks before it keep their tags. The clicks after it are then a section of their own and show no tags. You can tag them there.
- **The anchor goes away.** The section is whole again, and its clicks have the tags you gave them before. The tags you set for the section that started at the anchor are kept too, and show again if you practice from the same place again.
- **A checkpoint placed again close by.** Within the **Anchor merge distance (blocks)** of [Engram's settings](../reference/settings.md#anchors) it is the same anchor, and the tags stay.

So a tag never shows in a section that starts further than that distance from where its own section started.

Closer than that, a click can show the tag you gave the click before it. This happens when you place a checkpoint again past a click, close enough to be the same anchor. The runs from the later checkpoint begin one click later, and they are runs of the same section. The lab tells the two kinds of run apart by where their first click is, which works when you make the first click after a checkpoint in about the same place every time. In a part where you click freely, as when flying a ship, those places overlap, and a click of the later runs shows the tag of the click before it.

In a ship part a checkpoint one press on is usually that close. The default distance is 3 blocks, and at 6 presses a second one press is 1.7 blocks at normal speed and 3.2 blocks at 4x speed. To keep the tags of the two apart, place the checkpoint further on than the merge distance, and do not place the first checkpoint again between the two: a start that you use more than either takes in both when each is within the merge distance of it. Checkpoints more than twice the merge distance apart are never one anchor.

A tag that shows on two clicks this way is one tag: changing it on either click changes it on both, and setting it to **not set** removes it from both.

### Clicks on the beat

When a click falls on the beat that your own clicks keep through the level, the list says so and suggests an audio cue. This is the rhythm of your clicks, not the song itself: the lab cannot hear the song, but in a level built on its music the two are the same. The suggestion changes nothing until you tag the click.

## Settings

| Setting | What it does |
| --- | --- |
| **Comfortable presses a second** | The fastest you can keep pressing without losing consistency, 6 unless you change it. A pattern that asks for more has a lower estimate. A short burst counts from one and a half times this rate. |
| **Strain penalty (%)** | How much a pattern's estimate loses for being faster than that. 100 is the lab's own weight, and 0 turns the penalty off. |

## What the comparison does not know

- It rates what you have played. It cannot say that a way you never tried would be better.
- Two patterns differ in their clicks: how many there are, which button they are on, or whether you come into the section already holding. Two ways through a section that use the same clicks at other moments count as one pattern, with a wide room and a wide spread, and are not compared.
- The estimate can be well off your real pass rate. When one of two patterns is harder and the estimate breaks a close call, it points to the harder one about one time in four.
- Where two patterns start with the same clicks, those clicks are left out, even if one pattern needs them placed more exactly.
- The estimate assumes that you aim at the middle of a click's room. If you are early or late by habit, the cue helper is the tool for that.
- The numbers the estimate is built from, such as how much a tag counts or what each press a second costs, are starting values that have not been tuned on real play.
