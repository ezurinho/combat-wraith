# Research R82: simple and advanced mode in every UI

Date: 2026-12-22

This round gives every combat-wraith UI a simple and an advanced mode. Simple
is the clean default with the basic controls. Advanced shows every option,
the deep cards and the setup checks. The switch sits in the header and the
choice is saved.

## Sources

1. Nielsen Norman Group - progressive disclosure: show only the most
   important options first, offer the specialized ones on request, and make
   the way to the second level obvious and clearly labeled.
   https://www.nngroup.com/articles/progressive-disclosure/
2. KDE HIG - simple vs advanced settings: "simple by default, powerful when
   needed". Advanced options are hidden by default with easy access, and the
   split is per group.
   https://blogs.kde.org/2016/02/08/hig-about-simple-vs-advanced-settings/
3. Omniscio - settings pages, essentials first: everything useful but not
   everyday sits behind an advanced section, and closed is the default.
   https://docs.omniscio.com/library/settings-progressive-disclosure.html
4. bbmmtech - designing settings with progressive disclosure: a good default
   means most users never open the setting at all.
   https://bbmmtech.com/blog/designing-settings-progressive-disclosure/
5. Userflow - progressive disclosure: keep decision-critical information on
   the first level and move rare or risky controls to the second level.
   https://www.userflow.com/blog/progressive-disclosure-ui-design
6. 101 UX Principles - hide advanced settings from most users: group the
   power-user options in their own section instead of mixing them in.
   https://subscription.packtpub.com/book/business-and-other/9781788837361/26/ch26/hide-advanced-settings-from-most-users
7. DynamicLayer - segmented control: a segmented control changes the
   presentation of a view and shows the current choice at a glance.
   https://www.dynamiclayer.io/docs/segmented-control
8. GodUI - segmented control: a two-cell selector with a clear active cell.
   https://godui.design/docs/lab/navigation/segmented-control

## What the references share

- **Simple by default.** Most people never need the deep options, so the
  first view shows the basic controls and a good default.
- **The switch is easy to find.** The way to the advanced view sits in a
  clear, visible spot (the header) and names both modes.
- **The split is per group.** Basic controls stay on the first level; deep
  analysis, setup checks and fine tuning move to the second level.
- **The choice is remembered.** A view mode is a preference, not a one-time
  action, so it is saved and restored on the next open.
- **Two levels, not three.** More than two levels get confusing; simple and
  advanced is enough.

## What changed

- `src/menu.cpp` and `src/menu.hpp`:
  - The simple / advanced switch moves from the bottom of the rail to the
    header (`layout::modeToggle` at 286, 13, 110, 28). The choice is still
    saved as `ui_mode`.
  - The page arrows move to a pager at the bottom of the rail
    (`layout::pager`, `layout::pageStep`).
  - The update button moves to the rail above the divider
    (`layout::updateButton`). In simple mode a click turns advanced mode on
    and opens the update page, so the button is never dead.
- `src/replay_page.cpp`:
  - The page opens with `data-mode="simple"` and the header gains a
    `simple` / `advanced` switch.
  - Simple mode hides every block wrapped in `.adv-only`: the setup check,
    the drill plan, the deep analysis cards, the time marks and the `lead`,
    `drills`, `setup` nav links. The stage, playback, events, roster, damage
    per second, team health, map control, death recap, damage share, damage
    trade and scoreboard stay.
  - The choice is saved in `localStorage` as `cw-mode`.
- `src/menu_test.cpp` updates the update button and pager checks and adds
  the header switch and the simple-mode update button checks.
- `src/replay_test.cpp` adds checks for the mode switch, the saved key and
  the advanced-only blocks.
- `tools/replay_browser_test.js` checks simple hides the setup check and the
  drill plan, advanced shows them and the choice survives a reload.
- `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/`
  are regenerated for the new header and rail.
