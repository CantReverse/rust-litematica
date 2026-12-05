# Rust Litematica

Rust Litematica saves bases from the game *Rust* as blueprints. A layout keeps each piece’s type, grade, position and rotation relative to a shared origin. That lets you move or rotate the whole design and compare it with a set of observed pieces. A base project can also hold several stages, such as a starter base and its first expansion.

[Watch Rust Litematica in use on YouTube](https://www.youtube.com/watch?v=mt2ucuVeOxk)

![P60 blueprint library showing a 32-piece bunker and a two-stage base with 3D thumbnails](docs/client/p60/menu-library-check.png)

*The blueprint library in the P60 development client. This repository contains the offline blueprint tools, preview and rendering source, and sample layouts.*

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

## Build and test

On Windows, use a Visual Studio Developer PowerShell with the C++ desktop tools, a Windows SDK and CMake 3.21 or newer. From the repository root, run

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The blueprint test opens the 16-piece 2×2 and checks placement transforms, grade and orientation matching, ambiguous observations, malformed input and clipping. The Windows settings test checks saving and reloading preferences. Both run offline using files in the checkout.

## Project layout

| Path | Contents |
| --- | --- |
| `blueprints/` | The five saved layouts listed above. |
| `src/client/p60/` | C++ blueprint library, staged projects, guide geometry, rendering and settings. |
| `src/client/p60/models/` | Model asset tools, catalog metadata and validation records. |
| `src/client/p60/tests/` | Offline regression checks built by the root CMake project. |
| `docs/` | Product requirements and P60 visual comparisons. |
| `third_party/drizzy/` | Rendering library, fonts and bundled dependency notices. |

The full development workspace also holds the game-integrated client, packaged builds under `releases/`, server worlds and research data under `research/`, the original model asset pack, and the source history under `archive/`. Those materials stay on the development machine. The root CMake project builds the offline checks independently of them. [Product requirements](docs/project-requirements.md) · [P60 marker rendering comparison](docs/client/p60/marker-stability-check.png)
