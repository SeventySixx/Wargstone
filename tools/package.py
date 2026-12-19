"""Crea lo zip da distribuire: programma e licenze. Nessun dato del gioco.

    py -3.11 tools/package.py [--build build] [--strip PERCORSO]

Scrive build/dist/Wargstone-<commit>.zip. Entra solo ciò che è elencato qui sotto.
"""
import argparse
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Stessi percorsi del repository, così i collegamenti di THIRD_PARTY_LICENSES.md restano validi.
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
]

README = """Wargstone - unofficial native port of Puzzle Quest: Challenge of the Warlords (PS2)

This package contains NO game data. Run wargstone.exe: the first time it asks for the image of your own disc
(PAL, SLES-54995; .chd or .iso) and prepares the data in %APPDATA%\\Wargstone. From then on it starts the game.

Optional remastered dialogue backdrops: on first use the game asks to download Real-ESRGAN (45 MB) from its
official release. It needs a graphics card with Vulkan.

Licences: LICENSE (this project), THIRD_PARTY_LICENSES.md and third_party/ (everything else).
"""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build", type=Path, default=ROOT / "build")
    parser.add_argument("--strip", default=shutil.which("llvm-strip") or "<TOOLS_DIR>/llvm-mingw/bin/llvm-strip.exe")
    args = parser.parse_args()

    port = args.build / "port"
    files = {name: port / name for name in ("wargstone.exe", "SDL3.dll", "logo.png")}
    files.update({name: ROOT / name for name in LICENCES})
    missing = [str(path) for path in [*files.values(), Path(args.strip)] if not path.is_file()]
    if missing:
        print("Mancano:\n  " + "\n  ".join(missing), file=sys.stderr)
        return 1

    git = ["git", "-C", str(ROOT)]
    version = subprocess.check_output([*git, "rev-parse", "--short", "HEAD"], text=True).strip()
    if subprocess.check_output([*git, "status", "--porcelain"], text=True).strip():
        version += "-dirty"
    name = f"Wargstone-{version}"
    out = args.build / "dist" / f"{name}.zip"
    out.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as temporary:
        # La copia distribuita non ha i simboli: pesa molto meno e non porta i percorsi di questo computer.
        stripped = Path(temporary) / "wargstone.exe"
        subprocess.run([args.strip, "-o", str(stripped), str(files["wargstone.exe"])], check=True)
        files["wargstone.exe"] = stripped
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as package:
            for inside, path in files.items():
                package.write(path, f"{name}/{inside}")
            package.writestr(f"{name}/README.txt", README)

    print(f"{out} ({out.stat().st_size / 1e6:.0f} MB, {len(files) + 1} file)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
