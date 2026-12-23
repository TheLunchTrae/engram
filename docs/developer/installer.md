# The installer

The installer is a mod of its own, `thelunchtrae.engram-installer`, in `mods/installer/`. A player installs it once by hand. It installs Engram, keeps Engram and itself up to date, and lists the other mods in this repository for the player to install.

Like Engram, it has a core with no Geode or Cocos types (`mods/installer/core/`) and a thin mod layer over it (`mods/installer/src/`). The core decides and keeps state. The mod layer asks GitHub, downloads, writes files and draws.

## The catalog

The catalog (`core/src/catalog.cpp`) lists every mod the installer looks after, itself included.

| Field | Meaning |
| --- | --- |
| `slug` | The mod's directory in `mods/`. A release of the mod has the tag `<slug>-<version>`. |
| `id` | The Geode mod ID. The mod's package is the file `<id>.geode`. |
| `name` | The name the list shows. |
| `installedByDefault` | The game offers the mod by itself when it is missing. A mod without this is installed only when the player asks for it in the list. |

A core test compares the catalog with every `mods/*/mod.json`: each mod in the repository is in the catalog, and the two agree on the ID and the name.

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
- GitHub answers 60 requests an hour from one network address without a sign-in. The installer makes one when the game starts and one for each **Check again**.

## Versions

`Version` reads a version in Geode's form: `v`, three numbers, at most one of the suffixes `-alpha`, `-beta` and `-prerelease` (also written `-pr`), and at most a number after the suffix. The release workflow accepts the same form.

A version with a suffix comes before the same numbers without one, so `v1.2.0` replaces `v1.2.0-beta.1`. Geode's `VersionInfo` orders the two the other way round: it compares the suffix as an `std::optional`, and an empty one sorts first (`loader/include/Geode/utils/VersionInfo.hpp`, SDK 6.1.0). The installer therefore compares versions with its own type only, and reads an installed mod's version from the text Geode prints for it.

## The session

`Session` holds everything the installer knows while the game runs. It does no input or output, so its rules are core tests.

- **Offer**: for each mod, the newest release that is newer than the installed version. A release with a suffix counts only while **Offer prereleases** is on. A release older than the installed version is never offered.
- **Startup offers**: the offers the game brings up by itself. They are the offers of mods that are installed or installed by default, without the versions that were declined.
- **Declined version**: **Not now** declines the version of each startup offer. A package that does not fit the running game declines its version too. The mod layer keeps one declined version for each mod in the installer's saved values, under `declined-<slug>`. A declined version stays in the list and can be installed from there.
- **Check**: not run, running, done or failed. A failed check keeps the offers that the check before it found.
- **Downloads**: one at a time, in the order they were asked for. A mod is idle, queued, downloading or failed, and a failed one can be asked for again. A new check forgets a failure once it offers a different release.
- **Checks and downloads do not overlap**: a check does not start while a download is queued or running, and a download is not queued while a check is running.
- **Restart**: an installed package makes its mod count as installed at the new version, and marks the mod as waiting for a restart.

## Installing a package

`Installer::installPackage` has the whole package in memory when it starts. It takes these steps in order, and a package that fails one is deleted and reported in the list:

1. The size and the SHA-256 of the download match what the list of releases gave.
2. The package is written to `<id>.geode.part` in Geode's mods folder. Geode loads only files whose name ends in `.geode`.
3. Geode reads the package (`ModMetadata::createFromGeodeFile`) without errors, its `mod.json` holds the ID of the mod that was asked for and the version of the release, and its Geometry Dash and Geode versions fit the running game (`checkTargetVersions`).
4. The file is renamed to `<id>.geode`, which replaces the package that is there.

The package in use is replaced only by one that passed every step.

Geode loads the new package at the next start. `Loader::Impl::unzipGeodeFile` (`loader/src/loader/LoaderImpl.cpp`, SDK 6.1.0) unpacks a package again when its modification time differs from the one recorded at the last unpacking. Geode does not keep a package open while the game runs: its own updater (`loader/src/server/DownloadManager.cpp`) deletes and rewrites packages in the running game.

## What the installer trusts

The installer trusts GitHub's answers over HTTPS, and the releases of this repository. The SHA-256 protects against a download that is damaged or replaced on the way. It does not protect against a release published by someone who controls the repository. A player who downloads a package from the releases page by hand trusts the same things.

## In the game

- The installer hooks `MenuLayer::init` and nothing else. The hook calls the original first and returns what it returned.
- The hook adds a button to `bottom-menu`. The first time the main menu appears, and with **Check for updates when the game starts** on, it starts a check.
- A timer on the menu layer brings the startup offers up once the check has an answer and the menu's scene is the scene on screen. A layer's timer runs only while the layer is on screen, so nothing appears in a level or on another page.
- The list redraws when the session's revision or the download's percentage changes. It looks every tenth of a second. A button calls the installer and never redraws the list itself.
- Geode delivers a request's answer on the main thread (`async::TaskHolder`). The download's progress is read from the request when the list redraws.
- The installer object is never destroyed, so that no request is torn down while the game exits.

## Limits

- Like every mod with hooks, the installer is built for one Geometry Dash version. After a game update, the installer made for it is installed by hand.
- The installer cannot be on the Geode index, whose guidelines refuse a mod that installs code from outside the index.
- The installer does not remove mods. Geode's mod list does. A mod that is installed by default and was removed is offered again at the next start, until its version is declined.
