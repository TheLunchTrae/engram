# Beta builds

The site holds one beta of each mod: the build of the newest state of the Engram project. This page lists the set that is there now. [Betas](betas.md) says what a beta is, how to turn betas on, and how to leave them.

## The current builds

| Package | Version | Size |
| --- | --- | --- |

The site fills in this table when the page opens, from [the list that the installer reads](https://engram.traejks.dev/beta.json). On GitHub the table stays empty: read the page at [engram.traejks.dev](https://engram.traejks.dev/installer/beta-builds/).

The packages of a set are built together and belong together. Engram's beta needs the installer's beta of the same set, and Engram Lab's beta needs Engram's.

## Install them with the installer

To get these builds, turn on **Install betas** in the installer's settings. A download from this page is no substitute:

- The installer installs the betas of the mods you have together, so that their versions match.
- The installer checks each package against the site's checksum and against GitHub's record of the build before it installs it. A package that you copy into Geode's `mods` folder yourself gets neither check.

[Where betas come from](betas.md#where-betas-come-from) describes the two checks.
