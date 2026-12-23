# The installer

The installer is a mod of its own, `thelunchtrae.engram-installer`, in `mods/installer/`. A player installs it once by hand. It installs Engram, keeps Engram and itself up to date, and lists the other mods in this repository for the player to install.

Like Engram, it has a core with no Geode or Cocos types (`mods/installer/core/`) and a thin mod layer over it (`mods/installer/src/`). The core decides and keeps state. The mod layer asks GitHub, downloads, writes files and draws.

## The catalog

The catalog (`mods/installer/core/src/catalog.cpp`) lists every mod the installer looks after, itself included.

| Field | Meaning |
| --- | --- |
| `slug` | The mod's directory in `mods/`. A release of the mod has the tag `<slug>-<version>`. |
| `id` | The Geode mod ID. The mod's package is the file `<id>.geode`. |
| `name` | The name the list shows. |
| `installedByDefault` | The game offers the mod by itself when it is missing. A mod without this is installed only when the player asks for it in the list. |

Engram and the installer are installed by default. Engram Lab is not: the installer installs it only when the player selects **Install** in the list, and a core test holds that.

A core test compares the catalog with every `mods/*/mod.json`: each mod in the repository is in the catalog, and the two agree on the ID and the name.

The installer installs each mod on its own. The lab requires Engram, and Geode is what enforces that: with an Engram older than the lab asks for, Geode does not load the lab until Engram is updated.

## Releases

The installer reads GitHub's list of the repository's releases, `https://api.github.com/repos/TheLunchTrae/engram/releases?per_page=100`, without signing in. `parseReleases` takes these fields of each release:

| Field | Use |
| --- | --- |
| `draft` | A draft is left out. |
| `tag_name` | `<slug>-<version>` names the mod and the version. A release with any other tag belongs to no mod. |
| `assets[].name` | The package is the asset named `<id>.geode`. |
| `assets[].state` | The package counts when this is `uploaded`. |
| `assets[].size` | The package's size in bytes: more than 0 and at most 64 MiB. |
| `assets[].digest` | `sha256:` and 64 hex digits: the SHA-256 that GitHub computed for the package. |

A release that lacks any of these is left out, because its package could not be installed and checked. GitHub's `prerelease` flag is not read: a release is a prerelease when its version has a suffix.

The package is downloaded from `https://github.com/TheLunchTrae/engram/releases/download/<tag>/<id>.geode`. The installer builds this address from the tag and the ID, and does not take one from the answer.

The fields are the ones in GitHub's REST reference for [releases](https://docs.github.com/en/rest/releases/releases#list-releases) and [release assets](https://docs.github.com/en/rest/releases/assets). `digest` is described in GitHub's changelog entry [Releases now expose digests for release assets](https://github.blog/changelog/2025-06-03-releases-now-expose-digests-for-release-assets/).

Two limits follow from this request:

- Only the 100 most recent releases are read.
- GitHub answers 60 requests an hour from one network address without a sign-in. The installer makes one when the game starts and one for each **Check again**. With the check at startup off, it makes one the first time the list is opened.

## Versions

`Version` reads a version in Geode's form: `v`, three numbers of at most nine digits, at most one of the suffixes `-alpha`, `-beta` and `-prerelease` (also written `-pr`), and at most a number after the suffix. The release workflow accepts the same form and no other.

A version with a suffix comes before the same numbers without one, so `v1.2.0` replaces `v1.2.0-beta.1`. Geode's `VersionInfo` orders versions the same way (`loader/include/Geode/utils/VersionInfo.hpp`, SDK 6.1.0). The core has no Geode types, so it has a version type of its own, and the mod layer hands it the text Geode prints for an installed mod's version.

## The session

`Session` holds everything the installer knows while the game runs. It does no input or output, so its rules are core tests.

- **Offer**: for each mod, the newest release that is newer than the installed version. A release with a suffix counts only while **Offer prereleases** is on. A release older than the installed version is never offered.
- **Startup offers**: the offers the game brings up by itself. They are the offers of mods that are installed, and of mods that are installed by default and that the player did not remove, without the versions that were declined.
- **Startup question**: the main menu asks about the startup offers once, after the check that was made for it. It is waiting while that check runs, due when the check found startup offers, and gone once it was asked, the list was opened, or the check failed or found nothing to bring up.
- **Declined version**: **Not now** declines the version of each startup offer. A declined version stays in the list and can be installed from there.
- **Unfit version**: a package that does not fit the running game. Its version is not brought up either, until Geode or the game is another version.
- **Presence**: what the installer remembers of a mod from one run of the game to the next: never seen installed, installed, or removed. A mod that was installed and whose package is gone was removed by the player. A removed mod is not a startup offer, whatever its version. Installing it again, from the list or by hand, makes it installed. A package that Geode cannot read is not a removal: the mod counts as not installed and is offered.
- **Withdrawn download**: a mod that Geode had a package of, readable or not, and that is uninstalled after its download was asked for, is not installed. A download that is waiting is dropped, and one that is running ends as failed.
- **Disabled**: Geode reports the mod as disabled. Its updates are offered like any other, and installing one leaves it disabled.
- **Check**: not run, running, done or failed. A failed check keeps the offers that the check before it found.
- **Downloads**: one at a time, in the order they were asked for. A mod is idle, queued, downloading or failed, and a failed one can be asked for again. A new check forgets a failure once it offers a different release.
- **Checks and downloads do not overlap**: a check does not start while a download is queued or running, and a download is not queued while a check is running.
- **Restart**: an installed package makes its mod count as installed at the new version, and marks the mod as waiting for a restart. Geode keeps reporting the version it loaded when the game started, so for such a mod the session takes only whether it is disabled from what Geode reports.

## Installing a package

`Installer::installPackage` has the whole package in memory when it starts. Before it, the installer reads Geode's state again, and a withdrawn download ends there. The function takes these steps in order, and a package that fails one is deleted and reported in the list:

1. The size and the SHA-256 of the download match what the list of releases gave (`downloadProblem` in the core).
2. The package is written next to its final place, under that name with `.part` after it. Geode loads only files whose name ends in `.geode`.
3. Geode reads the package (`ModMetadata::createFromGeodeFile`) without errors, its `mod.json` holds the ID of the mod that was asked for and the version of the release (`packageProblem` in the core), and its Geometry Dash and Geode versions fit the running game (`checkTargetVersions`).
4. The file is renamed to its final name, which replaces the package that is there.

The final place is the package Geode loaded the mod from (`Mod::getPackagePath`), whatever its file name, when that file exists and is in Geode's mods folder. Otherwise it is `<id>.geode` in that folder. That covers a mod Geode does not have, and a mod that Geode installed from a file since the game started: Geode copies such a file into the folder, under that name when no file has it, and reports the file it copied from (`Loader::Impl::installModManuallyFromFile`). The installer writes no package outside the mods folder. Geode loads every file in the folder whose name ends in `.geode`, and of two packages with one ID it loads the first and reports the second as a problem (`Loader::Impl::queueMods`), so an update must not leave a second file.

The package in use is replaced only by one that passed every step.

Geode loads the new package at the next start. `Loader::Impl::unzipGeodeFile` (`loader/src/loader/LoaderImpl.cpp`, SDK 6.1.0) unpacks a package again when its modification time differs from the one recorded at the last unpacking. Geode does not keep a package open while the game runs: its own updater (`loader/src/server/DownloadManager.cpp`) deletes and rewrites packages in the running game.

## Geode's safe mode and mod pages

Geode is where a player turns a mod off or takes it out, and the installer leaves both to it. Each fact here was read in the Geode loader's source, SDK 6.1.0.

- **Safe mode loads no mod, the installer included.** In safe mode Geode lists every installed mod and loads the code of none (`Mod::Impl::loadBinary` in `loader/src/loader/ModImpl.cpp`). On Windows it starts when the player holds Shift while the game starts and confirms, from **Restart in safe mode** in Geode's crash window, or with the `--geode:safe-mode` launch option (`loader/src/load.cpp`, `loader/src/platform/windows/crashlogWindow.cpp`). The installer therefore does nothing in safe mode: it asks nothing and installs nothing. Geode's mod list works there, and it is how a mod that stops the game from starting is disabled or uninstalled.
- **Disabling is Geode's switch.** `Mod::disable` and `Mod::enable` save a value in Geode's own data, keyed by the mod's ID, and act at the next start. The package is not touched, so a package the installer puts in place stays disabled. The installer never calls either.
- **Uninstalling deletes the package.** `Mod::uninstall` deletes the package file at once, and `Loader::getInstalledMod` stops returning the mod. The installer never calls it.
- **The list opens Geode's page for a mod.** A row of an installed mod has an info button that calls `geode::openInfoPopup` (`loader/include/Geode/ui/GeodeUI.hpp`). The page has Geode's own **Enable**, **Disable** and **Uninstall**. Like every page of Geode's for a mod, it asks Geode's server about the mod. That request is Geode's, not the installer's.
- **The installer follows what Geode reports.** `Installer::readGeode` asks Geode for each mod's version and for `Mod::isOrWillBeEnabled`. It runs when the installer starts, before each check, before the startup question, when a mod is asked for, when a download ends, and twice a second while the list is open. A package whose metadata Geode could not read (`ModMetadata::hasErrors`) is reported as unreadable.

Two rules follow, and core tests hold them:

- A mod the player uninstalled is not brought up by itself again. It stays in the list with an **Install** button.
- A mod the player disabled stays disabled when it is updated. The list says that it is disabled.

## Saved values

The installer keeps these in its saved values, each a text. It writes them to disk at once: after a crash, the game has not saved by itself, and these are the values that matter then.

| Value | Meaning |
| --- | --- |
| `declined-<slug>` | The version of the mod that the player answered **Not now** to. |
| `unfit-<slug>` | The version of the mod that did not fit the running game. |
| `unfit-on` | The Geode version and the game version that the `unfit-` values were found on. When either is another version at startup, the `unfit-` values are emptied. |
| `presence-<slug>` | `installed` or `removed`. Empty while the mod was never seen installed. |

## What the installer trusts

The installer trusts GitHub's answers over HTTPS, and the releases of this repository. The SHA-256 protects against a download that is damaged or replaced on the way. It does not protect against a release published by someone who controls the repository. A player who downloads a package from the releases page by hand trusts the same things.

## In the game

- The installer hooks `MenuLayer::init` and nothing else. The hook calls the original first and returns what it returned.
- The hook adds a button to `bottom-menu`. The first time the main menu appears, and with **Check for updates when the game starts** on, it starts a check.
- A timer on the menu layer brings the startup offers up once the check has an answer and the menu's scene is the scene on screen. A layer's timer runs only while the layer is on screen, so nothing appears in a level or on another page.
- The list looks at the session every tenth of a second. It builds its rows again when the session's revision has changed, and rewrites only the downloading mod's line when the percentage has, so that a click on a button is not lost to a rebuild. A button calls the installer and never rebuilds the list itself.
- Geode delivers a request's answer on the main thread (`async::TaskHolder`). The download's progress is read from the request when the list redraws.
- The installer object is never destroyed, so that no request is torn down while the game exits.

## Limits

- Like every mod with hooks, the installer is built for one Geometry Dash version. After a game update, the installer made for it is installed by hand.
- The installer cannot be on the Geode index. Rule `reject-runtime-code` of the index's [guidelines](https://docs.geode-sdk.org/mods/guidelines) refuses a mod that installs other mods from outside the index.
- A package is checked and written on the main thread when its download ends. A player who starts a download and enters a level before it ends can see a short pause there.
- The installer does not disable or remove mods. Geode does, and the list links to Geode's page for each mod.
- A package that is uninstalled in Geode after the installer updated it, in the same run of the game, still shows as installed in the list until the game restarts.
- The installer cannot tell a mod that the player uninstalled from one whose package was deleted some other way. After the mods folder is emptied while the game's saved data stays, such as when the game is installed again, the mods that were in it count as removed, and are installed from the list.
