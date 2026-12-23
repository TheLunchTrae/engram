# Agent Guide

Engram is a Geode mod for Geometry Dash: a practice trainer that learns a level by sections, measures retention, and recommends what to practise next.

Read `CONTEXT.md` first. Then read the docs that own the change before changing architecture or domain language.

## Project

`README.md` stays minimal, and agent context goes in this file. Docs live in `docs/`, in two sets for two readers: `docs/user/` explains the mod in the player's terms with no implementation detail, and `docs/developer/` explains how it works and why. A change that affects both updates both.

- [`docs/user/README.md`](docs/user/README.md): installing and using the mod.
- [`docs/developer/README.md`](docs/developer/README.md): repository layout, building, testing and releasing.
- [`docs/developer/architecture.md`](docs/developer/architecture.md): the core and mod layers, the hooks, and how anchors, statistics and schedules are computed.
- [`docs/developer/formats.md`](docs/developer/formats.md): the files Engram writes and the history formats it reads.
- [`docs/developer/in-game-checks.md`](docs/developer/in-game-checks.md): what a person checks in the game on Windows.
- [`docs/developer/prior-art.md`](docs/developer/prior-art.md): related mods, their licenses, and what may be reused.
- [`docs/developer/checkpoint-mod-api.md`](docs/developer/checkpoint-mod-api.md): the upstream API that automatic anchor switching needs.

## Constraints

These hold for every change.

- The mod never changes input, physics, speed or hitboxes. A hook calls the original with the arguments it received and returns what the original returned.
- In normal mode the mod draws nothing. It logs, and only on a tracked level. The only in-level node is the practice-mode label.
- A level with tracking off is not logged, and tracking is off until the player turns it on.
- Anchor clustering, statistics, mastery, scheduling, importers and export live in `mods/engram/core/`, which has no Geode or Cocos types. `mods/engram/src/` holds hooks and UI and stays thin: logic that can be tested goes in the core.
- Nothing throws into the game's call stack. The core returns results instead of throwing on bad input, and the mod layer catches at the boundary.
- Practice Checkpoint Permanence is GPL-3.0 and Death Tracker has no license: read them, copy nothing. Blitzkrieg and blitztrainer are MIT: keep `THIRD_PARTY_NOTICES.md` current when reusing from them.
- The attempt log is append-only and versioned. A format change updates `docs/developer/formats.md` in the same change.

## Commands

A change is done when the core tests pass and the mod cross-compiles to a `.geode` package.

- `cmake --preset core && cmake --build --preset core && ctest --preset core` builds and runs the core tests on the host. No Geode SDK is needed.
- The `core-sanitize` preset does the same with AddressSanitizer and UndefinedBehaviorSanitizer on Linux. CI runs this one.
- `geode build` in the repository root builds the mod on Windows. `geode build -p windows` cross-compiles it from Linux. Both need the Geode SDK and CLI, and both write `thelunchtrae.engram.geode` into `mods/engram/` under the build directory.

The game does not run in CI or in a Linux container. A change to hooks or UI adds what a person must verify to `docs/developer/in-game-checks.md`, and the handoff lists those checks.

## Platform

The mod targets Windows. The core and its tests run on any host with a C++20 compiler. The mod itself needs C++23 and builds with MSVC or clang on Windows, or with clang and the Geode cross toolchain on Linux.

## Leave It Current

The repository holds current contracts: the code, the tests that defend it, and the docs that explain it. Git holds history. Apart from the versioned attempt log and export schema, it makes no compatibility promise: no shims, aliases, deprecations, dual code paths, or version-numbered names.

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
- Interface text follows Windows conventions: sentence case for buttons, labels and titles.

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
