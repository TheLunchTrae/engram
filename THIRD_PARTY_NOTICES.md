# Third-party notices

Engram is MIT licensed. It builds on the work below.

## Blitzkrieg

<https://github.com/ZhulinskiiDanil/blitzkrieg>, MIT License, Copyright (c) 2026 Zhulynskyi Danylo.

Engram reimplements two of Blitzkrieg's detection ideas with its thresholds: the frame-timing speedhack detector (`mods/engram/core/src/speed.cpp`) and the rule that the first object to hit the player without killing is not noclip (`mods/engram/src/hooks/PlayLayer.cpp`). Its staged ranges informed the growing-windows schedule.

> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## Click Between Frames

<https://github.com/theyareonit/Click-Between-Frames>, MIT License, Copyright (c) 2025 theyareonit.

Engram Lab replays an input inside a step the way Click Between Frames applies one. The hooks in `mods/lab/src/hooks/PlayerObject.cpp` that update the players in the parts of a step are derived from its `PlayerObject` hooks and its `Slerp2D` hook in `src/main.cpp` (version 1.5.2), and the file carries its notice. Engram Lab's core works out the parts of a step that a moved input lands in as its `buildStepQueue` does. Engram itself contains none of its code.

> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## blitztrainer

<https://github.com/phoenixd123/blitztrainer>, MIT License, Copyright (c) 2026 phoenixd123. Its staged ranges informed the growing-windows schedule. No code is reused.

## Libraries

- [nlohmann/json](https://github.com/nlohmann/json), MIT License: JSON reading and writing in the core. It is compiled into the mod.
- [doctest](https://github.com/doctest/doctest), MIT License: the core's test framework. It is not part of the mod.
- [Geode SDK](https://github.com/geode-sdk/geode), Boost Software License 1.0: the mod loader the mod is built against.

## Read for behaviour only

Practice Checkpoint Permanence (GPL-3.0) and Death Tracker (no license) were read to learn how they behave and what Death Tracker's save files contain. gd-click-trainer, SYNC and Frameing (no license) were read to learn how the game times and applies inputs. The mods here contain no code from any of them. [`docs/developer/prior-art.md`](docs/developer/prior-art.md) has the details.
