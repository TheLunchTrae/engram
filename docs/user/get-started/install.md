# Install

Engram is not on the Geode index, so Geode neither installs nor updates it for you. The Engram Installer, a small mod of its own, does both, and Engram needs it: without the installer, Engram and Engram Lab do not load.

The installer is the only file you put in a folder by hand. It picks versions of the mods that work together, which a file you copy in yourself may not.

## Before you start

You need Geometry Dash 2.2091 with [Geode](https://geode-sdk.org/install) 6, version 6.1 or later, on Windows or on a Mac. Start the game once after installing Geode, so that its folders exist.

## Install the installer and Engram

1. Download `thelunchtrae.engram-installer.geode` from the [latest release](https://github.com/TheLunchTrae/engram/releases/latest). The file is the same for Windows and macOS.
2. Put it in Geode's `mods` folder:
    - **Windows:** `geode\mods` inside your Geometry Dash folder. In Steam, right-click Geometry Dash and select **Manage** > **Browse local files** to open that folder.
    - **macOS:** the folder is inside the application. In Finder, Control-click Geometry Dash, select **Show Package Contents**, and open `Contents/geode/mods`. In Steam, **Manage** > **Browse local files** shows the application.
3. Start the game.
4. On the main menu, the installer asks whether to install Engram. Select **Install**. The installer's list opens and shows the download.
5. When the download is done, select **Restart**. Engram appears in Geode's mod list.
6. Engram needs the Node IDs mod. If Geode reports it as missing after the restart, install it from Geode's mod list and restart the game.

If the question does not come up, select the round green **E** button in the bottom row of the main menu. It opens the installer's list, where Engram has an **Install** button.

## Check that it works

Open the page of an online level that is not a platformer level. A round gray **E** button on the left side of the page means Engram is loaded. [Your first level](first-level.md) goes on from there.

If the button is not there, see [Troubleshooting](../reference/troubleshooting.md#engram-does-not-load).

## Add Engram Lab

Engram Lab is optional and is not installed with Engram. To add it, open the installer with the **E** button on the main menu, select **Install** beside **Engram Lab**, and restart the game. [Engram Lab](../lab/index.md) says what it is for.

## Windows and macOS

The mods work the same way on both. These are the places where a step differs:

| | Windows | macOS |
| --- | --- | --- |
| Geode's `mods` folder | `geode\mods` in the Geometry Dash folder | `Contents/geode/mods` inside the Geometry Dash application |
| Engram's data | `%LOCALAPPDATA%\GeometryDash\geode\mods\thelunchtrae.engram` | `~/Library/Application Support/GeometryDash/geode/mods/thelunchtrae.engram` |
| Geode's safe mode | Hold Shift while the game starts and confirm, or select **Restart in safe mode** in Geode's crash window | Hold Shift while the game starts and confirm |
| Open a context menu | Right-click | Control-click |

On a tracked level, **Open folder** in Engram's panel opens the data folder on either system, so you rarely need the path.

## After a Geometry Dash update

Like every mod that hooks into the game, Engram and the installer are built for one version of Geometry Dash. After a game update they do not load until versions made for it are out. Install that installer by hand, as in the steps on this page, and it brings the other mods up to date.

## What goes online

Engram and Engram Lab never go online. The installer contacts GitHub, for the list of releases and for the packages, and nothing else unless you turn [betas](../installer/betas.md) on. A request names the installer and its version, and nothing about you or your game. [Updates](../installer/updates.md) says how to keep it from going online by itself.
