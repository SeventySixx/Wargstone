"""Creates the zip to distribute: program, recomplauncher.json, Real-ESRGAN and licences. No game data.

    py -3.11 tools/package.py [--build build] [--strip PATH]

Writes build/dist/Wargstone-<version>-<commit>-Windows-x64.zip and its .sha256; the version is that of CMakeLists.txt. Only what is listed below goes in. Real-ESRGAN comes from its official
release, downloaded once into build/cache and checked against the SHA-256 of the archive that was tried.
"""
import argparse
import hashlib
import io
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# v0.2.5.0 of xinntao/Real-ESRGAN.
UPSCALER_URL = (
    "https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesrgan-ncnn-vulkan-20220424-windows.zip"
)
UPSCALER_SHA256 = "abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d"
# The only files taken (never `vcomp140d.dll`, which may not be distributed).
UPSCALER_FILES = [
    "realesrgan-ncnn-vulkan.exe",
    "vcomp140.dll",
    "models/realesrgan-x4plus.bin",
    "models/realesrgan-x4plus.param",
]

# Same paths as the repository, so the links of THIRD_PARTY_LICENSES.md stay valid.
LICENCES = [
    "LICENSE",
    "THIRD_PARTY_LICENSES.md",
    "third_party/lua-5.0.2/COPYRIGHT",
    "third_party/SDL3/LICENSE.txt",
    "third_party/libchdr/LICENSE.txt",
    "third_party/libchdr/deps/lzma-26.02/LICENSE",
    "third_party/libchdr/deps/miniz-3.1.2/LICENSE",
    "third_party/libchdr/deps/zstd-1.6.0/LICENSE",
    "third_party/llvm-mingw/LICENSE-LLVM.txt",
    "third_party/llvm-mingw/COPYING.MinGW-w64.txt",
    "third_party/llvm-mingw/COPYING.MinGW-w64-runtime.txt",
    "third_party/llvm-mingw/COPYING.winpthreads.txt",
    "third_party/realesrgan/LICENSE-realesrgan-ncnn-vulkan.txt",
    "third_party/realesrgan/LICENSE-Real-ESRGAN.txt",
    "third_party/realesrgan/LICENSE-ncnn.txt",
    "third_party/realesrgan/LICENSE-libwebp.txt",
    "third_party/realesrgan/LICENSE-glslang.txt",
]

README = """Wargstone - unofficial native port of Puzzle Quest: Challenge of the Warlords (PS2)

This package contains NO game data. Run wargstone.exe: the first time it asks for the image of your own disc
(PAL, SLES-54995; .chd or .iso) and prepares the data in %APPDATA%\\Wargstone. From then on it starts the game.

After preparing the data it also makes remastered dialogue backdrops and story paintings, on your computer, with
Real-ESRGAN (in upscaler/). This needs a graphics card with Vulkan.

Options: F1, or both sticks pressed on a controller. To report a problem, attach
%APPDATA%\\Wargstone\\Wargstone\\wargstone.log (the run before is in wargstone.old.log).

Licences: LICENSE (this project), THIRD_PARTY_LICENSES.md and third_party/ (everything else).
"""


def upscaler(cache: Path) -> bytes:
    archive = cache / UPSCALER_URL.rsplit("/", 1)[1]
    if not archive.is_file():
        cache.mkdir(parents=True, exist_ok=True)
        print(f"Downloading {UPSCALER_URL}")
        with urllib.request.urlopen(UPSCALER_URL) as response:
            archive.write_bytes(response.read())
    data = archive.read_bytes()
    if hashlib.sha256(data).hexdigest() != UPSCALER_SHA256:
        raise SystemExit(f"{archive} is not the expected archive: delete it and try again")
    return data


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build", type=Path, default=ROOT / "build")
    parser.add_argument("--strip", default=shutil.which("llvm-strip") or "<TOOLS_DIR>/llvm-mingw/bin/llvm-strip.exe")
    args = parser.parse_args()

    port = args.build / "port"
    files = {name: port / name for name in ("wargstone.exe", "SDL3.dll", "logo.png")}
    files["recomplauncher.json"] = ROOT / "recomplauncher.json"  # RecompLauncher reads it from the release
    files.update({name: ROOT / name for name in LICENCES})
    missing = [str(path) for path in [*files.values(), Path(args.strip)] if not path.is_file()]
    if missing:
        print("Missing:\n  " + "\n  ".join(missing), file=sys.stderr)
        return 1

    git = ["git", "-C", str(ROOT)]
    version = subprocess.check_output([*git, "rev-parse", "--short", "HEAD"], text=True).strip()
    if subprocess.check_output([*git, "status", "--porcelain"], text=True).strip():
        version += "-dirty"
    number = re.search(r"project\(Wargstone VERSION ([0-9.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))[1]
    name = f"Wargstone-{number}-{version}-Windows-x64"
    out = args.build / "dist" / f"{name}.zip"
    out.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as temporary:
        # The distributed copy has no symbols: it weighs much less and does not carry the paths of this computer.
        stripped = Path(temporary) / "wargstone.exe"
        subprocess.run([args.strip, "-o", str(stripped), str(files["wargstone.exe"])], check=True)
        files["wargstone.exe"] = stripped
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as package:
            for inside, path in files.items():
                package.write(path, f"{name}/{inside}")
            package.writestr(f"{name}/README.txt", README)
            with zipfile.ZipFile(io.BytesIO(upscaler(args.build / "cache"))) as tool:
                for inside in UPSCALER_FILES:
                    package.writestr(f"{name}/upscaler/{inside}", tool.read(inside))

    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    out.with_name(out.name + ".sha256").write_text(f"{digest}  {out.name}\n", encoding="ascii", newline="\n")
    print(f"SHA-256 {digest}")
    print(f"{out} ({out.stat().st_size / 1e6:.0f} MB, {len(files) + 1 + len(UPSCALER_FILES)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
