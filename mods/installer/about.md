# Engram Installer

Installs [Engram](https://github.com/TheLunchTrae/engram) and its add-ons from inside the game, and keeps their versions together. Engram needs this mod to load.

- When the game starts, the installer asks GitHub for the list of Engram releases. If Engram is missing or a newer version is out, it offers to install it on the main menu.
- The **E** button at the bottom of the main menu opens the list of what is installed and what is available. Engram Lab, an add-on that replays your practice runs, is in the list and is installed only when you select **Install** for it.
- When one mod needs a certain version of another, the installer installs them together and shows everything that will change first. If one download fails, nothing is installed.
- **Versions** in a mod's row lists its other versions. **Go back** installs an earlier one, and takes the mods that need the newer one back with it.
- A package is installed only after it matches its published checksum. The game loads it the next time it starts.

Turn off **Check for updates when the game starts** in the mod's settings to keep the installer from going online until you open it.

Turn on **Install betas** to get the latest builds of the mods before they are released. Betas come from `engram.traejks.dev` and not from GitHub's releases, and the installer asks that site only while the setting is on. A beta is checked against a checksum from that site, and is installed only when the Engram repository on GitHub has a record of building a file with that checksum. Turning it off offers the latest releases again.

## Licenses

The Engram Installer is under the MIT License, Copyright (c) 2026 Trae. It contains code of these projects:

- [nlohmann/json](https://github.com/nlohmann/json), Copyright (c) 2013-2025 Niels Lohmann, with code by Bjoern Hoehrmann, Copyright (c) 2008-2009, and by Florian Loitsch, Copyright (c) 2009: MIT License.
- [asp](https://github.com/dankmeme01/asp2) and [arc](https://github.com/dankmeme01/arc), Copyright (c) 2026 dank_meme: MIT License.
- [nontype_functional](https://github.com/geode-sdk/nontype_functional), Copyright (c) 2022, Zhihao Yuan, All rights reserved: BSD 2-Clause License.

### MIT License

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

### BSD 2-Clause License

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
