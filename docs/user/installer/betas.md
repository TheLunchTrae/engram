# Betas

A beta is the newest state of the mods, built each time anything in the Engram project changes, this guide included. It has what the next release will have, earlier and untried. A new beta can therefore hold the same mods as the one before it.

Betas are off unless you turn them on. [Beta builds](beta-builds.md) lists the betas that are on the site now.

## Turn betas on

Open the Engram Installer's settings in Geode's mod list and turn on **Install betas**.

- The installer's list then offers the newest beta of every mod at once, and the main menu asks about the betas the next time the game starts.
- The betas of the mods you have are installed together, the installer's own included. As with releases, the installer adds no mod you have not installed by itself, apart from Engram.
- A beta has a version such as `v0.2.1-beta.57`. The number after `beta` goes up with every build.
- A release that is newer than the beta is still offered: the newest version wins.

## Where betas come from

Betas come from `engram.traejks.dev`, the site of the Engram project that also holds this guide, and not from GitHub's releases. The installer asks that site only while **Install betas** is on.

The installer checks a beta twice before it installs it:

1. **Against the site's checksum.** The installer checks each package against the checksum the site publishes, which catches a damaged download.
2. **Against GitHub's record of the build.** That checksum comes from the same site as the package. So the installer also asks GitHub whether the Engram repository has a record of building a file with that checksum, and installs a beta only when it has one.

Someone who took over the site or its address, and not the repository, therefore cannot have a package of their own installed. A release is checked against a checksum that GitHub itself publishes.

If GitHub does not answer the question about a build, the beta is not installed, and the row says why. **Try again** asks again.

## Leave the betas

When you turn **Install betas** off, the installer's list offers each mod its latest release at once, with a **Go back** button, and the main menu asks about it the next time the game starts.

- **Not now** there keeps the betas you have.
- A mod that has no release yet keeps its beta, and so do the mods it needs, until you uninstall it.
- Only the newest beta is kept on the site. To leave a beta that gives you trouble, turn **Install betas** off and go back to the releases.

[Go back to an earlier version](versions.md#what-an-earlier-version-does-with-your-data) says what a step back can mean for your data.

## If a beta of the installer gives you trouble

1. Replace `thelunchtrae.engram-installer.geode` in Geode's `mods` folder with the one from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest). [Install](../get-started/install.md) says where the folder is.
2. Start the game. The betas of the other mods do not load yet, because a beta needs the installer's beta.
3. If the installer offers its beta again, answer **Not now**.
4. Turn **Install betas** off in the installer's settings.
5. Open the installer and go back to the releases with the other mods.
