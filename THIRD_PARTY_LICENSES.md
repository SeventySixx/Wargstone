# Third-party licences

The [MIT licence](LICENSE) of this project covers only its own code and documentation. The components below belong to
their authors and keep their own licences. Nothing here grants any right over the game itself.

## Used by the program

| Component | Use | Licence | Text |
|---|---|---|---|
| [Lua 5.0.2](https://www.lua.org/) | runs the game's scripts; sources in the repository, compiled into the program | MIT | [third_party/lua-5.0.2/COPYRIGHT](third_party/lua-5.0.2/COPYRIGHT) |
| [SDL 3](https://libsdl.org/) | window, graphics, audio, input; `SDL3.dll` next to the program | zlib | [third_party/SDL3/LICENSE.txt](third_party/SDL3/LICENSE.txt) |
| [libchdr](https://github.com/rtissera/libchdr) | reads `.chd` disc images on first run; sources in the repository | BSD 3-Clause | [LICENSE.txt](third_party/libchdr/LICENSE.txt) |
| [LZMA SDK](https://www.7-zip.org/sdk.html), [miniz](https://github.com/richgel999/miniz), [Zstandard](https://github.com/facebook/zstd), [dr_flac](https://github.com/mackron/dr_libs) | decompression, inside libchdr | public domain; MIT; BSD 3-Clause; public domain or MIT-0 | [LZMA](third_party/libchdr/deps/lzma-26.02/LICENSE), [miniz](third_party/libchdr/deps/miniz-3.1.2/LICENSE), [zstd](third_party/libchdr/deps/zstd-1.6.0/LICENSE), dr_flac: end of its source |
| [LLVM libc++ and runtime](https://llvm.org/), [mingw-w64](https://www.mingw-w64.org/) | C++ and C runtime linked into the program by the llvm-mingw toolchain | Apache 2.0 with LLVM exception; mingw-w64 permissive licences | [LLVM](third_party/llvm-mingw/LICENSE-LLVM.txt), [mingw-w64](third_party/llvm-mingw/COPYING.MinGW-w64.txt), [runtime](third_party/llvm-mingw/COPYING.MinGW-w64-runtime.txt), [winpthreads](third_party/llvm-mingw/COPYING.winpthreads.txt) |

## Optional: remastered backdrops (downloaded on first use)

These files are not in the repository, but the program's package includes them in `upscaler/`
(`tools/package.py` takes them, unchanged, from the
[official release](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0)).

| Component | Licence | Text |
|---|---|---|
| [realesrgan-ncnn-vulkan](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan) (program) | MIT | [LICENSE-realesrgan-ncnn-vulkan.txt](third_party/realesrgan/LICENSE-realesrgan-ncnn-vulkan.txt) |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (model `realesrgan-x4plus`) | BSD 3-Clause | [LICENSE-Real-ESRGAN.txt](third_party/realesrgan/LICENSE-Real-ESRGAN.txt) |
| [ncnn](https://github.com/Tencent/ncnn), inside the program | BSD 3-Clause, with third-party parts listed in its file | [LICENSE-ncnn.txt](third_party/realesrgan/LICENSE-ncnn.txt) |
| [glslang](https://github.com/KhronosGroup/glslang), inside the program | several permissive licences, listed in its file | [LICENSE-glslang.txt](third_party/realesrgan/LICENSE-glslang.txt) |
| [libwebp](https://github.com/webmproject/libwebp), inside the program | BSD 3-Clause | [LICENSE-libwebp.txt](third_party/realesrgan/LICENSE-libwebp.txt) |
| `vcomp140.dll` (Visual C++ OpenMP runtime) | Microsoft Visual Studio licence, redistributable code | [Microsoft's terms](https://visualstudio.microsoft.com/license-terms/) |

The model's authors publish it under the licence above. It was trained on public photo collections (DIV2K, Flickr2K,
OutdoorSceneTraining), some of which are offered for research use: check this yourself before any commercial use.

The enlarged pictures are still the game's art: they are made on the player's computer and must not be distributed.

## Tools used to prepare the data (not distributed)
[unluac](https://sourceforge.net/projects/unluac/) (Lua decompiler), `chdman` (part of MAME), Python and Java keep their
own licences.
