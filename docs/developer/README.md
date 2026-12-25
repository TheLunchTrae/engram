# Engram developer guide

The repository is a workspace of Geode mods, each in its own directory under `mods/`: Engram, Engram Lab, and the installer that installs them and keeps their versions together. Every mod has two layers: a core library that does every calculation, and a thin layer of hooks and UI over it.

The [user guide](../user/index.md) explains the mods in the player's terms. It is published at <https://engram.traejks.dev>.

## Pages

- [Architecture](architecture.md): Engram's two layers, its hooks, how anchors, statistics, mastery, schedules, click statistics and cues are computed, and the interface for other mods.
- [Formats](formats.md): the attempt log, the click log, the opt-in file, the lab timings file with its cue tags, the export schema, and the history formats the importers read.
- [The lab](lab.md): how a run is recorded and replayed, how sweeps find a click's window, when the lab may play an input back, how it replays an input inside a step with Click Between Frames, and how it compares a section's click patterns.
- [The installer](installer.md): the catalog, why Engram requires it, the releases and betas it reads, how it works out a set of versions, and how a set is checked and installed.
- [In-game checks](in-game-checks.md): what a person verifies in the game, on Windows and on a Mac.
- [Prior art](prior-art.md): related mods, their licenses, and what Engram took from each.
- [Checkpoint mod API](checkpoint-mod-api.md): what Practice Checkpoint Permanence would need to expose for Engram to switch anchors by itself.

## Layout

| Path | Contents |
| --- | --- |
| `CMakeLists.txt` | The workspace. It pins the libraries the cores share, adds the Geode SDK once, and adds each mod in `mods/`. It builds the cores always, and the mods when the Geode SDK and a Windows or macOS target are present. The tests are built when the mods are not, and `-DENGRAM_BUILD_TESTS=ON` builds them beside the mods. It sets the oldest macOS a build runs on. |
| `CMakePresets.json` | The native core builds. |
| `mods/<mod>/` | One mod: its `CMakeLists.txt`, its `mod.json` with the metadata and settings, and `about.md` and `changelog.md`, the texts Geode shows for it. |
| `mods/<mod>/core/` | The mod's core: public headers in `include/`, sources in `src/`, and tests in `tests/` ([doctest](https://github.com/doctest/doctest)). |
| `mods/<mod>/src/` | The mod layer: hooks and UI. |
| `mods/engram/core/src/` | Engram's core: log, click log, anchors, analysis, click patterns, cues, scheduler, importers, export, recorder, prefs, speed monitor, text. |
| `mods/engram/api/` | The header other mods include to call Engram. The lab uses it. |
| `mods/engram/src/hooks/` | The hooks into `PlayLayer`, `GJBaseGameLayer`, `PauseLayer`, `UILayer` and `LevelInfoLayer`. |
| `mods/engram/src/ui/` | The panel and the button that opens it. |
| `mods/engram/src/` | The glue between the game and the core: the tracker, the cue helper, the interface for other mods, level keys, settings, storage and the history import. |
| `mods/lab/core/src/` | The lab's core: the recording, the plan of a replay, the sweep, the session, the comparison of click patterns, text. |
| `mods/lab/src/` | The hooks into `PlayLayer`, `GJBaseGameLayer`, `RandTriggerGameObject`, `PlayerObject`, `PauseLayer` and `UILayer`, the indicator, the panel and the key. |
| `mods/installer/core/src/` | The installer's core: versions and requirements, the catalog, the lists of releases and betas, the planning of a set, the session, text. |
| `mods/installer/src/` | The hook into `MenuLayer`, the list, the list of a mod's versions, and the downloading and installing. |
| `docs/user/` | The user guide: one Markdown page for each topic, and in `javascripts/` the script that lists the beta builds. It is the only copy, and the site is built from it. |
| `docs/zensical.toml` | The site's configuration: its navigation, its theme and its address. |
| `docs/requirements.in`, `docs/requirements.txt` | The version of Zensical that builds the site, and that version with everything it needs, each with its SHA-256. |
| `docs/developer/` | These pages. |
| `.github/scripts/` | What the `Build` workflow runs to stamp beta versions, to merge each mod's builds into one package, to check the built user guide's navigation and links, and to add the beta set to the site. |

### Add a mod

1. Create `mods/<name>/` with a `CMakeLists.txt`, a `mod.json`, an `about.md` with the [license notices](#license-notices), and a `changelog.md`. `<name>` is lowercase letters, digits and hyphens: it is also the start of the mod's release tags.
2. In its `mod.json`, give it a version without a suffix, and list the mods of this repository that it needs under `dependencies` in the short form, `"<ID>": ">=<version>"`. A mod that needs Engram gets the installer through it. Core tests read both. Under `gd`, name the game version for `win` and for `mac`: the build for a platform that `gd` does not name fails when it is configured.
3. Add the directory to the root `CMakeLists.txt`, after any mod of this repository that it depends on: a mod configured earlier counts as a dependency that this build provides.
4. Add the mod to the installer's catalog in `mods/installer/core/src/catalog.cpp`. A core test fails until it is there.
5. Add `<name>` to the `mod` options in [`build.yml`](../../.github/workflows/build.yml), so that it can be released.

The beta set takes in every mod in `mods/` by itself.

One SDK builds every mod, so every `mod.json` names the same Geode and Geometry Dash versions.

## Build and test

A change is done when the core tests pass and the mods build to `.geode` packages. A change to the user guide is done when [the guide builds](#the-user-guide).

### Core tests

The cores need a C++20 compiler and the CMake version that `CMakeLists.txt` names. CMake downloads nlohmann/json and doctest at configure time.

```sh
cmake --preset core
cmake --build --preset core
ctest --preset core
```

The `core-sanitize` preset adds AddressSanitizer and UndefinedBehaviorSanitizer and needs GCC or Clang on Linux.

On a Mac the cores are compiled for the oldest macOS the mods run on, like the mods. Apple's standard library then refuses what that version lacks, which a build on Linux does not show.

### The mods

The mods need the [Geode SDK and CLI](https://docs.geode-sdk.org/getting-started/) for Geode 6.1.0, and C++23.

Run these in the repository root:

- On Windows: `geode build`.
- On Linux, cross-compiling for Windows: `geode build -p windows`.

Both build every mod and write each package into `mods/<mod>/` under the build directory: `thelunchtrae.engram.geode`, `thelunchtrae.engram-lab.geode` and `thelunchtrae.engram-installer.geode`. On Windows the Geode CLI also installs them into the game.

Such a package holds the binary for Windows only. The macOS binaries are built in CI, in Geode's build image, and the packages with both platforms come from there: see [CI](#ci). `geode build` on a Mac is the same configure with Apple's toolchain, and nothing here runs it.

### The user guide

[Zensical](https://zensical.org) builds the site from the Markdown in `docs/user/`, as [`docs/zensical.toml`](../zensical.toml) says. It needs Python 3.11 or later. Run these in the repository root:

```sh
python3 -m venv .venv
.venv/bin/pip install --require-hashes --requirement docs/requirements.txt
.venv/bin/zensical build --config-file docs/zensical.toml --clean --strict
python3 .github/scripts/guide-pages.py
.venv/bin/zensical serve --config-file docs/zensical.toml
```

On Windows the programs are in `.venv\Scripts`. `build` writes the site to `docs/site/`, which Git ignores. `serve` shows the site at a local address and builds it again when a page changes. With `--strict`, the build fails on a link to a page or a heading that is not there, and on a link that leaves `docs/user/`. It checks a link only when the link is the relative path of a Markdown file or an image, or a heading of the same page, and it does not check the navigation. [`guide-pages.py`](../../.github/scripts/guide-pages.py) reads the site that `build` wrote: it fails when `nav` and the pages are not the same set, when a link of a built page, the navigation's included, leads to a file or a heading that the site does not have, and when a page or a style sheet names a file on another site for the browser to load. It reads the built pages and style sheets. It neither reads a script file nor runs a script. CI runs both.

- A page is plain Markdown, so that it reads the same on GitHub as on the site. It links to another page of the guide by the relative path of its file, and to anything else in the repository by its full address on GitHub.
- The one exception is the table of [`installer/beta-builds.md`](../user/installer/beta-builds.md), which is empty in the Markdown. On the site, [`javascripts/beta-builds.js`](../user/javascripts/beta-builds.js) fills it in from the [beta set's list](installer.md#betas) each time the page is shown. The theme shows a page without loading it when the reader comes from another page, so the script fills the table in whenever the theme's `document$` gives it a page. It finds the table by the id of the heading above it, and `guide-pages.py` fails when no page has that id. A local build has no list, and the page says that the list could not be read.
- A page of the guide asks no other site for anything: the script above asks the site itself. A page therefore has no image or other file from another site, and none of what the theme's script loads from another site: a Mermaid diagram, an image that opens in a lightbox, or a code block that runs in the page.
- A new page is added to `nav` in `docs/zensical.toml`. Zensical builds a page that `nav` leaves out, and a `nav` that names a page that is not there, without a warning.
- The site's addresses `beta.json` and `beta/` belong to the [beta set](installer.md#betas), so `docs/user/` has no `beta.md`, `beta.json` or `beta/` of its own. `beta-site.sh` refuses a site that has either address.
- `docs/requirements.in` names the version of Zensical. To change it, edit that file and run `uv pip compile --universal --generate-hashes --python-version 3.11 requirements.in -o requirements.txt` in `docs/`, which writes `docs/requirements.txt`.

### CI

Two workflows run on every pull request and every push to `main`, one for each gate. [`tests.yml`](../../.github/workflows/tests.yml) runs the core tests: on Linux with sanitizers, and on macOS with Apple's compiler and standard library. [`build.yml`](../../.github/workflows/build.yml) builds the mods for Windows, for macOS on Apple Silicon and for macOS on Intel, and uploads one package for each mod in the `packages` artifact; it also runs by hand, to make a test build or a release. Every build uses the bindings commit pinned in the workflow, the one the hooks and member names were checked against.

A package is one file for every platform. It holds `<mod ID>.dll` for Windows and `<mod ID>.dylib` for macOS, with the code for Apple Silicon and for Intel in the one file, and Geode loads the binary named for its platform. [`merge-packages.sh`](../../.github/scripts/merge-packages.sh) makes it from the three builds, and refuses builds whose packages differ in anything but the binary. Betas and releases are made from these packages only.

Every run of `build.yml` but a release stamps the mods with [versions of their own](installer.md#beta-versions) before it builds, betas on a push to `main` and alphas in every other run. It then builds the user guide with `--strict`, adds the beta set from the packages to the guide's site, and checks the set's list with the installer's own reader. A pull request therefore tests what a push to `main` publishes. Only a push to `main` attests and publishes it: see [The site](#the-site).

The game runs in neither CI nor a Linux container, so nothing automated exercises the hooks or the UI. A change to either adds what a person must verify to [In-game checks](in-game-checks.md).

## Distribution

No mod here is on the Geode index. A player installs the installer by hand, from its package in the [latest release](https://github.com/TheLunchTrae/engram/releases/latest), and [the installer](installer.md) installs the rest: from the releases, or from the beta site when the player turns betas on. Engram requires the installer, so a package of Engram or the lab that is put in the mods folder by hand loads only next to it.

Each mod is released by itself and has its own tags, the mod's directory name and its version: `engram-v0.1.0`, `installer-v0.1.0`. A release holds one mod's package. A release has a version without a suffix. Versions with one are betas.

### License notices

The licenses of the code that is compiled into a mod ask for their notices in every copy, and a player gets a package, not the repository. So the notices are in two places, which change together:

- The **Licenses** section of the mod's `about.md` has the copyright line and the license text of everything that this mod's binary contains and that asks for it. The Geode CLI puts `about.md` in the package, and Geode shows it on the mod's page. A core test holds that each mod has the notices of the libraries that every mod contains.
- [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md) has the same for the whole repository, and says what each work is used for.

Geode's SDK links libraries of its own into every mod: its `entry.cpp`, which is compiled into each, calls arc, and arc uses asp and nontype_functional. This was read in SDK 6.1.0, in `CMakeLists.txt` and `entry.cpp`. Read both again before raising the Geode version. The user guide's site has its own notices in [`reference/licenses.md`](../user/reference/licenses.md), which come from the packages in `docs/requirements.txt`.

### The site

Every push to `main` publishes the site on GitHub Pages, at the address in [The installer](installer.md#betas). The site holds the user guide and, as the beta set, the mods built from that commit. Publishing needs no step by hand, makes no release and no tag, and replaces the site before it.

- A deployment to GitHub Pages replaces the whole site. The guide and the beta set are therefore one artifact and one deployment, and no other workflow deploys to Pages: one that published the guide by itself would remove the beta set.
- The three `Mods for` jobs stamp the beta versions and build, one for each platform, and `Packages` merges what they built. `User guide` builds the guide and checks the built site. `Site` adds the beta set to the guide's directory and checks its list. `Build records` attests the packages that `Packages` made, which gives each the [build record](installer.md#build-records) the installer asks GitHub for, and is the only job with permission to attest. `Publish the site` is the only job with permission to write to GitHub Pages. Both run only for a push to `main`, and a site is published only after every package in its list has a build record.
- `User guide` installs Zensical from `docs/requirements.txt`, which pins every package with its SHA-256, and is the only job in which that code runs. Every job of a run can replace the run's artifacts, so the workflow keeps that code from supplying a package. The job starts after `Packages` has merged the builds, and `cache-mode: none` keeps it from saving a cache that a later build would restore. `Site` downloads the packages by the ID of the artifact that `Packages` uploaded, which a replacement does not have. `Build records` attests the SHA-256s that `Packages` passed on as an output of the job, never those of the files on the site, so a package that was replaced on the way has no build record and stops the run. `Packages` reads the platforms' builds by name, so re-run it only together with the jobs that make them, never by itself.
- A guide that does not build fails the run, and the run publishes nothing, the beta set included. A pull request's run builds the guide the same way, so the failure shows before the merge.
- Only the newest commit of `main` is published. `Publish the site` asks GitHub for the tip of `main` right before it publishes. A run that a later push overtook, or a job that is run again later, publishes nothing, so an older site never replaces a newer one.
- Publishing needs settings of the repository on GitHub, which no file here sets: Pages with GitHub Actions as the source and the custom domain, a `github-pages` environment that lets `main` deploy, and Actions settings that allow the actions the workflow uses, `actions/attest` among them.
- To change the site's address, change the domain in the Pages settings, `kBetaSite` in the installer's core, `site_url` in `docs/zensical.toml`, and the address in the text a player reads: the README, the mods' `mod.json` and `about.md`, and the docs. Installers that are out already keep asking the old address.

### Make a test build

Run the `Build` workflow by hand on any branch: on GitHub, select **Actions** > **Build** > **Run workflow**, or use `gh workflow run build.yml --ref <branch>`. The run's `packages` artifact holds every mod's package, for Windows and macOS, whichever mod is chosen. The `geode-build-` artifacts beside it are the single platforms' builds, which `Packages` merges. Nothing is tagged or published. The packages have alpha versions and require each other at those versions, so install the ones you test together, the installer's included. An alpha comes before every beta with the same three numbers, so with **Install betas** on, the installer offers the betas of `main` in place of a test build. The build of a branch that raises a mod's version stays ahead of them until the branch is merged.

### Release a version of a mod

1. In a pull request, set `version` in the mod's `mod.json` and add a section for it at the top of the mod's `changelog.md`, under a heading that is `# ` and the version exactly as `mod.json` has it. When the version needs something new of another mod here, raise the requirement on that mod under `dependencies` too. Merge the pull request.
2. Check that the `Tests` run that the merge started on `main` passed. The `Build` workflow does not run the core tests.
3. Make a test build on `main`, install it, and make the [in-game checks](in-game-checks.md) with it. CI cannot make them, and a pass on one platform does not cover the other.
4. Run the `Build` workflow on `main` the same way, with the mod chosen under **Mod to release** and **Tag this commit with the mod's version and publish a release** selected, or use `gh workflow run build.yml --ref main -f mod=<mod> -f release=true`.

The run takes the commit at the tip of `main`, so check first that it is still the one tested. It builds the packages again at the versions in the repository, tags the commit `<mod>-<version>`, and publishes a GitHub release named for the mod, with the mod's package and the version's changelog section. Under that text it writes what the package requires of the other mods here, read from the package's own `mod.json`.

Release a mod after the mods it requires: the installer first, then Engram, then the lab. Start each run only after the one before it has finished: GitHub keeps one manual run on `main` waiting behind the one that is running, and a third cancels the one that waits. The installer installs a mod only together with releases of what it requires, so the job refuses a release whose requirement no release meets.

The repository's latest release is always the installer's release with the highest version: it is the package a player downloads by hand, and the link in the README leads to it. A release of any other mod, or of an installer version below one that is released already, is never marked as the latest.

The installer finds a mod's releases by their tags and by the name of the package, both of which the workflow takes from the mod's directory and `mod.json`. [The installer](installer.md#releases) lists what it needs of a release.

After a release, the mod's betas are stamped with the patch after it, so they sort above the release without a change to `mod.json`.

The `Release` job tags and publishes nothing in these cases:

- The run is not on `main`.
- `mods/` has no mod by the name given.
- The version is not `v` and three numbers, such as `v1.2.3`.
- The build has no package for the mod.
- The mod's tag for the version exists already.
- The mod's `changelog.md` has no text for the version.
- The package requires another mod here in a form other than `>=` and such a version, or `*`.
- The package requires a version of another mod here that the newest release of that mod does not meet.

When a job fails for a reason outside the repository, such as a download that did not finish, re-run the failed jobs. GitHub keeps the artifact that holds the site for one day, so to publish the site after that, re-run all jobs. If a workflow file on `main` has changed since the run started, start a new run instead: GitHub refuses the release of the older commit.
