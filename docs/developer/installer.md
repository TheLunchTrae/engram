# The installer

The installer is a mod of its own, `thelunchtrae.engram-installer`, in `mods/installer/`. It is the way the mods of this repository are installed. A player installs it once by hand. It installs Engram, keeps the versions of the mods together, goes back to earlier versions, installs betas, and lists the other mods for the player to install. Engram requires it, so none of the other mods loads without it.

Like Engram, it has a core with no Geode or Cocos types (`mods/installer/core/`) and a thin mod layer over it (`mods/installer/src/`). The core decides and keeps state. The mod layer asks GitHub and the beta site, downloads, writes files and draws.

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

## Engram requires the installer

`mods/engram/mod.json` lists the installer under `dependencies`, and `mods/lab/mod.json` lists Engram. The installer's own `mod.json` lists no mod at all. Core tests hold all three. No mod has code of its own that looks for another: Geode does all of it.

Each fact here was read in the Geode loader's source, SDK 6.1.0.

- **A dependency written as `"<ID>": "<requirement>"` is required**, and a requirement is `>=` and a version, or `*` for any version (`ModMetadata::Impl::parse` in `loader/src/loader/ModMetadataImpl.cpp`).
- **Geode loads a mod only when each required dependency is loaded at a version that meets the requirement** (`ModMetadata::Dependency::isResolved`, used by `Loader::Impl::loadModGraph` in `loader/src/loader/LoaderImpl.cpp`). So Engram does not load while the installer is missing, disabled, unreadable, made for another game version, or older than Engram requires. The lab requires Engram, so it does not load either.
- **The player sees it in Geode.** The main menu shows the notification "There were errors - see Geode page!" once (`loader/src/hooks/MenuLayer.cpp`). In Geode's mod list, Engram has a problem titled **Missing dependencies** (`loader/src/ui/mods/list/ModItem.cpp`). Its text asks to install a mod to use Engram when the installer is not there, to enable one when the installer is installed and not loaded, and to update one when it is older than required (`Loader::Impl::findProblems`). The text names Engram, and a row below it stands for the installer.
- **Geode cannot install the installer.** For a dependency that is not installed, that row asks Geode's server for the mod and shows only what the server answers (`AnyModItem` in `loader/src/ui/mods/list/ModItem.cpp`). The installer is not on the index, so the row shows the server's error and not the installer's name. The player installs the installer by hand.
- **Disabling the installer asks first.** Geode names the enabled mods that list the installer as a dependency, which is Engram, as mods that will fail to load, and asks whether to go on (`loader/src/ui/mods/sources/ModSource.cpp`, `Mod::getEnabledDependants`). It does not name the lab, which depends on the installer only through Engram.

The first install works because the installer requires no mod: alone in the mods folder, it loads and offers Engram. When Engram's package requires a newer installer than the one that is running, the set that installs Engram holds that installer too.

The installer requires no mod of another project either, so that no mod that is missing, disabled or too old keeps it from loading: it is what installs and repairs the others. That includes Node IDs, which Engram and the lab require and the installer does not need: see [In the game](#in-the-game). A required dependency is more than a line in `mod.json`: `setup_geode_mod` links a mod's binary against the binary of each mod it requires (`cmake/GeodeFile.cmake`, SDK 6.1.0). On macOS the binary then names that one as a library it does not load without, whether or not it calls into it, as Engram's does with the load command `LC_LOAD_DYLIB @rpath/geode.node-ids.dylib`.

The Geode CLI checks each mod's dependencies while it configures (`setup_geode_mod` in the SDK's `cmake/GeodeFile.cmake`, which runs `geode project check`). It takes a mod that the same build set up earlier as provided, so the root `CMakeLists.txt` adds the installer before Engram and Engram before the lab.

### Recovering

| What happened | What to do |
| --- | --- |
| The installer is disabled. | Enable it on Geode's page for it, and restart the game. |
| The installer's package is missing or cannot be read. | Download `thelunchtrae.engram-installer.geode` from the latest release and put it in `geode/mods`, in place of the one there. |
| The installer is older than Engram requires. | The installer still loads. Its list offers its own update. |
| The game does not start with the installer. | Start the game in [safe mode](#geodes-safe-mode-and-mod-pages), where no mod loads. Uninstall the installer in Geode's mod list, or replace its package in `geode/mods`, and start the game again. |
| A beta of the installer does not work. | Replace its package in `geode/mods` with the one from the latest release, and start the game. The betas of the other mods require the installer's beta, so they do not load yet, and the main menu offers the same beta of the installer again: answer **Not now**. Turn **Install betas** off in the installer's settings, and select **Go back** in the row of each mod that has a beta. |

## Releases

The installer reads GitHub's list of the repository's releases, `https://api.github.com/repos/TheLunchTrae/engram/releases?per_page=100`, without signing in. `parseReleases` takes these fields of each release:

| Field | Use |
| --- | --- |
| `draft` | A draft is left out. |
| `tag_name` | `<slug>-<version>` names the mod and the version. A release with any other tag belongs to no mod. A version with a suffix is left out: a release has none. |
| `assets[].name` | The package is the asset named `<id>.geode`. |
| `assets[].state` | The package counts when this is `uploaded`. |
| `assets[].size` | The package's size in bytes: more than 0 and at most 64 MiB. |
| `assets[].digest` | `sha256:` and 64 hex digits: the SHA-256 that GitHub computed for the package. |
| `body` | The release's text. The lines under `## Requires` say what the package requires of the other mods. |

A release that lacks the tag or any of the package's fields is left out, because its package could not be installed and checked. A release without text requires nothing. GitHub's `prerelease` flag is not read.

The requirements in `body` look like this:

```text
## Requires

- thelunchtrae.engram-installer >=v0.2.0
```

Each line is `- `, a mod ID, a space and a [requirement](#versions-and-requirements). Empty lines are skipped, and the lines end at the first other line that does not start with `- `. A line that names a mod outside the catalog, or the release's own mod, is skipped. A release with a line for another catalog mod that cannot be read, or with two lines for one mod, is left out. A release without the heading requires nothing.

Text in any other form, such as another heading or list marker, reads as requiring nothing. The set is then planned without the requirement, and the check of the downloaded package's own `mod.json` refuses it.

The release workflow writes these lines from the `dependencies` of the package's own `mod.json`, so they are not kept by hand. They let the installer work out a set before it downloads anything. When a package arrives, its own `mod.json` is what counts: see [Installing a set](#installing-a-set).

The package is downloaded from `https://github.com/TheLunchTrae/engram/releases/download/<tag>/<id>.geode`. The installer builds this address from the tag and the ID, and does not take one from the answer.

The fields are the ones in GitHub's REST reference for [releases](https://docs.github.com/en/rest/releases/releases#list-releases) and [release assets](https://docs.github.com/en/rest/releases/assets). `digest` is described in GitHub's changelog entry [Releases now expose digests for release assets](https://github.blog/changelog/2025-06-03-releases-now-expose-digests-for-release-assets/).

Two limits follow from this request:

- Only the 100 most recent releases are read.
- GitHub answers 60 requests an hour from one network address without a sign-in. The installer makes one when the game starts, one for each **Check again**, and one when **Install betas** changes after a check was made. With the check at startup off, it makes the first one when the list is opened. It makes one more for each beta package of a set it installs, for the package's [build record](#build-records).

## Betas

A beta is a build of the `main` branch. Every push to `main` builds all the mods from that commit and publishes them together as the beta set, in place of the set before it. No release and no tag is made.

The set is on GitHub Pages, at `https://engram.traejks.dev`. The address is `kBetaSite` in `mods/installer/core/include/installer/catalog.hpp` and is written nowhere else in the code. The installer asks the site only while **Install betas** is on.

| Address | Contents |
| --- | --- |
| `/beta.json` | The list of the set. |
| `/beta/<commit>/<id>.geode` | A mod's package, built from that commit. |

The site's other addresses hold the [user guide](../user/index.md), which the same deployment publishes: see [The site](README.md#the-site). The installer asks for the two kinds of address in the table and for nothing else. The guide's page of [beta builds](../user/installer/beta-builds.md) shows the list to a reader: a script reads `commit` and each mod's `id`, `version` and `size` in the browser, and links each package's address. A change to the list or to the addresses changes [`beta-builds.js`](../user/javascripts/beta-builds.js) with it.

```json
{
  "commit": "f72de66d82201fbec952f7e50f62edc4db908f99",
  "mods": [
    {
      "id": "thelunchtrae.engram",
      "version": "v0.2.1-beta.57",
      "size": 2732127,
      "sha256": "44f7b3e0085376088d54dd161eb3b753b010d6ac7974dcf6f64728d82736c770",
      "requires": { "thelunchtrae.engram-installer": ">=v0.2.1-beta.57" }
    }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `commit` | The commit of `main` the set was built from: 40 lowercase hex digits. |
| `mods[].id` | The Geode mod ID. |
| `mods[].version` | The beta version the build stamped. It has a suffix. |
| `mods[].size` | The package's size in bytes: more than 0 and at most 64 MiB. |
| `mods[].sha256` | The SHA-256 of the package: 64 hex digits. |
| `mods[].requires` | What the package requires of the other mods: an object of mod IDs and requirements, empty when it requires none. |

`.github/scripts/beta-site.sh` writes the list from each package's own `mod.json`, into the directory that holds the guide. It refuses a directory that has `beta.json` or `beta/` already, so the guide's build supplies neither a list nor a package. `parseBetas` reads the list, and takes all of it or none: when anything it says of a catalog mod cannot be used, there is no beta set. A mod the list names that is not in the catalog is skipped, so that an installer made before a mod was added still reads the list.

**One build, never two.** The installer builds a package's address from the commit in the list it read and the mod's ID. The list and the packages of one build are published in one step, and every package's address holds its commit, so a list never points at a package of another build. Each download must also match the size and the SHA-256 in the list. When the site is replaced between the reading of the list and a download, the download fails, and the set is installed not at all.

The `Build` workflow checks the list before it publishes it: `installer_beta_list_check`, built from the installer's core, reads it with `parseBetas` and plans the whole set with `planSet`. A list that the script writes and the installer cannot use fails the run.

### Beta versions

`.github/scripts/stamp-versions.sh` gives every mod of a push to `main` its beta version, in the working tree of the run only. Nothing is committed, and a core test holds that every `mod.json` in the repository has a version without a suffix.

A beta version is `<base>-beta.<number>`:

- The number is the count of commits up to the one built (`git rev-list --count HEAD`). A later commit of `main` has a higher one.
- The base is the version in the mod's `mod.json`. Once that version has a release, which is when the tag `<slug>-<version>` exists, the base is the patch after it.

So a beta sorts above every release of its mod and every earlier beta, and below the next release: with `v0.2.0` in `mod.json`, the betas are `v0.2.0-beta.57` until `v0.2.0` is released and `v0.2.1-beta.61` after it.

A test build, which is the build of a pull request or of a run by hand, is stamped the same way with `-alpha` in place of `-beta`. A branch counts more commits than `main` has once the branch is merged as one commit, so a number alone would put the branch's build above the betas that follow. An alpha comes before every beta of the same base, so the installer offers a tester the betas of `main` in its place. The workflow checks an alpha set the way it checks a beta set, and publishes none.

Geode compares versions the same way, and two facts shape a beta set. Core tests hold the installer's side of the first.

- A version with a suffix is older than the same numbers without one, and `ComparableVersionInfo::compareWithReason` meets `>=` with any version that is at least the one named and has the same major number. So `v0.2.1-beta.57` meets `>=v0.2.0` and does not meet `>=v0.2.1`. This was read in `loader/include/Geode/utils/VersionInfo.hpp`, SDK 6.1.0.
- The Geode CLI checks a mod's dependencies at build time with the Rust `semver` crate, which accepts a version with a suffix only for a requirement that names one with the same three numbers. This was read in `check_dependencies` in the CLI's `src/project.rs`, CLI 4.0.2.

The stamping script therefore rewrites each requirement on another mod of the repository to `>=` that mod's own stamped version. The mods of one build require each other, so a beta of one mod is installed together with the betas of the mods it requires, and the next release of each meets the requirement too.

### Build records

The list and the packages come from one site, so the SHA-256 in the list says nothing about where a package was built. The installer therefore installs a beta only when GitHub has a build record of it: an [artifact attestation](https://docs.github.com/en/actions/security-guides/using-artifact-attestations-to-establish-provenance-for-builds) that this repository holds for a file with the package's SHA-256.

**Making them.** The `Build records` job of the `Build` workflow runs for a push to `main`, after the site is written and before it is published. It attests, with `actions/attest`, the SHA-256s that the `Packages` job passed on when it made the packages, and takes none from the site. The action signs a statement that this run of the workflow built files with those SHA-256s, and stores it with the repository. The job then asks GitHub for the record of every SHA-256 in the site's list, and fails when one has none. So a set with a package that `Packages` did not make, which the installer would refuse, is not published. The job is the only one with permission to attest: `attestations: write` to store the statement and `id-token: write` to sign it. It has no permission to write to GitHub Pages.

An attestation is public. It names the repository, the workflow, the commit, and each file's name and SHA-256, and its signature is in Sigstore's public log.

**Asking for them.** Before the installer downloads a beta package, it asks GitHub for `https://api.github.com/repos/TheLunchTrae/engram/attestations/sha256:<SHA-256>`, without signing in (`buildRecordUrl`). The SHA-256 is the one in the beta list, which the download has to match afterward.

| Answer | Meaning |
| --- | --- |
| A status from 200 to 299, and an object whose `attestations` is a list of objects with at least one | GitHub has a build record, and the package is downloaded. |
| A status from 200 to 299 and an empty `attestations` list, or status 404 | GitHub has no record. |
| Anything else | The request failed, or the answer is not in the form expected. |

`buildRecordProblem` reads a successful answer, and `buildRecordErrorText` gives the reason for any other status. `Session::finishBuildRecord` takes the outcome. Without a record the set fails as it does when a download fails: nothing of it is installed, and the mod's row says why. A release has no build record to ask for, because GitHub itself reports its SHA-256.

The installer reads whether GitHub lists an attestation, and nothing of the attestation itself. Each one comes with the address of a signed bundle on another host, which says which run, commit and branch made the file. Checking that signature takes Sigstore's certificates and its log, which the installer does not take on. GitHub's description of the request says that an attestation gives meaningful security only when its signature and its signer are verified, and names its CLI for that. [What the installer trusts](#what-the-installer-trusts) says what the installer relies on instead, and what that leaves open.

The answers are the ones GitHub gives a request without a sign-in from a GitHub Actions runner. For a file that a public repository attested, the status is 200 and the answer is `{"attestations": [...]}`, where each item has `bundle`, which is null, `bundle_url`, `initiator` and `repository_id`. For a file that repository did not attest, the status is 200 and the list is empty. This repository answers with status 404 and GitHub's `Not Found` object while it holds no attestation at all, so the installer takes both answers as no record. A request with a sign-in gets status 404 and the same object for a SHA-256 that no file has, in both versions of the API, also while the repository holds attestations. The address is the one in GitHub's REST reference for [attestations](https://docs.github.com/en/rest/repos/attestations#list-attestations), and the request and its answer are in GitHub's [description of its API](https://github.com/github/rest-api-description), which also says who may store an attestation: a user or token with permission to write to the repository.

GitHub's API has two versions, `2022-11-28` and `2026-03-10`, and the installer names `2026-03-10` in its requests. GitHub answers a request without a sign-in in `2022-11-28` whichever of the two the request names, and marks the attestation request in that version as deprecated, with 10 March 2028 as the day it can stop answering it. The installer reads what both versions give: GitHub's description of the release list is the same in both, and in `2026-03-10` an item of the attestation list has no `bundle`, which the installer does not read.

`actions/attest` takes its inputs as its `action.yml` at the pinned version describes them. Its `README.md` names a third permission, `artifact-metadata: write`, which the action uses only to record where a container image is stored (`src/attest.ts`), and the job does not give it.

### What the installer does with them

- While **Install betas** is on, a check reads the list of releases and then the beta list. The beta set is offered next to the releases, and the newest version of a mod wins, so a release that is newer than the set is still offered.
- A beta of a mod is a set with the betas of the mods it requires. The game brings the offers up together, the installer's own included, and installs them as one set.
- A mod the player has not installed is not added: the rule for [startup offers](#the-session) is the same as for releases.
- When the beta list cannot be read, the releases stand alone: nothing of a beta is offered, and nothing goes back. The list says why.
- With **Install betas** off, a mod that has a beta installed is offered its newest release, which is a step [back](#going-back), and a mod that requires that beta goes back with it. A mod that has no release keeps its beta. While it does, a mod that it requires at its beta version cannot go back: selecting **Go back** for that mod shows which mod to uninstall first.
- GitHub is asked for a [build record](#build-records) only for a beta of a set that is being installed, so never while **Install betas** is off.
- The installer asks the beta site for nothing while **Install betas** is off. A check reads the setting again before it asks for the beta list, a set with a beta in it is not started while the setting is off, and turning the setting off ends such a set that is still downloading, with nothing of it installed. An answer of the beta site that comes after the setting was turned off is not read.

## Versions and requirements

`Version` reads a version in Geode's form: `v`, three numbers of at most nine digits, at most one of the suffixes `-alpha`, `-beta` and `-prerelease` (also written `-pr`), and at most a number after the suffix.

A version with a suffix comes before the same numbers without one, so `v1.2.0` replaces `v1.2.0-beta.1`. Geode's `VersionInfo` orders versions the same way (`loader/include/Geode/utils/VersionInfo.hpp`, SDK 6.1.0). The core has no Geode types, so it has a version type of its own, and the mod layer hands it the text Geode prints for an installed mod's version.

`Requirement` reads what one mod requires of another: `>=` and a version, or `*`. It is met by a version that is at least the one named and has the same major number, which is Geode's rule. The mod layer hands it the text Geode prints for a dependency (`ComparableVersionInfo::toString`).

The installer reads requirements in three places, and none is a list kept by hand:

| Requirements of | Read from |
| --- | --- |
| An installed mod | Geode, which read them from the package's `mod.json` (`ModMetadata::getDependencies`). |
| A release or a beta, before it is downloaded | The release's text, or the beta list. Both are written from the package's `mod.json` when it is published. |
| A downloaded package | Its own `mod.json`. |

## Sets

A set is the packages that are installed together. `planSet` in the core works one out from what was asked for, what is installed and what is published. The player never installs one package of a set without the rest.

- **What a package requires comes with it.** For a package of the set that requires a version of another mod that is not installed, the set gets the newest published version of that mod that meets the requirement.
- **What requires a mod follows it.** For an installed mod whose requirement held and would not hold next to the set, the set gets the newest version of that mod whose requirements hold next to the set: among the earlier ones when the required mod goes back, and among the later ones when it moves up.
- **A set brings in no [unfit version](#the-session).** The two rules above pass over a version that was found not to fit this game. It is in a set only when the player asked for that very version, from the list of versions.
- **No set rather than a broken one.** When no published version fits, there is no set. The offer is blocked: selecting its button shows which mod requires what, and installs nothing.
- **A requirement that is broken already is left alone.** A set does not touch an installed mod whose requirement did not hold before it and that none of its packages is about.

The list shows a set before it is installed when it changes more than the button said: more than one mod, or any step back (`asksFirst`). `planText` writes one line for each change. A set is not started when it is no longer the one the player saw: when it is no longer what its packages require, because something was installed or published in between, or when a package that was asked for is not published any more with the same address and checksum, as after the beta set was replaced.

## Going back

The **Versions** button of a row lists every other version of the mod that the last check found, newest first. An earlier one has a **Go back** button.

- Going back follows the rules for sets. Going back with Engram takes the lab back with it when the lab requires the newer Engram, to the newest earlier version of the lab that works with that Engram.
- When a mod that would have to follow has no earlier version that works, there is no set: **Go back** shows which mod to uninstall first.
- The version a mod went back from becomes its [declined version](#the-session). The game does not bring it up by itself, also not when a new version of another mod requires it. It stays in the list, and so does an update that requires it, which shows both changes first.
- Before any step back, the list warns that an earlier version may not read everything a newer one saved. [Formats](formats.md#going-back-to-an-earlier-version) says what an earlier Engram does with each file.

**An earlier version is downloaded again.** The installer keeps no package of an earlier version on disk.

- A release stays on GitHub, and is checked against GitHub's SHA-256 like any install. The repository's releases are immutable, which is a setting of the repository on GitHub, so the package of a release is the one that was published. A copy on disk would have no checksum from outside the player's computer.
- A kept copy needs rules for when it is deleted, and a second place for packages that Geode must not load.
- Going back is rare, and a package is a few megabytes.

The beta site holds one set. An earlier beta cannot be gone back to: from a beta, the way back is a release.

## The session

`Session` holds everything the installer knows while the game runs. It does no input or output, so its rules are core tests.

- **Packages**: the releases the last check found and, while betas are on, the beta set.
- **Offer**: for each mod, the newest package that is newer than the installed version and, as far as is known, can be installed on this game. With betas off and a beta installed, it is the newest release that is not. Each offer has its set, or the reason it is blocked.
- **Versions**: every package of a mod but the installed version.
- **Startup offers**: the offers the game brings up by itself. They are the offers of mods that are installed, and of mods that are installed by default and that the player did not remove. An offer is left out when it is blocked, and when its set would install a version that was declined, or a mod the game would not bring up by itself. They are installed as one set, so an offer that does not go together with the ones before it in the catalog is left out too.
- **Startup question**: the main menu asks about the startup offers at most once in a run of the game, after the check that was made for it at startup. It is waiting while a check runs and due when there are startup offers. It is gone once it was asked or the list was opened, and for the rest of the run once the startup check failed or found nothing to bring up: a later check, such as the one a change of **Install betas** makes, does not bring it back. A question that is due and not asked yet, because the player was elsewhere, stays through a later check that fails, which leaves the offers, and goes when a later check leaves none. The answer is about the set the question listed: **Install** installs that set or nothing, and **Not now** declines every version it listed, also the ones that only came in with another mod's offer.
- **Declined version**: **Not now** declines the versions the question listed, and going back declines the version that was left. For each mod, the newest declined release and the newest declined beta are remembered, and the game brings up by itself only a version that is newer than the one of its kind. The two are remembered apart because which of them is offered changes with **Install betas** and with whether the beta list could be read. A declined version is not brought up alone, and not in the set of another mod's offer. So after **Not now** to a set, a later version of one of its mods that needs the declined version of another is not brought up either, until that other mod has a newer version too. The declined version stays in the list and can be installed from there.
- **Unfit version**: a version whose package turned out not to fit the running game, which only its download shows. Every unfit version of a mod is remembered, until Geode or the game is another version. With one alone, two newer versions that do not fit would take turns as the offer. The offer passes over them, and over a version that needs one of them, to the newest version that may fit. When none is left, the row says which version does not fit. A set that failed because a package it was asked for does not fit, or needs one that does not, is not tried again: the row's button installs the offer instead.
- **Presence**: what the installer remembers of a mod from one run of the game to the next: never seen installed, installed, or removed. A mod that was installed and whose package is gone was removed by the player. A removed mod is not a startup offer, whatever its version. Installing it again, from the list or by hand, makes it installed. A package that Geode cannot read is not a removal: the mod counts as not installed and is offered.
- **Withdrawn set**: when a mod that Geode had a package of, readable or not, is uninstalled after a set with it was asked for, nothing of the set is installed.
- **Disabled**: Geode reports the mod as disabled. Its updates are offered like any other, and installing one leaves it disabled. A mod that needs a disabled one, itself or through another mod, does not load after a restart (`ModMetadata::Dependency::isResolved` in `loader/src/loader/ModMetadataImpl.cpp`, SDK 6.1.0), so the row of an installed package that waits for the restart says to enable that one (`disabledNeed`).
- **Check**: not run, running, done or failed. A failed check keeps what the check before it found.
- **The running set**: one set at a time. Its packages are downloaded one after the other, and each mod of it is queued, downloading or downloaded. When one package fails, the set fails: every mod of it shows why, and the set can be asked for again as a whole. A new check forgets a failure once it finds other packages.
- **Build record**: a beta of the running set counts as downloaded only after `finishBuildRecord` took GitHub's answer for that package. Without it, `finishDownload` fails the set, so no caller installs a beta that has no build record.
- **Checks and sets do not overlap**: a check does not start while a set is running, and a set is not started while a check is running.
- **Restart**: an installed set makes its mods count as installed at the new versions, with the requirements of the new packages, and marks them as waiting for a restart. Geode keeps reporting what it loaded when the game started, so for such a mod the session takes only whether it is disabled from what Geode reports.

## Installing a set

A beta package is downloaded only once GitHub has answered with a [build record](#build-records) of it (`Installer::onBuildRecordRead`). A beta without one fails the set before its download starts, and so does a set that was withdrawn by then.

`Installer::stage` has a whole package in memory when it starts. Before it, the installer reads Geode's state again, and a withdrawn set ends there. Each package takes these steps in order as it arrives. A package that fails one is deleted, and the set fails with it:

1. The size and the SHA-256 of the download match the published ones (`downloadProblem` in the core).
2. The package is written into the mods folder as `<id>.geode.part`. Geode loads only files whose name ends in `.geode` (`Loader::Impl::queueMods`).
3. Geode reads the package (`ModMetadata::createFromGeodeFile`) without errors, its `mod.json` holds the ID of the mod that was asked for and the version that was published (`packageProblem` in the core), and its Geometry Dash and Geode versions fit the running game (`checkTargetVersions`).
4. What the package's own `mod.json` requires of the other mods is met by the set and by what stays installed (`unmetNeed` in the core). The published requirements planned the set, and these are the ones Geode goes by.

Nothing in use is touched until every package of the set has passed. `placeSet` in the core then puts them in place one after the other. The mod layer does the file operations it asks for (`StagedFiles`), and the core tests run it on a folder in memory where an operation fails:

1. The package in use, when there is one, is copied to `<id>.geode.old`.
2. The `.part` file is renamed to the package's name, which replaces the package in one step.

When a package cannot be put in place, the ones before it are taken out again, the last one first: the `.old` copy is renamed back, or the new file is deleted where there was none. The mods folder then holds what it held before. A package that cannot be taken out ends that, and the ones before it stay as well: the message says that part of the set is in place and to restart the game. After the last package, the `.old` copies are deleted.

The packages are downloaded and put in place in the order `placingOrder` in the core gives. While part of a set is in place, the folder holds one mod at its new version next to another at its old one, and a package comes before another when the other way around would leave a package that requires more of the other mod than it finds. That is read from the requirements of the new packages and of the installed ones. A package that requires the new version of another so comes after it, and a package whose installed version requires the old version of another comes before it. So the folder holds a set that Geode loads after each package, also when the game ends between two of them or a package cannot be taken out again. The installer also deletes `.part` and `.old` files of its mods when it starts, which are what a game that ended in the middle of a set leaves behind.

A package's place is the file Geode loaded the mod from (`Mod::getPackagePath`), whatever its file name, when that file exists and is in Geode's mods folder. Otherwise it is `<id>.geode` in that folder. That covers a mod Geode does not have, and a mod that Geode installed from a file since the game started: Geode copies such a file into the folder, under that name when no file has it, and reports the file it copied from (`Loader::Impl::installModManuallyFromFile`). The installer writes no package outside the mods folder. Geode loads every file in the folder whose name ends in `.geode`, and of two packages with one ID it loads the first and reports the second as a problem (`Loader::Impl::queueMods`), so an update must not leave a second file.

A package holds the mod's binary for Windows, `<id>.dll`, and for macOS, `<id>.dylib`, beside one `mod.json`. Geode loads the one named for its platform (`ModMetadata::Impl::parse` in `loader/src/loader/ModMetadataImpl.cpp`), so the installer downloads the same file on both and checks it the same way. `checkTargetVersions` reads the game version that `mod.json` names for the platform the game runs on, `win` or `mac`, and a package that names none for it does not fit there.

Geode loads the new packages at the next start. `Loader::Impl::unzipGeodeFile` (`loader/src/loader/LoaderImpl.cpp`, SDK 6.1.0) unpacks a package again when its modification time differs from the one recorded at the last unpacking. Geode does not keep a package open while the game runs: its own updater (`loader/src/server/DownloadManager.cpp`) deletes and rewrites packages in the running game.

## Geode's safe mode and mod pages

Geode is where a player turns a mod off or takes it out, and the installer leaves both to it. Each fact here was read in the Geode loader's source, SDK 6.1.0.

- **Safe mode loads no mod, the installer included.** In safe mode Geode lists every installed mod and loads the code of none (`Mod::Impl::loadBinary` in `loader/src/loader/ModImpl.cpp`). On Windows it starts when the player holds Shift while the game starts and confirms, from **Restart in safe mode** in Geode's crash window, or with the `--geode:safe-mode` launch option (`loader/src/load.cpp`, `loader/src/platform/windows/crashlogWindow.cpp`). On macOS it starts with Shift held and confirmed, or with the launch option (`loader/src/load.mm`): Geode has no crash window there. The installer therefore does nothing in safe mode: it asks nothing and installs nothing. Geode's mod list works there, and it is how a mod that stops the game from starting is disabled or uninstalled.
- **Disabling is Geode's switch.** `Mod::disable` and `Mod::enable` save a value in Geode's own data, keyed by the mod's ID, and act at the next start. The package is not touched, so a package the installer puts in place stays disabled. The installer never calls either.
- **Uninstalling deletes the package.** `Mod::uninstall` deletes the package file at once, and `Loader::getInstalledMod` stops returning the mod. The installer never calls it.
- **The list opens Geode's page for a mod.** A row of an installed mod has an info button that calls `geode::openInfoPopup` (`loader/include/Geode/ui/GeodeUI.hpp`). The page has Geode's own **Enable**, **Disable** and **Uninstall**. Like every page of Geode's for a mod, it asks Geode's server about the mod. That request is Geode's, not the installer's.
- **The installer follows what Geode reports.** `Installer::readGeode` asks Geode for each mod's version, for `Mod::isOrWillBeEnabled` and for the mod's dependencies. It runs when the installer starts, before each check, before the startup question, when a set is asked for, when a download ends, before a set is put in place, and twice a second while the list is open. A package whose metadata Geode could not read (`ModMetadata::hasErrors`) is reported as unreadable.

Two rules follow, and core tests hold them:

- A mod the player uninstalled is not brought up by itself again. It stays in the list with an **Install** button.
- A mod the player disabled stays disabled when it is updated. The list says that it is disabled.

## Settings and saved values

| Setting | Meaning |
| --- | --- |
| `check-at-startup` | A check is made the first time the main menu appears. On by default. |
| `betas` | **Install betas**. Off by default. A change takes effect at once: the installer listens for it (`listenForSettingChanges`) and checks again, unless no check was made yet. |

The installer keeps these in its saved values, each a text. It writes them to disk at once: after a crash, the game has not saved by itself, and these are the values that matter then.

| Value | Meaning |
| --- | --- |
| `declined-<slug>`, `declined-beta-<slug>` | The newest release and the newest beta of the mod that the player answered **Not now** to, or went back from. |
| `unfit-<slug>` | The versions of the mod that did not fit the running game, with a space between them. |
| `unfit-on` | The Geode version and the game version that the `unfit-` values were found on. When either is another version at startup, the `unfit-` values are emptied. |
| `presence-<slug>` | `installed` or `removed`. Empty while the mod was never seen installed. |

## What the installer trusts

For a release, the installer trusts GitHub's answers over HTTPS, and the releases of this repository. The SHA-256 comes from GitHub's API and the package from GitHub's download servers, so it protects against a download that is damaged or replaced on the way. It does not protect against a release published by someone who controls the repository. A player who downloads a package from the releases page by hand trusts the same things.

For a beta, the installer trusts the beta site over HTTPS for the list and the packages, and GitHub's answers over HTTPS for the [build record](#build-records). The list and the packages come from the same site, so the SHA-256 in the list catches a damaged or incomplete download and a package of another build, and does not catch a site that serves a list and a package made to match. The build record does. The installer relies on one rule of GitHub's: it stores an attestation for a repository only from someone with permission to write to that repository. Someone who controls the site, the domain or its DNS, and not the repository, therefore cannot make the installer install a file of their own.

The build record leaves two things open:

- The site decides which attested packages the installer sees. Someone who controls it can keep serving an earlier beta set, or put packages of two builds of `main` in one list. Each package is still one that the repository built, holds the mod and version the list names, and is installed only in a set that meets its requirements.
- The installer does not check an attestation's signature, or which run, commit or branch it names. Anyone who can run a workflow in the repository with permission to attest, which is anyone who can push a branch to it, can add an attestation for any file. So a beta depends on the repository and on GitHub, as a release does: to have the installer install a file of their own, someone needs control of the site and permission to write to the repository.

Betas are builds of `main` that nobody tested, and they are off until the player turns them on.

## In the game

- The installer hooks `MenuLayer::init` and nothing else. The hook calls the original first and returns what it returned.
- The hook adds a button to `bottom-menu`. Geode's loader gives the main menu that ID itself, without the Node IDs mod: its own hook on `MenuLayer::init` calls `NodeIDs::provideFor` right after the game's function (`loader/src/hooks/MenuLayer.cpp`), and the provider in `loader/src/ids/MenuLayer.cpp` names the menu and gives it its layout. That is the menu Geode puts its own button in. The loader's hook has the priority `GEODE_ID_PRIORITY`, which runs what follows the game's function before the same part of a hook with the default priority, such as the installer's. This was read in the loader's source, SDK 6.1.0. Without the menu, the hook logs a warning and adds no button.
- The first time the main menu appears, and with **Check for updates when the game starts** on, the hook starts a check.
- A timer on the menu layer brings the startup offers up once the check has an answer and the menu's scene is the scene on screen. A layer's timer runs only while the layer is on screen, so nothing appears in a level or on another page.
- The list and the list of a mod's versions open from the main menu only. Each looks at the session every tenth of a second. It builds its rows again when the session's revision has changed, and the list rewrites only the downloading mod's line when the percentage has, so that a click on a button is not lost to a rebuild. A button calls the installer and never rebuilds its list itself, so a button can be pressed once more before its list has redrawn without it. A press that asks for a set while one runs does nothing. The list of versions closes when a set starts.
- A change of **Install betas** makes a check and shows nothing. The list has the new offers at once, and the main menu asks about them at the next start.
- Geode delivers a request's answer on the main thread (`async::TaskHolder`). The download's progress is read from the request when the list redraws.
- The installer object is never destroyed, so that no request is torn down while the game exits.

## Limits

- Like every mod with hooks, the installer is built for one Geometry Dash version. After a game update, the installer made for it is installed by hand.
- The installer cannot be on the Geode index. Rule `reject-runtime-code` of the index's [guidelines](https://docs.geode-sdk.org/mods/guidelines) refuses a mod that installs other mods from outside the index.
- An answer has no limit on its size. Geode's requests hold a whole answer in memory, a package included, and take whatever the server sends until the request's time is up (`loader/src/utils/web.cpp`, SDK 6.1.0): 30 seconds for a list or a build record, and 300 for a package. GitHub or the beta site, or someone who controls one of them, can therefore make the game run out of memory, and cannot make the installer install anything that way. The installer cannot set a limit itself: it sees an answer's size only as the bytes that arrived, before Geode unpacks a compressed answer.
- A package is checked and written on the main thread when its download ends. A player who starts a set and enters a level before it ends can see a short pause there.
- The installer does not disable or remove mods. Geode does, and the list links to Geode's page for each mod.
- A package that is uninstalled in Geode after the installer updated it, in the same run of the game, still shows as installed in the list until the game restarts.
- The installer cannot tell a mod that the player uninstalled from one whose package was deleted some other way. After the mods folder is emptied while the game's saved data stays, such as when the game is installed again, the mods that were in it count as removed, and are installed from the list.
- The planner takes the newest version of a mod that meets a requirement, and does not try an earlier one when what that version requires in turn is not published. The release job refuses a release whose requirement the newest release of the required mod does not meet, and the mods of a beta set require each other, so published versions do not get there.
- When a mod goes back, the planner takes each mod that has to follow to its newest earlier version that works with it, and does not take that choice back when a mod further along then has no version to follow to. This can happen only once a mod has a new major version: with Engram back at v1.0.0 from a beta and no release of the lab that works with Engram v1, **Go back** for the installer or Engram says to uninstall the lab first, although a set with Engram v0.2.0 exists. **Go back** in the lab's own row finds that set.
- A version earlier than a declined one of its kind is not brought up by itself either. So after **Not now** to a release, the main menu does not ask about a set that takes that mod back to an earlier release, as the way back with **Install betas** off can. The list offers it.
- The installer does not repair a requirement that is broken already, such as after a package was replaced by hand. Geode reports it, and the list offers the versions that fix it when they are published.
- A game that ends while a set is being put in place, between two packages, leaves part of the set. Geode loads what is there, because of the order the packages are put in place, and the installer offers the rest at the next start. The order cannot help a set that moves a mod to another major version, which the earlier versions of the mods that require it do not load with.
- A beta cannot be installed while GitHub does not answer the question about its build record, such as while it limits requests from the network. The set fails with the reason, and **Try again** asks again.
- The beta site holds only the newest set, and GitHub Pages can serve an address for some minutes after the site was replaced. A list that is read just before a push to `main` is published can name packages that are gone: the downloads fail, and **Check again** reads the new list.
