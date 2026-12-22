# Rust Litematica

Rust Litematica saves bases from the game *Rust* as blueprints. A layout keeps each piece’s type, grade, position and rotation relative to a shared origin. That lets you move or rotate the whole design and compare it with a set of observed pieces. A base project can also hold several stages, such as a starter base and its first expansion.

This repository contains the **P60 Windows x64 DLL source**, the bundled renderer, asset tools, tests and sample blueprints. The DLL entry point is `DllMain` in [validator.cpp](src/client/p60/validator.cpp). The [client CMake project](src/client/p60/CMakeLists.txt) builds `RustSilentBuildC2U1P60.dll`.

[Build the DLL](#build-the-dll) · [Manual build](#manual-build) · [Offline tests](#offline-tests) · [Troubleshooting](#troubleshooting)

[Watch Rust Litematica in use on YouTube](https://www.youtube.com/watch?v=mt2ucuVeOxk)

![P60 blueprint library showing a 32-piece bunker and a two-stage base with 3D thumbnails](docs/client/p60/menu-library-check.png)

*The blueprint library in the P60 development client.*

## Build the DLL

> **Version compatibility.** P60 targets a specific Rust build. The client checks `GameAssembly.dll`, `UnityPlayer.dll` and the game metadata against the fingerprints in [validator.cpp](src/client/p60/validator.cpp) and [capture_test.h](src/client/p60/capture_test.h). A newer installation can supply usable models and still fail these checks. Building and running the offline tests does not establish in-game compatibility.

### Install the prerequisites

Use Windows x64 and a writable folder with several GB free. Install these tools before opening PowerShell.

1. [Git for Windows](https://git-scm.com/install/windows) to clone the repository. You can also download and unpack the source ZIP from GitHub.
2. [Visual Studio or Build Tools](https://visualstudio.microsoft.com/downloads/) with the **Desktop development with C++** workload. Include the x64 MSVC compiler, **C++ CMake tools for Windows**, and a Windows 10 or 11 SDK with the resource compiler and `fxc.exe`. [Microsoft's CMake setup guide](https://learn.microsoft.com/en-us/cpp/build/cmake-projects-in-visual-studio)
3. [64-bit Python for Windows](https://www.python.org/downloads/windows/) with pip and venv. Python 3.14 is the tested version. The build helper requires 3.11 or newer.
4. A local Steam installation of **Rust**. The first build reads the installed game's `Bundles\shared` folder and downloads the Python dependencies from PyPI. No game process, server, admin account, research directory or Git LFS download is needed.

The clean build was tested with Visual Studio 2026, MSVC 19.51, Windows SDK 10.0.28000.0, CMake 4.3.1, Python 3.14 and UnityPy 1.25.4.

### Clone and build

In PowerShell, run the following from the directory where you want the project. If you already have a checkout, open PowerShell in the folder containing `build.py` and run just the last command.

```powershell
git clone https://github.com/CantReverse/rust-litematica.git
Set-Location .\rust-litematica
py -3.14 .\build.py
```

The default game directory is `C:\Program Files (x86)\Steam\steamapps\common\Rust`. If Steam uses another library, supply the folder that contains `Bundles` on your first build.

```powershell
py -3.14 .\build.py --rust-dir "D:\SteamLibrary\steamapps\common\Rust"
```

**Output** — `build\client\Release\RustSilentBuildC2U1P60.dll`

The [build helper](build.py) creates an isolated Python environment under `build\assets-env`, installs [UnityPy](src/client/p60/models/requirements.txt), and generates the model pack locally. Loading the game bundles can take several minutes. CMake then compiles the x64 Release DLL and two offline tests. The helper checks all 144 model slots, material references and texture hashes, verifies the complete pack inside the DLL, and runs CTest. Look for `100% tests passed` and `Built and checked` followed by the output path.

Run `py -3.14 .\build.py` again after source changes. It reuses the local pack. To replace the pack after a game update, run `py -3.14 .\build.py --regenerate-assets` and supply `--rust-dir` again if needed. This also requests a clean rebuild. The exporter reads the installation without modifying it.

### Manual build

These commands do the same work in separate steps. Use a Visual Studio Developer PowerShell at the repository root with `cmake` and `ctest` on PATH. Use the CMake version bundled with your Visual Studio installation, at least 3.21. Stop at the first failed command.

```powershell
$models = ".\src\client\p60\models"
py -3.14 -m venv .\build\assets-env
$python = ".\build\assets-env\Scripts\python.exe"
& $python -m pip install -r "$models\requirements.txt"
& $python "$models\export-textured-models.py"
cmake -S . -B build -A x64 -DRUST_LITEMATICA_BUILD_DLL=ON -DBUILD_TESTING=ON
cmake --build build --config Release
& $python "$models\verify-assets.py" --dll ".\build\client\Release\RustSilentBuildC2U1P60.dll"
ctest --test-dir build -C Release --output-on-failure
```

For a custom Steam folder, append `--rust-dir "D:\SteamLibrary\steamapps\common\Rust"` to the exporter command. If the pack already exists, skip the environment, dependency and export steps and run the verifier with your installed Python. Use `--force` on the exporter only to replace the pack. The older `generate-models.py` script produces a different geometry format and is outside the P60 build.

The CMake target for just the DLL is `RustSilentBuildC2U1P60`. After configuration you can run `cmake --build build --config Release --target RustSilentBuildC2U1P60` to skip the tests.

### Troubleshooting

| Symptom | What to check |
| --- | --- |
| PowerShell cannot find `py` | Run `python --version`. If it reports a compatible 64-bit installation, substitute `python` for `py -3.14`. |
| CMake cannot find Visual Studio, `rc.exe` or `fxc.exe` | In Visual Studio Installer, select **Modify** and check the C++ workload, CMake tools and Windows SDK. Reopen Developer PowerShell. |
| Missing `content.bundle`, `assetscenes.bundle` or `textures.*.bundle` | Check the Rust directory passed to `--rust-dir`. It should contain `Bundles\shared` with these files. |
| Missing prefab or unsupported texture format | The installation may use a different asset catalog. Check the reported item against the installed version. Keep any working pack until the export succeeds. |
| CMake only built tests | Generate the pack, then rerun the configuration with `-DRUST_LITEMATICA_BUILD_DLL=ON`. The helper sets this explicitly. |
| DLL contains a stale pack | Run `cmake --build build --config Release --clean-first` and rerun the verifier. |
| CMake reports a generator or architecture mismatch | Use a fresh build directory for the x64 Visual Studio generator. Keep the same directory in the build, verification and test commands. |

### Local files

The model pack (`src/client/p60/models/model-assets.bin`, about 360 MB) and its `texture-evidence.local.json` record stay on the build machine. The checked-in evidence files describe the original P60 build. Another Rust version can produce a different pack size and SHA-256. The compiled DLL embeds the pack. Keep both local, along with PDBs, configuration files and captures. The source tree includes the generated C++ headers needed to compile without regeneration.

## Explore a blueprint

From the repository root, run this in PowerShell to see what goes into the reference 2×2 base.

```powershell
$layout = Get-Content -Raw -LiteralPath './blueprints/default-2x2.blueprint.json' | ConvertFrom-Json
$layout.pieces |
    Group-Object { [IO.Path]::GetFileNameWithoutExtension($_.prefab) } |
    Sort-Object Name |
    Select-Object Name, Count
```

The example contains four foundations, seven walls, one doorway frame and four floors. [Open the 2×2 blueprint](blueprints/default-2x2.blueprint.json)

| Saved layout | Building pieces | Deployables |
| --- | ---: | ---: |
| [Default 2×2](blueprints/default-2x2.blueprint.json) | 16 | 0 |
| [2×2 bunker](blueprints/2x2bunker.blueprint.json) | 32 | 7 |
| [Newtest](blueprints/newtest.blueprint.json) | 26 | 0 |
| [Stackshack](blueprints/stackshack.blueprint.json) | 29 | 1 |
| [Two-stage base](blueprints/base-51695937.base.json) | 29 in Starter, 91 in Expansion 1 | 0 |

## How the files work

A `*.blueprint.json` file describes one layout. Each building piece has a blueprint-local ID, a prefab identifier, a grade, and a pose relative to the origin piece. Positions use metres with X right, Y up and Z forward. Rotations use quaternions in `x, y, z, w` order. Version 2 layouts can also record deployable placements.

A `*.base.json` file holds named stages in build order. Each stage is a complete blueprint including the pieces from earlier stages. In the example above, the expansion contains 91 pieces in total.

The preview applies a common anchor and yaw to the layout. It compares prefab, position, orientation and grade to distinguish a missing piece, a lower-grade match, a completed piece or a conflicting observation. [Blueprint reader and matching](src/client/p60/preview_core.h) · [Staged project format](src/client/p60/base_project.h)

## Offline tests

To run only the blueprint and settings tests without Rust or Python, use a Visual Studio Developer PowerShell from the repository root.

```powershell
cmake -S . -B build/offline -A x64 -DRUST_LITEMATICA_BUILD_DLL=OFF -DBUILD_TESTING=ON
cmake --build build/offline --config Release
ctest --test-dir build/offline -C Release --output-on-failure
```

The blueprint test opens the 16-piece 2×2 and checks placement transforms, grade and orientation matching, ambiguous observations, malformed input and clipping. The Windows settings test checks saving and reloading preferences. Both run offline using files in the checkout.

## Project layout

| Path | Contents |
| --- | --- |
| `blueprints/` | The five saved layouts listed above. |
| `src/client/p60/` | P60 DLL entry point, client integration, generated headers, blueprint library, capture, construction, rendering and settings. |
| `src/client/p60/models/` | Model asset tools, catalog metadata and validation records. |
| `src/client/p60/tests/` | Offline checks and additional, opt-in development test targets. |
| `docs/` | Product requirements and P60 visual comparisons. |
| `third_party/drizzy/` | Rendering library, fonts and bundled dependency notices. |

Packaged builds under `releases/`, research captures and server worlds under `research/`, and historical files under `archive/` stay local. [Product requirements](docs/project-requirements.md) · [P60 marker rendering comparison](docs/client/p60/marker-stability-check.png)
