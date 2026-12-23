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
| `core/include/engram/` | The core's public headers. |
| `core/src/` | The core: log, anchors, analysis, scheduler, importers, export, recorder, prefs, speed monitor, text. |
| `core/tests/` | The core's tests ([doctest](https://github.com/doctest/doctest)). |
| `src/hooks/` | The hooks into `PlayLayer`, `PauseLayer` and `LevelInfoLayer`. |
| `src/ui/` | The panel and the button that opens it. |
| `src/` | The glue between the game and the core: the tracker, level keys, settings, storage and the history import. |
| `mod.json` | The mod's metadata and settings. |
| `about.md`, `changelog.md` | The texts Geode shows for the mod. |
| `CMakeLists.txt` | Builds the core always, the tests on a native configure, and the mod when the Geode SDK and a Windows target are present. |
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

- On Windows: `geode build`.
- On Linux, cross-compiling: `geode build -p windows`.

Both write `thelunchtrae.engram.geode` into the build directory. On Windows the Geode CLI also installs it into the game.

### CI

[`.github/workflows/build.yml`](../../.github/workflows/build.yml) runs both gates on every pull request: the core tests with sanitizers, and a Windows build of the mod that uploads the package as an artifact. The Windows build uses the bindings commit pinned in the workflow, the one the hooks and member names were checked against.

The game runs in neither CI nor a Linux container, so nothing automated exercises the hooks or the UI. A change to either adds what a person must verify to [In-game checks](in-game-checks.md).

## Distribution

Engram is not on the Geode index. It is installed from a package file: a local build, or the artifact of a CI run.
