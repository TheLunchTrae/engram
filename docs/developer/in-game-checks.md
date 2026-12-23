# In-game checks

The game does not run in CI or in the Linux build container. The core's behavior is covered by tests; everything on this page depends on the running game and needs a person on Windows with Geometry Dash 2.2091 and Geode 6.

To watch what is recorded, open `levels/<level key>/attempts.jsonl` in the mod's save folder (**Open folder** in the panel) and read the lines added last. [Formats](formats.md) explains the fields.

## Loading

- The mod loads without an error in Geode's mod list, with `geode.node-ids` installed.
- Entering and leaving a level with tracking off creates no file under `levels/`, and no `levels.json`.

## Buttons and panel

- The level page shows the **E** button in the left column, and the pause menu shows it in the left menu, without overlapping other buttons. With other mods that add buttons there, the menus still lay out.
- The button is grey on an untracked level and green on a tracked one. It is absent on platformer levels.
- With tracking off, the panel shows the title, the **Track this level** check box, and one sentence. Nothing else.
- With tracking on, the panel shows the schedule selector, the recommendation, the totals line, the section table and four buttons. No text overlaps or leaves the panel, including with long reasons and with twenty or more sections.
- The section list scrolls with the mouse wheel and by dragging, and starts at the top.
- The schedule arrows change the schedule, the recommendation changes with it, and the choice is still there after restarting the game.
- Closing the panel with Esc in the pause menu closes the panel only, not the pause menu.
- Buttons respond after the panel has rebuilt itself (toggle tracking twice, then use the arrows).

## Recording

For each case, check the last line of `attempts.jsonl`.

- **Normal mode from 0**: `mode` is `normal`, `start_pct` is 0, `end_pct` is the percent shown at death, and `outcome` is `died`.
- **Completion**: `outcome` is `completed` and `end_pct` is 100, in normal mode, in practice mode and from a start position.
- **Start position**: `mode` is `startpos`. `start_pct` and `start_x` are the same on every attempt from that start position.
- **Vanilla practice checkpoint**: `mode` is `practice`. After dying and respawning at the same checkpoint, `start_pct` and `start_x` repeat exactly.
- **Practice Checkpoint Permanence checkpoint**: the same, for a saved checkpoint, a checkpoint loaded in a later session, and a checkpoint PCP marks as degraded.
- **PCP Integrated Normal Mode**: switching to a checkpoint records the next attempt as `practice`; switching back out records the next one as `normal`.
- **Restart** (the restart key or button) after moving: one line with `outcome` `aborted`, ending where the player was.
- **Switching checkpoints** several times in a row, in the pause menu and while playing, with PCP and with a start position switcher: no line for a switch during which the player did not move.
- **Leaving the level** mid-attempt: one `aborted` line. Leaving while dead adds no line.
- **Dual mode**: one line per death, not two.
- **Enabling practice mode mid-attempt**: the attempt in progress keeps `mode` `normal`; the next one is `practice`.
- **Time-based percent**: on a level whose percentage follows time, `start_pct` and `end_pct` match the percent the game shows.
- **Session**: all attempts of one visit share a `session`; leaving and re-entering the level gives a new one.
- **Turning tracking on in the pause menu**: the attempt in progress is not recorded; the next respawn is. Turning it off stops recording at once and drops the attempt in progress.
- **No hitching**: no visible stall at death or respawn, including on a level with several thousand recorded attempts.

## Nothing changes the game

- With the mod on and tracking on, a level plays the same: same physics, same speed, same deaths. A recorded macro or a known frame-perfect input still works.
- In normal mode on a tracked level, nothing of Engram is on screen at any time.

## Practice label

- In practice mode on a tracked level, the label is in the bottom-left corner, readable, and clear of the practice buttons and other mods' labels.
- It says **go to** an anchor, and **stay at** it once the attempt starts from that anchor.
- It disappears on leaving practice mode, on switching to normal mode through PCP, and on turning tracking off, without waiting for a respawn.
- It is absent with **Show next anchor in practice mode** off.

## Anchors and statistics

- Three attempts from one start position or checkpoint create an anchor at its percent; the panel's section table gains a row.
- A practice checkpoint placed again within three blocks of an earlier one joins the same anchor. One placed ten blocks away becomes its own anchor after three attempts.
- Passing a section raises its **Last 10** count; dying in it adds an attempt without a pass.
- Five passes in ten attempts move a section from acquiring to review.

## Flags

- **Clean play** on several levels, including one with a time warp trigger, one at high FPS or with a physics or TPS bypass mod if you use one, and after alt-tabbing: no line has `speedhack` or `noclip` set, and the totals line shows no flagged attempts.
- **Speedhack** from a mod menu: attempts are recorded with `speedhack` `true`.
- **Noclip** from a mod menu: attempts that pass through an obstacle are recorded with `noclip` `true`.
- **The game's ignore-damage option**: attempts are recorded with `noclip` `true`.
- With **Detect speedhacks from frame timing** off, no attempt is flagged for speed.

## Import

- On a level with Death Tracker data: **Import history** names Death Tracker, and afterwards the log holds `attempt` lines with `source` `death-tracker`, `aggregate` lines, and one `import` line. The counts in the message match the file.
- With Death Tracker's save path changed in its settings, the import still finds the file.
- On a level without Death Tracker data: the import names Geometry Dash and writes `aggregate` lines with `source` `gd-native`.
- **Completions in the game's own data**: on a level you have completed, compare the imported `0` to `100` aggregate's `count` with the number of completions you know of. This settles how the game stores completed runs; see [Formats](formats.md).
- After an import the button reads **History imported** and does nothing. It stays that way after restarting the game.
- On a level with no history, the import says so and the button stays available.
- Importing a level that Engram has already recorded for a while skips Death Tracker runs dated after Engram's first attempt, and the message says how many.

## Export

- **Export level** and **Export session** each write a JSON file under `exports/<level key>/` and show its name. The files parse as JSON and carry `schema_version` 1.
- **Export session** from the pause menu exports the current visit; from the level page it exports the latest one.
- **Open folder** opens the mod's save folder in Explorer.

## Settings

- Every setting appears in Geode's settings page with a readable name.
- Changing **Anchor merge distance** or **Attempts that make an anchor** changes the anchors the panel shows the next time it opens.
