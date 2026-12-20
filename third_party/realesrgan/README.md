# Real-ESRGAN (optional, for the remastered backdrops)

The files of the tool are not in the repository: `tools/package.py` takes them from the official release (checking its
SHA-256) and puts them in the package, in `upscaler/`, together with these licences.

- `realesrgan-ncnn-vulkan.exe`: MIT; from release v0.2.5.0 of Real-ESRGAN.
- `realesrgan-x4plus` model: Real-ESRGAN, 3-clause BSD.
- ncnn (3-clause BSD, with the components listed in its file) and libwebp (3-clause BSD), included in the program.
- glslang (permissive licences listed in its file), included in the program; text from the `main` branch of
  KhronosGroup/glslang.
- `vcomp140.dll`: Microsoft library (Visual C++ redistributable, release version). It remains subject to the Microsoft
  licence and is not covered by the MIT licence of this project. Do not distribute `vcomp140d.dll`.
