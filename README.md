# Engram

Engram is a practice trainer for Geometry Dash, built as a [Geode](https://geode-sdk.org) mod. It learns a level by sections on the real level, measures how well each section sticks, and recommends what to practise next.

## Use it

Engram runs on Geometry Dash 2.2091 with Geode 6 on Windows. Download `thelunchtrae.engram-installer.geode` from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest), put it in the `geode/mods` folder of your Geometry Dash installation and start the game. The installer offers to install Engram, keeps the mods up to date together, and can go back to an earlier version. Engram needs it to load.

The [user guide](docs/user/README.md) explains installing, tracking, anchors, mastery states and schedules.

## Develop it

The repository is a workspace of mods, each in its own directory under `mods/`: Engram, Engram Lab and their installer. Start with the [developer guide](docs/developer/README.md) and [`AGENTS.md`](AGENTS.md).

## License

Engram is released under the [MIT License](LICENSE). [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) lists the work it builds on.
