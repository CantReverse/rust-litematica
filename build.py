"""Build and check the Windows x64 Rust Litematica client from a source checkout."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import venv


ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"
MODELS = ROOT / "src/client/p60/models"
DLL = BUILD / "client/Release/RustSilentBuildC2U1P60.dll"


def run(*command):
    print(">", subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True)


def find_cmake():
    # Visual Studio's CMake tools are often installed without a PATH entry.
    locator = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if locator.is_file():
        result = subprocess.run(
            [locator, "-latest", "-products", "*", "-requires",
             "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-find",
             r"Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe", "-utf8"],
            capture_output=True, text=True, encoding="utf-8", check=True,
        )
        for path in result.stdout.splitlines():
            if Path(path).is_file():
                return Path(path)
    if path := shutil.which("cmake"):
        return Path(path)
    raise SystemExit("Install Visual Studio's C++ CMake tools for Windows or add CMake to PATH.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rust-dir", type=Path, help="Steam's Rust folder containing Bundles")
    parser.add_argument("--regenerate-assets", action="store_true", help="Rebuild and replace the local pack")
    args = parser.parse_args()
    if sys.platform != "win32" or struct.calcsize("P") != 8 or sys.version_info < (3, 11):
        raise SystemExit("Use 64-bit Python 3.11 or newer on Windows x64. See README.md.")

    cmake = find_cmake()
    pack = MODELS / "model-assets.bin"
    if not pack.exists() or args.regenerate_assets:
        environment = BUILD / "assets-env"
        python = environment / "Scripts/python.exe"
        if not python.is_file():
            print("Creating a local Python environment for the asset exporter.", flush=True)
            venv.create(environment, with_pip=True)
        run(python, "-m", "pip", "install", "-r", MODELS / "requirements.txt")
        export = [python, MODELS / "export-textured-models.py"]
        if args.rust_dir:
            export.extend(["--rust-dir", args.rust_dir.resolve()])
        if args.regenerate_assets:
            export.append("--force")
        run(*export)
    else:
        print("Reusing the local model pack. Use --regenerate-assets to replace it.", flush=True)

    run(cmake, "-S", ".", "-B", BUILD, "-A", "x64",
        "-DRUST_LITEMATICA_BUILD_DLL=ON", "-DBUILD_TESTING=ON")
    build = [cmake, "--build", BUILD, "--config", "Release"]
    if args.regenerate_assets:
        build.append("--clean-first")
    run(*build)
    run(sys.executable, MODELS / "verify-assets.py", "--dll", DLL)
    run(cmake.with_name("ctest.exe"), "--test-dir", BUILD, "-C", "Release", "--output-on-failure")
    print(f"Built and checked {DLL}")


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        raise SystemExit(f"Step failed with exit code {error.returncode}. See the output above.") from error
