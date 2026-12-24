# Research R114: aim path preview, trigger key 2 and recoil return

Date: 2026-12-24

This round looks at what Combat Master cheats and other external overlays ship
for a second activation key, a live aim path preview and a recoil pull that
comes back after the spray, and adds every missing piece that fits the
read-only overlay.

## Sources

1. GriefBot CS2 aimbot: "Aim humanisation: shape every aim movement: seven
   curves including human min-jerk and overshoot, reaction delay, jitter, path
   bend and tremor, with an animated preview" and "Recoil humanisation: recoil
   pull that reacts like a person: reaction time, smoothing, strength jitter
   and return to position, previewed against the real kick".
   https://griefbot.net/cs2-aimbot
2. LinusWare features: aim curve "Linear, Cubic bezier, Hermite spline,
   Catmull-Rom, Time, bend and randomness, Live preview of the path".
   https://www.linusware.org/features
3. Cherry DMA aimbot menu reference: "Secondary Key: a second key that works
   the same as the main key, e.g. a side mouse button", close-range lock-on
   and auto trigger.
   https://cherrydma.com/help/en/menu/aimbot/
4. Kernaim cheat guide: "Aim Key 2: secondary activation key. Works
   identically to Aim Key 1" and "Recoil Compensation: reduces weapon recoil
   while keeping a natural appearance".
   https://help.kernaim.to/hc/help-center/en/categories/cheat-guide
5. NoName CS2 triggerbot and keys: "Dual aim keys allow two activation
   choices for the aimbot", triggerbot with its own key and delay, and a
   keybinds widget.
   https://nonamememes.com/blog/cs2-triggerbot-controller-aim-keys/
6. Aimmy DeepWiki basic configuration: "Second Aim Keybind" next to the main
   aim keybind.
   https://deepwiki.com/Babyhamsta/Aimmy/3.2-basic-configuration
7. Project Cheats Combat Master VIP: aimbot with target lock and retention,
   four bones, ESP with an interactive preview window.
   https://www.projectcheats.com/en/store/combatmastervip
8. kawinkp080-ux combat-master-overlay: aimbot with FOV, smoothing curve and
   bone priority, radar overlay, triggerbot with delay and hold key, and
   per-weapon profile presets.
   https://github.com/kawinkp080-ux/combat-master-overlay
9. Combat Master Cheats features: aimbot profiles, no recoil and no spread,
   radar minimap with adjustable range.
   https://combatmastercheats.com/features/
10. Midnight CS2 update: "Humanize parameter for aimbot" and "Easing in-out"
    smoothing.
    https://midnight.im/threads/17060/
11. Mixcheats best aimbot settings: smoothing and humanization, reaction
    delay.
    https://mixcheats.ru/en/blog/best-aimbot-settings-guide/
12. UnknownCheats Aimbot Humanization thread: overaiming, a small deadzone,
    curved movements, bezier curves and windmouse.
    https://www.unknowncheats.me/forum/counter-strike-2-a/701420-aimbot-humanization.html
13. UnknownCheats GFusion closet cheat: "Aimbot & Recoil Control System
    (RCS)", target switch delay, aim start delay and downward offset.
    https://www.unknowncheats.me/forum/counter-strike-2-releases/711867-gfusion-closet-cheat-due-rules.html
14. UnknownCheats R6 no recoil script: humanization randomness for recoil
    (randomLevelX, randomLevelY) and per-weapon tuning.
    https://www.unknowncheats.me/forum/rainbow-six-siege/718855-r6-script-lua-recoil.html
15. Reddit r/VACsucks Aimbot Anomalies: recoil vector compensation and human
    aim anomalies (overaim, aimlocks, bezier curves).
    https://www.reddit.com/r/VACsucks/comments/6iyr3o/aimbot_anomalies/

## What shipped in 1.66.0

- **Trigger key 2**: the `human` page `keys` card gains a second row,
  `trigger key 2` (key chip, `trigger_key2` 0..255, default 0 = none: a second
  trigger key that works like the trigger key, in hold, toggle and always
  modes; the aim `either` activation uses it too). The key joins the key
  check, `--settings-check` and the key report.
- **Aim path preview**: the `human` page gains a live `aim path preview`
  panel under the cards. It runs the same step, curve, strength, vertical,
  spring and speed cap the overlay uses from a fixed start error to the
  target, so the path shows how the current aim settings move. The helper
  `wraith::aimPathPreview` is pure math, so the menu and the tests share it.
- **Recoil return**: the `more` page `trigger and look` card gains
  `recoil return` (0..100 %, `recoil_return`, default 0: after the left
  button goes up the mouse moves back up by the pulled amount, fast at first
  and slow at the end, most of it back in about 250 ms; 0 keeps the crosshair
  where the pull left it). The helper `wraith::recoilReturnStep` is pure math.
- **Fixes**: the active list now names the 1.65 aim modifiers (aim once, lock
  one, mouse blend, loss grace, max speed, aim time, combined aim) plus aim
  spring, aim curve, recoil pull and recoil return; when the event log and the
  active list share a corner the list moves below it (top corners) or above it
  (bottom corners), so the two panels never overlap.
- **Layout**: the `human` page `keys` card has two rows and ends at 462; the
  preview panel sits at 470..590. The `more` page `trigger and look` card uses
  24 px rows and ends at 591. `--page` stays 0..29; search is page 29.
- **Search**: the index adds `trigger key 2` and `recoil return` and the
  aliases `trigger_key2` and `recoil_return`.
- **UI pass**: followed the design skills (ui-ux-pro-max, frontend-design,
  anti-slop-ui, impeccable, better-interface, better-ui, better-layout,
  better-typography, better-colors, better-motion, better-writing,
  better-accessibility, polish, critique-ui-screen, ui-design-principles)
  and reviewed every screen from the renders. Changes: the rail shows a page
  counter; the pager arrows carry `prev` and `next` words; simple mode shows
  a small note under its three pages that switches to advanced on click;
  the aim path preview fits the whole path inside the panel with `start`
  and `target` marks, a straight guide line and a settings line.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Per-weapon profiles and per-weapon keys: the overlay reads no weapon data.
- Silent aim, magic bullet, no recoil and no spread: they write game memory
  or need data the overlay does not read.
- Sound pings, hit markers and sound ESP: the overlay reads no sound or hit
  events.
- Backtrack aim: it needs a longer position history and a ping read the
  overlay does not have.
- FOV angle and cone types: the aim pick is screen-space pixels, and the ring
  draws the same circle; a second unit would need a new pick path.
- Recoil reaction time and recoil strength jitter: the pull already has a
  small random jitter per tick, and the return covers the missing half of the
  recoil loop; a separate reaction delay would overlap the trigger react
  delay.
- Min-jerk ease curve as a fifth cell: the ease segment has four cells of
  87 px and a fifth label would not fit; the smooth modes and the ease curves
  already cover the curve shapes.
- Independent part key: the bone cycle and the random bone already move the
  aim bone; a second key for a second bone would overlap the bone cycle.
- Rage key and flickbot key: aim 360, aim flick and the trigger mode already
  cover the snap and fire path; a second key would overlap them.
