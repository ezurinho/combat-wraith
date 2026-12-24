# Research R113: lock page, aim once, mouse blend and active list

Date: 2026-12-24

This round looks at what Combat Master cheats and other external overlays ship
for aim lock control, mouse movement activation, overlay focus hiding and an
on-screen active feature list, and adds every missing piece that fits the
read-only overlay.

## Sources

1. Hexui CS2 aimbot settings: "Mouse blend: while you hold the activation key,
   the aimbot corrects your aim only while you are also moving the mouse
   yourself", "Aim once: moves your aim to the selected aiming point once,
   after reaching that point aim correction stops until you release and press
   the activation key again", "Target loss grace: how long aim may recover the
   same target after losing it, no different player can be acquired during
   grace" and "Target switching: off keeps one target per activation".
   https://hexui.com/cheats/cs2/aimbot/
2. RECALL External full feature list: "Max speed: hard ceiling on turn rate,
   whatever the other settings ask for", "Target mode: crosshair, lowest HP,
   nearest", "Human aim: a beat before it engages a new target", "Flickbot"
   and "Rage key".
   https://projectrecall.lol/features
3. Sensory Aimbot docs: "Hard Lock: stays locked to the current target even if
   they move out of FOV, rather than switching to a closer target", "Aim
   Priority: FOV, Distance, Health, Combined (FOV x distance)" and "Stickiness:
   resists user mouse movement that pulls the crosshair away".
   https://sensory.ac/docs/valorant/features/aimbot
4. GriefBot CS2 aimbot: "Mouse motion activation: arms the aimbot when your
   own hand is already moving toward an enemy in the FOV", "Target lock: stays
   on the player it picked until they die or leave the cone" and "Aim
   humanisation".
   https://griefbot.net/cs2-aimbot
5. Traceless CS2 cheat: "On mouse movement: activates the legit aimbot during
   mouse movements", "Ease", "Linear" and "Activation delay".
   https://sanriocheats.com/en/shop/traceless
6. Whiteout full feature list: "Active Feature List on screen", "Auto-Hide
   when unfocused" and "Playstyle presets".
   https://www.whiteoutexternal.com/features
7. PROOFCORE feature explanation: Hardlock, Drop if no LOS, Bone Switch Delay,
   Target Switch Delay and Dynamic FOV.
   https://docs.proofcore.io/guides/features-explained
8. Arctic Cheats glossary: Retarget delay, the pause before the aimbot locks a
   new enemy after letting go of the last one.
   https://arcticcheats.wtf/glossary/retarget-delay
9. Obsidian Publish target selection docs: "Loss grace period (default 0.15s)
   is how long a target that stopped being detected is kept before it is
   dropped".
   https://publish.obsidian.md/grimjimgames/Simple+Interaction+Plugin+Documentation/02+Core/Target+Selection
10. Insodimension styles reference: "GracePeriod: hold the lock through brief
    invalidity, seconds the lock is held after the target first fails
    validation".
    https://www.insodimension.com/docs/targeting/reference/styles
11. DestroyerDarkNess Cheat-Menu-Example: "Fully functional overlay, detects if
    the focus of the game is lost and hides".
    https://github.com/DestroyerDarkNess/Cheat-Menu-Example
12. CrimsonDesertTools dx_overlay.cpp: "Only show the overlay when the game is
    the foreground window, hide otherwise so the overlay does not linger over
    other apps when alt-tabbed".
    https://github.com/tkhquang/CrimsonDesertTools/blob/main/CrimsonDesertLiveTransmog/src/dx_overlay.cpp
13. MPGH thread: an overlay with topmost draws on top of every program, so it
    needs a focus check.
    https://www.mpgh.net/forum/thread/1308095-when-target-application-not-open-dont-draw
14. Whyper Arma Reforger cheats: "Active features" on screen.
    https://whyper.ac/reforger
15. iOSGods Combat Master Mobile +20 and UnknownCheats Combat Master forum:
    Combat Master feature lists (priority, FOV, trigger on box entry, radar,
    streamer mode).
    https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
    https://www.unknowncheats.me/forum/combat-master/

## What shipped in 1.65.0

- **Lock page**: a new `lock` page (advanced mode, page 28) sits between human
  and search and holds three cards at 24 px rows: `hold`, `limit` and
  `overlay`.
- **Hold**: `aim once` (`aim_once`, default off: one pull per key press; after
  the aim reaches the target it stops until the key goes up and down again),
  `lock one` (`lock_one`, default off: keep the first target of the key press,
  no switch to another target until the key goes up), `mouse blend`
  (`mouse_blend`, default off: the aim only corrects while you move the mouse
  yourself; raw mouse input is compared with the steps the aim sent) and
  `loss grace` (0..1000 ms, `loss_grace`, default 0: keep the lock on the last
  target for this time after it drops; no other target is picked during
  grace).
- **Limit**: `max speed` (0..2000 px/s, `aim_speed`, default 0 = off: hard cap
  on the aim step in pixels per second) and `aim time` (0..2000 ms, `aim_time`,
  default 0 = off: the aim corrects for this time after the key goes down).
- **Overlay**: `hide unfocused` (`hide_unfocused`, default off: hide the
  overlay and the menu while the game window is not the foreground window),
  `active list` (`active_list`, default off: a small panel in a corner names
  every feature that is on, capped with a `+N more` line), `list corner`
  (`top`, `bottom`) and `list side` (`left`, `right`) (`active_corner` 0..3,
  default 0 top left).
- **Priority**: the aim priority segment gains a fourth cell `combined`
  (`aim_priority` 3: screen distance times world distance, so a close enemy
  slightly off the crosshair can beat a far one right on it). The lock
  strictness uses the same combined score.
- **Fixes**: the aim once latch resets on key release, menu, panic and aimbot
  off; the lock one root resets on the same events; the loss grace root clears
  when the target comes back or the grace ends; the overlay registers raw
  mouse input with `RIDEV_INPUTSINK` so mouse blend works while the game has
  the focus.
- **Layout**: the `lock` page uses 24 px rows, so the three cards end at 270,
  378 and 534, all above the status toast. The rail fits thirty slots at 15 px
  steps and `--page` accepts 0..29; search is page 29.
- **Search**: the index adds the ten lock rows and the aliases `aim_once`,
  `lock_one`, `mouse_blend`, `loss_grace`, `aim_speed`, `aim_time`,
  `hide_unfocused`, `active_list` and `active_corner`.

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
- Kill delay and stop aim delay: the sticky hold, the switch pause and the aim
  hold already cover the waits before a switch and after the key goes up.
- Independent part key: the bone cycle and the random bone already move the
  aim bone; a second key for a second bone would overlap the bone cycle.
- Trigger aim key: the trigger mode and the block key already cover when the
  trigger fires; a second key rule would overlap them.
- Rage key and flickbot key: aim 360, aim flick and the trigger mode already
  cover the snap and fire path; a second key would overlap them.
- Soft aim: aim strength and max step already cover the soft pull.
