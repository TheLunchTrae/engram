# The lab

Engram Lab finds how much room a click has. It records a practice run of the player's, replays it from the same checkpoint with one click a step earlier or later at a time, and notes which replays survive. For a run made with Click Between Frames it then moves the click by parts of a step, to find where inside a step the window ends. With that and Engram's click statistics it compares the click patterns the player has passed a section with, and recommends the one that is easiest for this player to hit consistently. It is a mod of its own, `thelunchtrae.engram-lab` in `mods/lab/`, and it requires Engram.

All input playback of this repository is in the lab. Engram contains none.

## Two layers

- **The core** (`mods/lab/core/`) holds the recording, the plan of a replay, the sweep, the session that orders them, the comparison of click patterns, and the short English texts. It uses the C++ standard library and Engram's core types, and no Geode or Cocos type. Its tests run natively and drive the session against a small simulated level.
- **The mod layer** (`mods/lab/src/`) tells the session what the game does, applies the inputs the session hands back, and carries out what it asks for: a restart, a pause, a release of buttons. The session itself touches nothing.

## When the lab may act

The lab exists in practice mode only.

- It is disarmed when a level is entered. **Arm** in the lab's panel and the **Arm or disarm the lab** key arm it, and both do nothing unless `m_isPracticeMode` is set and the level is not a platformer. The pause menu's lab button opens the panel, and is not added to the pause menu outside practice mode or on a platformer.
- While armed, the label `armed-indicator` is on the UI layer. It is removed when the lab is disarmed.
- `Lab::inject` is the one function that applies an input. It reads `m_isPracticeMode` itself, whatever its caller checked, and applies nothing outside practice mode.
- The lab updates the players in parts only to apply a replay's inputs between the parts ([Inputs inside a step](#inputs-inside-a-step)). It reads `m_isPracticeMode` before it does, and does not while the mode is off or no replay is running.
- The hooks around every step, the hook before every frame and the hook after every respawn each disarm the lab when the level is not in practice mode.
- `PlayLayer::togglePracticeMode(false)` disarms the lab before the original runs, while the level is still in practice mode, so playback lets go of its buttons there and nothing of the lab is left when normal mode begins. Practice Checkpoint Permanence's Integrated Normal Mode leaves practice mode through this function before it resets the level ([Prior art](prior-art.md)).
- `PauseLayer::onNormalMode`, the callback of the pause menu's button that turns practice mode off, disarms the lab in the same way, before the original runs. The lab does not count on that button reaching the hook on `togglePracticeMode`: a build of the game can have a function inline in a caller, and a hook misses such a call. Practice Checkpoint Permanence's source says that the game for Windows has `togglePracticeMode` inline in `PauseLayer::onPracticeMode`, the callback of the button that turns practice mode on, and hooks that callback on Windows for it. Whether `onNormalMode` has it inline, on Windows or on a Mac, is not known from any source read here, and with this hook the lab lets go either way. [In-game checks](in-game-checks.md#normal-mode) has the check for each platform.
- `UILayer::handleAction` with `GJActionID::TogglePracticeMode`, the game's own key for practice mode, disarms the lab in the same way when the level is in practice mode. The key works during play, where the pause menu's callback does not run, and whether the game has `togglePracticeMode` inline there is not known either. The action and its number are in the bindings' `Geode/Enums.hpp`. A key press that turns out not to leave practice mode disarms the lab all the same.
- Practice mode can still end where none of these hooks runs, when another mod clears `m_isPracticeMode` itself. The lab is then disarmed by the next frame, step or respawn, and `Lab::inject` applies nothing by then, a release included: a button that playback held is left to the game's restart.
- `PlayLayer::onQuit` disarms the lab, and the lab of a level goes away with its play layer.

The lab never holds back or changes an input of the player's: its `handleButton` hook calls the original with the arguments it received. When the player makes an input during a replay, the lab stops playing, lets go of the buttons it holds, and only then lets the input through, so that the input meets the buttons as the player left them. The level is the player's from there. Between a replay's end and the next respawn no replay is running, and an input there changes nothing in the lab. The [game's own first input](#the-games-first-input) of a replay is the player's only when it is a press.

## Hooks

Every hook calls the original with the arguments it received and returns what the original returned, with one exception: while a replay plays an input back inside a step, the hooks on `PlayerObject` update the players in the parts of that step ([Inputs inside a step](#inputs-inside-a-step)). They do that for a replay's own inputs only, never for an input of the player's.

| Hook | When | What the lab does |
| --- | --- | --- |
| `PlayLayer::init` | before the original | Creates the level's `Lab`, disarmed. |
| `PlayLayer::resetLevel` | around the original | Before: notes that the game is restarting, so that the releases the game makes during a restart are not taken for the player's. After: tells the session where the players respawned. |
| `PlayLayer::destroyPlayer`, right behind Engram's hook | around the original | Tells the session of a death, also when another mod respawns from inside the death, and of a hit that the player lived through ([Trust](#trust)). |
| `PlayLayer::togglePracticeMode` | before the original | Disarms the lab when practice mode is turned off. |
| `PlayLayer::onQuit` | before the original | Disarms the lab. |
| `GJBaseGameLayer::update` | before the original | On the play layer, while armed: stops the lab when the level has ended, carries out a restart or a pause the session asked for, and refreshes the indicator. |
| `GJBaseGameLayer::processCommands` | around the original | On the play layer, while armed: one step. Before a replay's first step, has the game apply [its own first input](#the-games-first-input). Before and after, applies the inputs that are due, takes the click track of a replay that passed, and lets go of its buttons; after, records or compares where the players are. |
| `GJBaseGameLayer::handleButton`, before Engram's hook | before the original | On the play layer, while armed: tells the session of an input that is not the lab's own. |
| `PauseLayer::customSetup` | after the original | In practice mode, on a level that is not a platformer: adds the lab button to `left-button-menu`. |
| `PauseLayer::onNormalMode` | before the original | Disarms the lab: the pause menu's button is turning practice mode off. |
| `UILayer::handleAction` | before the original | In practice mode, on the game's action for turning practice mode on and off: disarms the lab. |
| `RandTriggerGameObject::triggerObject` | before the original | On the play layer, while armed: tells the session that a random trigger is about to pick, and from what random state. |
| `SpawnTriggerGameObject::triggerObject` | before the original | On the play layer, while armed: the same for a spawn trigger that has a range for its delay. |
| `GJBaseGameLayer::spawnGroup`, `GJBaseGameLayer::toggleGroupTriggered` | before the original | On the play layer, while armed: tells the session which group the level spawns or toggles, and the delay of a spawn. |
| `GJBaseGameLayer::processAdvancedFollowAction`, `GJBaseGameLayer::triggerAdvancedFollowEditCommand` | around the original | On the play layer, while armed: tells the session of a pick when the trigger has a variance and the random state is another one afterward. |
| `PlayerObject::update`, before Click Between Frames' hook | around the original | On the level's first player: tells the session that the game's own update of the players begins and ends, and by how much it moves them. |
| `PlayerObject::update`, after Click Between Frames' hook | around the original | On the level's players: tells the session of each part a player is updated by. During a replay, updates the players in parts around the replay's inputs for this step. |
| `PlayerObject::updateRotation`, `PlayerObject::updateShipRotation`, and the game's function at `0x84c80` | around the original | In a step that the lab split: what Click Between Frames does in a step that it split. |

The hooks on `PlayerObject` and the one at `0x84c80` are for Click Between Frames. Geode does not turn them on with the mod: the lab turns them on when Click Between Frames is loaded, at once or when Geode loads it later. While Click Between Frames is not loaded they stay off, and where it is not installed the one at `0x84c80` is not made.

While the lab is disarmed, each hook on `GJBaseGameLayer` and on the random and spawn triggers compares one pointer and one flag and goes on, and each hook on `PlayerObject` a few more. While it is armed, a step reads four positions and appends to a buffer that was reserved when the lab was armed.

The lab applies an input by calling `GJBaseGameLayer::handleButton` on the play layer, the function the game itself applies inputs through. Every hook on it runs, so Engram logs a played-back input like any other. The one call that does not start at the first hook is the release of playback's buttons when the player takes over: the lab makes it from inside its own hook on `handleButton`, and such a call goes on to the hooks after the lab's only ([What must hold](#what-must-hold)). The lab therefore asks Geode for a priority just ahead of Engram's hook on the function, by Engram's ID, so that Engram logs those releases too, ahead of the player's input. A hook of another mod that runs before the lab's does not see them.

The hooks are the same on Windows and on macOS, except that `updateShipRotation` and the function at `0x84c80` are hooked on Windows only. [Architecture](architecture.md#windows-and-macos) says what was read about the game for each.

## Steps

The lab counts steps from the respawn: a step is one call of `GJBaseGameLayer::processCommands`, which the game makes once for each step of its simulation ([In-game checks](in-game-checks.md) confirms it). An input of the player's belongs to the number of steps completed when `handleButton` receives it.

A replay applies an input when the same number of steps is complete. That leaves two places: just before the next call of `processCommands`, or just after the call that reached the count. Between the two lies whatever the game does between two steps, and which side of it the game applies inputs on is not visible in the bindings. The lab does not assume: verification tries the first place, and when the replay does not repeat the run, the second. A run that repeats at the first place is not tried at the second. A run whose inputs act the same at both places gives no way to tell them apart, and a window measured on it can be a step off at either end.

The game applies inputs at steps, 240 a second at normal time. Click Between Frames applies them inside steps, and the lab records and replays those where they landed ([Inputs inside a step](#inputs-inside-a-step)).

With the game's own **Click Between Steps** on, the game splits a whole step in two for an input whose timestamp falls in its second half ([Architecture](architecture.md#timestamps-and-click-between-steps)). It decides that from its input queue, which a replay's inputs do not pass through, and it runs the step's commands once for each half, where the lab counts steps. Replaying such a run takes making the game split a step, which is other work than splitting the players' update. The lab refuses to arm and to start while `m_clickBetweenSteps` is set on the play layer, and its message names the option. Click Between Frames clears that member while it is active.

### The game's first input

The game begins every attempt with an input of its own: the jump button as it is at the respawn, a press while the player holds it and a release while it is up ([Architecture](architecture.md#click-logging)). It is queued in the reset and applied in the first step, before the player's inputs.

- **In a run.** The release lets go of nothing, and is no input of the recording, and neither is another before the run's first other input. The press is the recording's first input, with `heldAtStart` set: the run began in the middle of a hold. Playback makes that press like any other input. No sweep moves it, because the player timed nothing by it, and the first click that is swept is the next one. The run repeats where the game takes the press as it took the hold. From a checkpoint in the middle of a dash it seems not to: in the [reconstruction](prior-art.md), the reset restores the dash only while the button is down, and in a replay it is up then. Verification refuses such a run.
- **In a replay.** The game does the same, by the button as the player has it then. A press means that the player is holding the button, and is a takeover. The release has to come before the replay's inputs of the first step, or it would let go of what they press. The lab makes its inputs before `processCommands`, inside which the game applies its queue, so once the attempt is marked the lab has the game apply the queue first, through `GJBaseGameLayer::processQueuedButtons`, the game's own function for it, which it also calls when it pauses. The release then arrives before any input of the replay's, and the session passes it over. An input of the player's that is already queued behind it arrives then too, less than a frame early at most, and takes the level over.

Any other release that comes without a press before it, as of the second player's key, is an input of the run. It is recorded and replayed as it came. Whether a run repeats is for [verification](#verification) to say.

## Inputs inside a step

Click Between Frames (version 1.5.2, [Prior art](prior-art.md#click-between-frames)) takes the player's inputs out of the game's queue and applies each one inside the step it landed in. It does that in a hook on `PlayerObject::update`, during the game's update of the first player:

1. It updates the players by the part of the step that came before the input, and then checks collisions, updates the rotation and clears the collision log.
2. It applies the input through `handleButton`.
3. After the step's last input it updates the players by the rest of the step.

A player that would buffer the input, such as a cube in the air, is not updated in parts: it gets the inputs first and one whole update after. In the first frame after a respawn or a pause, Click Between Frames leaves the queue to the game, and the inputs of that frame land between steps.

### What is recorded

Every input has a **place**: between two steps, or inside a step. The lab's first hook on `PlayerObject::update` runs before Click Between Frames' and brackets the game's own update of the first player. An input that `handleButton` receives inside that bracket is inside the step. The lab's second hook runs after Click Between Frames' and sees each part that a player is updated by, so for each input inside a step the lab has the part before it, and for the step's last input the part after it.

A part is a `float` that Click Between Frames works out as the step's update times a factor. The lab keeps each part as its **share** of the update, in double precision: the part divided by the whole. The whole times the share, rounded to `float`, is the same part to the last bit, which a core test proves over many values. An input that a player buffered has no parts, so where inside its step it landed is not known. The lab takes it as at the step's start, and a sweep moves it by whole steps only.

The recording also keeps how many steps were complete at the attempt's first update of the players, because no input can be inside a step before that update.

### How it is replayed

A replay's inputs do not pass through the game's queue, so Click Between Frames has nothing to apply during a replay and every hook of it passes its call on. When the game's update of the first player arrives whole at the lab's second hook, and the replay has inputs for inside this step, the hook updates the players itself in the recording's parts and applies each input between two parts. It tells the session which players it moves in parts, so that the session knows which of the replay's clicks were buffered. A click counts as buffered when the player it is logged at buffers: the second player for a click of the second player's key in a two-player level in dual mode, and the first player for every other click, whichever key made it. That is the player Engram reads a click's position from ([Architecture](architecture.md#click-logging)), and the click's x says where inside the step it was only when that player moves in parts. An update that arrives in parts is one that Click Between Frames is splitting for an input the player has just made. The lab leaves that one alone, and the player's input ends the replay as it does anywhere else. The two therefore never split the same step, with one exception that cannot be seen from the lab: a first part of Click Between Frames' that equals the whole update to the last bit, which takes an input in about the last thirty-millionth of a step. The player's input ends that replay all the same.

The split in `mods/lab/src/hooks/PlayerObject.cpp` is derived from Click Between Frames' source under its MIT license, and does what Click Between Frames does in a step with inputs, in the same order:

- Whether each player is updated in parts or buffers the step's inputs is decided from the game's state when the update begins, by Click Between Frames' rule.
- After each part that an input follows: the fix of `m_isOnGround` after the first part, `checkCollisions`, `updateRotation` with the part, and the clearing of the collision log.
- The second player is updated inside the first player's update, and the game's own update of the second player in that step is left out.
- The game's call of `updateRotation` at the end of the step gets the last part, and `m_lastPosition` is set to where the player was when the update began.
- A ship's rotation in that step goes through `updateShipRotation` with a 1,024th and the step's time put back in the game's function at `0x84c80`. Click Between Frames does this on Windows only, and so does the lab.

What Click Between Frames keeps from a split step until the first player's next update, the lab keeps as long. It also clears it at a respawn, so that a replay does not depend on how the attempt before it ended.

For a step that is as it was recorded, the parts are the recording's own. For a step that a sweep changed, the lab places each input by its distance from the step's start and works the parts out the way Click Between Frames does, with the same least part.

### What must hold

- The lab's hooks stand on either side of Click Between Frames' hook on `PlayerObject::update`. The lab asks Geode for a priority before and after that hook by the mod's ID.
- The lab reads Click Between Frames' settings by their keys in its `mod.json`: `soft-toggle`, `click-on-steps` and `physics-bypass`.
- The address `0x84c80` is that of Geometry Dash 2.2091 for Windows, and it is the address Click Between Frames 1.5.2 hooks there. The hook is compiled for Windows only.
- A call to a hooked function from inside one of its own hooks goes on to the next hook, and a call to another hooked function runs all of that function's hooks. Click Between Frames' updates of the players reach the lab's second hook by the first rule. It is read from TulipHook's `Handler::incrementIndex` (version 3.1.16, which Geode 6.1.0 builds with).

All of this was confirmed by reading Click Between Frames at commit `5c393e4` and Geode 6.1.0. None of it has been run in the game. A version of Click Between Frames that splits a step in another way needs the lab's split changed with it. Until then verification refuses the run, and its message names **Click on Steps**, the setting of Click Between Frames that puts inputs back between steps.

### Click Between Frames' settings

| Setting | What the lab does |
| --- | --- |
| None of the three below | Records each input's place, and replays and sweeps inputs inside steps. |
| **Click on Steps** | Click Between Frames applies inputs between steps, in its hook on `processCommands`. The lab records and replays them between steps, as without the mod. |
| **Disable CBF** | The game applies inputs itself. The same as without the mod. |
| **Enable Physics Bypass** | The lab refuses to arm and to start, and names the setting. The bypass changes how many steps a frame has, and it is active even with **Disable CBF** on. |

The lab reads the settings when it is armed and again when a sweep starts, and decides in `timingOf` in the core. A run with an input inside a step is refused when inputs land between steps by the time the sweep starts.

## Recording

While armed, the lab records every attempt from its respawn: each input of the player's with its step and its place, and after every step a **frame**, the x and y of both players. A recording holds at most 14,400 steps and 4,096 inputs.

**Sweep flagged clicks** and **Sweep every click** in the lab's panel capture the attempt in progress, from its respawn to the pause, as the recording, close the panel and resume the game, so that the replays start. The lab asks Engram for the attempt's click track and keeps it beside the inputs, index for index: where each click was, in the x that Engram measures clicks in. The lab does not start when:

- the attempt was not watched from its respawn, the player died, or the run is longer than a recording holds;
- the run has no input, or none but the press of a hold from before the respawn;
- Engram's click track is not the run's inputs, which is the case on a level that is not tracked;
- Engram flags no click that the run contains, for **Sweep flagged clicks**;
- a setting is on that the lab cannot repeat a run with: the game's **Click Between Steps**, or Click Between Frames' **Enable Physics Bypass**. The lab does not arm with either on;
- Click Between Frames applies inputs inside steps and one of the lab's hooks for it could not be turned on. The lab does not arm then either, and Geode's log says which hook;
- the game's **Ignore Damage** is on (`m_ignoreDamage` on the play layer). The lab does not arm with it on either;
- the run shows noclip ([Trust](#trust)): Ignore Damage was on during it, or the player was hit and lived;
- an input of the run is inside a step, and inputs land between steps by now, because **Click on Steps** or **Disable CBF** was turned on after the run.

## Verification

Checkpoint restore is the game's, or Practice Checkpoint Permanence's, and nothing in the bindings says that a restored checkpoint puts back every value a run depends on. The lab measures it instead of assuming it.

Before any sweep the lab replays the recording unchanged. A replay repeats the run when it respawns on the recording's first frame and every frame after equals the recording's, step for step. Frames are compared for equality, never within a tolerance: a run that differs by a thousandth of a unit is a different run.

- Two replays in a row must repeat the run. Then the sweeps start.
- When the first replay does not, the lab applies inputs at the other place in the step and asks for two again.
- When neither place repeats the run twice, the lab stops and says that the level does not replay the same way. Nothing is swept.
- When the level itself did something else in one of these replays, its activity or its picks ([One case at a time](#one-case-at-a-time)), the replay does not repeat the run, also where the players' course is the same. The lab stops and says so.
- A replay that respawns on another frame than the recording began on stops the lab: the checkpoint changed under it.

An input inside a step has one place, so a run with every input inside a step is tried once: when its first replay does not repeat it, the lab stops. A replay in which the game never updated the players in a step that has an input inside it did not apply that input, and does not repeat the run.

Frames are compared after whole steps. With inputs inside steps the comparison is as strict as without: the parts are the recording's to the last bit, so a replay that the lab split as Click Between Frames split the run lands on the same frames, and one that it split differently does not.

## One case at a time

A level can be random: its random triggers pick groups, and the groups decide what the player meets. What they pick follows from the game's random state, so a run is a run of one **case**, a starting point together with a seed ([Architecture](architecture.md#the-seed)).

**The seed.** At capture the lab asks Engram what the attempt in progress started from and keeps it with the recording. Before the first restart it has Engram hold that seed (`holdSeed`), which goes before the player's own seed option, and at every restart in between the hold stays. Before the first step of each replay the lab reads back what the replay started from, and stops when that is not the recording's seed. It releases the hold at the first respawn or frame at which no replay is due, and Engram gives the next attempt that is not on a fixed seed a new random one. The attempt that begins when the last replay is over still starts from the held seed. The player can play on in it, and it counts toward no statistic. A run recorded in it is on a fixed seed only when the swept run was (`Session::runSeed`): nobody chose that case.

**What the level does.** The same seed does not promise the same layout: a mod can draw from the generator in between, and a level can choose by item counters and collisions instead of random triggers. The lab therefore follows the level itself, in two ways.

- **Activity**: every group that a trigger spawns or toggles goes into one number for the attempt, in order. It is recorded after every step and must be equal after every step until a moved input can act, like the frames. After that a moved click can rightly make the level do something else, so it is not compared any more.
- **Picks**: every random pick, with the trigger that picks and the low 31 bits of the random state before it. Only those bits reach a draw. The picks of a replay must be the recording's, in the same order, through the whole replay. A moved click can change when a trigger picks, and that is no difference. A replay in which something else was picked, or a pick more or fewer, met another layout.

**What a result is of.** When the attempt was on a fixed seed, or the level picked at random in the recorded run, the timings of a sweep are of that case, and Engram keeps them as such ([Formats](formats.md#the-lab-timings-file)). Any other run says something about the level however it is dealt. **Sweep flagged clicks** reads the click statistics of the case for a run on a fixed seed, and those of the level as dealt otherwise.

**What this does not cover.**

- A level that makes its own randomness from item counters, and first does so after the moved click, can deal a sweep's replays another layout by the moment of the click. The two unchanged replays agree, the picks do not differ because there are none, and the sweep's result is trusted. It then says when the click works together with the layout that it brings about.
- A random trigger that fires before the checkpoint has done its work when the recording begins. Its pick is not in the recording, and what it did is in the checkpoint. A run in which nothing else is picked is not taken for a run of one case, unless its seed is fixed.
- When a run begins at a start position, the game sets the level up to that point in the reset, and Engram sets the seed after the reset. The bindings do not show whether random triggers before the start position pick then. If they do, a replay can have another layout from its first step, and the lab notices only what that changes in its activity, its picks or the players' course. From a checkpoint this does not arise, because the checkpoint has the state.
- A group that is moved, rotated or recolored is not followed by itself. Those follow from a group that was spawned or toggled, or from the players' positions, which are compared.

The hooks were chosen from the bindings for 2.2091. `RandTriggerGameObject::getRandomGroupID` is the one place there that draws for a random trigger, and `triggerObject` is where that trigger runs. A spawn trigger's `m_delayRange` is the range of its delay. The bindings do not show the draw of the delay, or which generator it comes from. If that is not the seeded one, two unchanged replays get different delays, and the lab stops before it sweeps. `GJBaseGameLayer::modifyObjectPhysics` draws for an advanced follow trigger. It draws without a variance too and multiplies the draw by it, so only a trigger with a variance counts as a pick. The bindings leave six of the trigger's values without a name, `m_property310` to `m_property315`. If one of them is a variance, a trigger with only that one is taken for a trigger that decides nothing at random. It is inline on Windows, where a hook on it would not run, so the lab watches the two functions it is called for. All the hooked functions have addresses for Windows and for macOS on Intel and on Apple Silicon. That the game calls them for every random trigger and every group is an [in-game check](in-game-checks.md#random-levels-and-cases).

## Sweeps

What to sweep comes from Engram's click statistics ([Architecture](architecture.md#click-statistics)): first the chains it flags, each as one joint sweep, then its killer clicks that are in no swept chain, each on its own. A click of Engram's is the recording's input of the same kind nearest the center of the click's surviving range, within ten units of the range. A chain of more than three clicks is swept as its three neighboring clicks with the most of the section's latest deaths. **Sweep every click** takes each input of the recording on its own instead. Neither takes the press of a hold from [before the respawn](#the-games-first-input).

A sweep moves its clicks by whole steps first. A set of shifts is a run only when every input stays inside the recording and behind the input before it on its own button, so a press never passes its release. An input inside a step also stays where the game updates the players, and an input between steps that moves stays a whole step clear of an input inside a step on its button, because the order of the two inside one step is not the plan's to say.

A replay passes when the players are alive once everything the game does in the recording's last step is done. Where in a step the game finds a death is not visible in the bindings, so the lab concludes a replay at the start of the step after the last. It reads the players' `m_isDead` there, besides hearing of deaths through `PlayLayer::destroyPlayer`. A death before that is a death of the replay.

The sweep starts from the recording, which passes, and replays the neighbors of every set of shifts that passed: each click one step earlier, the same, or one step later. It so covers the whole region of passing shifts that is joined to the recording, and the failures around it, and nothing further out. It stops at the radius set for it, 12 steps for one click and 4 for a chain, and at the replay limit.

From what passed, the sweep recommends the shifts with the largest **margin**: the number of steps every click can be off, each in either direction and all at once, with the run still passing. Of several, it takes the one that moves the clicks least. For one click that is the middle of its window. A click never moves away from the recording's first or last step: a window that ends there goes on for all the lab knows, so its middle would only follow from where the recording was cut off, and could lie nearer the death on the other side. For a chain that begins on the recording's first step this can leave every click as recorded, also where another click of it has more room to one side. Each click then gets its **window**: the shifts it passes with while the other clicks stand at their recommended shifts. An end of a window is closed where the next shift dies, or where the click would pass its neighbor on the same button. Any other end is open: it reaches the radius, the recording's first or last step, a replay the limit left out, or a replay that was not trusted. The recording begins where the player respawned and ends where they paused, which says nothing about the click.

Where nothing in the radius closes an end, no shift is known to be better than another, and the sweep recommends the clicks as they were recorded. The middle of such a window would only follow from where the recording was cut off.

Replays run in real time. The lab changes no speed, so a sweep of a five-second recording with a window ten steps wide takes about a minute.

### Inside a step

In a recording with inputs inside steps, a shift is counted in **units** of an eighth of a step, about half a millisecond. Whole steps are swept first, exactly as above, and they decide the recommended shifts of a chain and every margin. Then, for each click that was recorded inside a step:

1. **Ends.** At each end of the click's window that a death marks, the lab halves the step between the last shift that passed and the first that died, three replays for an end. A shift that is no run takes no replay. The other clicks of a chain stand at their recommended shifts.
2. **Middle.** A sweep of one click then recommends the middle of the window it found, unless that is a move away from the recording's first or last step, and replays it once when it is not a whole step. When that replay does not pass, the recommendation stays on its whole step.

A window whose ends were found this way is **fine**: it is known to an eighth of a step, and the panel shows it to a tenth of a millisecond. An end that reaches the radius or the edge of the recording stays on its whole step. So does every end of a click that was recorded between steps or that its player buffered, which the lab moves by whole steps only. When a replay of these stages is not trusted or the replay limit ends them, the window stays in whole steps and the result says so as it does for any sweep.

A click can also be buffered where a replay moves it to. Its player then gets it before one whole update, so every place inside that step does the same, and Engram logs the click at the x where the step began. When the last shift that passes at an end of a window is such a click, the x of that end says no more than its step, and the window stays in whole steps: its grain is 1, as for a click between steps.

The panel shows the shifts of such a recording as time. It works a shift's time out as it does the window's width: from the x between the two clicks, as the replays' click tracks have it, and the recorded click's x speed, which Engram measures in the player's own time. A step is a 240th of a second of the game's time, and a time warp above 1 fits more of them into a second of the player's, so a time counted from steps would be too long there and the two sides of a line would not add up to its width. Shifts in whole steps are shown as steps.

One click with both ends marked takes up to seven replays more than its whole steps, and each click of a chain up to six.

The halving finds one place where passing turns into dying inside the step. A click whose window has a gap inside one step, passing and dying and passing again, is not measured right by it, and neither is the inside of a window between two whole steps that both pass: the lab replays whole steps there and takes the eighths between them as passing.

## Trust

A replay must stay on the recording's course until a moved click can act: its frames must equal the recording's, and the players must be alive. A replay that leaves the course before that did not replay the level the same way, and what it did afterward says nothing about the click. It is **untrusted**. So is a passing replay whose click track from Engram does not hold the inputs the lab applied.

With T the earliest step of a moved click, in the recording or in the replay, the frames after steps 1 to T must equal the recording's. Which deaths count depends on where the click is applied:

- Applied before the next call of `processCommands`, the input of step T comes after the game's work that follows call T. A death with T steps complete is before the click, and the replay is untrusted.
- Applied right after call T, the input comes before that work. A death with T steps complete can be the click's doing, and the replay died. Only a death with fewer steps complete is untrusted.
- Applied inside the update of the players, the input is part of that work. A death with T steps complete counts once the update has begun, and is untrusted before.

A replay that has an input left for inside a step that the game did not update the players in is untrusted too.

A replay whose picks are not the recording's is untrusted, whether it passed or died, and so is one whose activity differs before the moved click can act ([One case at a time](#one-case-at-a-time)).

A sweep with an untrusted replay has an untrusted result. The panel shows it as such, and Engram is not given its timings.

A replay passes when the players are alive, so a player who cannot die passes with every shift. The lab goes by the game's `m_ignoreDamage`, read before every frame, and by any object that hit the player without killing them, apart from the game's own anti-cheat spike (`m_anticheatSpike`) and hits during the end animation. That is stricter than the rule Engram flags [noclip](architecture.md#flags) with, which forgives an attempt the first object that hits the player: most sweeps are of a click at a single obstacle, and with it forgiven every shift would pass. When a replay shows noclip, the lab stops at once and drops the sweep in progress. A recorded run that shows it is refused.

The lab sees a hit only where the game calls `PlayLayer::destroyPlayer`. The lab's hook on it runs ahead of every other mod's but Engram's, so it also sees a hit that a mod keeps from the original. A mod that keeps the game from calling the function at all shows nothing, to the lab or to Engram. That, and that a clean run shows no other hit that the player lives through, are [in-game checks](in-game-checks.md#noclip).

## Between replays

- After a replay that passed or left the course, the session asks for a restart, and the hook before the next frame calls `PlayLayer::resetLevel`.
- After a death the session asks for nothing: in practice mode the game respawns by itself. The same holds when a player dies between a replay's end and the restart it asked for, so that the game's own respawn does not arrive in the middle of the next replay.
- A restart in the middle of a replay that the lab did not ask for stops the lab. The game lets go of every button in a restart, so the lab releases nothing afterward.
- When a replay ends, the lab releases every button it still holds.
- A level that ends during a replay stops the lab: `m_levelEndAnimationStarted` or `m_hasCompletedLevel` is set on the play layer, the game shows its own end screen, and there is no run to restart into. A recording must end before the level does. The two members are the ones the game's own `PlayLayer::canPauseGame` reads, which is inline in the bindings. That a restart clears them is an [in-game check](in-game-checks.md#sweeps).
- When the sweeps are done, and when the lab stops because the run does not repeat, the level does something else, a replay starts from another seed or respawns elsewhere, Engram does not mark a replay, or a replay shows noclip, it pauses the game through `PlayLayer::pauseGame`, and the panel shows why. It does not pause when the player takes over or restarts the level, or when the level ends: the game is theirs then.

## Engram

The lab calls Engram through `engram/api.hpp` ([Architecture](architecture.md#the-interface-for-other-mods)) and compares the interface's version with its own before it arms, before it compares patterns, and before it saves a cue tag.

- **Click track.** At capture, and after every replay that passed, the lab takes the attempt's click track. A passing replay's track gives the x of each moved click, which becomes the timing's position and its window in the coordinate Engram's own click statistics use.
- **Playback attempts.** Before the first step of every replay the lab asks Engram to mark the attempt in progress. Engram opens an attempt in its own hook on `resetLevel`, which may run after the lab's, so the mark waits for the first step. If Engram does not confirm it, the lab applies nothing and stops. An attempt the player took over before its first step has no input of the lab's in it and is not marked.
- **Timings.** At the respawn after a sweep has finished, the lab hands the timings of a trusted result to Engram: for each click its kind, where it was in the recording, its place in its section, the recommended x, the window with which of its ends are open, the share of a step the window's ends are known to, and how many clicks were moved together. The place is worked out when the sweep starts, from where the recorded run began and Engram's sections, and a click before the first section that the run entered has none. The restart for the replays ends the recorded run, so Engram counts it as a pass only of the sections it got through, and [finds the click](architecture.md#the-cue-helper) without it. The lab offers a result once. The panel says whether Engram kept it: **Sent to Engram** or **Engram did not save it**. [Formats](formats.md#the-lab-timings-file) describes the file Engram keeps them in.
- **The seed.** The lab reads the seed and the case of the attempt in progress at capture, has Engram hold the seed for its replays, and reads the seed back at each of them ([One case at a time](#one-case-at-a-time)).
- **Patterns and cue tags.** For the comparison the lab reads the click statistics, of the level as dealt or of one saved case, the timings Engram keeps, and the player's cue tags. A cue tag the player sets in the lab's panel is saved by Engram, in the same file as the timings.

## Comparing click patterns

A section can often be passed in more than one way: with fewer clicks, with a hold in place of two taps, with a click on the other player's button. Engram groups a section's passes into [click patterns](architecture.md#click-statistics) by each player's inputs in order, so two patterns of a section always differ in their inputs: in how many there are, in a button or a player, or in whether the section begins with a press or with the release of a button held on the way in. The lab compares the patterns the player has passed a section with and says which one to play, why, how sure it is, and what would settle it. It compares only patterns that are in the player's own passes: it invents none.

The comparison is `compare` in `mods/lab/core/src/compare.cpp`. It reads Engram's records and plays nothing back, so it needs no armed lab. Every number it weighs with is a member of `Weights` in `mods/lab/core/include/lab/compare.hpp`, and [Weights](#weights) says which of them are judgment calls.

### What is compared

Two patterns are compared on the clicks they do not have in common. Their **shared clicks** are their leading clicks of the same kind whose surviving ranges meet. Up to there a run on one pattern is the same run as on the other, so those clicks say nothing about which pattern is easier, and a death among them belongs to neither. What is left of each pattern is its **side** of the comparison.

A side's pass rate is read from the runs that tell its pattern from the other one: the pattern's passes, and the deaths that Engram judged against it and that got past the shared clicks ([Architecture](architecture.md#click-statistics)). So the estimate and the pass rate answer the same question: once the shared clicks are done, how often does the rest pass?

A section's patterns with too few passes for Engram to read deaths against are compared too, as **new patterns**. A pattern the player has just tried or recorded is one of these. Its passes say nothing of its pass rate, because its deaths went to other patterns, so it has an estimate and no verdict. A death among the clicks it shares with a pattern is left out of that pattern's side all the same.

At most six patterns of a section are compared: its patterns, most passes first, then its new patterns.

### The estimate

The **estimate** is the chance that a side passes, worked out from its clicks. It says why a pattern is easy or hard, and it decides no more than [a close call](#what-the-estimate-decides). It is the product of three parts.

**Timing.** Each click has a chance that its timing is right, and the part is the product of those chances.

- A click's **room** is the length of x in which it passes. Where a sweep found a window for the click, the room is the window. Otherwise it is the click's surviving range, and only when a death marks an end of it: a click with no early and no late death shows where the player clicks, not where the room ends. A range of x holds one step more of room than its width, because the game applies inputs at whole steps. A step is taken as a 240th of a second of the player's time, which is more than it is under a time warp above 1. A sweep's window whose ends were found inside steps holds an eighth of a step more instead: the timing's `grain`.
- The player's **spread** on the click is Engram's measurement. With few samples it is pulled toward an assumed spread, on a logarithmic scale: `assumedSamples` samples' worth of the assumption against the samples there are. The assumed spread is the player's typical spread on the level's well-sampled clicks that come about as fast after the input before them, then on all of the level's well-sampled clicks, and 20 ms when the level has fewer than three of them. A spread smaller than whole steps can show counts as the spread of one step.
- The chance is that of a normally distributed timing, aimed at the middle of the room, landing inside it: `1 - ends × Φ(-room / (2 × spread))`, where `ends` is how many ends of the room are marked. A sweep marks the ends of its window that are closed. Where the sweep did not look further, nothing says that the click dies there, and the panel says "or more". What such an end costs is read from the player's deaths past it instead, as below.
- A click whose room nothing marks is not known to go wrong by its timing, and neither is one whose range has no width because its x speed is not known. Its chance starts at `unmarkedHit` instead of 1, in the next step.
- Every click's chance is multiplied by the share of the runs inside its room that lived on: `(runs - lost + assumedSamples × start) / (runs + assumedSamples)`, where `start` is 1, or `unmarkedHit` for a click whose room nothing marks. `runs` is the click's samples without its early and late deaths, which Engram counts as mistimed: outside the surviving range. Runs that died because the click never came, or because another input came in its place, have no sample of the click and are added to it. A press that comes too late is often one of these: the player is dead before making it. `lost` is those runs and the click's deaths in range, where the click was where it survives and the run died before the next click. The room says nothing about any of them. A click that kills that way is hard, whatever its room. Where the sweep left an end of the window open, the deaths past that end count as lost too, and so do deaths at a distance that no pass has.
- A click chained to the one before it ([Architecture](architecture.md#click-statistics)) is rated by the distance between the two: the room is the sweep's window for the click, which the sweep found with its neighbor standing still, or else the range of distances in the passes, and the spread is that of the distance. The first click of a chain is rated by its own surviving range, and a sweep's window is not used for it, because that window is the same distance again. A chained click's deaths in range at a distance that no pass has are the room's own account: they were outside the room, and only the rest of its deaths in range are lost.

Where the player aims is left out on purpose. Engram measures it as the click's bias, and a player can correct it, with the cue helper for one. The estimate is how the pattern does once the player aims well.

**Clicks.** Every click can go wrong for a reason that is not its timing: a finger that slips, a click that is forgotten. Each click of the side costs `slip`, so more clicks lower the estimate by themselves.

**Strain.** Fast clicking costs consistency however much room each click has. The side's **sustained rate** is the most presses of one button of one player in any one second that ends on one of its presses, and its **peak rate** is that of its two fastest such presses in a row. A second that ends on one of the side's presses can reach back into the shared clicks, because the hand is as tired from those. The part is `exp(-strainScale × (strainPerCps × over + burstPerCps × burst))`, where `over` is the sustained rate above the comfortable rate and `burst` is the peak rate above `burstRatio` times the comfortable rate. The comfortable rate and the scale are the player's settings **Comfortable presses a second** and **Strain penalty (%)**.

An estimate is **measured** when each click of its side has a sweep or `minAttempts` samples. One that is not rests on guesses. A side with no click has no estimate: there is nothing to rate.

### Cues

No mod here can see or hear a level, so the lab does not judge a cue. What a good cue does shows in the player's spread, and the spread is what the estimate reads.

A **cue tag** is the player's own note on a click: timed by something seen, by something heard, or by neither. The player sets it in the panel's **Cue tags** view, and patterns that have the click in common have its tag in common ([Architecture](architecture.md#the-interface-for-other-mods)). A tag multiplies the assumed spread of its click: `visualCue`, `audioCue` or `noCue`. It does nothing to a measured spread, so its effect fades as samples come in: after 20 samples a fifth of it is left. A tag does nothing to a click whose room nothing marks, because that click's chance does not use a spread.

The lab suggests an audio cue for a click that falls on **the beat the player's clicks keep**. `findBeat` in `mods/lab/core/src/rhythm.cpp` takes the song time of every press of each section's most used pattern and looks for one beat, from 60 to 300 a minute, that nearly all of them fall on. It reads the first 400 presses, and none later than four minutes after the first, which bounds the time the search takes. The lab does not know the song's own beats: the game gives a tempo for its built-in tracks only, and none of what it gives says where a beat starts. A level built on its song has its clicks on the song's beat, and for any other level the presses keep no one beat and nothing is suggested. The suggestion changes no estimate. Only a tag does.

### Real results

The pass rates alone say which pattern is easier. They hold everything the estimate models, and what it does not: how well a cue works, how the clicks lead into each other, what fast clicking does to this player.

The pass rate the lab **expects** of a side is that of its latest `recentAttempts` runs, on top of one pass and one death that stand for knowing nothing. The chance that one side's rate is the higher one is read from the two expected rates and how unsure each is, with a normal approximation.

### A fair comparison

A pattern played 500 times has had practice that a pattern played 40 times has not. The runs are read twice:

- **Latest.** Each side's latest `recentAttempts` runs: how the patterns do now.
- **Matched practice.** With `n` the number of runs of the less practiced side, each side's runs up to its `n`th, the latest `recentAttempts` of them: how each pattern did when it had as much practice as the less practiced one has now.

A leader with more practice than the other has to lead on both, and the lower of the two chances counts. A leader with less practice leads in spite of it, and the latest runs alone count: how well the other pattern once did takes nothing from it.

Where neither pattern is clearly ahead, the two readings say whether practice may be why. The comparison is **split** in two cases:

- **Ahead by practice.** The more practiced pattern clearly passes more often now, and did not after as little practice as the other has had.
- **Catching up.** The less practiced pattern clearly passes more often than the other did after as little practice, and not clearly more often than the other does now.

A split comparison is too early to tell, and the less practiced pattern needs the attempts. Fewer than `minAttempts` runs on a side say nothing about practice, so a comparison with fewer is not split.

Matched practice favors the newer pattern in one respect: the player learned the level on the older one. That is why it does not decide by itself.

The latest runs favor the pattern played last in the same way: a player who gets better at the section passes more often on whatever comes later. So the leader has to have been played beside the other. Of the other's latest runs, `minAttempts` have to come after the first `minAttempts` of the leader's latest, and the leader has to be ahead of those too, by a chance of `confident`. While a side has fewer than `settledAttempts` runs, a third of its runs takes the place of `minAttempts`. Until then the lead is a leaning, however large. A leader that was played first meets this at once: getting better speaks against it. In a simulation of two equal patterns, 40 runs on one and then 40 on the other, while the player went from passing three in ten to eight in ten, the later one was confidently ahead in 65% of cases without this rule and never with it. After that, in turns, it was so in 1 to 3% of cases at any point of the next 50 turns. The price is a slower verdict: of two patterns that pass five and eight times in ten, played in turns from the start, 30 runs on each name the better one confidently in 70% of cases instead of 80%.

### The verdict

Two patterns against each other are a **duel**. Its leader is the side with the higher expected rate, and its **confidence** is one of four. It rests on the pass rates alone.

| Confidence | When |
| --- | --- |
| Confident | The chance is at least `confident`, both sides have `settledAttempts` runs, and the leader was also played beside the other, and is ahead there. |
| Leaning | The chance is at least `leaning` and both sides have `minAttempts` runs. |
| Close call | Both sides have `settledAttempts` runs, the chance is below `leaning`, and the comparison is not split. |
| Too early to tell | Everything else: too few runs, a lead that is not clear yet, or a split comparison. |

The chance starts from knowing nothing of either rate. Two patterns that a player is torn between are usually close, and there a lead of that size comes up by chance often: of two equal patterns, a look at 30 runs or more each names one about four times in ten, and is confident about one time in ten. The pass rates are of the latest `recentAttempts` runs, so the verdict on two close patterns also keeps moving, and over a long stretch of play it can be confident of each in turn. A wrong name costs little there. Patterns that are far apart are rarely named the wrong way around.

**What would settle it** is the number of attempts that brings each side to `settledAttempts` runs, from where every verdict but a split one is given, or, when the comparison is split, as many attempts on the less practiced side as it has had fewer, `recentAttempts` at most. A leader that was not played beside the other needs `minAttempts` runs of the other after its own. A sweep is suggested for a side that has fewer runs than that and a click that a sweep would measure and none has: until its runs are in, a measured estimate is what there is to know about it.

Every pattern of a section meets every other. The **leading** pattern is the one that loses the fewest duels, then wins the most, then has the most close calls broken for it, and the more used one of equals. It is recommended when it leans ahead of every pattern there is enough to judge, which is every pattern with `minAttempts` runs, and the comparison is as sure as the least sure of those duels. So beating a third pattern does not recommend one that is level with a second. Patterns with fewer runs are listed with what would settle them, and do not take the recommendation away.

### What the estimate decides

The estimate has a **favorite** in a duel when both sides are measured and the two estimates differ by at least a hundredth. The favorite is by the **part** it is ahead by most: timing, clicks, or strain, and for strain either the rate kept up for a second or the fastest two presses, whichever it saves more by. Two timing parts within `timingNoise` of each other count as equal, because samples do not tell spreads apart any closer. How many clicks there are and how fast they come are known exactly, and count from there.

The favorite does two things:

- **It explains.** Beside a verdict stands what the estimate has for the pattern that is ahead, "By the estimate, it has fewer clicks to get right: 3 against 7.", or against it, "Less room, but you pass it more often". With too few runs for a verdict, it is said as what the estimate finds.
- **It breaks a close call**, for the pattern that is ahead by a hair or of two that are even, as in "Close call, slightly for pattern 2: you pass both about as often, and pattern 2 has fewer clicks to get right". That is a preference and no recommendation. An estimate for the pattern that is behind breaks nothing.

The last rule holds because an estimate against the pass rates says nothing. Between simulated pairs of ways through a section, in a close call at 30 to 60 runs each, the estimate's favorite was the worse way in half the cases or more where the pass rates pointed to the other one, and in 20 to 27% of cases where they did not and the ways were at least 3 points apart.

With fewer runs the estimate decides nothing either. A click has no more samples than its pattern has runs, so an estimate that rests on them has runs beside it to go by, and a sweep measures the room of a click and not the player.

### Weights

Each of these is a judgment call unless it says otherwise. None is measured, and none was tuned on play, which this repository cannot run. They are starting values to be corrected against real click logs.

| Weight | Value | What it stands for |
| --- | --- | --- |
| `comfortCps` | 6 | The player's setting. The default is a judgment call. |
| `strainScale` | 1 | The player's setting, as a share. 0 turns the strain part off. |
| `assumedSpreadMs` | 20 ms | The spread of a click nothing is known about. |
| `assumedSamples` | 5 | How many samples the assumed spread is worth. With 10 samples the measurement has two thirds of the say. |
| `visualCue`, `audioCue`, `noCue` | 0.9, 0.8, 1.25 | What a tag does to the assumed spread. That a cue heard tightens timing more than a cue seen is common in timing research, and the sizes are guesses. |
| `similarTempo`, `tempoClicks` | 1.5, 3 | How alike two clicks' tempo must be, and how many of the level's clicks replace the assumed spread. |
| `unmarkedHit` | 0.97 | The chance of a click with no samples and no marked room. |
| `slip` | 0.005 | The chance that a click goes wrong for a reason other than timing. |
| `strainPerCps` | 0.06 | The cost of each press a second above the comfortable rate, kept up for a second. |
| `burstRatio`, `burstPerCps` | 1.5, 0.03 | From where a short burst strains, and how much. |
| `habitSamples` | 20 | Samples of a click that make its spread one of the player's habits. |
| `timingNoise` | 0.05 | How close two timing parts are as good as equal. |
| `recentAttempts` | 50 | The runs a pass rate is read from. |
| `minAttempts` | 10 | Fewer runs say nothing by themselves, and neither do fewer samples of a click or fewer runs of one pattern beside the other. |
| `settledAttempts` | 30 | From here a comparison can be confident, and a difference that does not show is a close call. |
| `leaning`, `confident` | 0.8, 0.95 | How likely the leader must be the easier one. |

### What the comparison cannot know

- **The same inputs in other places.** Passes that make the same inputs in the same order are one pattern to Engram, wherever the clicks are. Two ways through a section that differ only in where a click is made show as one pattern with a wide surviving range and a wide spread, and the lab does not compare them. Telling them apart is a change to how Engram groups passes.
- **Which case a tag was set on.** A comparison reads the statistics and the timings of one case, or of the level as dealt. A cue tag is the player's note on a click, and the same tag is read for every case in which the click comes at that place of its pattern.
- **Room without a sweep is a floor.** A surviving range is where the player's passes were, and the real room can be wider. The lab uses the range only where a death marks an end, and a sweep is the measurement.
- **Whole steps without a sweep.** Engram's click log does not say whether a click landed inside a step. A surviving range's room and the least spread that counts stay at one step, also for a player whose inputs land inside steps. Only a sweep's window is known finer.
- **A sweep's window and mistimed deaths.** Engram counts a death as mistimed when the click was outside its surviving range. A sweep's window can be wider than that range, and such a death may have had the click inside the window. The lab still takes it for mistimed, which leaves it out of the click's lost runs.
- **Cue tags follow a click's place in its section.** A tag is for the click at its place of a pattern, in the section that starts at the tag's anchor, where the pattern begins with the click that the tag's pattern began with ([Architecture](architecture.md#the-interface-for-other-mods)). Two patterns of a section have a tag in common only for a click at the same place in both, and a click that the player reaches by other inputs, as after entering the section with the button held, is tagged by itself. That guarantees one thing: a tag never shows in a section that starts further than the anchor merge distance from where its own section started. A checkpoint that becomes an anchor inside a section leaves the clicks after it untagged until it is no anchor any more. It does not guarantee that a click never shows the tag of a neighbor:
  - **Starts on both sides of a click can be one anchor.** A start belongs to an anchor when it is within the merge distance of the anchor's position, which is the anchor's most used start, so two starts of one anchor can be up to twice the merge distance apart. With a checkpoint placed again past a click and that near the anchor, the runs from it are a pattern of the same section that begins with a later click, so the click at a place of that pattern is a neighbor of the click at that place in the runs from the first checkpoint. The range of the first click tells the two patterns apart where the later checkpoint is past all of it, as after a first press that is timed off the respawn. Where the first press is made anywhere over a stretch that reaches the first press of the later runs, as in a ship part, the two ranges meet, and a click of the later runs shows the tag of the click before it. Nothing that a tag holds tells these runs apart: they are runs of one section, and with one button every pattern of a ship part is the same presses and releases in turn. Telling them apart is a change to click statistics, which do not know where the runs of a pattern began.
  - **One press is nearer than the merge distance at most rates.** The default merge distance of 3 blocks is 90 units, which the player crosses in 358, 289, 232, 192 and 156 ms at half, normal, double, triple and quadruple speed. `LevelTools::valueForSpeedMod` in the 2.2091 bindings has the speeds: 251.16, 311.58, 387.42, 468 and 576 units a second. A checkpoint one press on is therefore the same anchor when the presses come faster than 2.8, 3.5, 4.3, 5.2 and 6.4 a second at those speeds, and at down to half those rates where the anchor's position lies between the two checkpoints. At 6 presses a second, the default of **Comfortable presses a second**, one press is 1.4, 1.7, 2.2, 2.6 and 3.2 blocks.
  - **A tag that shows on two clicks is one entry.** Setting it to another sense on the neighbor changes the entry, so the click it was set on shows the new sense too, and taking it away on either click removes it from both.
  - **An input more or fewer.** Two patterns of a section that begin with the same click and have an input more or fewer before a tagged click do the same.
  - **A tag whose section starts at no anchor**, because the anchor is gone or has moved further than the merge distance from where it stood when the click was tagged, is kept in the file and shown nowhere. When a section starts within the merge distance of that position again, with a click between the old start and the new one, the tag can come back on a neighbor of its click in the same way.
  - **Two anchors** can both stand within the merge distance of where a tag's section started, one on each side. The tag is then one of both sections' tags, and shows in each on the click it fits.

  The Cue tags view lists the clicks that the patterns on show do not share, each with its tag, so it shows a tag on the wrong click only where that click is one of those. The comparison of two patterns does not read a tag on a click they share. With three patterns or more, a tag can be read without being listed: the view lists the leading pattern's clicks against the pattern that decides only, and the leading pattern's comparison with another pattern reads the tag of every click that those two do not share. The view shows nothing of a tag whose section starts at no anchor. A tag counts for little once a click has samples.
- **Shared clicks can differ.** Two patterns can need the same click in different places within ranges that meet. The lab takes them for one click, and a sweep's window for it is found on one of the patterns. The same goes for a later click at the same place of two patterns that begin with the same click.
- **Going back to a pattern after a long break.** `minAttempts` runs of the leader from before the other one was played put the two beside each other. A player who has got much better since, and has played only the leader since, can see a confident lead that is not the pattern's. It goes away as the two are played in turns.
- **A death among shared clicks counts for neither pattern.** The pass rates therefore say nothing about a pattern that makes the shared clicks themselves harder. Against a new pattern, the same holds for a death with no input after the shared clicks.
- **A third pattern.** A death among the clicks that two patterns share counts against one of the two, the more used one where nothing else says, when either is compared with a third.
- **A pattern with no click of its own.** When one pattern is another without its last clicks, its side is empty and has no estimate, so nothing breaks a close call between the two.
- **Entering with a button held.** A section that the player runs into with a button held begins with a release, and is another pattern from the same clicks begun with a press. The lab compares the two as ways through the section, and what the player does before the section decides which of them a run is.
- **The estimate is not calibrated.** Its weights are judgment calls, so it can be far from a pattern's real pass rate.
- **A new pattern's deaths.** Engram reads no death against a pattern with too few passes, so a death on a new pattern is counted against the pattern it followed longest, until the new one has enough passes.
- **Intent.** A death is judged against the pattern it followed. A player who meant one pattern and clicked like another is counted for the other.
- **The model is simple.** Timing errors are taken as normal and independent between clicks that are not chained, and the chance of two patterns' rates is a normal approximation.

## The panel

The panel has three views. The button beside the title switches between Sweeps and Patterns, and **Cue tags** in the Patterns view opens the third, which **Back** leaves.

- **Sweeps** shows what the lab is doing, its buttons and what the sweeps found.
- **Patterns** shows one section that the player has passed in more than one way: the verdict and its reason at the top, then the leading pattern and every other pattern with its pass rate, its estimate, its clicks, its fastest second and its hardest click, and for each other pattern where it stands and what would settle it. The arrows step through the sections. On a level with saved cases, a button switches between the patterns of all cases and those of each saved case, and **Use case** puts the case on show in use.
- **Cue tags** lists the clicks of the patterns on show, each with its room, where the room is known from, the spread and the chance. The arrows move the selection, and **Cue** gives the selected click the next tag: visual, audio, none, and back to not set.

The patterns are read from Engram and compared when the Patterns view opens, which includes the search for a beat. That search takes tens of milliseconds, so it runs once for each visit. A tag compares the patterns again with what was read then, and reads only the tags afresh. The panel is the only place the comparison shows: nothing of it is drawn during play.

A paragraph in a panel is a `CCLabelBMFont` with a width, and that width is the one on screen whatever the label's scale is: `setScale` breaks the lines again, and `updateLabel` compares each line with the width at the label's scale. This is read from `CCLabelBMFont.cpp` of cocos2d-x 2.2.3, not from the game's own build of it. [In-game checks](in-game-checks.md#arming) has the check that confirms it.
