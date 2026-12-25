# Updates

The Engram Installer installs Engram and Engram Lab and keeps the three mods up to date together. [Install](../get-started/install.md) covers the first install. This page covers what happens after it.

## Open the installer

Select the round green **E** button in the bottom row of the main menu. The installer's list has one row for each mod:

| In a row | Meaning |
| --- | --- |
| The status line | What is installed and what is available, as in "v0.2.0 installed, v0.2.1 available" or "Not installed, v0.1.0 available". |
| **Install**, **Update** or **Go back** | Installs the version on offer. |
| **Try again** | Starts a failed install over. |
| **Versions** | Lists the mod's other versions. See [Go back to an earlier version](versions.md). |
| The **i** button | Opens Geode's page for the mod, where you disable, enable or uninstall it. See [Turn a mod off or remove it](manage.md). |

**Check again** at the bottom asks for the list of versions again. **Restart** appears after an install: an installed version is loaded the next time the game starts.

The installer shows nothing outside the main menu.

## When a new version is out

Each time the game starts, the installer asks GitHub which versions are out. When there is a newer version of a mod you have, it asks on the main menu whether to install it.

- **Install** downloads and installs what the question lists, and opens the list so that you can follow it.
- **Not now** stops the question for those versions. A newer version of a mod asks again, unless it needs a version of another mod that you declined with it: then the question waits for a newer version of that other mod. The list always has the update, with its button.
- The installer asks at most once each time you start the game, and never while you are in a level or on another page: the question waits for the main menu.

It does not offer a mod you have not installed, with one exception: Engram itself, which the installer is there to install. It does not offer a mod you [uninstalled](manage.md) either.

## Mods are installed together

The mods need certain versions of each other: Engram needs the installer, and Engram Lab needs Engram. The installer therefore never installs one package that would leave another one broken.

- When an update needs a newer version of another mod, the installer installs both together.
- Before it installs more than the one mod you pointed at, it tells you everything that will change, as in "Engram will be updated from v0.2.0 to v0.2.1." for each mod, and asks.
- A set is installed whole or not at all. If one download fails, nothing is installed, the row says why, and **Try again** starts over.
- If no published version meets what a mod needs, the installer installs nothing and says which mod needs what.

## What is checked before anything is installed

The installer installs a package only after the download matches the size and the checksum published for it, by GitHub for a release and by the beta site for a [beta](betas.md), and only when the package names the mod and the version that were asked for and fits your versions of Geometry Dash and Geode. A package that fails any of this is deleted.

Whether a version fits your game shows only once it is downloaded. If the newest version of a mod does not fit, the installer offers the newest earlier one that may, until you update Geometry Dash or Geode. If there is none, the row says which version is made for another version of the game or of Geode.

Nothing in use is touched until every package of a set has passed.

## What goes online

- The installer contacts GitHub only, for the list of releases and for the packages, unless you turn [betas](betas.md) on.
- A request names the installer and its version, and nothing about you or your game.
- Geode's own pages, such as the one the **i** button in the list opens, belong to Geode and go online as Geode does.
- With **Check for updates when the game starts** off, the installer goes online only once you open it. The setting is in Geode's mod list, under Engram Installer.

GitHub answers a limited number of such requests an hour from one network. If the list says that GitHub is limiting requests, try again later.

## After a Geometry Dash update

After a Geometry Dash update, Engram and the installer do not load until versions made for it are out. The installer cannot update itself while it does not load, so install that installer by hand, as in [Install](../get-started/install.md). It then brings the other mods up to date.
