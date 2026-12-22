# Research R78: offscreen arrows, aim target priority and a live crosshair preview

Date: 2026-12-22

This round adds three things: edge arrows for enemies outside the view, a
target pick for the aim, and a live crosshair preview in the menu. Each idea
comes from tools and UI guides that people already use.

## Sources

1. MiDNiGHT docs - targeting priority: Least FoV, Least HP, Least Dist.
   https://docs.midnight.software/rivals/detailed_descriptions/
2. Sensory aimbot docs - aim priority: FOV, Distance, Health, Combined.
   https://sensory.ac/docs/valorant/features/aimbot
3. shatter.cc - Overwatch target priority: angle, distance or health.
   https://shatter.cc/blog/overwatch-target-priority
4. m39d/crosshair-overlay - a settings window with a live preview.
   https://github.com/m39d/crosshair-overlay
5. Crosshair editor guide (hurryapp) - every change updates the preview and
   the live crosshair at once.
   https://hurryapp.uk/crosshair/wiki/crosshair-editor/
6. LightCrosshair settings - preview zoom at fit, 1x, 2x or 4x.
   https://github.com/PrimeBuild-pc/LightCrosshair/blob/main/docs/SETTINGS.md
7. Crosshair Ultra - "Live preview - see your changes instantly as you edit."
   https://apps.microsoft.com/detail/9nxxgx49240c
8. Off-Screen Indicator (Matthew Derek Rall) - an arrow at the screen edge
   points to the target; edge clamping uses a padding; behind-camera targets
   flip the viewport point.
   https://matthewderekrall.com/projects/offscreen-indicator/offscreen-indicator-view.html
9. Unity forum - 3D offscreen target indicator: draw an arrow on the edge of
   the screen.
   https://discussions.unity.com/t/3d-game-offscreen-target-indicator/640002

## What the references share

- **Target pick is a separate choice.** The filters (FOV, distance, team)
  decide who can be picked; the priority then picks one of them. The three
  common rules are closest to the crosshair, nearest in the world and lowest
  health. A downed player with zero health is not a target.
- **Edge arrows point the way to turn.** The arrow sits on an inset screen
  edge, along the line from the screen centre to the target. A target behind
  the camera still gets a clear spot on the edge. The distance text tells how
  far the target is.
- **A crosshair editor needs a live preview.** Every crosshair tool in the
  list shows the sight in the settings window and updates it on each change.
  A small preview can scale down when the sight is larger than the panel.
  A bright and a dark background show why the outline and the shadow matter.

## What changed

- `src/offscreen.hpp` holds the pure edge marker math: `edgeMarker` maps a
  world point to an inset screen edge and a unit direction, `arrowShape`
  builds the triangle. `render.cpp` draws up to eight arrows with the
  distance text in `drawEsp`, under the new `offscreen` setting.
- `src/targetinfo.hpp` adds `pickAimTarget`, `aimPriorityName` and
  `clampAimPriority`. `gameplay.cpp` uses the pick for the aim and the
  triggerbot. The new `aim_priority` setting picks crosshair, nearest or
  health. Downed players are skipped when health reads, and a player with no
  head point aims at the body point.
- `src/xhair.hpp` adds `previewScale`. `menu.cpp` draws the live preview in
  the simple visuals page and in the crosshair page header, with the same
  shape, colour, rgb speed, outline, shadow, opacity and breathe the overlay
  uses.
- `src/menu.cpp` adds the `offscreen arrows` row and the `priority` segment.
  The aim card moved up and the custom-preset note moved into the card hint,
  so the aim and trigger cards end above the footer.
- `tests.cpp` and `src/menu_test.cpp` cover the new math, settings and menu
  rows. `tests/fixtures/menu-720x680.png` is regenerated for the preview
  panel.

## Limits

- No live game or real match was used. The arrow math and the target pick are
  checked with fixed cameras and players in the native tests.
- The preview shows the sight at 1:1 when it fits the panel and scales it down
  when it does not; the label says so.
- Offscreen arrows are part of the ESP master switch and the overlay toggle
  key, like every other ESP element.
