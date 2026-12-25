# Seeds

Some levels are different on every attempt: a random trigger picks which path opens, which object is the real one, or which pattern comes next. The game makes those picks from one number, the **seed**. Two attempts that start at the same place from the same seed get the same picks. This guide calls what the level's randomness does on an attempt a **case**.

In practice mode on a tracked level, Engram can set the seed for you, so that you can practice one case until you know it, or meet a new one at every attempt.

Engram never sets the seed outside practice mode. In normal mode, and from a start position with practice mode off, the level's randomness is the game's own. When you leave practice mode after practicing one case, Engram gives the game a new random seed first, so that nothing of the case is left for normal mode.

## Choose what the seed does

1. Play the level in practice mode and pause.
2. Open the panel with the **E** button and select **Seeds** beside the title.
3. Select one of the three options.

| Option | What happens at every attempt in practice mode |
| --- | --- |
| **Game's own** | Nothing. The game deals the cases as it always does. Every level starts out this way. |
| **New every attempt** | The attempt starts from a new random seed. |
| **Keep seed** | The attempt starts from the seed of the attempt you were in when you selected the option. |

The page shows what is in effect, and the seed and the starting point of the attempt you are in. Each level remembers its own option, so a kept seed is still on at your next visit. While a kept seed or a saved case decides your attempt, the [practice label](schedules.md#the-practice-label) ends in "kept seed" or in "case" and the case's name.

The **Seeds** button is there on the level page, and in the pause menu in practice mode. On the level page you can switch options and manage saved cases. Keeping or saving a seed needs an attempt in practice mode.

## Practice one case

1. In practice mode, play from the place you want to practice from until the case you want comes up. **New every attempt** makes sure each attempt deals a new one.
2. Pause while you are still in that attempt. Once you die and respawn, you are in the next attempt, which has another seed.
3. Open **Seeds** and select **Keep seed**.

From then on, every attempt from that place is the same case. Select **Game's own** or **New every attempt** to go back. The first attempt after that gets a new random seed, so the case does not come back by itself.

A seed repeats a case only from the same starting point. After you move your checkpoint, the kept seed gives some other case from the new place, the same one at every attempt. To choose the case there, select **New every attempt**, play from the new place until the case you want comes up, and select **Keep seed** again.

## Save a case

A saved case is a seed with a name, kept with the level together with the place its attempt started from.

1. Pause in an attempt that has the case.
2. Open **Seeds**, type a name in the box, and select **Save case**.

The case appears in the list with its starting point and its seed.

- **Use** puts a case in use: every attempt that starts from the case's starting point gets its seed. An attempt from any other place is left to the game, because the seed would be some other case there.
- **In use** takes the case out of use again.
- **Delete** removes the case after asking.

A level keeps up to 64 cases. A name has up to 24 characters: letters, digits, spaces and ``- _ . , ' ( ) # + ! ? & :``. No two cases of a level have the same name.

The starting point is matched the way [anchors](anchors.md) are: a start within the anchor merge distance of the case's own is the same place. A start position and a checkpoint that a checkpoint mod saved come back to exactly the same spot, so a case saved there holds across visits. A practice checkpoint that you place by hand a little earlier or later is still the same place to Engram, and can still be another case if a random trigger lies in between.

## What these attempts count for

Attempts on a kept seed or a saved case tell how one case goes, not how the level goes. They count toward [anchors](anchors.md), and toward no pass rate, [mastery state](mastery.md) or [killer click](killer-clicks.md). The panel's totals show them as "on a fixed seed".

Attempts under **New every attempt** are the level as it is dealt, and count like any others.

## With Engram Lab

Engram Lab can [measure the clicks of a case](../lab/measure.md#levels-with-random-parts) and [compare the click patterns](../lab/patterns.md#compare-on-one-case-of-a-random-level) you have passed it with. While the lab plays your run back, the seed is the one of that run, whatever you selected here.

The attempt you are in after a sweep is still on the seed of your run. You can save it as a case.

## Where a seed cannot be relied on

- **From another starting point.** The seed stands for a case only together with the place the attempt starts from.
- **Levels that make their own randomness.** Some levels, Limbo among them, do not use random triggers for their random part. They work it out from item counters and from when you click. No seed decides such a level, and every option here leaves it as it is.
- **Random picks that your clicks time.** A trigger that fires when you touch something, or two random triggers whose order depends on where you are, pick at a moment that you decide. The same seed can then give more than one case. If a kept seed does not repeat a case, this is the likely reason.
- **Another mod that sets the seed.** A bot or a mod menu with a seed option of its own sets the same number, and only one of the two wins. Turn the other one off while you use Engram's.

Checkpoint mods such as Practice Checkpoint Permanence work with seeds: a saved checkpoint is a starting point like any other.
