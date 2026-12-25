# Engram

Engram is a practice trainer, loosely inspired by [Blitzkrieg](https://github.com/ZhulinskiiDanil/blitzkrieg) and more dynamic. It needs no start positions, because it works out a level's sections from where you start your attempts, and it helps you identify the clicks and sections that give you trouble.

The [user guide](https://engram.traejks.dev) explains how to use it and how it works.

- **Opt-in per level.** Tracking is off until you turn it on from the level page or the pause menu. A level with tracking off logs nothing.
- **Anchors are discovered.** Wherever you start attempts from again and again (a start position, a practice checkpoint, a saved checkpoint from another mod) becomes an anchor. Sections are the spans between anchors.
- **Retention, not just progress.** Each section has a rolling pass rate, a cold pass rate from your first attempts of each day, and a mastery state: new, acquiring, review or maintenance.
- **Recommendations.** Four schedules: blocked, interleaved review, backward chain and growing windows. The panel and a small practice-mode label name the anchor to start from next. You switch anchors yourself.
- **Killer clicks.** In practice mode and from start positions, every press and release is logged. Once a section has enough passes, the panel ranks the clicks that kill you and says whether you click them early or late.
- **Cue helper.** In practice mode, a thin line and a tick mark where a killer click belongs. They fade as the section's pass rate rises.
- **Seeds.** On a level with random triggers, practice mode can start every attempt from a new random seed, from a kept seed, or from a case you saved under a name.
- **Your data.** Attempts and clicks are appended to plain JSON Lines files per level, and can be exported as JSON.

Engram never changes input, physics, speed or hitboxes. It sets a level's random seed only in practice mode, and only when you choose a seed option. In normal mode it only logs and draws nothing.

Engram needs the Engram Installer, which installs it and keeps it up to date. If Geode reports a missing dependency for Engram, install or enable the installer.

Platformer levels are not supported.

## Licenses

Engram is under the MIT License, Copyright (c) 2026 Trae. It contains code of these projects:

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
