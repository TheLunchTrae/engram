# Measure a click

A click's **window** is how far early and how far late the click still works. Your own passes only show where you happened to click. The lab finds the real window by trying the other timings for you.

## Run a sweep

1. Turn off **Click Between Steps** in the game's options. The lab does not arm while that option is on. Click Between Frames can stay on: see [Click Between Frames](click-between-frames.md).
2. In practice mode, pause and select the pink **L** button, then **Arm**. You can also set a key for this in the lab's settings. While the lab is armed, **Lab armed** shows at the top of the screen.
3. Respawn at your checkpoint, with every button up, and play the part you want to test without dying. Do not place checkpoints on the way, and stop before the end of the level.
4. A little after the part, pause, open the lab again and choose what to measure:
    - **Sweep flagged clicks** takes the chains and killer clicks that Engram has found in the part you played.
    - **Sweep every click** takes each press and release of your run in turn.
5. The game resumes and plays your run back by itself. First it repeats the run unchanged, twice, to check that the level replays the same way. Then it tries the clicks at other timings. The label at the top says how far it is, as in "Sweep 2 of 5, replay 14".
6. When it is done, the game pauses. Select **L** again: the lab's panel lists each click with its window.

Replays run at the game's normal speed, so a long part or a wide window takes a while: sweeping one click of a five-second run with a window ten steps wide takes about a minute. To stop early, pause and select **Stop**, or just click while a replay is running: the lab hands the level back to you.

## Read the results

Each click the lab swept has two lines, such as:

> Press at 47.3%: 3 steps early to 2 steps late, best 1 step early
>
> Window 25 ms. Sent to Engram.

| Part | Meaning |
| --- | --- |
| 3 steps early to 2 steps late | The window, measured from where you made the click in the recorded run. |
| best 1 step early | The timing with the most room on both sides. |
| or more | The window reaches as far as the lab looked on that side. It may be wider. |
| only as recorded | The click works at the recorded timing and at no other one the lab tried. |
| Window 25 ms | The width of the window as time. |
| Moved with 1 other click, all good within 1 step | The click was swept with the other clicks of its chain. Every click of the chain can be off by that much at once. |
| The sweep stopped at its replay limit | The lab reports what it had found by then. |
| Sent to Engram | Engram keeps the timing, and its [cue helper](../engram/cue-helper.md) moves the click's line and tick to it. |

A **step** is the game's own time unit: 240 to the second at normal speed, a little over 4 milliseconds. Without Click Between Frames the game applies every click on a step, so the lab moves clicks by whole steps and shows windows in steps.

## How the lab measures

1. **It records your run.** While the lab is armed, it notes every press and release of each attempt with the step it landed on, and where the players were after every step.
2. **It checks that the run repeats.** Before it changes anything, the lab replays the run unchanged. The replay must put the players in exactly the same place after every step, twice in a row. If it does not, the lab stops and sweeps nothing: on a level that does not repeat, a replay that dies says nothing about the click.
3. **It moves one click.** The lab replays the run with the click one step earlier, then one step later, then two, and so on outwards. A replay passes when the players are alive at the end of the recorded run.
4. **It stops where the click stops working.** On each side, the window ends at the last timing that passes before one that dies. The lab looks 12 steps each way for one click. A window that reaches that far is shown as "or more".
5. **It recommends the middle.** The timing with the most room on both sides is the one to aim for.

The clicks of a [chain](../engram/killer-clicks.md#chains) depend on each other, so the lab moves them together, 4 steps each way. It reports the timings that leave every click of the chain the most room at once. A chain of more than three clicks is swept as its three neighbouring clicks with the most deaths.

A recorded run can be up to a minute long.

## Which clicks are swept

**Sweep flagged clicks** needs Engram's [click statistics](../engram/killer-clicks.md) for the part you played. It sweeps the chains Engram flags there, and then the killer clicks that are in no chain. If Engram flags nothing in your run, the lab says so: use **Sweep every click**, or record a run through a section that has killer clicks.

**Sweep every click** needs no statistics. It is the way to measure a part you have only just started, and it takes one sweep for every press and release of the run.

## When the lab refuses or stops

The lab's panel says why. These are the messages and what to do about each:

| The lab says | What to do |
| --- | --- |
| No run is recorded yet. | Arm the lab first, then respawn and play the part without dying. The lab records an attempt only from its respawn. |
| The recorded run has no input to move. | Record a run with at least one click in it. |
| A button was already down when the run began. | Respawn with every button up and record again. |
| Engram's click log does not match the recorded run. | Turn tracking on for the level in Engram. |
| Engram flags no click in the recorded run. | Select **Sweep every click**, or record a run through a section with killer clicks. |
| The run did not replay the same way twice. | The level has something random in it, or an option or a mod changes physics or when inputs are applied. The lab measures nothing on a run it cannot repeat. |
| A replay did not respawn where the recording began. | A checkpoint changed during the sweep. Keep the same checkpoint while the lab plays, and turn off automatic checkpoints. |
| A replay reached the end of the level. | Record a run that ends before the level does. |
| You made an input during playback. | Nothing: the lab stopped and left the level to you. Start the sweep again when you are ready. |
| The level restarted in the middle of a replay. | Start the sweep again, and leave the level alone while the lab plays. |
| Engram could not mark a replay as a playback attempt. | Check that tracking is still on for the level in Engram, then sweep again. |

Two notes can stand beside a result:

- **Not trusted** means that a replay went wrong before the moved click was even reached. Such a result is shown and not passed on to Engram. Sweep again.
- **Engram did not save it** means that Engram could not store the timings. The cue helper uses them until you leave the level or turn tracking off, and your own timings after that. Sweep again to send them again.

## Settings

The lab's settings are in Geode's mod list, under Engram Lab.

| Setting | What it does |
| --- | --- |
| **Arm or disarm the lab** | The key that arms and disarms the lab. It has none until you set one. |
| **Steps to try for one click** | How far the lab moves a click on its own, in steps each way. 12 unless you change it. |
| **Steps to try for chained clicks** | How far the lab moves each click of a chain. 4 unless you change it. Each step more multiplies the replays. |
| **Replays for one sweep** | Where a sweep gives up and reports what it has. 300 unless you change it. |

[Settings](../reference/settings.md#engram-lab) lists the two settings of the pattern comparison as well.
