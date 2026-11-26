# combat wraith

External, read-only-first ESP / aim tooling for **Combat Master** (Steam, app id `2281730`).
No injection, no DLL, no hooks inside the target process — it opens a handle, reads memory and draws in its own layered overlay.

```
Unity 6 / IL2CPP        -> GameAssembly.dll (managed assembly name: Project.dll)
Anti-cheat              -> in-house, user mode, no kernel driver
Overlay                 -> D3D11 flip-model swapchain + ImGui, WS_EX_LAYERED | WS_EX_TRANSPARENT
```

## What it does

- **ESP** — boxes, health bars, distance, snaplines, per-team colours, distance cutoff.
- **Aimbot** — two modes: smoothed relative mouse movement, or direct angle write when a writable chain is configured.
- **Triggerbot** — fires when an enemy head sits inside a pixel radius around the crosshair.
- **Patches** — byte-verified code patches (ammo, grenades, head bob). The original bytes are checked before any write; a mismatch is refused and reported.

## Layout

```
src/memory.hpp    process attach by module, RPM/WPM, chunked module image read, pattern scan
src/sdk.hpp       IL2CPP object reader, transform chain, player list, camera, world-to-screen
src/overlay.hpp   D3D11 layered click-through window + ImGui
src/main.cpp      ESP, aimbot, triggerbot, patches, menu, --verify / --dump
offsets.json      every version-dependent number, hot-editable
third_party/      ImGui v1.91.5, nlohmann/json v3.11.3 (vendored, offline build)
```

## Build

MSVC (Visual Studio 2019+):

```bat
build.bat
```

CMake alternative:

```bash
cmake -B build -A x64
cmake --build build --config Release
```

Output: `build\combat-wraith.exe`, with `offsets.json` copied next to it.

## Run

```bash
build/combat-wraith.exe --verify   # diagnostics: static block, local player, camera, players
build/combat-wraith.exe --dump     # print the player list once
build/combat-wraith.exe            # overlay + menu
```

`INSERT` toggles the menu and mouse capture. `RMB` aims, `MB4` triggers by default; both are configurable in `offsets.json`.

## How it finds the game

There is no hardcoded module RVA for the player list. On start the tool reads `GameAssembly.dll`, walks its initialised sections and probes pointer-shaped values until one satisfies the IL2CPP object shape rules:

- the value at `block + all_players` must be an IL2CPP object (its first qword points at a class inside the module),
- `block + my_player` and `block + 0x10` must be null or such an object,
- the player list must be walkable and bounded.

That found block is the `PlayerRoot` static-field block. A known-good RVA can be pinned in `player.root_static` to skip the scan.

## Offsets

Everything version-dependent lives in `offsets.json`:

| Key | Meaning |
|---|---|
| `player.my_player` / `all_players` | `PlayerRoot` static fields (`0x8` / `0x18`) |
| `player.health` / `armor` / `team_id` | `0xB8` / `0xC0` / `0xE0` |
| `player.head_hitbox` / `body_hitbox` | transform pointers `0x58` / `0x50` |
| `transform.local_rotation / local_position / local_scale / father` | Unity 2022+/6 layout `0x40 / 0x50 / 0x5C / 0x70` |
| `camera.yaw_chain` / `pitch_chain` | pointer chains to engine aim angles; empty = derive from head rotation |
| `patches[]` | `rva`, `original`, `patched` bytes |

After a game update: run `--verify` while in a match. Bad positions or zero players means the transform block moved — fix those four keys first, they are the only ones that change between Unity revisions.

## Status

- Compiles clean with `cl /W4 /permissive- /std:c++20`: no warnings.
- Live-tested against build `21934483` / July 2026 client: attach, static-block discovery and local-player pointer resolve.
- In-match ESP and aim behaviour are not yet validated on that build; the patch table carries 2024 RVAs and will refuse to apply once the bytes differ.
