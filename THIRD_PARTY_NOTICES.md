# Third-party notices

Engram is MIT licensed. It builds on the work below. A mod's package carries the notices of the code in it in the **Licenses** section of its `about.md`.

## Blitzkrieg

<https://github.com/ZhulinskiiDanil/blitzkrieg>, MIT License, Copyright (c) 2026 Zhulynskyi Danylo.

Engram reimplements two of Blitzkrieg's detection ideas with its thresholds: the frame-timing speedhack detector (`mods/engram/core/src/speed.cpp`) and the rule that the first object to hit the player without killing is not noclip (`mods/engram/core/include/engram/noclip.hpp`). Its staged ranges informed the growing-windows schedule.

## Click Between Frames

<https://github.com/theyareonit/Click-Between-Frames>, MIT License, Copyright (c) 2025 theyareonit.

Engram Lab replays an input inside a step the way Click Between Frames applies one. The hooks in `mods/lab/src/hooks/PlayerObject.cpp` that update the players in the parts of a step are derived from its `PlayerObject` hooks and its `Slerp2D` hook in `src/main.cpp` (version 1.5.2), and the file carries its notice. Engram Lab's core works out the parts of a step that a moved input lands in as its `buildStepQueue` does. Engram itself contains none of its code.

## blitztrainer

<https://github.com/phoenixd123/blitztrainer>, MIT License, Copyright (c) 2026 phoenixd123. Its staged ranges informed the growing-windows schedule. No code is reused.

## Libraries in the mods

Every mod contains code of these libraries:

- [nlohmann/json](https://github.com/nlohmann/json), MIT License, Copyright (c) 2013-2025 Niels Lohmann. It reads and writes JSON in the cores. It holds a UTF-8 decoder, Copyright (c) 2008-2009 Bjoern Hoehrmann, and a way to print numbers, Copyright (c) 2009 Florian Loitsch, both under the MIT License.
- [asp](https://github.com/dankmeme01/asp2) and [arc](https://github.com/dankmeme01/arc), MIT License, Copyright (c) 2026 dank_meme. Geode's SDK builds both into every mod, and Engram and the installer also call asp.
- [nontype_functional](https://github.com/geode-sdk/nontype_functional), BSD 2-Clause License, Copyright (c) 2022, Zhihao Yuan, All rights reserved. Geode's SDK uses it for the functions a mod hands to Geode.

The licenses of the [Geode SDK](https://github.com/geode-sdk/geode) and its [result](https://github.com/geode-sdk/result) and [json](https://github.com/geode-sdk/json) libraries (Boost Software License 1.0) and of [fmt](https://github.com/fmtlib/fmt) (MIT License with an exception) ask for no notice in a compiled mod.

[doctest](https://github.com/doctest/doctest), MIT License, is the cores' test framework. It is in no mod.

## The user guide's site

The site is built with Zensical and has icons of Lucide. [Its page on licenses](docs/user/reference/licenses.md) has their notices.

## Read for behavior only

Practice Checkpoint Permanence (GPL-3.0) and Death Tracker (no license) were read to learn how they behave and what Death Tracker's save files contain. gd-click-trainer, SYNC and Frameing (no license) were read to learn how the game times and applies inputs. The mods here contain no code from any of them. [`docs/developer/prior-art.md`](docs/developer/prior-art.md) has the details.

## License texts

### MIT License

This text applies to each work above that is under the MIT License, with that work's copyright line.

> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

### BSD 2-Clause License

This text applies to nontype_functional, with its copyright line.

> Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
>
> 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
>
> 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
