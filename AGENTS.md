# Agent Guide

Engram is a Geode mod for Geometry Dash: a practice trainer, loosely inspired by [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) and more dynamic. It needs no start positions, because it works out a level's sections from where the player starts attempts, and it helps the player identify the clicks and sections that give trouble. The repository is a workspace of mods, each in `mods/`: Engram, Engram Lab, which replays the player's practice runs to find how much room a click has and compares the click patterns of a section, and the installer that installs the mods here and keeps their versions together.

Read `CONTEXT.md` first. Then read the docs that own the change before changing architecture or domain language.

## Project

`README.md` stays minimal, and agent context goes in this file. Docs live in `docs/`, in two sets for two readers: `docs/user/` explains the mod in the player's terms with no implementation detail, and `docs/developer/` explains how it works and why. A change that affects both updates both. `docs/user/` is the only copy of the user guide and the source of the site at `https://engram.traejks.dev`.

- [`docs/user/index.md`](docs/user/index.md): the user guide's home page. The guide has a page for each topic in the folders beside it, and [`docs/zensical.toml`](docs/zensical.toml) holds its navigation.
- [`docs/developer/README.md`](docs/developer/README.md): repository layout, adding a mod, building, testing and releasing.
- [`docs/developer/architecture.md`](docs/developer/architecture.md): the core and mod layers, the hooks, how anchors, statistics and schedules are computed, and when Engram sets the game's random seed.
- [`docs/developer/formats.md`](docs/developer/formats.md): the files Engram writes and the history formats it reads.
- [`docs/developer/lab.md`](docs/developer/lab.md): the lab's recording, replays and sweeps, when it may play an input back, how it replays an input inside a step with Click Between Frames, and how it compares click patterns.
- [`docs/developer/installer.md`](docs/developer/installer.md): the installer's catalog, why Engram requires it, the releases and betas it reads, how it works out a set of versions, and how it checks and installs one.
- [`docs/developer/in-game-checks.md`](docs/developer/in-game-checks.md): what a person checks in the game, on Windows and on a Mac.
- [`docs/developer/prior-art.md`](docs/developer/prior-art.md): related mods, their licenses, and what may be reused.
- [`docs/developer/checkpoint-mod-api.md`](docs/developer/checkpoint-mod-api.md): the upstream API that automatic anchor switching needs.

## Constraints

These hold for every change.

- No mod here changes the player's own inputs, physics, speed or hitboxes. A hook calls the original with the arguments it received and returns what the original returned. The one exception is the lab's playback of an input inside a step: to apply it, the lab updates the players in the parts of that step, as Click Between Frames does for an input of the player's.
- The one thing of the game's state that a mod here writes is the seed: the state of the generator that a level's random triggers draw from. Only Engram writes it, in one function of its mod layer, and only in practice mode on a tracked level. It writes the seed that the player's seed option or the lab's replays ask for as an attempt starts, and by default it writes nothing. After a fixed seed it writes a new random one: for the next attempt that is not on a fixed seed, and when practice mode or the level is left or tracking is turned off, so that no fixed seed is left for an attempt that is not its to set. Outside practice mode no mod here reads or writes that state. The lab asks Engram for a seed through `mods/engram/api/`, holds the recorded run's seed while it replays, and neither the lab nor the installer writes the state. While it is armed in practice mode the lab reads the state where the level draws from it.
- The only inputs a mod here makes are the lab's playback. The lab plays inputs back only while it is armed in practice mode, it checks practice mode on every step at the point where it applies an input, and it never holds back or changes an input of the player's. It is disarmed until the player arms it, and again on leaving the level or practice mode. Engram and the installer contain no input playback.
- Click Between Frames is optional. The lab's hooks for it are on only while it is loaded, and no mod here requires it. The lab splits no step that Click Between Frames is splitting.
- While it plays back, the lab restarts the level between replays and pauses it when it is done or stops by itself, not when the player takes over or restarts the level, or when the level ends, and starting a sweep from its panel resumes the game. No other mod here restarts, pauses or resumes a level.
- Every attempt in which the lab played an input back is a playback attempt. Engram counts it toward no anchor and no statistic.
- The lab compares and measures one case at a time. A replay in which the level picked something else than in the recorded run is untrusted, a timing found on one case carries that case, and no comparison and no cue reads the timings of another case than its statistics are of.
- Outside practice mode, which includes normal mode and a start position without practice mode, no mod here draws anything during play or on the end screen, plays a sound, or answers a key. Engram logs, and only on a tracked level; its cue helper and the lab do not exist there. The pause menu has Engram's button, which opens its panel, and nothing of the lab.
- In practice mode the in-level nodes are Engram's practice-mode label, the cue helper's marker lines, and the lab's indicator, which is on screen exactly while the lab is armed. The only sound is the cue helper's tick, the only key the lab's, and the pause menu also has the lab's button. The lab reports a failure to arm, or to hand its timings to Engram, with a Geode notification. Click statistics show in the panel, never during play.
- A level with tracking off is not logged, and tracking is off until the player turns it on.
- Each mod has a `core/` with no Geode or Cocos types and a `src/` that holds hooks and UI and stays thin: logic that can be tested goes in the core. Engram's anchor clustering, statistics, mastery, scheduling, click statistics, cue planning, seed options and saved cases, importers and export live in `mods/engram/core/`. The lab's recording, replay planning, sweeps, session and pattern comparison live in `mods/lab/core/`. The installer's versions, requirements, catalog, reading of releases and betas, planning of sets and decisions live in `mods/installer/core/`.
- The lab reaches Engram only through `mods/engram/api/`. The two pass core types by value, so a change to that interface or to a type it passes raises `engram::api::kVersion`.
- Nothing throws into the game's call stack. The core returns results instead of throwing on bad input, and the mod layer catches at the boundary.
- Practice Checkpoint Permanence is GPL-3.0, and Death Tracker, gd-click-trainer, SYNC and Frameing have no license: read them, copy nothing. Blitzkrieg, blitztrainer and Click Between Frames are MIT: keep the [license notices](docs/developer/README.md#license-notices) current when reusing from them, in the repository and in each mod's package. Code derived from Click Between Frames is in `mods/lab/src/hooks/PlayerObject.cpp`, under its notice.
- The attempt log and the click log are append-only and versioned. A format change updates `docs/developer/formats.md` in the same change.
- Engram requires the installer as a Geode dependency, and the lab requires Engram. Geode keeps a mod from loading without what it requires: no mod here has code that looks for another mod and does nothing without it.
- The installer goes online to GitHub, and only for this repository's releases and its build records. While betas are on, and only then, it also goes to the beta site, `https://engram.traejks.dev`, for the beta set. That address is in the code once, as `kBetaSite`. It asks GitHub for a build record only for a beta that it is installing. Betas are off until the player turns them on.
- The installer installs a package only after the package matches the published SHA-256, which GitHub reports for a release and the beta site's list for a beta, and names the mod and version that were asked for. It installs a beta only when GitHub also has a build record of it: an attestation, held by this repository, of a file with that SHA-256. It shows nothing outside the main menu.
- The installer installs a set whole or not at all, and only a set in which every requirement between the mods is met by the packages' own `mod.json`. It shows everything a set changes before it installs more than the one package the player pointed at, or any earlier version.
- Geode disables and uninstalls mods, and the installer follows it: it never enables a mod, and never brings up by itself a mod that the player uninstalled.
- The lab is not installed by default: the installer installs it only when the player asks for it in the list.
- A mod is published as one package for Windows and macOS. The `Build` workflow merges the platforms' builds, and a beta set or a release never holds the package of one platform.
- Every mod in `mods/` is in the installer's catalog and in the `mod` options of the `Build` workflow. A release of a mod has the tag `<directory>-<version>` and a version without a suffix. A `mod.json` never holds a beta version: the `Build` workflow stamps a push to `main` as betas and every other build but a release as alphas, and commits nothing.
- The user guide and the beta set are one site, and a deployment replaces the whole site. Only the `Build` workflow deploys it, with both in one artifact, and no page of the guide is at `beta.json` or under `beta/`. The guide's scripts ask the site itself for the beta set's list and no other site for anything.
- Only a push to `main` attests packages and publishes the site. A pull request builds the guide with `--strict` and publishes nothing. Only the `Build` workflow's `Build records` job has permission to attest, and only its publishing job has permission to write to GitHub Pages.

## Commands

A change is done when the core tests pass and the mods cross-compile to `.geode` packages.

- `cmake --preset core && cmake --build --preset core && ctest --preset core` builds and runs the core tests on the host. No Geode SDK is needed.
- The `core-sanitize` preset does the same with AddressSanitizer and UndefinedBehaviorSanitizer on Linux. CI runs this one.
- `geode build` in the repository root builds every mod on Windows. `geode build -p windows` cross-compiles them from Linux. Both need the Geode SDK and CLI, and both write each mod's package into `mods/<mod>/` under the build directory.
- The macOS binaries are built in CI: the `Build` workflow builds every mod for Windows, for Apple Silicon and for Intel, and merges each mod's builds into one package.
- `zensical build --config-file docs/zensical.toml --clean --strict` builds the user guide into `docs/site/`, with Zensical installed from `docs/requirements.txt`, and `python3 .github/scripts/guide-pages.py` then checks the built site for what the build does not: the navigation, every other link, and that no built page names a file on another site for the browser to load. A change to `docs/user/` or to the site's configuration is done when both pass.

The game does not run in CI or in a Linux container. A change to hooks or UI adds what a person must verify to `docs/developer/in-game-checks.md`, and the handoff lists those checks. A check made on one platform does not confirm a fact about the game for the other.

## Platform

The mods target Windows and macOS, on Apple Silicon and on Intel, from the same code. The cores and their tests run on any host with a C++20 compiler. The mods themselves need C++23 and build with MSVC or clang on Windows, or with clang and Geode's cross toolchains on Linux. The standard library of the oldest macOS the mods run on lacks parts of C++ that Windows and Linux have, and only a build for macOS shows it.

## Leave It Current

The repository holds current contracts: the code, the tests that defend it, and the docs that explain it. Git holds history. Apart from the versioned attempt log, click log and export schema, it makes no compatibility promise: no shims, aliases, deprecations, dual code paths, or version-numbered names.

- Supersede rather than accumulate. Rename in place, replace a format, and delete the old reader with its fixtures and tests in the same change.
- A change that makes something obsolete removes it: functions and exports nothing calls, settings nothing reads, tests of retired behavior, and docs that describe it. Finishing a feature includes removing the scaffolding that built it.
- Shipped code has no test-only branches, alternate rules, or test-only diagnostic surfaces. A seam that production also uses, such as passing the clock into the scheduler, is fine.
- Proof lives in the gate. Back each lasting claim with a core test that CI runs. A one-off diagnostic leaves with the question it answered, and its result goes in the commit message.
- Keep task notes in `.scratch/`. It stays untracked and never becomes a second policy source. Do not commit briefs, plans, handoffs, research, reports, or dated audits.

## Principles

- Complexity is the enemy; see [grugbrain.dev](https://grugbrain.dev/). Prefer boring, obvious code with local state, explicit side effects, and direct data flow. Add structure after the shape is visible: small duplication beats premature indirection.
- Build deep modules with small interfaces. Change a feature's behavior, state, and tests together. Split a module that holds more than one cohesive responsibility. Fold shallow wrappers and forwarding helpers into their callers.
- Respect Chesterton fences. Understand why code exists before deleting or replacing it; once it serves no current contract, delete it.
- Name things for what they do in the domain, in `CONTEXT.md` vocabulary.
- Comments explain a current invariant, a non-obvious algorithm, a trust boundary, or a public interface. Delete prose that retells an old implementation or narrates what names and types already say.
- Write good-enough idiomatic code that is easy to reason about, and optimize only what a measurement shows matters. Hooks that run every frame stay cheap: no allocation, no file access.

## Editing

- Repair the cause of a failure; a retry does not turn an unexplained divergence into a pass.
- Suppress a warning only on the smallest item, with a stated reason.
- Paths that `.gitignore` ignores are generated or local. When generated output is wrong or stale, fix its source and regenerate.
- A fact about the game or another mod that the code relies on, such as a member's meaning or a file format, is confirmed against current bindings or source before it is relied on, and the doc that owns it says how it was confirmed.

## Documentation

- Docs explain current behavior and design constraints. Update the owning page when the contract changes. State each policy once and link to it elsewhere.
- Executable config is the source of truth; docs point at it rather than restate it.
- Write in the present tense. Do not date text or narrate history, as in "now uses", "no longer", "previously", or "the new parser".
- Follow the [Google developer documentation style guide](https://developers.google.com/style) for docs and commit prose.
- Write U.S. English everywhere: in docs, interface text, identifiers, comments and commit prose. It is *practice* for the verb too, *color*, *center*, *analyze* and *toward*. A name that another project or the game owns keeps its spelling. So does a name that saved data holds: a setting ID, a saved key, and a field or a value of a versioned format, such as `centre_x` and `backwards` in the export.
- Interface text follows Windows conventions: sentence case for buttons, labels and titles.
- A page of the user guide is plain Markdown that reads the same on GitHub as on the site, and is in `nav` in `docs/zensical.toml`. The one exception is the table of beta builds, which a script fills in on the site. It links to another page of the guide by relative path, and to anything else in the repository by its address on GitHub.

## Testing

- A test earns its place by defending behavior, an invariant, a failure mode, or a trust boundary that types do not already enforce. Do not test trivial getters, constructors, enum declarations, or incidental numbers.
- A meaningful assertion fails for a concrete production defect and stays valid through behavior-preserving refactors. For a bug, reproduce it with a failing regression test before the fix when practical.
- Prefer one focused test at the narrowest stable interface over duplicated examples. Keep test setup smaller than the behavior it protects.
- For each fact an outcome depends on, test two cases that differ only in that fact.

## Git

- Keep generated and local-only files out of commits.
- Follow [Conventional Commits 1.0.0](https://www.conventionalcommits.org/en/v1.0.0/#specification) for all git commit messages.
- Keep the subject concise: imperative mood, lowercase, no ending punctuation. Aim for 50 characters and do not exceed 72.
- Add a body only when it provides useful context. Wrap it at 72 characters and explain the problem, the reason for the change, and material consequences. Let the diff explain the implementation.

## Handoff

- Get an independent read-only agent review of the actual diff for non-trivial behavior and architecture changes. The author does not approve their own change. Verify material findings before acting on them.
- Report the checked revision, behavior proved, commands run and their results, skipped checks and why, and the in-game checks a person still has to make.
- Bots advise, gates block, and humans merge.
