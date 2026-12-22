# Research R76: a clearer look for the menu, the overlay and the replay

Date: 2026-12-22

The tool works, but the look was flat in the wrong way. Every surface was a
white wash on near-black. The selected state was a dark fill with white text.
The footer was one line of grey text. The replay page was a long stack of
cards with the same tiny uppercase label on each one. This round reads how
other game tools and web apps solve the same problems, then applies the
parts that fit a flat overlay with no gradients and no shadows.

## Sources

1. Vercel Web Interface Guidelines - focus rings, reduced motion, tabular
   numbers, sticky bars must not cover the focused element, skip links,
   `scroll-margin-top` on anchors, `theme-color` meta.
   https://raw.githubusercontent.com/vercel-labs/web-interface-guidelines/main/command.md
2. Game UI/UX skill - anchors and containers, one clear focus state, a
   primary action that looks primary, short labels, safe areas.
   https://alyn.dev/skills/game-ui-ux
3. Game UI design guide 2025 - visual hierarchy, contrast, recognition over
   recall, visible state, keyboard access.
   https://generalistprogrammer.com/tutorials/game-ui-design-complete-interface-guide-2025
4. Dark UI design best practices - dark grey surfaces instead of pure black,
   clear elevation steps, text contrast, one accent.
   https://nighteye.app/dark-ui-design/
5. Scope.gg CS2 demo viewer - 2D replay with overlays and match analysis in
   one page.
   https://scope.gg/
6. Leetify match details - a timeline tab beside the general match report,
   so a long report can be read in parts.
   https://leetify.com/app/match-details/d42d8ba4-2949-454a-895c-7b1c005fde48/details-timeline
7. Sticky mini player pattern - keep the playback controls in reach while the
   reader scrolls the long content below.
   https://aoneplayer.com/blog/sticky-mini-player
8. NN/g UI copy and keyboard shortcuts - name the action, show the key next
   to it, keep the wording short.
   https://www.nngroup.com/articles/ui-copy/

## What the references share

- **State reads by colour and fill, not by a second look.** A selected cell,
  a primary button and an on switch should be the brightest thing in the
  row. A dark fill with white text on a dark page does not do that.
- **Dark is a set of steps, not one black.** Window, rail, card and control
  each get their own value. Borders are cool grey, not white alpha.
- **Keys look like keys.** A shortcut hint is easier to scan when the key
  sits in a small cap and the action sits next to it.
- **Long pages need a map and a handle.** A short section nav answers "where
  do I go", and a sticky scrubber keeps the frame and clock in reach while
  the reader scrolls the cards.
- **Motion stays short and answers the action.** The page fade and the rail
  bar slide run for 180 ms. Reduced motion turns them off.

## What changed

### Menu (draw list, ImGui and software preview)

- New tokens: ink window `#0b0e14`, rail `#07090e`, card `#121720`, cool
  border `rgba(148,163,184,.14)`, paper text `#f0f2f7`. Light theme gets
  white cards on a grey window.
- Selected segment, primary button, on switch and mode cell now use the
  accent fill with dark ink text (`kOnAccent`). The accent reads as "on".
- The brand tile shows a W mark. A 3 px accent strip runs along the top edge
  and matches the replay page top border.
- Page title is 24 px with an accent tick. Cards get an 8 px radius and a
  1 px top highlight line. Sliders get a ring knob. Toggles get a dark knob
  on the accent track.
- The rail accent bar slides from the old page slot to the new one while the
  page fades in.
- Footer binds are keycaps: `[INSERT] menu  [MOUSE2] aim  [MOUSE5] trigger`
  on the same line as the signature, so the crosshair page keeps its height.
- The status toast is opaque with an accent edge so it reads over a card.

### Overlay (in-game draw)

- HUD pill: ink panel, cool border, status edge bar, clearer spacing.
- ESP: dark underlay under box lines, a 4 px health bar with a dark frame,
  and a dark offset under the distance text.
- Aim FOV circle: a segmented ring with four ticks and a centre dot.
- Radar: ink disc, two range rings, four edge ticks, dark rings around
  player dots, and a dark edge on the own-facing marker.
- Clip toast: ink panel with a teal edge bar.

### Replay page

- New palette and type scale: ink surfaces, warm paper text, 48 px title,
  22 px section titles with an accent number chip and a rule to the right.
- Uppercase micro labels are gone. Card heads and fact labels are 12 px
  sentence case.
- The button bar is split into five groups: playback, jump, view, export,
  help. `Play` is the primary button.
- The scrubber, frame, clock and live status moved into a sticky transport
  bar at the top of the viewport, with `scroll-padding-top` so anchor jumps
  and focus stay clear of it.
- A section nav links to replay, damage, health, lead, events, roster,
  drills and setup. A skip link jumps to the stage.
- Canvas: ink background, cool grid, dark ring around each player dot, and
  a framed health bar that turns amber then red as health drops.
- Dialogs: rounded cards, keycap style key list, swatch chips in the themes
  grid. Footer has a back-to-top link.

## Limits

- No gradients, no shadows and no glow: the repo check `check_ui_style.py`
  and the replay tests still reject them.
- The sticky transport is one row on desktop and wraps on narrow screens.
  It stays inside `main`, so it stops at the footer.
- No live game or real match was used. Renders come from the fixture trace
  and the offscreen menu shot.
