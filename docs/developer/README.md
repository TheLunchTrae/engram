# Engram developer guide

The repository is a workspace of Geode mods, each in its own directory under `mods/`: Engram, Engram Lab, and the installer that installs and updates them. Every mod has two layers: a core library that does every calculation, and a thin layer of hooks and UI over it.

## Pages

- [Architecture](architecture.md): Engram's two layers, its hooks, how anchors, statistics, mastery, schedules, click statistics and cues are computed, and the interface for other mods.
- [Formats](formats.md): the attempt log, the click log, the opt-in file, the lab timings file with its cue tags, the export schema, and the history formats the importers read.
- [The lab](lab.md): how a run is recorded and replayed, how sweeps find a click's window, when the lab may play an input back, and how it compares a section's click patterns.
- [The installer](installer.md): the catalog, the releases it reads, and how a package is checked and installed.
- [In-game checks](in-game-checks.md): what a person verifies in the game on Windows.
- [Prior art](prior-art.md): related mods, their licenses, and what Engram took from each.
- [Checkpoint mod API](checkpoint-mod-api.md): what Practice Checkpoint Permanence would need to expose for Engram to switch anchors by itself.

## Layout

| Path | Contents |
| --- | --- |
| `CMakeLists.txt` | The workspace. It pins the libraries the cores share, adds the Geode SDK once, and adds each mod in `mods/`. It builds the cores always, the tests on a native configure, and the mods when the Geode SDK and a Windows target are present. |
| `CMakePresets.json` | The native core builds. |
| `mods/<mod>/` | One mod: its `CMakeLists.txt`, its `mod.json` with the metadata and settings, and `about.md` and `changelog.md`, the texts Geode shows for it. |
| `mods/<mod>/core/` | The mod's core: public headers in `include/`, sources in `src/`, and tests in `tests/` ([doctest](https://github.com/doctest/doctest)). |
| `mods/<mod>/src/` | The mod layer: hooks and UI. |
| `mods/engram/core/src/` | Engram's core: log, click log, anchors, analysis, click patterns, cues, scheduler, importers, export, recorder, prefs, speed monitor, text. |
| `mods/engram/api/` | The header other mods include to call Engram. The lab uses it. |
| `mods/engram/src/hooks/` | The hooks into `PlayLayer`, `GJBaseGameLayer`, `PauseLayer` and `LevelInfoLayer`. |
| `mods/engram/src/ui/` | The panel and the button that opens it. |
| `mods/engram/src/` | The glue between the game and the core: the tracker, the cue helper, the interface for other mods, level keys, settings, storage and the history import. |
| `mods/lab/core/src/` | The lab's core: the recording, the plan of a replay, the sweep, the session, the comparison of click patterns, text. |
| `mods/lab/src/` | The hooks into `PlayLayer`, `GJBaseGameLayer` and `PauseLayer`, the indicator, the panel and the key. |
| `mods/installer/core/src/` | The installer's core: versions, the catalog, the list of releases, the session, text. |
| `mods/installer/src/` | The hook into `MenuLayer`, the list, and the downloading and installing. |

### Add a mod

1. Create `mods/<name>/` with a `CMakeLists.txt`, a `mod.json`, an `about.md` and a `changelog.md`. `<name>` is lowercase letters, digits and hyphens: it is also the start of the mod's release tags.
2. Add the directory to the root `CMakeLists.txt`, after any mod of this repository that it depends on: a mod configured earlier counts as a dependency that this build provides.
3. Add the mod to the installer's catalog in `mods/installer/core/src/catalog.cpp`. A core test fails until it is there.
4. Add `<name>` to the `mod` options in [`build.yml`](../../.github/workflows/build.yml), so that it can be released.

One SDK builds every mod, so every `mod.json` names the same Geode and Geometry Dash versions.

## Build and test

A change is done when the core tests pass and the mods build to `.geode` packages.

### Core tests

The cores need a C++20 compiler and the CMake version that `CMakeLists.txt` names. CMake downloads nlohmann/json and doctest at configure time.

```sh
cmake --preset core
cmake --build --preset core
ctest --preset core
```

The `core-sanitize` preset adds AddressSanitizer and UndefinedBehaviorSanitizer and needs GCC or Clang on Linux.

### The mods

The mods need the [Geode SDK and CLI](https://docs.geode-sdk.org/getting-started/) for Geode 6.1.0, and C++23.

Run these in the repository root:

- On Windows: `geode build`.
- On Linux, cross-compiling: `geode build -p windows`.

Both build every mod and write each package into `mods/<mod>/` under the build directory: `thelunchtrae.engram.geode`, `thelunchtrae.engram-lab.geode` and `thelunchtrae.engram-installer.geode`. On Windows the Geode CLI also installs them into the game.

### CI

Two workflows run on every pull request and every push to `main`, one for each gate. [`tests.yml`](../../.github/workflows/tests.yml) runs the core tests with sanitizers. [`build.yml`](../../.github/workflows/build.yml) builds the mods for Windows and uploads their packages as one artifact; it also runs by hand, to make a test build or a release. The Windows build uses the bindings commit pinned in the workflow, the one the hooks and member names were checked against.

The game runs in neither CI nor a Linux container, so nothing automated exercises the hooks or the UI. A change to either adds what a person must verify to [In-game checks](in-game-checks.md).

## Distribution

No mod here is on the Geode index. Each is installed from its package file: the one attached to a [release](https://github.com/TheLunchTrae/engram/releases), the artifact of a CI run, or a local build. A player installs the installer by hand, and [the installer](installer.md) installs the rest from the releases.

Each mod is released by itself and has its own tags, the mod's directory name and its version: `engram-v0.1.0`, `installer-v0.1.0`. A release holds one mod's package.

### Make a test build

Run the `Build` workflow by hand on any branch: on GitHub, select **Actions** > **Build** > **Run workflow**, or use `gh workflow run build.yml --ref <branch>`. The run's `geode-build-win` artifact holds every mod's package, whichever mod is chosen. Nothing is tagged or published.

### Release a version of a mod

1. In a pull request, set `version` in the mod's `mod.json` and add a section for it at the top of the mod's `changelog.md`, under a heading that is `# ` and the version exactly as `mod.json` has it. Merge the pull request.
2. Check that the `Tests` run that the merge started on `main` passed. The `Build` workflow does not run the core tests.
3. Make a test build on `main`, install it, and make the [in-game checks](in-game-checks.md) with it. CI cannot make them.
4. Run the `Build` workflow on `main` the same way, with the mod chosen under **Mod to release** and **Tag this commit with the mod's version and publish a release** selected, or use `gh workflow run build.yml --ref main -f mod=<mod> -f release=true`.

The run takes the commit at the tip of `main`, so check first that it is still the one tested. It builds the packages again, tags the commit `<mod>-<version>`, and publishes a GitHub release named for the mod, with the mod's package and the version's changelog section. A version with a hyphen, such as `v0.2.0-beta.1`, is published as a prerelease.

The repository's latest release is always the newest full release of the installer: it is the package a player downloads by hand, and the link in the README leads to it. A release of any other mod is never marked as the latest.

The installer finds a mod's releases by their tags and by the name of the package, both of which the workflow takes from the mod's directory and `mod.json`. [The installer](installer.md#releases) lists what it needs of a release.

The `Release` job tags and publishes nothing in these cases:

- The run is not on `main`.
- `mods/` has no mod by the name given.
- The version is not `v` and three numbers with at most a suffix that Geode reads: `-alpha`, `-beta`, `-prerelease` or `-pr`, each with an optional number as in `-beta.1`.
- The build has no package for the mod.
- The mod's tag for the version exists already.
- The mod's `changelog.md` has no text for the version.

When a job fails for a reason outside the repository, such as a download that did not finish, re-run the failed jobs. If a workflow file on `main` has changed since the run started, start a new run instead: GitHub refuses the release of the older commit.
