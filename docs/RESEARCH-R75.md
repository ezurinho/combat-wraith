# Research R75: crosshair opacity and what 1.28.0 closes

Date: 2026-12-22

R74 compared crosshair overlays and closed the RGB speed gap. Every tool in
that comparison also lets the player dim the sight: opacity is one of the
few controls shared by the free and the paid apps. combat-wraith drew the
crosshair at fixed full strength. This note checks the current sources and
lists the gap this round closes.

## Sources

1. Crosshair EDGE Lite on Steam (free) - five shapes and eight sliders
   including Opacity ("Gap, Length, Thickness, Outline, Rotate, Opacity, Blur,
   and Scale"), presets and hotkeys.
   https://www.crosshairedge.com/crosshair-edge-lite
   https://store.steampowered.com/app/4815580/Crosshair_EDGE_Lite/
2. Crosshair EDGE (Steam, 5.99 USD) - up to nine layers, each with its own
   colour, outline, opacity, scale and blur; no game memory access.
   https://crosshairedge.com/
3. HudSight on Steam (7.99 USD; 7 USD direct) - change colour, opacity, offset
   and size straight from the menu, layers with outline and blur, reactive
   animations.
   https://store.steampowered.com/app/1477830/HudSight__crosshair_overlay/
   https://hudsight.com/
4. CrossOver (free, open source) - 530 crosshairs; "Size, color, opacity and
   the center dot are all yours to change."
   https://crossover.lacy.sh/
5. CrossX Overlay pricing (December 2026) - free plan includes "Basic size,
   color, and opacity controls"; Pro is 14.99 USD perpetual or 3.99 USD a year.
   https://crossxoverlay.com/pricing
6. Crosshair overlay apps compared (November 2026) - Crosshair X 9.99 USD list
   (designer with lines, dots, outlines, opacity and animations), CrossOver
   free, Simple Sight free, HudSight 7.99 USD, Crosshair V2 free, Crosshair
   Magic 4.99 USD, ChrossX 1.99 USD.
   https://www.chrossx.io/blog/best-crosshair-overlay-apps
7. Crosshair Overlay Plus (Microsoft Store) - 256 designs; "Customize colors,
   size, line thickness and opacity live"; hide while aiming.
   https://apps.microsoft.com/detail/9p99wmz6m15z
8. Crosshair Patch (free, 466 crosshairs) - colour and performance tools sit
   behind Pro, so opacity is not free there. Used as the counter-example that
   keeps a dimmer from being taken for granted.
   https://crosshairpatch.com/

## What the tools share and where they differ

| Tool | Price | Opacity | Notes |
| --- | --- | --- | --- |
| Crosshair EDGE Lite | free | yes, slider | 5 shapes, 8 sliders, presets |
| Crosshair EDGE | 5.99 USD | yes, per layer | up to 9 layers, bullet counter |
| HudSight | 7.99 USD | yes, per layer | reactive animations, editor |
| CrossOver | free | yes | 530 built in, image import |
| CrossX Overlay | free / 14.99 USD Pro | yes, in free plan | Pro adds shapes, images, profiles |
| Crosshair X | 9.99 USD | yes | designer, Workshop, Game Bar route |
| Crosshair Overlay Plus | store app | yes | 256 designs, hide while aiming |
| Crosshair Patch | free / Pro | Pro only | 466 free crosshairs |
| combat-wraith 1.27.0 | free | no | fixed alpha: fill 255, outline 190, shadow 110 |
| combat-wraith 1.28.0 | free | yes, slider | 20..100 %, scales fill, outline and shadow |

## Gap closed in 1.28.0

- A tenth row, `opacity` (20..100 %, default 100), in the shape card on the
  crosshair page (advanced mode). One slider scales the fill, the dark
  outline and the drop shadow together through `xhair::opacityAlpha`, so a
  dimmed sight keeps its shape, colour, RGB speed and shadow proportions.
- Input below 20 clamps to 20 and above 100 clamps to 100; a file without the
  key keeps full strength, so old settings look exactly as before. Presets
  leave the opacity alone, like breathe, outline px and shadow.
- The shape rows are 28 px high (was 30) so the ten-row card still ends at
  620 px, above the footer hints. A `menu-clicks` check guards the bottom
  edge and the slider drag at both ends.
- Saved as `crosshair_opacity` (float percent), written by `saveSettings`,
  clamped by `loadSettings`, carried by export/import and listed as a known
  key for `--settings-check`.

## What was skipped and why

- Per-layer opacity and a full HSV picker (Crosshair EDGE, HudSight): the
  sight is a single shape, not a layer stack.
- Hide while aiming / reactive animations (Crosshair Overlay Plus, HudSight):
  they need live fire or ADS state inside the game and cannot be checked in
  the headless tests.
- Blur and rotation (Crosshair EDGE): no text or screenshot proves a blur
  radius on the overlay without a live capture; skipped.
- Opacity in simple mode: simple keeps the three crosshair rows on purpose;
  dimming is a fine-tune control and lives with the shape rows.

## Not verified

- No live Combat Master or MuMu session was used. The checks are the native
  unit tests (`xhair` alpha and clamp, settings round trip) and the headless
  menu click tests; the overlay draw call compiles in the Windows build.
