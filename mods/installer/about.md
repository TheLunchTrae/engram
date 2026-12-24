# Engram Installer

Installs [Engram](https://github.com/TheLunchTrae/engram) and its add-ons from inside the game, and keeps their versions together. Engram needs this mod to load.

- When the game starts, the installer asks GitHub for the list of Engram releases. If Engram is missing or a newer version is out, it offers to install it on the main menu.
- The **E** button at the bottom of the main menu opens the list of what is installed and what is available. Engram Lab, an add-on that replays your practice runs, is in the list and is installed only when you select **Install** for it.
- When one mod needs a certain version of another, the installer installs them together and shows everything that will change first. If one download fails, nothing is installed.
- **Versions** in a mod's row lists its other versions. **Go back** installs an earlier one, and takes the mods that need the newer one back with it.
- A package is installed only after it matches its published checksum. The game loads it the next time it starts.

Turn off **Check for updates when the game starts** in the mod's settings to keep the installer from going online until you open it.

Turn on **Install betas** to get the latest builds of the mods before they are released. Betas come from `engram.traejks.dev` and not from GitHub's releases, and the installer asks that site only while the setting is on. A beta is checked against a checksum from that site, and is installed only when the Engram repository on GitHub has a record of building a file with that checksum. Turning it off offers the latest releases again.
