# Research R81: menu polish round two

Date: 2026-12-22

This round makes the menu easier to scan and nicer to use. It changes only
the look and the layout: no setting, no key and no update rule changes.

## Sources

1. OAIT Design System - elevation and borders: dark surfaces rise by tone,
   cards use a 1 px hairline edge and dividers are hairlines, not shadows.
   https://oait.app/design-system/foundations/elevation
2. PaperUI surfaces and borders: a card sits one step above the page, and a
   subtle border token draws the rule between settings rows.
   https://paperboard.dev/docs/paperui/surfaces/
3. ATOM63 surface model: in dark mode the fill carries the step, so a heavy
   border on every panel reads too loud; one hairline is enough.
   https://system.atom63.io/docs/surface-model
4. UI Bible - dark theme: stacked surfaces only go up; depth is lightness.
   https://ui.skylanex.com/dark-theme
5. SaglitzDesign - mobile settings and grouped list patterns: short section
   headers, label left and value right, one setting per row, status shown in
   the list, and one container style for the whole tree.
   https://saglitz.com/design/mobile-settings-lists
6. Mobbin - mobile settings screens: grouped rows, inline switches and a
   status dot for state.
   https://mobbin.com/explore/mobile/screens/settings-preferences
7. Mobbin - status dot element: a small dot next to a short label reads as
   state at a glance.
   https://mobbin.com/explore/mobile/ui-elements/status-dot
8. Dribbble - dark mode UI and panel card searches: card headers with a
   divider, a clear title row and a quiet body.
   https://dribbble.com/search/ui-dark-mode
   https://dribbble.com/search/panel-card
9. Bootcamp - smart settings UX: group settings into short scannable
   categories and keep each group small.
   https://medium.com/design-bootcamp/settings-a-success-story-tips-for-improving-your-ui-by-designing-products-with-smart-settings-a2b4e8d72865
10. Brandon Lapomeray - designing for every state: default, empty, loading
    and error states each need a clear look.
    https://medium.com/@lapomeray/designing-for-every-state-a-comprehensive-guide-to-ui-states-in-product-design-77b72cef0034
11. itgurkha - loading state design: keep loading states in the same design
    language and use a subtle motion so it does not distract.
    https://itgurkha.com.np/blog/loading-state-design

## What the references share

- **A card needs a header rule.** A short title row, then a hairline, then
  the rows. The eye finds the start of the list at once.
- **Depth comes from tone, not shadows.** A card is one step lighter than the
  page and a 1 px hairline marks its edge. No glow, no drop shadow.
- **State belongs in the row.** A value on the right is fine, but a state
  reads faster as a small pill with a dot and a short word.
- **A busy action needs a sign of life.** A moving bar under the text says
  "working" without a spinner or a popup.
- **A multi-step job needs a map.** Three small steps with a coloured dot
  show where the job is: done, running, failed or waiting.
- **Hover and drag should answer back.** A one pixel lift on hover and a
  bigger slider knob while held make the control feel alive.

## What changed

- `src/menu.cpp`:
  - `card()` draws a hairline under the card header.
  - `rail()` draws a small `pages` label at the top and a hairline above the
    simple / advanced switch.
  - `build()` draws a hairline above the footer keycaps.
  - `accentButton()` and `ghostButton()` lift one pixel while hovered; the
    hit box stays the same.
  - `sliderRow()` grows the knob and tints the value chip border while the
    slider is held.
  - `badgeRow()` draws a label on the left and a tinted pill with a dot and a
    short value on the right. The update page uses it for `status`.
  - `pageVisuals()` puts the `box style` label on the left and the two-cell
    segment on the right, so the label is no longer covered.
  - `pageUpdate()` uses the accent button for the download, draws a moving
    progress bar while the download or unpack runs, and draws a three-step
    strip (`1 check`, `2 verify`, `3 install`) with a green, amber, red or
    dim dot.
- `src/menu_test.cpp` updates the box style cell rects and adds checks for
  the rail label, the two hairlines, the status pill, the steps strip, the
  busy bar, the hover lift and the dragged knob.
- `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/`
  are regenerated for the new look.
