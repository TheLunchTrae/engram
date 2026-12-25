# Go back to an earlier version

If a version gives you trouble, you can go back to an earlier one.

1. Open the installer with the **E** button on the main menu.
2. Select **Versions** in the mod's row. The button is there when the mod has other versions to offer.
3. Select **Go back** beside the version you want, read what will change, and select **Install**.
4. Restart the game.

## What goes back with it

If another mod needs the newer version, the installer takes it back too, and says so first. Going back with Engram can take Engram Lab back with it, to the newest earlier version of the lab that works with that Engram.

When a mod that would have to follow has no earlier version that works, the installer installs nothing and says which mod to uninstall first.

## The version you left

The installer does not ask you to update to the version you left, or to a new version of another mod that needs it. The version you left stays in the list, and the version after it asks as usual.

## What an earlier version does with your data

An earlier version may not read everything a later one saved, and the installer warns you before every step back. For Engram's files:

| File | What an earlier version does with a file it cannot read |
| --- | --- |
| Attempts and clicks | Keeps them, and leaves out the ones it cannot read. They count again after you update. |
| Your choice of tracked levels | Sets the file aside as `levels.json.corrupt` in its [data folder](../engram/history.md#where-your-data-is) and starts with no level tracked. Updating again does not bring the choices back by itself: see [Troubleshooting](../reference/troubleshooting.md#my-tracked-levels-are-gone-after-going-back-a-version). |
| Engram Lab's timings and your cue tags | Sets the file aside as `lab.json.corrupt` in the level's folder and starts with no timing and no tag for the level. To get them back after you update again, close the game and rename the file to `lab.json`, in place of the one that is there. |
| Engram Lab's timings for one case of a random level | A version from before them does not use them, and drops them when it saves a timing or a cue tag. A sweep finds them again. |
| A level's seed option and saved cases | Sets the file aside as `seeds.json.corrupt` in the level's folder and starts with no saved case. A version from before the seed options leaves the file alone, and counts attempts on a kept seed or a saved case in the statistics until you update again. |

Engram's changelog says when a version changes the file of tracked levels in a way that an earlier version cannot read.

## Betas

The beta site keeps only the newest beta, so you cannot go back to an earlier beta. From a beta, the way back is a release: see [Betas](betas.md#leave-the-betas).
