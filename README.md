# combat wraith

External ESP / aim tooling for **Combat Master** (Steam, app id `2281730`).
No injection, no DLL, no hooks inside the target process — it opens a handle, reads memory and draws in its own layered overlay.

```
Unity 6 / IL2CPP        -> GameAssembly.dll (managed assembly name: Project.dll)
Anti-cheat              -> in-house, user mode, no kernel driver
Overlay                 -> D3D11 flip-model swapchain + ImGui, WS_EX_LAYERED | WS_EX_TRANSPARENT
```

## Risk

This tool reads another process's memory and draws an overlay in an online game
with an anti-cheat. Using it can get the account banned and may carry legal
exposure. The repository is private; treat it as research, not a product, and
do not run it on an account you care about. The [LICENSE](LICENSE) grants no
reuse and no use against an account you do not own or control.

## Features

- **ESP** — boxes, health bars, distance, snaplines, per-team colours, distance cutoff.
- **Radar** — 2D blip map drawn from the player list alone, rotated with your own yaw; works without a camera.
- **Aimbot** — smoothed relative mouse movement, or direct angle write when a writable chain is configured.
- **Triggerbot** — fires when an enemy head sits inside a pixel radius around the crosshair.
- **Patches** — signature or RVA driven, byte-verified before every write.
- **Calibration** — solves transform, health, team and camera offsets in the running game.

## Download for Windows

GitHub Releases publishes `CombatWraith-*-windows-x64.zip` and the bare
`combat-wraith.exe`, with `SHA256SUMS.txt`. These are unsigned preview
builds, so Windows may warn. Download the zip: it carries
`offsets.default.json`; the first launch copies it to `offsets.json`, so the
calibrated file has somewhere to live.

`combat-wraith.exe --version` prints the packaged version without opening the
game, the overlay, or reading another process. `combat-wraith.exe --help` lists
every flag, including `--menu`, `--capturable` and `--solid`. The release runs
both before publishing.

### Upgrade and rollback

Starting with 1.1.4 settings live in `settings.json`, not in `offsets.json`.
Extract the new zip over the old folder: the archive carries
`offsets.default.json`, so it does not replace your calibrated `offsets.json`,
and the first launch reads the old `settings` block once and writes
`settings.json`. Back up both files before a version jump. Fresh installs start
from `offsets.default.json` and create `offsets.json` on first launch. To roll
back to 1.1.3 or older, keep the previous folder or download the older build
and put your pre-upgrade `offsets.json` beside it: those builds read settings
from `offsets.json` and ignore `settings.json`. If you no longer have that
file, copy the `settings` object from `settings.json` into `offsets.json`
before launching the old build.

## Quick start

```bat
build.bat
build\combat-wraith.exe
```

`offsets.json` is copied next to the exe, so `build\` is a self-contained folder.
The menu opens with `INSERT`; aim and trigger only fire while the menu is closed.
Settings save on exit and from the Config tab.

## Menu

The interface is a sidebar plus cards, not a stack of stock ImGui widgets: one
row owns one setting, the label sits on the left and the control is right
aligned, so every page lines up without positioning anything by hand.

- **Navigation** — six grouped items with stroke icons and one accent pill that
  glides to the selected page instead of six separate highlights.
- **Controls** — animated pill toggles, sliders with a gradient fill, a live
  value chip you can click to type an exact number, custom dropdowns, key chips
  that pulse while they wait for a key, and a segmented preset control.
- **Motion** — every state change (hover, toggle, page, pill, reveal) goes
  through one exponential smoothing helper, so it looks the same at 30 and
  240 fps and costs nothing once it settles.
- **Icons** — drawn as stroke polylines on a 16x16 grid, so they need no icon
  font, no atlas space and stay sharp at any size.
- **Tokens** — colours, radii and metrics live in `theme.hpp`; the accent violet
  means "interactive", the cold cyan means "this value came from the game".

`--shot <file.png>` renders the menu offscreen with no game attached and writes a
PNG. `--page <0-5>` picks the page. It is how the layout was tuned and it runs in
CI, so a broken page fails the build instead of shipping.

```bash
combat-wraith --shot menu.png --page 1
```

## Layout

```
src/memory.hpp    process attach by module, RPM/WPM, chunked image read, memchr pattern scan
src/sdk.hpp       IL2CPP reader, mob-view chain, PlayerHealth indirection, camera view matrix,
                  transform-layout detection, calibration solvers
src/overlay.hpp   layered click-through window: D3D11 to an offscreen target, read back into a
                  DIB and composited with UpdateLayeredWindow for per-pixel alpha
src/theme.hpp     design tokens: palette, radii, metrics and the three Poppins sizes
src/widgets.hpp   the widget kit: cards, rows, toggles, sliders, combos, key chips,
                  a gliding nav pill and stroke icons, all drawn from the public API
src/fonts_poppins.h  Poppins 15/17/21 embedded as raw TTF arrays (SIL OFL 1.1)
src/main.cpp      entry point: flags, attach, bootstrap, mode dispatch, overlay loop
src/config.cpp    settings, patch table, signature/RVA resolution, write gate
src/gameplay.cpp  state reader, aimbot, triggerbot, worker thread
src/render.cpp    ESP, radar, HUD and the menu pages
src/modes.cpp     diagnostic output for --verify/--dump/--dump-classes/--calibrate
src/trace.cpp     streaming per-frame recorder for offline analysis
src/shot.cpp      offscreen menu renderer behind --shot (D3D11 to a PNG, no game)
offsets.json      every version-dependent number, hot-editable
third_party/      ImGui 1.90 WIP from the LianFlow kit (with its imgui_settings.h),
                  nlohmann/json v3.11.3 (vendored, offline build)
```

## Run

```bat
run.bat
```

Starts `build\combat-wraith.exe` from the project folder, so `offsets.json` is
always found no matter where the shell is.

While a match is running:

```bat
prepare.bat
```

Waits for the match, dumps the reachable objects, calibrates the transform /
health / camera offsets and rewrites `offsets.json`. Output goes to
`prepare.txt`; nothing else needs to be typed.

## Build

```bat
build.bat
```

or

```bash
cmake -B build -A x64 && cmake --build build --config Release
```

Output: `build\combat-wraith.exe`, with `offsets.json` copied next to it.

The vendored ImGui compiles at `/W0` in its own pass because the kit's tree is
not `/W4`-clean; everything under `src\` still builds with `/W4 /permissive-`.
Three edits were needed to make the kit's tree compile in conforming mode:
`IMGUI_ENABLE_FREETYPE` is off (their FreeType binaries are not in the zip), its
settings header renamed `default` to `default_color`, and one `GetColorU32` call
in `imgui_widgets.cpp` got an explicit `ImVec4` cast.

The Aimbot tab opens with three presets - `Legit`, `Semi-rage`, `Rage` - that
rewrite the aim, trigger and ESP sliders in one click and save themselves right
after. The button of the profile whose values are live is highlighted and named
next to the row; move anything and the row says `custom` instead.

```bat
tests.bat
```

Compiles `tests.cpp` plus `fixture.cpp` and runs the assertions over the pure
helpers (projection, camera origin, pattern scan, byte parsing, offset
plausibility) and the integration tests, without the game or the overlay. Exit
code 0 means every check passed.

The integration tests spawn a second copy of the test binary (`--fixture`), which
builds an arena shaped like an IL2CPP process: a module-resident static block
slot, `List<Player>` with an array object, mob views, transforms carrying a
quaternion/position/scale/father, a `PlayerHealth` object and a camera controller
with a world-to-camera matrix. The parent then attaches with the real
`ReadProcessMemory` path, so `bootstrap`, `readPlayers`, `findHealth`, `findTeam`
and `findCamera` are exercised end to end. The second fixture puts the camera
1.3 km from the player to prove `findCamera` rejects an absurd origin.

## Modes

| Mode | What it does |
|---|---|
| *(none)* | overlay + menu, `INSERT` toggles mouse capture |
| `--verify` | state summary: static block, local player, camera, players, patch table |
| `--dump` | player list once |
| `--dump-classes` | walks reachable IL2CPP objects, classifies every slot, detects the real Transform layout |
| `--calibrate` | solves transform layout, health field, team field and the camera matrix; `--write` persists them |
| `--scan-patches` | resolves the patch table, prints match counts, candidate RVAs and widened unique windows |
| `--trace <s>` | records players, camera and transform every 16 ms for `<s>` seconds into `--out` (default `trace.json`); `--wait` holds until a match appears |
| `--menu` | starts with the overlay menu already open |
| `--capturable` | keeps the overlay inside screen captures (diagnostics only) |
| `--solid` | fills the overlay instead of staying transparent (diagnostics only) |
| `--shot <png>` | renders the menu offscreen to a PNG, no game needed (diagnostics only) |

All modes share one state reader, so they can never disagree about what the game looks like.

## Object chains

```
PlayerRoot static block
 ├─ my_player  (0x8)   -> local PlayerRoot
 └─ all_players(0x18)  -> List<PlayerRoot>

PlayerRoot
 ├─ head_hitbox (0x58) -> Transform        (0.30.2: the hitbox itself, not a container)
 ├─ body_hitbox (0x50) -> Transform / hitbox component
 ├─ player_health (0xB8) -> PlayerHealth object -> health float (offset solved live)
 └─ camera_controller (0x48) -> controller -> Camera object -> worldToCameraMatrix
```

`mob_view` is set to `0` in the shipped `offsets.json`, which turns the
`PlayerMobView` chain off (`sdk.hpp` defaults it to `0x58`, and only the JSON can
disable it). On 0.30.2 `PlayerRoot+0x58` is the head hitbox itself, so reading it
as a container pointer only yields garbage. Head and body come straight from
`head_hitbox` / `body_hitbox`; `--calibrate` is what would re-enable the mob chain
if a build ever moves it back behind a container.

`PlayerRoot+0xB8` is a **pointer**, not a health value: reading it as a float is why early builds showed garbage health. Health is read through the indirection when `health_value` is set, with a fallback to the direct float.

The camera path is exact: the ESP reads the camera's `worldToCameraMatrix`, derives `right/up/forward` and the camera origin from its rows, and projects with that basis. Only when the matrix is unavailable does it fall back to head rotation + FOV.

## How it finds the game

No hardcoded RVA for the player list. On start the tool reads `GameAssembly.dll`, walks its initialised sections and probes pointer-shaped values until one satisfies the IL2CPP object shape rules:

- `block + all_players` must be an IL2CPP object (first qword points at a class inside the module),
- `block + my_player` and `block + 0x10` must be null or such an object,
- the player list must be walkable and bounded.

## Calibration

`--calibrate` (in a match, not in the menu) reports and can persist:

| Solver | Method |
|---|---|
| Transform layout | scan a live Transform for a unit quaternion, finite position, sane scale and a father of the same class |
| Health | walk the `PlayerHealth` object for a float equal to 100, else the largest value ≤ 100 |
| Team | scan PlayerRoot fields for an int in `0..4` that differs between players |
| Camera | scan the camera controller for an object whose row-orthonormal 4×4 sits at some offset, then derive the origin |

```bash
combat-wraith --calibrate          # report only
combat-wraith --calibrate --write  # persist into offsets.json
```

## Client protection notes (0.30.2, July 2026)

From the public dump thread for this build:

- `GameAssembly.dll` is the on-disk name again and appears packed / semi-encrypted,
- `global-metadata.dat` is embedded and encrypted,
- **IL2CPP engine structs are scrambled**: dummy fields added, order changed — stock Unity headers (and hardcoded Transform offsets) are unreliable.

That is why the transform offsets in `offsets.json` are marked unverified and why `--calibrate` exists: it derives them from the live process instead of trusting a header.

## Status

- Compiles clean with `cl /W4 /permissive- /std:c++20`: no warnings.
- The menu renders and every page is checked offscreen by `--shot`, which CI runs on each push: sidebar, cards, controls, icons and the reveal animation all render without a game attached. What that does not prove is how it looks over a live frame, which is the only part left to see in a match.
- Live-verified on build `21934483` / July 2026 client: attach, static-block discovery, object classification, calibration run (menu shows no mob view — expected), patch resolution and 32-byte signature widening (0.4 s per full-module sweep).
- **Not yet verified in a match**: transform layout detection, health/team solvers, camera matrix discovery, ESP and radar rendering.
- Patch table stays unresolved: 2024 windows are too short, and the widened candidates need a live test to pick the right one.
