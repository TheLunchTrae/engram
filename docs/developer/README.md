# Engram developer guide

Engram is a Geode mod in two layers: a core library that does every calculation, and a thin layer of hooks and UI over it.

## Pages

- [Architecture](architecture.md): the two layers, the hooks, and how anchors, statistics, mastery and schedules are computed.
- [Formats](formats.md): the attempt log, the opt-in file, the export schema, and the history formats the importers read.
- [In-game checks](in-game-checks.md): what a person verifies in the game on Windows.
- [Prior art](prior-art.md): related mods, their licenses, and what Engram took from each.
- [Checkpoint mod API](checkpoint-mod-api.md): what Practice Checkpoint Permanence would need to expose for Engram to switch anchors by itself.

## Layout

| Path | Contents |
| --- | --- |
| `mods/engram/core/include/engram/` | The core's public headers. |
| `mods/engram/core/src/` | The core: log, anchors, analysis, scheduler, importers, export, recorder, prefs, speed monitor, text. |
| `mods/engram/core/tests/` | The core's tests ([doctest](https://github.com/doctest/doctest)). |
| `mods/engram/src/hooks/` | The hooks into `PlayLayer`, `PauseLayer` and `LevelInfoLayer`. |
| `mods/engram/src/ui/` | The panel and the button that opens it. |
| `mods/engram/src/` | The glue between the game and the core: the tracker, level keys, settings, storage and the history import. |
| `mods/engram/mod.json` | The mod's metadata and settings. |
| `mods/engram/about.md`, `mods/engram/changelog.md` | The texts Geode shows for the mod. |
| `mods/engram/CMakeLists.txt` | The mod's targets: its core, the core's tests, and the mod itself. |
| `CMakeLists.txt` | The workspace. It adds each mod in `mods/`, and builds the cores always, the tests on a native configure, and the mods when the Geode SDK and a Windows target are present. |
| `CMakePresets.json` | The native core builds. |

## Build and test

A change is done when the core tests pass and the mod builds to a `.geode` package.

### Core tests

The core needs a C++20 compiler and the CMake version that `CMakeLists.txt` names. CMake downloads nlohmann/json and doctest at configure time.

```sh
cmake --preset core
cmake --build --preset core
ctest --preset core
```

The `core-sanitize` preset adds AddressSanitizer and UndefinedBehaviorSanitizer and needs GCC or Clang on Linux.

### The mod

The mod needs the [Geode SDK and CLI](https://docs.geode-sdk.org/getting-started/) for Geode 6.1.0, and C++23.

Run these in the repository root:

- On Windows: `geode build`.
- On Linux, cross-compiling: `geode build -p windows`.

Both write `thelunchtrae.engram.geode` into `mods/engram/` under the build directory. On Windows the Geode CLI also installs it into the game.

### CI

Two workflows run on every pull request and every push to `main`, one for each gate. [`tests.yml`](../../.github/workflows/tests.yml) runs the core tests with sanitizers. [`build.yml`](../../.github/workflows/build.yml) builds the mod for Windows and uploads the package as an artifact; it also runs by hand, to make a test build or a release. The Windows build uses the bindings commit pinned in the workflow, the one the hooks and member names were checked against.

The game runs in neither CI nor a Linux container, so nothing automated exercises the hooks or the UI. A change to either adds what a person must verify to [In-game checks](in-game-checks.md).

## Distribution

Engram is not on the Geode index. It is installed from a package file: the one attached to a [release](https://github.com/TheLunchTrae/engram/releases), the artifact of a CI run, or a local build.

### Make a test build

Run the `Build` workflow by hand on any branch: on GitHub, select **Actions** > **Build** > **Run workflow**, or use `gh workflow run build.yml --ref <branch>`. The run's `geode-build-win` artifact holds the package. Nothing is tagged or published.

### Release a version

1. In a pull request, set `version` in `mods/engram/mod.json` and add a section for it at the top of `mods/engram/changelog.md`, under a heading that is `# ` and the version exactly as `mod.json` has it. Merge the pull request.
2. Check that the `Tests` run that the merge started on `main` passed. The `Build` workflow does not run the core tests.
3. Make a test build on `main`, install it, and make the [in-game checks](in-game-checks.md) with it. CI cannot make them.
4. Run the `Build` workflow on `main` the same way, with **Tag this commit with the version in mod.json and publish a release** selected, or use `gh workflow run build.yml --ref main -f release=true`.

The run takes the commit at the tip of `main`, so check first that it is still the one tested. It builds the package again, tags the commit with the version, and publishes a GitHub release with the package and the version's changelog section. A version with a hyphen, such as `v0.2.0-beta.1`, is published as a prerelease, which the latest-release link skips.

The `Release` job tags and publishes nothing when the run is not on `main`, when the version is not `v` and three numbers with at most a suffix that Geode reads (`-alpha`, `-beta`, `-prerelease` or `-pr`, each with an optional number as in `-beta.1`), when its tag exists already, or when `changelog.md` has no text for it. When a job fails for a reason outside the repository, such as a download that did not finish, re-run the failed jobs. If a workflow file on `main` has changed since the run started, start a new run instead: GitHub refuses the release of the older commit.
