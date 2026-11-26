# combat wraith

External ESP / aim tooling for **Combat Master** (Steam, app id `2281730`).
No injection, no DLL, no hooks inside the target process — it opens a handle, reads memory and draws in its own layered overlay.

```
Unity 6 / IL2CPP        -> GameAssembly.dll (managed assembly name: Project.dll)
Anti-cheat              -> in-house, user mode, no kernel driver
Overlay                 -> D3D11 flip-model swapchain + ImGui, WS_EX_LAYERED | WS_EX_TRANSPARENT
```

## Features

- **ESP** — boxes, health bars, distance, snaplines, per-team colours, distance cutoff.
- **Aimbot** — smoothed relative mouse movement, or direct angle write when a writable chain is configured.
- **Triggerbot** — fires when an enemy head sits inside a pixel radius around the crosshair.
- **Patches** — signature or RVA driven, byte-verified before every write.

## Layout

```
src/memory.hpp    process attach by module, RPM/WPM, chunked image read, pattern scan
src/sdk.hpp       IL2CPP object reader, transform chain, player list, camera, world-to-screen,
                  self-dump helpers (object classification + transform layout detection)
src/overlay.hpp   D3D11 layered click-through window + ImGui
src/main.cpp      modes, ESP, aimbot, triggerbot, patches, menu
offsets.json      every version-dependent number, hot-editable
third_party/      ImGui v1.91.5, nlohmann/json v3.11.3 (vendored, offline build)
```

## Build

```bat
build.bat
```

or

```bash
cmake -B build -A x64 && cmake --build build --config Release
```

Output: `build\combat-wraith.exe`, with `offsets.json` copied next to it.

## Modes

| Mode | What it does |
|---|---|
| *(none)* | overlay + menu, `INSERT` toggles mouse capture |
| `--verify` | state summary: static block, local player, camera, players, patch table |
| `--dump` | player list once |
| `--dump-classes` | walks the reachable IL2CPP objects (static block, local player, remote player) and prints every non-null slot as `class` / `object` / `pointer` / packed int+float, flags slots that look like a Transform, and emits a ready-to-paste `transform` block when it detects the real layout |
| `--scan-patches` | resolves the patch table against the live module and prints match counts plus candidate RVAs |

All modes share one state reader, so `--verify`, `--dump` and the overlay loop can never disagree about what the game looks like.

## How it finds the game

There is no hardcoded RVA for the player list. On start the tool reads `GameAssembly.dll`, walks its initialised sections and probes pointer-shaped values until one satisfies the IL2CPP object shape rules:

- `block + all_players` must be an IL2CPP object (first qword points at a class inside the module),
- `block + my_player` and `block + 0x10` must be null or such an object,
- the player list must be walkable and bounded.

`player.root_static` can pin a known-good RVA to skip the scan.

## Offsets

| Key | Meaning |
|---|---|
| `player.my_player` / `all_players` | `PlayerRoot` static fields (`0x8` / `0x18`) |
| `player.health` / `team_id` | `0xB8` / `0xE0` |
| `player.head_hitbox` / `body_hitbox` | transform pointers `0x58` / `0x50` |
| `transform.local_rotation / local_position / local_scale / father` | Unity 2022+/6 layout `0x40 / 0x50 / 0x5C / 0x70` |
| `camera.yaw_chain` / `pitch_chain` | pointer chains to engine aim angles; empty = derive from head rotation |
| `patches[]` | `signature` (with `??` wildcards) or `rva`, plus `original` / `patched` bytes |

After a game update run `--dump-classes` **in a match**: it prints the real transform layout and a JSON block to paste. `--verify` afterwards confirms the chains read sane players.

## Patch table

Signatures are authoritative. A lone RVA is accepted only while the bytes on disk still match `original`, and the app refuses to write otherwise.

Current state on build `21934483` (July 2026 client), measured with `--scan-patches`:

| Patch | Signature | Matches | Status |
|---|---|---|---|
| `infinite_ammo` | `42 89 7C C2 20` | 4 | ambiguous |
| `infinite_grenades` | `89 7C C2 20` | 175 | ambiguous |
| `posec_ammo` | `89 7C C2 20` | 175 | ambiguous |
| `no_recoil_headbob` | `44 89 77 54` | 0 | no match |

All four are **unresolved**: the 2024 windows are too short to identify a single instruction. To fix one, take 16–40 bytes around the instruction in a fresh dump, replace `signature`, and re-run `--scan-patches` until it reports exactly one match.

## Status

- Compiles clean with `cl /W4 /permissive- /std:c++20`: no warnings.
- Live-tested: attach, static-block discovery, local-player pointer, all diagnostic modes.
- In-match ESP and aim behaviour are still unvalidated on the current build.
