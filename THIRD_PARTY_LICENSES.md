# Third-party licences

The [MIT licence](LICENSE) of this project covers only its own code and documentation. The components below belong to
their authors and keep their own licences. Nothing here grants any right over the game itself.

## Used by the program

| Component | Use | Licence | Text |
|---|---|---|---|
| [Lua 5.0.2](https://www.lua.org/) | runs the game's scripts; sources in the repository, compiled into the program | MIT | [third_party/lua-5.0.2/COPYRIGHT](third_party/lua-5.0.2/COPYRIGHT) |
| [SDL 3](https://libsdl.org/) | window, graphics, audio, input; `SDL3.dll` next to the program | zlib | [third_party/SDL3/LICENSE.txt](third_party/SDL3/LICENSE.txt) |
| [LLVM libc++ and runtime](https://llvm.org/), [mingw-w64](https://www.mingw-w64.org/) | C++ and C runtime linked into the program by the llvm-mingw toolchain | Apache 2.0 with LLVM exception; mingw-w64 permissive licences | from the toolchain |

## Optional: remastered backdrops (`upscaler/`)

These files are **not** in the repository. Whoever distributes the program together with them must include these licences.

| Component | Licence | Text |
|---|---|---|
| [realesrgan-ncnn-vulkan](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan) (program) | MIT | [LICENSE-realesrgan-ncnn-vulkan.txt](third_party/realesrgan/LICENSE-realesrgan-ncnn-vulkan.txt) |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (model `realesrgan-x4plus`) | BSD 3-Clause | [LICENSE-Real-ESRGAN.txt](third_party/realesrgan/LICENSE-Real-ESRGAN.txt) |
| [ncnn](https://github.com/Tencent/ncnn), inside the program | BSD 3-Clause, with third-party parts listed in its file | [LICENSE-ncnn.txt](third_party/realesrgan/LICENSE-ncnn.txt) |
| [libwebp](https://github.com/webmproject/libwebp), inside the program | BSD 3-Clause | [LICENSE-libwebp.txt](third_party/realesrgan/LICENSE-libwebp.txt) |
| `vcomp140.dll` (Visual C++ OpenMP runtime) | Microsoft Visual Studio licence, redistributable code | [Microsoft's terms](https://visualstudio.microsoft.com/license-terms/) |

`vcomp140.dll` is Microsoft software: it must be the unmodified release version (never `vcomp140d.dll`), it is
distributed only together with this program, it stays under Microsoft's licence terms and is not covered by the MIT
licence of this project. You may not use it apart from the program it comes with, modify it, or reverse engineer it beyond
what the law allows.

The model's authors publish it under the licence above. It was trained on public photo collections (DIV2K, Flickr2K,
OutdoorSceneTraining), some of which are offered for research use: check this yourself before any commercial use.

The enlarged pictures are still the game's art: they are made on the player's computer and must not be distributed.

## Tools used to prepare the data (not distributed)
[unluac](https://sourceforge.net/projects/unluac/) (Lua decompiler), `chdman` (part of MAME), Python and Java keep their
own licences.
