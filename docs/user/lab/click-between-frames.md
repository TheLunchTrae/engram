# Click Between Frames

[Click Between Frames](https://github.com/theyareonit/Click-Between-Frames) is a mod that lets a click land anywhere inside a step, where the game by itself applies clicks on whole steps. The lab works with it, and with it a sweep measures a window more finely than a step. Click Between Frames is optional: neither Engram nor the lab needs it.

Do not confuse it with **Click Between Steps**, an option of the game itself. The lab does not arm while that option is on.

## What changes with it

The lab records where inside its step each of your clicks landed, and plays the click back at exactly that point.

A sweep first moves a click by whole steps, as it does without the mod. Then, at each end of the window where a replay died, it moves the click by parts of a step: it tries the middle between the last timing that passed and the first that died, and halves again, three replays for each end. That finds where the window ends to an eighth of a step, about half a millisecond.

With Click Between Frames in its normal mode, the lab shows every window in milliseconds, as in "3.1 ms early to 1.0 ms late". Finding the ends inside steps takes a few replays more: up to seven for one click, and up to six for each click of a chain.

## Click Between Frames' settings

The lab follows Click Between Frames' own settings:

| Setting of Click Between Frames | The lab |
| --- | --- |
| Its normal mode | Measures windows finer than a step. |
| **Click on Steps** | Works as without the mod, in whole steps. |
| **Disable CBF** | Works as without the mod, in whole steps. |
| **Enable Physics Bypass** | Does not arm, and tells you to turn the setting off. With it a run does not repeat. |

If you change **Click on Steps** or **Disable CBF** after recording a run, record the run again before you sweep.

## What stays in whole steps

Some things are measured in whole steps with Click Between Frames on. The lab still shows such a window in milliseconds, in steps of about 4.2 ms:

- A click in the first frame after a respawn or after you resume from a pause. Click Between Frames itself applies those on a step.
- A click that the game buffers, such as a cube's jump that you press in the air before the landing. Where inside its step such a click lands makes no difference to the game. A window that ends on such a click stays in whole steps too.
- An end of a window that no death marks, because the window reaches as far as the lab looked or your run went.
- What Engram's own click statistics know about a click. Only the lab's sweep measures finer.

## If a run does not repeat

If the lab says that your run did not replay the same way twice with its inputs inside steps, record it again. If that keeps happening, turn on **Click on Steps** in Click Between Frames' settings, and the lab measures in whole steps.

If the lab says that it could not set up its hooks for Click Between Frames, turn on **Click on Steps** or disable Click Between Frames. Geode's log names the hook.
