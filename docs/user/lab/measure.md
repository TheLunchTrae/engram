# Measure a click

A click's **window** is how far early and how far late the click still works. Your own passes only show where you happened to click. The lab finds the real window by trying the other timings for you.

## Run a sweep

1. Turn off noclip and, in the game's options, **Ignore Damage** and **Click Between Steps**, and restart the level. The lab does not arm while one of those options is on. Click Between Frames can stay on: see [Click Between Frames](click-between-frames.md).
2. In practice mode, pause and select the pink **L** button, then **Arm**. You can also set a key for this in the lab's settings. While the lab is armed, a label at the top of the screen says **Lab armed**, or **Lab playing back** during replays.
3. Respawn at your checkpoint and play the part you want to test without dying. Do not place checkpoints on the way, and stop before the end of the level.
4. A little after the part, pause, open the lab again and choose what to measure:
    - **Sweep flagged clicks** takes the chains and killer clicks that Engram has found in the part you played.
    - **Sweep every click** takes each press and release of your run in turn.
5. The game resumes and plays your run back by itself. First it repeats the run unchanged until the run has matched twice in a row, to check that the level replays the same way. Then it tries the clicks at other timings. The label at the top says how far it is, as in "Sweep 2 of 5, replay 14".
6. When it is done, the game pauses. Select **L** again: the lab's panel lists each click with its window.

Replays run at the game's normal speed, so a long part or a wide window takes a while: sweeping one click of a five-second run with a window ten steps wide takes about a minute. To stop early, pause and select **Stop**, or just click while a replay is running: the lab hands the level back to you.

## Read the results

Each click the lab swept has two lines, such as:

> Press at 47.3%: 2 steps early to 4 steps late, best 1 step late
>
> Window 25 ms. Sent to Engram.

| Part | Meaning |
| --- | --- |
| 2 steps early to 4 steps late | The window, measured from where you made the click in the recorded run. |
| best 1 step late | The timing with the most room on both sides. When two timings have the same room, it is the one nearer to where you made the click. |
| or more | The lab found no end on that side: the window reaches as far as it looked, or to the start or end of your run. It may be wider. |
| only as recorded | The click works at the recorded timing and at no other one the lab tried. |
| earlier not known, later not known | The lab could not try that side, for example because you clicked right after the respawn. |
| Window 25 ms | The width of the window as time: here six steps, from the earliest timing that works to the latest. |
| Moved with 1 other click, all good within 1 step | The click was swept with the other clicks of its chain. Every click of the chain can be off by that much at once. |
| The sweep stopped at its replay limit | The lab reports what it had found by then. |
| for this case only | The run was on one [case](../engram/seeds.md) of a random level. See [Levels with random parts](#levels-with-random-parts). |
| Sent to Engram | Engram keeps the timing, for this click of the part. Where the click has a cue, the [cue helper](../engram/cue-helper.md) moves its line and tick to that timing. |

A **step** is the game's own time unit: 240 to the second at normal speed, a little over 4 milliseconds. Without Click Between Frames the game applies every click on a step, so the lab moves clicks by whole steps and shows windows in steps.

## How the lab measures

1. **It records your run.** While the lab is armed, it notes every press and release of each attempt with the step it landed on, and where the players were after every step.
2. **It checks that the run repeats.** Before it changes anything, the lab replays the run unchanged. The replay must put the players in exactly the same place after every step, twice in a row. If it does not, the lab stops and sweeps nothing: on a level that does not repeat, a replay that dies says nothing about the click.
3. **It moves one click.** The lab replays the run with the click one step earlier, then one step later, then two, and so on outward. A replay passes when the players are alive at the end of the recorded run.
4. **It stops where the click stops working.** On each side, the window ends at the last timing that passes before one that dies, or before the click would pass another click on the same button. The lab looks 12 steps each way for one click, and no further than the recorded run goes. A window that reaches that far is shown as "or more".
5. **It recommends the middle.** The timing with the most room on both sides is the one to aim for. If the lab finds no end on either side, it recommends the timing you recorded. For a click right after the respawn or right before the pause, the lab cannot look past that moment, and never tells you to click further from it than you did.

The clicks of a [chain](../engram/killer-clicks.md#chains) depend on each other, so the lab moves them together, 4 steps each way. It reports the timings that leave every click of the chain the most room at once. A chain of more than three clicks is swept as its three neighboring clicks with the most recent deaths.

A recorded run can be up to a minute long. The lab keeps no run that is longer.

## Levels with random parts

Every replay starts from the same [seed](../engram/seeds.md) as your run, so the level's random triggers pick the same as they did for you. This works with any seed option: while the lab plays, its seed goes first, and your own option is back afterward.

What a sweep finds on such a run is true for that case only. On another case the same click can come at another moment, or not at all. The lab says "Sent to Engram for this case only", and the timing is used when you compare the click patterns of that case. The cue helper does not use it, because its cues are for the level however it is dealt.

To measure the clicks of one case:

1. [Save the case](../engram/seeds.md#save-a-case) in Engram and put it in use.
2. Arm the lab, respawn at the case's starting point, and play the part.
3. Sweep as usual. With a saved case in use or a kept seed, **Sweep flagged clicks** goes by your attempts on that case.

The lab also watches what the level does in each replay. If the level does something else than in your run before or around the moved click, or a random trigger picks something else at any time, the replay does not count, even if you would have survived it. A level that makes its own randomness, as Limbo does, can still slip through when it draws after the click: see [Limits](../reference/limits.md).

## Which clicks are swept

**Sweep flagged clicks** needs Engram's [click statistics](../engram/killer-clicks.md) for the part you played. It sweeps the chains Engram flags there, and then the killer clicks that are in no chain. If Engram flags nothing in your run, the lab says so: use **Sweep every click**, or record a run through a section that has killer clicks.

**Sweep every click** needs no statistics. It is the way to measure a part you have only just started, and it takes one sweep for every press and release of the run.

If you were already holding the button when you respawned, the lab keeps the hold in every replay and measures from your next click on: the release, and everything after it. Let go of the button before the replays begin, or the lab takes it as you taking over.

## When the lab refuses or stops

When the lab does not arm, it names the setting to change: see [Before you arm it](index.md#before-you-arm-it). The lab checks the same things again when a sweep starts, so a sweep can be refused with those messages too.

When a sweep does not start, or stops, the lab's panel says why. A sweep uses up the recorded run, also when it stops, so each new sweep starts with a new recording: respawn and play the part again. These are the messages about a sweep and what to do about each:

| The message begins | What to do |
| --- | --- |
| No run is recorded yet | Arm the lab first, then respawn, play the part without dying, and pause while the player is alive. The lab records an attempt only from its respawn, and keeps no run that is longer than a minute. |
| The recorded run has no input to move | Record a run with at least one click in it. A button that you only held from before the respawn is no click. |
| With the game's Ignore Damage on | Turn it off in the game's options, then respawn and record again. |
| Noclip or the game's Ignore Damage | You were hit and lived, or Ignore Damage was on. Turn off noclip in your mod menu and Ignore Damage in the game's options, then record again. |
| An input of this run landed inside a step | A setting of Click Between Frames changed after the recording. Respawn and record again. |
| Engram's click log does not match the recorded run | Turn tracking on for the level in Engram, then respawn and record again. |
| Engram flags no click in the recorded run | Select **Sweep every click**, or record a run through a section with killer clicks. |
| The run did not replay the same way twice | An option or a mod changes physics or when inputs are applied. The lab measures nothing on a run it cannot repeat. |
| The level did something else in a replay than in your run | The level makes its own randomness, or another mod sets the seed. Turn the other mod's seed option off. If the level still does it, the lab cannot measure this part. |
| A replay did not start from your run's seed | Check that tracking is still on for the level in Engram, then record and sweep again. |
| A replay did not respawn where the recording began | A checkpoint changed during the sweep. Keep the same checkpoint while the lab plays, and turn off automatic checkpoints. |
| A replay reached the end of the level | Record a run that ends before the level does. |
| You made an input during playback | Nothing: the lab stopped and left the level to you. Record and sweep again when you are ready. |
| The level restarted in the middle of a replay | Record and sweep again, and leave the level alone while the lab plays. |
| Engram could not mark a replay as a playback attempt | Check that tracking is still on for the level in Engram, then record and sweep again. |

Two notes can stand beside a result:

- **Not trusted** means that a replay went wrong before the moved click was even reached, or that the level's random parts came out differently in it. Such a result is shown and not passed on to Engram. Record and sweep again.
- **Engram did not save it** means that Engram could not store the timings. The cue helper uses them until you leave the level or turn tracking off, and your own timings after that. Record and sweep again to send them again.

## Settings

The lab's settings are in Geode's mod list, under Engram Lab.

| Setting | What it does |
| --- | --- |
| **Arm or disarm the lab** | The key that arms and disarms the lab. It has none until you set one. |
| **Steps to try for one click** | How far the lab moves a click on its own, in steps each way. 12 unless you change it. |
| **Steps to try for chained clicks** | How far the lab moves each click of a chain. 4 unless you change it. Each step more multiplies the replays. |
| **Replays for one sweep** | Where a sweep gives up and reports what it has. 300 unless you change it. |

[Settings](../reference/settings.md#engram-lab) lists the two settings of the pattern comparison as well.
