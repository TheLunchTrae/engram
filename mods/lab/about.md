# Engram Lab

Finds out how much room a click has, by replaying your own practice run with the click moved, and tells you which of the ways you click through a section is the easiest for you.

Engram Lab is an add-on for Engram and works in practice mode only.

- **Arm it** from the pause menu or with a key. While it is armed, a label in the level says so.
- **Record a run.** Respawn at a checkpoint and play the part you want to test without dying.
- **Sweep.** Pause and choose the clicks Engram flags, or every click. The lab first replays your run unchanged, twice, and refuses a level that does not replay the same way. Then it replays the run with one click a step earlier or later at a time, and with chained clicks moved together, and notes which replays survive.
- **Click Between Frames.** With it on, the lab plays each click back at the point inside its step where you made it, and measures windows to about half a millisecond.
- **Random levels.** Every replay starts from the seed of your run, so that it meets the same random picks, and what the lab finds is kept for that case.
- **Results.** Each click gets its window and a recommended timing. Engram's cue helper places its marker and tick there.
- **Patterns.** Where you have passed a section in more than one way, the lab compares the click patterns by your real pass rates and says which to play, how sure it is, and what would settle it. The room of each click against how much your timing varies, the number of clicks and how fast they come say why, and break a close call.

The lab never changes your own inputs, physics, speed or hitboxes. It plays inputs back only while it is armed in practice mode, and every attempt it plays in is left out of Engram's statistics. In normal mode it does not exist.

## Licenses

Engram Lab is under the MIT License, Copyright (c) 2026 Trae. It contains code of these projects:

- [Click Between Frames](https://github.com/theyareonit/Click-Between-Frames), Copyright (c) 2025 theyareonit: MIT License. How the lab plays a click back inside a step is derived from it.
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
