# The lab

Engram Lab finds how much room a click has. It records a practice run of the player's, replays it from the same checkpoint with one click a step earlier or later at a time, and notes which replays survive. It is a mod of its own, `thelunchtrae.engram-lab` in `mods/lab/`, and it requires Engram.

All input playback of this repository is in the lab. Engram contains none.

## Two layers

- **The core** (`mods/lab/core/`) holds the recording, the plan of a replay, the sweep, the session that orders them, and the short English texts. It uses the C++ standard library and Engram's core types, and no Geode or Cocos type. Its tests run natively and drive the session against a small simulated level.
- **The mod layer** (`mods/lab/src/`) tells the session what the game does, applies the inputs the session hands back, and carries out what it asks for: a restart, a pause, a release of buttons. The session itself touches nothing.

## When the lab may act

The lab exists in practice mode only.

- It is disarmed when a level is entered. The pause menu's lab button and the **Arm or disarm the lab** key arm it, and both do nothing unless `m_isPracticeMode` is set. The button is not added to the pause menu outside practice mode.
- While armed, the label `armed-indicator` is on the UI layer. It is removed when the lab is disarmed.
- `Lab::inject` is the one function that applies an input. It reads `m_isPracticeMode` itself, whatever its caller checked, and applies nothing outside practice mode.
- The hooks around every step, the hook before every frame and the hook after every respawn each disarm the lab when the level is not in practice mode.
- `PlayLayer::togglePracticeMode(false)` disarms the lab before the original runs, while the level is still in practice mode, so playback lets go of its buttons there and nothing of the lab is left when normal mode begins. Practice Checkpoint Permanence's Integrated Normal Mode leaves practice mode through this function before it resets the level ([Prior art](prior-art.md)).
- `PlayLayer::onQuit` disarms the lab, and the lab of a level goes away with its play layer.

The lab never holds back or changes an input of the player's: its `handleButton` hook calls the original with the arguments it received. When the player makes an input during a replay, the lab stops playing, lets go of the buttons it holds, and only then lets the input through, so that the input meets the buttons as the player left them. The level is the player's from there.

## Hooks

Every hook calls the original with the arguments it received and returns what the original returned.

| Hook | When | What the lab does |
| --- | --- | --- |
| `PlayLayer::init` | before the original | Creates the level's `Lab`, disarmed. |
| `PlayLayer::resetLevel` | around the original | Before: notes that the game is restarting, so that the releases the game makes during a restart are not taken for the player's. After: tells the session where the players respawned. |
| `PlayLayer::destroyPlayer` | around the original | Tells the session of a death, also when another mod respawns from inside the death. |
| `PlayLayer::togglePracticeMode` | before the original | Disarms the lab when practice mode is turned off. |
| `PlayLayer::onQuit` | before the original | Disarms the lab. |
| `GJBaseGameLayer::update` | before the original | On the play layer, while armed: carries out a restart or a pause the session asked for, and refreshes the indicator. |
| `GJBaseGameLayer::processCommands` | around the original | On the play layer, while armed: one step. Before and after, applies the inputs that are due; after, records or compares where the players are. |
| `GJBaseGameLayer::handleButton` | before the original | On the play layer, while armed: tells the session of an input that is the player's own. |
| `PauseLayer::customSetup` | after the original | In practice mode: adds the lab button to `left-button-menu`. |

While the lab is disarmed, each hook on `GJBaseGameLayer` compares one pointer and one flag and goes on. While it is armed, a step reads four positions and appends to a buffer that was reserved when the lab was armed.

The lab applies an input by calling `GJBaseGameLayer::handleButton` on the play layer, the function the game itself applies inputs through. Every hook on it runs, so Engram logs a played-back input like any other.

## Steps

The lab counts steps from the respawn: a step is one call of `GJBaseGameLayer::processCommands`, which the game makes once for each step of its simulation ([In-game checks](in-game-checks.md) confirms it). An input of the player's belongs to the number of steps completed when `handleButton` receives it.

A replay applies an input when the same number of steps is complete. That leaves two places: just before the next call of `processCommands`, or just after the call that reached the count. Between the two lies whatever the game does between two steps, and which side of it the game applies inputs on is not visible in the bindings. The lab does not assume: verification tries the first place, and when the replay does not repeat the run, the second.

The game applies inputs at steps, 240 a second at normal time. With **Click Between Steps** on it splits a step for an input whose timestamp falls in its second half ([Architecture](architecture.md#timestamps-and-click-between-steps)), and Click Between Frames applies inputs at any fraction of a step. A replay applies inputs at whole steps only, and its inputs do not pass through the game's input queue, so the game splits no step for them. A run recorded with either on does not repeat, and verification refuses it. A window the lab reports is therefore in whole steps: with Click Between Steps on in normal play, the real window can reach up to half a step further at each end.

## Recording

While armed, the lab records every attempt from its respawn: each input of the player's with its step, and after every step a **frame**, the x and y of both players. A recording holds at most 14,400 steps and 4,096 inputs.

**Sweep flagged clicks** and **Sweep every click** in the lab's panel capture the attempt in progress, from its respawn to the pause, as the recording. The lab asks Engram for the attempt's click track and keeps it beside the inputs, index for index: where each click was, in the x that Engram measures clicks in. The lab does not start when:

- the attempt was not watched from its respawn, the player died, or the run is longer than a recording holds;
- a button was already down when the run began, because a replay starts with every button up;
- Engram's click track is not the run's inputs, which is the case on a level that is not tracked;
- Engram flags no click that the run contains, for **Sweep flagged clicks**.

## Verification

Checkpoint restore is the game's, or Practice Checkpoint Permanence's, and nothing in the bindings says that a restored checkpoint puts back every value a run depends on. The lab measures it instead of assuming it.

Before any sweep the lab replays the recording unchanged. A replay repeats the run when it respawns on the recording's first frame and every frame after equals the recording's, step for step. Frames are compared for equality, never within a tolerance: a run that differs by a thousandth of a unit is a different run.

- Two replays in a row must repeat the run. Then the sweeps start.
- When the first replay does not, the lab applies inputs at the other place in the step and asks for two again.
- When neither place repeats the run twice, the lab stops and says that the level does not replay the same way. Nothing is swept.
- A replay that respawns on another frame than the recording began on stops the lab: the checkpoint changed under it.

## Sweeps

What to sweep comes from Engram's click statistics ([Architecture](architecture.md#click-statistics)): first the chains it flags, each as one joint sweep, then its killer clicks that are in no swept chain, each on its own. A click of Engram's is the recording's input of the same kind nearest the centre of the click's surviving range, within ten units of the range. A chain of more than three clicks is swept as its three neighbouring clicks with the most deaths. **Sweep every click** takes each input of the recording on its own instead.

A sweep moves its clicks by whole steps. A set of shifts is a run only when every input stays inside the recording and behind the input before it on its own button, so a press never passes its release. A replay passes when the players are alive at the recording's last step.

The sweep starts from the recording, which passes, and replays the neighbours of every set of shifts that passed: each click one step earlier, the same, or one step later. It so covers the whole region of passing shifts that is joined to the recording, and the failures around it, and nothing further out. It stops at the radius set for it, 12 steps for one click and 4 for a chain, and at the replay limit.

From what passed, the sweep recommends the shifts with the largest **margin**: the number of steps every click can be off, each in either direction and all at once, with the run still passing. Of several, it takes the one that moves the clicks least. For one click that is the middle of its window. Each click then gets its **window**: the shifts it passes with while the other clicks stand at their recommended shifts. An end of a window that no death marks is open: it reaches the radius, a replay the limit left out, or a replay that was not trusted.

Replays run in real time. The lab changes no speed, so a sweep of a five-second recording with a window ten steps wide takes about a minute.

## Trust

Up to the earliest step a moved click can act at, a replay must stay on the recording's course: its frames must equal the recording's, and the players must be alive. A replay that leaves the course before that did not replay the level the same way, and what it did afterwards says nothing about the click. It is **untrusted**. So is a passing replay whose click track from Engram does not hold the inputs the lab applied.

A sweep with an untrusted replay has an untrusted result. The panel shows it as such, and Engram is not given its timings.

## Between replays

- After a replay that passed or left the course, the session asks for a restart, and the hook before the next frame calls `PlayLayer::resetLevel`.
- After a death the session asks for nothing: in practice mode the game respawns by itself. The same holds when a player dies between a replay's end and the restart it asked for, so that the game's own respawn does not arrive in the middle of the next replay.
- A restart in the middle of a replay that the lab did not ask for stops the lab.
- When a replay ends, the lab releases every button it still holds.
- When the sweeps are done, or the lab stops because the level does not repeat, it pauses the game through `PlayLayer::pauseGame`, and the panel shows why.

## Engram

The lab calls Engram through `engram/api.hpp` ([Architecture](architecture.md#the-interface-for-other-mods)) and compares the interface's version with its own before it arms.

- **Click track.** At capture, and after every replay that passed, the lab takes the attempt's click track. A passing replay's track gives the x of each moved click, which becomes the timing's position and its window in the coordinate Engram's own click statistics use.
- **Playback attempts.** Before the first step of every replay the lab asks Engram to mark the attempt in progress. Engram opens an attempt in its own hook on `resetLevel`, which may run after the lab's, so the mark waits for the first step. If Engram does not confirm it, the lab applies nothing and stops.
- **Timings.** At the respawn after a sweep has finished, the lab hands the timings of a trusted result to Engram: for each click its kind, where it was in the recording, the recommended x, the window, and how many clicks were moved together. [Formats](formats.md#the-lab-timings-file) describes the file Engram keeps them in.
