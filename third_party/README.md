# Third-party code

## Lua 5.0.2
- Source: https://www.lua.org/ftp/lua-5.0.2.tar.gz
- SHA-256 of the archive: `a6c85d85f912e1c321723084389d63dee7660b81b8292452b190ea7190dd73bc`
  (matches the one published on lua.org).
- MIT licence: `lua-5.0.2/COPYRIGHT`.
- Contents: `include/`, `src/` and `src/lib/`, unmodified; interpreters, tests and build scripts are not copied.
- Configuration (in `CMakeLists.txt`): `lua_Number` is `float`.

## SDL 3
- Licence text only (`SDL3/LICENSE.txt`, from the 3.4.22 package): the library is kept outside the repository.

## libchdr
- Source: https://github.com/rtissera/libchdr, commit `72db197125ab29f1ef3bec4066884ec0e10851c8` (3-clause BSD).
- Contents: `include/`, `src/`, `deps/`, `cmake/` and `CMakeLists.txt`, unmodified; the tests and the alternative
  decoder `libchdr_flac_microflac.cpp` are removed. The licence texts of miniz (tag 3.1.2) and zstd are added.
- Used only by `port/Install.cpp`.

## llvm-mingw
- Licence texts only (`llvm-mingw/`), copied from the toolchain (clang 23.1.6): the C and C++ libraries end up inside
  the executable. `LICENSE-LLVM.txt` is the toolchain's `LICENSE.TXT`, the others come from
  `x86_64-w64-mingw32/share/mingw32/`.

## Real-ESRGAN
- Licence texts only: see `realesrgan/README.md` and `../THIRD_PARTY_LICENSES.md`.
