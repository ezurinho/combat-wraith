# Research R74: crosshair overlays and what 1.27.0 closes

Date: 2026-12-21

The crosshair in combat-wraith is one card of the overlay: styles, colours,
size, outline, shadow, breathe and the RGB wheel. This note compares it with
the crosshair tools players already pay for, and lists the gap this round
closes.

## Sources

1. Crosshair X on Steam - designer with lines, dot, outline, colour, opacity
   and animations, image upload, community designs, exclusive fullscreen
   through the Xbox Game Bar; list price 9.99 USD.
   https://store.steampowered.com/app/1366800/Crosshair_X/
2. HudSight on Steam - pixel editor, vector shapes, image import, layers,
   reactive animations (firing, aiming, reloading), per-game settings,
   multi-crosshair hotkeys, offset/scale/lean; 7.99 USD on Steam.
   https://store.steampowered.com/app/1477830/HudSight__crosshair_overlay
3. Crosshair overlay apps compared (November 2026) - Crosshair X 9.99 USD,
   CrossOver free (530+ built in), Simple Sight free with Workshop, HudSight
   7.99 USD, Crosshair V2 free (6 shapes, 3 sizes, 7 colours), Crosshair
   Magic 4.99 USD.
   https://www.chrossx.io/blog/best-crosshair-overlay-apps
4. Free Crosshair X alternative comparison (December 2026) - Crosshair Patch
   free (466 crosshairs, builder), Crosshair X 9.99 USD, Crosshair V2 free
   (7 colours), HudSight 7.99 USD.
   https://crosshairpatch.com/compare/crosshair-x-alternative/
5. Crosshair EDGE - up to 9 layers, full HSV picker, opacity/blur/rotation
   per layer, right-click hide or preset swap, bullet counter; 5.99 USD.
   https://www.crosshairedge.com/custom-crosshair-app
6. OpenCrosshair (free, MIT) - line crosshairs with length, thickness, gap,
   outline, T style, centre dot and circle; pixel canvas; per-game presets;
   ADS show/hide rules.
   https://tu2525.github.io/projects/opencrosshair

## What the best tools share

- A small set of shapes plus length, gap, thickness and outline, which
  combat-wraith already has (styles, length, gap, thickness, outline px,
  centre dot, shadow, breathe, four presets).
- Colour choice: paid tools ship a full picker or HSV pad; free tools stop at
  six or seven colours. combat-wraith gives six fixed tints plus a real RGB
  wheel whose speed the player can change (6 s, 3 s, 12 s).
- One thing every tool keeps in front of the player: the current state is
  readable without opening a second screen. In 1.26.0 the advanced look card
  named the RGB speed, but the simple card did not, and the hint lagged one
  repaint behind the click.

## Gap closed in 1.27.0

- The simple visuals crosshair card now cycles the RGB speed the same way the
  advanced look card does: press `rgb` again for fast (3 s), again for slow
  (12 s), again for normal (6 s). A simple-mode player no longer needs the
  advanced page to change the pace of the wheel.
- Both cards now build the hint from the colour and speed that the click of
  the same frame will leave armed, so pressing `rgb` reads
  `rgb speed: normal (click rgb)` at once and the next press reads
  `rgb speed: fast (click rgb)` on the press frame. This also fixes the
  `menu-clicks` check that failed in the Linux portable build of 1.26.0.
- Fixed colours keep the saved speed and hide the speed hint, in simple mode
  as in advanced mode.

## Left for later

- Full HSV picker and layered crosshairs (Crosshair X, HudSight, EDGE).
- Reactive crosshair on fire or reload (HudSight, Crosshair X).
- Per-weapon presets switched by a hotkey (HudSight, EDGE, OpenCrosshair).
- No live game or MuMu session was used; the checks are the headless menu
  tests and the software preview.
