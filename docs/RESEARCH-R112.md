# Research R112: human page, aim ease and precision fov

Date: 2026-12-24

This round looks at what Combat Master cheats and other external overlays ship
for aim humanization, precision fov keys, close-range lock and second aim
keys, and adds every missing piece that fits the read-only overlay.

## Sources

1. Lynx documentation: "Reaction Delay: pause before the first correction
   lands on a new target", the Smoothing Style curves (Linear, EaseInQuad,
   EaseOutQuad, EaseInOutQuad, EaseInCubic, EaseOutCubic, EaseInOutCubic,
   EaseInSine, EaseOutSine, EaseInOutSine), Smooth X / Y and the Humanizer
   (shake, pixel offset, jitter).
   https://getlynx.cc/docs/
2. Sensory Aimbot docs: "Smooth Bone Transitions: smooths movement when the
   selected target bone changes", Hard Lock, Dynamic FOV, Aim Delay, Kill
   Delay, Target Switch Delay, Aim Priority and Close Aim.
   https://sensory.ac/docs/valorant/features/aimbot
3. TATE AI smoothing curves explained 2026: ease-in (slow start, fast
   finish), ease-out (fast start, slow finish, the human flick) and ease-in-out
   (slow start and finish).
   https://tateware.com/blog/tate-ai-smoothing-curves-explained-2026
4. PowerAim FOV overlay docs: "Dynamic FOV: while a hotkey is held, the FOV
   temporarily shrinks to a smaller size. Use this for precision aiming."
   https://poweraim.de/features/fov-overlay/
5. Cherry DMA aimbot menu reference: "Secondary Key: a second key that works
   the same as the main key", FOV Mode "Aim shrink: the FOV shrinks when you
   aim down sights" and "Close-Range Lock-On: triggers when an enemy is within
   the set distance and ignores the FOV limit while locking".
   https://cherrydma.com/help/en/menu/aimbot/
6. Kernaim cheat guides: "Aim Key 2: secondary activation key, works
   identically to Aim Key 1", Focus Downed, Dynamic FOV, Max Dynamic FOV,
   Draw Dead Zone and Smoothing X / Y.
   https://help.kernaim.to/hc/help-center/en/categories/cheat-guide
7. GriefBot FOV type: Angle, Dynamic, Radius and Screen, each with its own
   unit and shape.
   https://griefbot.net/f/aim-fov-type
8. Rose Cheats Roblox features: "Smoothing controlling how quickly the view
   travels, Easing changing the shape of that travel, and Prediction leading
   a moving target".
   https://roses.baby/roblox/features/
9. Vitality FiveM: "Configurable aimbot with smoothing, aim curves,
   prediction and humanization".
   https://vitalitycheats.com/fivem
10. Moonlight client settings reference: First-Shot Delay min / max, Multishot
    Delay min / max and the "more settings" bar that names what it holds and
    how many values are changed from their defaults.
    https://moonlight.zip/docs/overviews/moonlight-client-settings-overview
11. VREDUX CS2: "Added a new smooth type: ease-in-out. Smooth types are now:
    constant, ease-in, ease-out, ease-in-out".
    https://vredux.com/
12. MemeSense CS2: static, accel and dynamic smoothing, separate pitch and
    yaw smoothing, reaction time and aim time.
    https://realdudesinc.net/store/cs2-mods/memesense-csgo
13. Hack vs Hack CS2 Legit/Semirage: target-switch delays, reaction and
    first-shot delays and multipoint hitboxes.
    https://hackvshack.net/threads/cs2-legit-semirage-cheat-made-fully-by-ai.13248/
14. RawCheats triggerbot guide: the aim-key triggerbot variant, active only
    while the aim key is held.
    https://rawcheats.com/answers/what-is-a-triggerbot
15. UnknownCheats Combat Master forum: CMLite and Combat Master Internal
    feature lists (aimbot, hipfire aimbot, ESP, movement).
    https://www.unknowncheats.me/forum/combat-master/

## What shipped in 1.64.0

- **Human page**: a new `human` page (advanced mode, page 27) sits between
  filters and search and holds three cards at 24 px rows: `ease`, `precision`
  and `keys`.
- **Ease**: the `ease` card holds `ease curve` (`off`, `in`, `out`, `in-out`,
  `aim_ease` 0..3, default 0: reshapes the aim step share; `in` is slow at
  the start and fast at the end, `out` is fast at the start and slow at the
  end, `in-out` is slow at both ends, `off` keeps the smoothing mode) and
  `bone blend` (0..300 ms, `bone_blend`, default 0: when the bone cycle
  changes bone the aim point moves from the old bone point to the new one
  over this time; 0 jumps at once).
- **Precision**: the `precision` card holds `precision key` (key chip,
  `precision_key` 0..255, default 0 = none: while the key is held the aim
  fov shrinks to the precision fov), `precision fov` (10..600 px,
  `precision_fov`, default 120: the fov while the key is held, it never grows
  the fov) and `close lock` (0..50 m, `close_lock`, default 0: enemies closer
  than this are picked even outside the fov circle; 0 keeps the fov rule).
- **Keys**: the `keys` card holds `aim key 2` (key chip, `aim_key2` 0..255,
  default 0 = none: a second aim key that works like the aim key, in hold and
  toggle modes).
- **Fixes**: the FOV ring follows the precision fov, so what you see is what
  the aim pick uses; the target marker, the aim line and the prediction dot
  follow the bone blend; the marks and the trigger follow the random bone
  too, because `gAimBone` now always holds the bone the aim uses; the second
  aim key and the precision key join the key check and `--settings-check`.
- **Layout**: the `human` page uses 24 px rows, so the three cards end at
  222, 354 and 438, all above the status toast. The rail fits twenty-nine
  slots at 16 px steps and `--page` accepts 0..28; search is page 28.
- **Search**: the index adds the six human rows and the aliases `aim_ease`,
  `bone_blend`, `precision_key`, `precision_fov`, `close_lock` and
  `aim_key2`.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Facing cone and facing alert: the overlay reads no enemy view angles.
- Silent aim, magic bullet, no recoil and no spread: they write game memory
  or need data the overlay does not read.
- Sound pings and hit markers: the overlay reads no sound or hit events.
- Per-weapon profiles: the overlay reads no weapon data.
- Backtrack aim: it needs a longer position history in the aim loop and a
  ping read the overlay does not have.
- Angle and radius FOV types: the aim pick is screen-space pixels, and the
  ring draws the same circle; a second unit would need a new pick path.
- Kill delay and stop aim delay: the sticky hold and the switch pause already
  cover the wait before a switch, and the aim hold covers the wait after the
  key goes up.
- Independent part key: the bone cycle and the random bone already move the
  aim bone; a second key for a second bone would overlap the bone cycle.
- Trigger aim key: the trigger mode and the block key already cover when the
  trigger fires; a second key rule would overlap them.
