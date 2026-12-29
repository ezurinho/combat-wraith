#pragma once

#include <atomic>
#include <string>

// Settings and virtual-key numbers with no Windows header. The menu, the
// settings loader and the software preview all use this file, so a Linux build
// can read the same values the overlay uses.

namespace app {

// The ranges the menu sliders offer. A settings file is a file a person can
// edit, so the loader clamps every number to the range the UI can produce.
namespace limits {
inline constexpr int keyMin = 1;
inline constexpr int keyMax = 255;
inline constexpr int aimMethodMin = 0;
inline constexpr int aimMethodMax = 1;
inline constexpr int aimPriorityMin = 0;
inline constexpr int aimPriorityMax = 3;
inline constexpr int triggerDelayMin = 0;
inline constexpr int triggerDelayMax = 1000;
inline constexpr int triggerJitterMin = 0;
inline constexpr int triggerJitterMax = 200;
inline constexpr float aimFovMin = 10.f;
inline constexpr float aimFovMax = 600.f;
inline constexpr float aimSmoothMin = 1.f;
inline constexpr float aimSmoothMax = 30.f;
inline constexpr float aimMaxStepMin = 0.f;
inline constexpr float aimMaxStepMax = 200.f;
inline constexpr float aimDeadzoneMin = 0.f;
inline constexpr float aimDeadzoneMax = 20.f;
inline constexpr int aimPointMin = 0;
inline constexpr int aimPointMax = 4;
inline constexpr int aimStickyMin = 0;
inline constexpr int aimStickyMax = 1000;
inline constexpr int aimDelayMin = 0;
inline constexpr int aimDelayMax = 500;
inline constexpr int snaplineOriginMin = 0;
inline constexpr int snaplineOriginMax = 2;
inline constexpr int aimOffsetMin = -40;
inline constexpr int aimOffsetMax = 40;
inline constexpr int aimSmoothVarMin = 0;
inline constexpr int aimSmoothVarMax = 50;
inline constexpr int aimPredictionMin = 0;
inline constexpr int aimPredictionMax = 200;
inline constexpr int aimModeMin = 0;
inline constexpr int aimModeMax = 2;
inline constexpr int aimCurveMin = 0;
inline constexpr int aimCurveMax = 100;
inline constexpr float aimDistanceMin = 0.f;
inline constexpr float aimDistanceMax = 1000.f;
inline constexpr int espColorMin = 0;
inline constexpr int espColorMax = 5;
inline constexpr int aimLineFromMin = 0;
inline constexpr int aimLineFromMax = 2;
inline constexpr int aimLineWidthMin = 1;
inline constexpr int aimLineWidthMax = 4;
inline constexpr int aimSmoothModeMin = 0;
inline constexpr int aimSmoothModeMax = 3;
inline constexpr int triggerModeMin = 0;
inline constexpr int triggerModeMax = 2;
inline constexpr int boxHeightMin = 50;
inline constexpr int boxHeightMax = 150;
inline constexpr int boxWidthMin = 50;
inline constexpr int boxWidthMax = 150;
inline constexpr int boxOffsetMin = -40;
inline constexpr int boxOffsetMax = 40;
inline constexpr int textSizeMin = 10;
inline constexpr int textSizeMax = 24;
inline constexpr int fovThicknessMin = 1;
inline constexpr int fovThicknessMax = 4;
inline constexpr int triggerReactMin = 0;
inline constexpr int triggerReactMax = 500;
inline constexpr int triggerHoldMin = 0;
inline constexpr int triggerHoldMax = 200;
inline constexpr int aimJitterMin = 0;
inline constexpr int aimJitterMax = 10;
inline constexpr int boxRoundingMin = 0;
inline constexpr int boxRoundingMax = 12;
inline constexpr int healthColorMin = 0;
inline constexpr int healthColorMax = 3;
inline constexpr int triggerCooldownMin = 0;
inline constexpr int triggerCooldownMax = 1000;
inline constexpr int triggerChanceMin = 0;
inline constexpr int triggerChanceMax = 100;
inline constexpr int aimOvershootMin = 0;
inline constexpr int aimOvershootMax = 30;
inline constexpr int aimStickMin = 0;
inline constexpr int aimStickMax = 300;
inline constexpr int aimAxisMin = 0;
inline constexpr int aimAxisMax = 2;
inline constexpr int aimFlickMin = 0;
inline constexpr int aimFlickMax = 100;
inline constexpr int fovColorMin = 0;
inline constexpr int fovColorMax = 3;
inline constexpr int radarOpacityMin = 20;
inline constexpr int radarOpacityMax = 100;
inline constexpr int aimSwitchMin = 0;
inline constexpr int aimSwitchMax = 300;
inline constexpr int fovOpacityMin = 20;
inline constexpr int fovOpacityMax = 100;
inline constexpr int aimLockMin = 100;
inline constexpr int aimLockMax = 350;
inline constexpr int aimTremorMin = 0;
inline constexpr int aimTremorMax = 5;
inline constexpr int recoilPullMin = 0;
inline constexpr int recoilPullMax = 100;
inline constexpr int recoilReturnMin = 0;
inline constexpr int recoilReturnMax = 100;
inline constexpr int lowHpMin = 0;
inline constexpr int lowHpMax = 100;
inline constexpr int aimDelayVarMin = 0;
inline constexpr int aimDelayVarMax = 200;
inline constexpr int aimHoldMin = 0;
inline constexpr int aimHoldMax = 300;
inline constexpr int triggerHoldVarMin = 0;
inline constexpr int triggerHoldVarMax = 100;
inline constexpr int hudCornerMin = 0;
inline constexpr int hudCornerMax = 3;
inline constexpr int nearAlertMin = 0;
inline constexpr int nearAlertMax = 100;
inline constexpr int hudScaleMin = 80;
inline constexpr int hudScaleMax = 140;
inline constexpr int blockKeyMin = 0;
inline constexpr int blockKeyMax = 255;
inline constexpr int triggerBurstMin = 1;
inline constexpr int triggerBurstMax = 5;
inline constexpr int triggerBurstPauseMin = 0;
inline constexpr int triggerBurstPauseMax = 1000;
inline constexpr int triggerMagnetMin = 0;
inline constexpr int triggerMagnetMax = 100;
inline constexpr int aimOffsetXMin = -40;
inline constexpr int aimOffsetXMax = 40;
inline constexpr int teamColorMin = 0;
inline constexpr int teamColorMax = 3;
inline constexpr int healthSideMin = 0;
inline constexpr int healthSideMax = 3;
inline constexpr int healthThicknessMin = 1;
inline constexpr int healthThicknessMax = 5;
inline constexpr int headDotSizeMin = 2;
inline constexpr int headDotSizeMax = 8;
inline constexpr int radarDotSizeMin = 2;
inline constexpr int radarDotSizeMax = 8;
inline constexpr int cornerSizeMin = 10;
inline constexpr int cornerSizeMax = 60;
inline constexpr int boxFillAlphaMin = 5;
inline constexpr int boxFillAlphaMax = 60;
inline constexpr int maxTargetsMin = 0;
inline constexpr int maxTargetsMax = 32;
inline constexpr int distanceUnitMin = 0;
inline constexpr int distanceUnitMax = 1;
inline constexpr int snaplineWidthMin = 1;
inline constexpr int snaplineWidthMax = 4;
inline constexpr int radarCornerMin = 0;
inline constexpr int radarCornerMax = 3;
inline constexpr float maxDistanceMin = 0.f;
inline constexpr float maxDistanceMax = 1000.f;
inline constexpr float triggerRadiusMin = 1.f;
inline constexpr float triggerRadiusMax = 40.f;
inline constexpr float radarSizeMin = 80.f;
inline constexpr float radarSizeMax = 360.f;
inline constexpr float radarRangeMin = 20.f;
inline constexpr float radarRangeMax = 400.f;
inline constexpr int accentMin = 0;
inline constexpr int accentMax = 5;
inline constexpr int boxStyleMin = 0;
inline constexpr int boxStyleMax = 1;
inline constexpr int boxThicknessMin = 1;
inline constexpr int boxThicknessMax = 4;
inline constexpr int uiModeMin = 0;
inline constexpr int uiModeMax = 1;
inline constexpr int crosshairStyleMin = 0;
inline constexpr int crosshairStyleMax = 3;
inline constexpr float crosshairLengthMin = 2.f;
inline constexpr float crosshairLengthMax = 30.f;
inline constexpr float crosshairGapMin = 0.f;
inline constexpr float crosshairGapMax = 20.f;
inline constexpr float crosshairThicknessMin = 1.f;
inline constexpr float crosshairThicknessMax = 6.f;
inline constexpr int crosshairColorMin = 0;
inline constexpr int crosshairColorMax = 6;
inline constexpr int crosshairRgbSpeedMin = 0;
inline constexpr int crosshairRgbSpeedMax = 2;
inline constexpr int crosshairEdgeMin = 1;
inline constexpr int crosshairEdgeMax = 6;
inline constexpr float crosshairOpacityMin = 20.f;
inline constexpr float crosshairOpacityMax = 100.f;
inline constexpr int watermarkSpotMin = 0;
inline constexpr int watermarkSpotMax = 1;
inline constexpr int radarOffsetXMin = -400;
inline constexpr int radarOffsetXMax = 400;
inline constexpr int radarOffsetYMin = -300;
inline constexpr int radarOffsetYMax = 300;
inline constexpr int arrowRadiusMin = 0;
inline constexpr int arrowRadiusMax = 600;
inline constexpr int menuScaleMin = 80;
inline constexpr int menuScaleMax = 140;
inline constexpr int overlayFpsMin = 30;
inline constexpr int overlayFpsMax = 60;
inline constexpr int healthStyleMin = 0;
inline constexpr int healthStyleMax = 2;
inline constexpr int distanceSideMin = 0;
inline constexpr int distanceSideMax = 1;
inline constexpr int profileKeyMin = 0;
inline constexpr int profileKeyMax = 255;
inline constexpr int radarIconMin = 0;
inline constexpr int radarIconMax = 2;
inline constexpr int targetColorMin = 0;
inline constexpr int targetColorMax = 3;
inline constexpr int eventLogCornerMin = 0;
inline constexpr int eventLogCornerMax = 3;
inline constexpr int eventLogSecondsMin = 2;
inline constexpr int eventLogSecondsMax = 30;
inline constexpr int eventLogOpacityMin = 10;
inline constexpr int eventLogOpacityMax = 100;
inline constexpr int markSecondsMin = 1;
inline constexpr int markSecondsMax = 10;
inline constexpr int hudOffsetXMin = -400;
inline constexpr int hudOffsetXMax = 400;
inline constexpr int hudOffsetYMin = -300;
inline constexpr int hudOffsetYMax = 300;
inline constexpr int watermarkScaleMin = 80;
inline constexpr int watermarkScaleMax = 140;
inline constexpr int triggerDistanceMin = 0;
inline constexpr int triggerDistanceMax = 200;
inline constexpr int fovOffsetXMin = -400;
inline constexpr int fovOffsetXMax = 400;
inline constexpr int fovOffsetYMin = -300;
inline constexpr int fovOffsetYMax = 300;
inline constexpr int fovHeightMin = 50;
inline constexpr int fovHeightMax = 150;
inline constexpr int aimEdgeMin = 0;
inline constexpr int aimEdgeMax = 100;
inline constexpr int aimLineColorMin = 0;
inline constexpr int aimLineColorMax = 3;
inline constexpr int aimLineOpacityMin = 20;
inline constexpr int aimLineOpacityMax = 100;
inline constexpr int markerSizeMin = 6;
inline constexpr int markerSizeMax = 20;
inline constexpr int markerThicknessMin = 1;
inline constexpr int markerThicknessMax = 4;
inline constexpr int arrowScaleMin = 50;
inline constexpr int arrowScaleMax = 150;
inline constexpr int menuOpacityMin = 60;
inline constexpr int menuOpacityMax = 100;
inline constexpr int trailDotsMin = 3;
inline constexpr int trailDotsMax = 12;
inline constexpr float trailTimeMin = 0.5f;
inline constexpr float trailTimeMax = 4.0f;
inline constexpr int trailWidthMin = 1;
inline constexpr int trailWidthMax = 4;
inline constexpr int moveArrowLenMin = 6;
inline constexpr int moveArrowLenMax = 20;
inline constexpr int moveArrowColorMin = 0;
inline constexpr int moveArrowColorMax = 3;
inline constexpr int radarColorMin = 0;
inline constexpr int radarColorMax = 5;
inline constexpr int aimStrengthMin = 10;
inline constexpr int aimStrengthMax = 100;
inline constexpr int aimVerticalMin = 0;
inline constexpr int aimVerticalMax = 200;
inline constexpr int aimEdgeCurveMin = 0;
inline constexpr int aimEdgeCurveMax = 2;
inline constexpr int aimSettleMin = 60;
inline constexpr int aimSettleMax = 600;
inline constexpr int aimDampingMin = 30;
inline constexpr int aimDampingMax = 150;
inline constexpr int triggerTargetMin = 0;
inline constexpr int triggerTargetMax = 3;
inline constexpr int triggerSlackMin = 0;
inline constexpr int triggerSlackMax = 20;
inline constexpr int triggerReactVarMin = 0;
inline constexpr int triggerReactVarMax = 200;
inline constexpr int elementColorMin = 0;
inline constexpr int elementColorMax = 4;
inline constexpr int rgbSpeedMin = 10;
inline constexpr int rgbSpeedMax = 400;
inline constexpr int minDistanceMin = 0;
inline constexpr int minDistanceMax = 200;
inline constexpr int healthFilterMin = 0;
inline constexpr int healthFilterMax = 2;
inline constexpr int filterHealthMin = 1;
inline constexpr int filterHealthMax = 100;
inline constexpr int dynamicRangeMin = 10;
inline constexpr int dynamicRangeMax = 200;
inline constexpr int dynamicMaxMin = 100;
inline constexpr int dynamicMaxMax = 300;
inline constexpr int boneCycleMin = 0;
inline constexpr int boneCycleMax = 2000;
inline constexpr int aimEaseMin = 0;
inline constexpr int aimEaseMax = 3;
inline constexpr int boneBlendMin = 0;
inline constexpr int boneBlendMax = 300;
inline constexpr int precisionFovMin = 10;
inline constexpr int precisionFovMax = 600;
inline constexpr int closeLockMin = 0;
inline constexpr int closeLockMax = 50;
inline constexpr int lossGraceMin = 0;
inline constexpr int lossGraceMax = 1000;
inline constexpr int aimSpeedMin = 0;
inline constexpr int aimSpeedMax = 2000;
inline constexpr int aimTimeMin = 0;
inline constexpr int aimTimeMax = 2000;
inline constexpr int activeCornerMin = 0;
inline constexpr int activeCornerMax = 3;
inline constexpr int hitMarkerStyleMin = 0;
inline constexpr int hitMarkerStyleMax = 2;
inline constexpr int hitMarkerSizeMin = 6;
inline constexpr int hitMarkerSizeMax = 24;
inline constexpr int hitMarkerTimeMin = 100;
inline constexpr int hitMarkerTimeMax = 1000;
inline constexpr int damageSizeMin = 10;
inline constexpr int damageSizeMax = 24;
inline constexpr int damageTimeMin = 200;
inline constexpr int damageTimeMax = 2000;
inline constexpr int damageColorMin = 0;
inline constexpr int damageColorMax = 4;
inline constexpr int sessionCornerMin = 0;
inline constexpr int sessionCornerMax = 3;
inline constexpr int selfHpAlertMin = 0;
inline constexpr int selfHpAlertMax = 100;
inline constexpr int alertColorMin = 0;
inline constexpr int alertColorMax = 3;
inline constexpr int hitColorMin = 0;
inline constexpr int hitColorMax = 4;
inline constexpr int feedbackFadeMin = 0;
inline constexpr int feedbackFadeMax = 100;
inline constexpr int damageRiseMin = 0;
inline constexpr int damageRiseMax = 40;
inline constexpr int sessionOpacityMin = 20;
inline constexpr int sessionOpacityMax = 100;
inline constexpr int sessionScaleMin = 80;
inline constexpr int sessionScaleMax = 140;
} // namespace limits

namespace key {
inline constexpr int mouseLeft = 0x01;
inline constexpr int mouseRight = 0x02;
inline constexpr int mouseMiddle = 0x04;
inline constexpr int mouse4 = 0x05;
inline constexpr int mouse5 = 0x06;
inline constexpr int escape = 0x1B;
inline constexpr int insert = 0x2D;
inline constexpr int end = 0x23;
inline constexpr int f8 = 0x77;
} // namespace key

struct Settings {
    std::atomic<int> menuKey{ key::insert };
    std::atomic<int> aimKey{ key::mouseRight };
    std::atomic<int> triggerKey{ key::mouse5 };
    // Toggles the whole overlay draw (boxes, radar, HUD) without closing it.
    // The default sits away from the other three so a fresh file never clashes.
    std::atomic<int> overlayKey{ key::f8 };
    // 1.32.0: panic hide. One press hides the window, closes the menu and
    // stops aim and trigger; the next press brings the overlay back.
    std::atomic<int> panicKey{ key::end };
    std::atomic<bool> esp{ true };
    std::atomic<bool> box{ true };
    std::atomic<bool> healthBar{ true };
    std::atomic<bool> distance{ true };
    std::atomic<bool> snaplines{ false };
    std::atomic<bool> teamCheck{ true };
    std::atomic<bool> aimbot{ false };
    std::atomic<bool> triggerbot{ false };
    std::atomic<int> aimMethod{ 0 };
    // 1.30.0: aim target pick: 0 closest to the crosshair, 1 nearest in the
    // world, 2 lowest health. Downed players are skipped when health reads.
    // 1.65.0: 3 combined (screen distance times world distance).
    std::atomic<int> aimPriority{ 0 };
    // 1.30.0: edge arrows for enemies outside the view.
    std::atomic<bool> offscreen{ false };
    // Aim key mode: false holds the aim while the key is down, true toggles
    // the aim on and off on each key press.
    std::atomic<bool> aimToggle{ false };
    std::atomic<float> aimFov{ 140.f };
    std::atomic<float> aimSmooth{ 8.f };
    std::atomic<float> aimSmoothY{ 8.f };
    // 1.32.0: aim limits. max step caps one tick in pixels (0 = no cap) and
    // deadzone stops the move when the target is closer than that to the
    // centre (0 = off).
    std::atomic<float> aimMaxStep{ 0.f };
    std::atomic<float> aimDeadzone{ 0.f };
    // 1.35.0: aim point: 0 head (head when known, else body), 1 body.
    // 1.46.0: 1 is the chest point (the old body point), 2 neck, 3 waist,
    // 4 legs. The extra points follow the head-to-body line.
    std::atomic<int> aimPoint{ 0 };
    // 1.35.0: sticky target. Hold the current target for this many ms before
    // switching to a better one. 0 switches at once.
    std::atomic<int> aimStickyMs{ 0 };
    // 1.35.0: start delay. Wait this many ms after the aim key goes down
    // before the aim moves. 0 moves at once.
    std::atomic<int> aimDelayMs{ 0 };
    // 1.35.0: snapline origin: 0 bottom, 1 center, 2 top.
    std::atomic<int> snaplineOrigin{ 0 };
    // 1.36.0: vertical aim offset in pixels: positive aims lower, negative
    // aims higher. 0 aims at the point itself.
    std::atomic<int> aimOffsetY{ 0 };
    // 1.36.0: smooth variation in percent (0..50). Each tick the smoothing
    // value moves up or down by up to this share, so the path is not a
    // perfect line. 0 keeps the fixed smoothing.
    std::atomic<int> aimSmoothVar{ 0 };
    // 1.36.0: draw a small dot on every enemy head.
    std::atomic<bool> headDot{ false };
    // 1.39.0: aim prediction in ms (0..200). The aim leads a moving target by
    // its speed times this time. 0 aims at the point itself.
    std::atomic<int> aimPrediction{ 0 };
    // 1.41.0: aim activation: 0 aim key (hold or toggle per aimToggle),
    // 1 aim key or trigger key, 2 always on.
    std::atomic<int> aimMode{ 0 };
    // 1.41.0: aim curve in percent (0..100). 0 moves in a straight line; a
    // higher value bends the path while the target is far and straightens as
    // the aim gets close.
    std::atomic<int> aimCurve{ 0 };
    // 1.41.0: aim range in meters (0..1000). 0 uses max distance.
    std::atomic<float> aimDistance{ 0.f };
    // 1.41.0: enemy colour: 0 team (the old rule), 1 red, 2 green, 3 cyan,
    // 4 white, 5 rgb cycle.
    std::atomic<int> espColor{ 0 };
    // 1.42.0: draw a line to the locked target. 0 bottom, 1 crosshair, 2 top.
    std::atomic<bool> aimLine{ false };
    std::atomic<int> aimLineFrom{ 1 };
    // 1.42.0: aim line width, 1..4. 1 keeps the old 1.2 px line.
    std::atomic<int> aimLineWidth{ 1 };
    // 1.42.0: draw a ring and four ticks on the locked target aim point.
    std::atomic<bool> targetMarker{ false };
    // 1.42.0: aim smoothing curve: 0 linear (old), 1 exp, 2 smoothstep,
    // 3 ease out.
    std::atomic<int> aimSmoothMode{ 0 };
    // 1.42.0: trigger mode: 0 hold (or toggle when triggerToggle is on),
    // 1 toggle, 2 always on.
    std::atomic<int> triggerMode{ 0 };
    // 1.42.0: fire only when a target enters the trigger box.
    std::atomic<bool> triggerEntry{ false };
    // 1.42.0: box size in percent of the projected box, 50..150. 100 keeps
    // the old box.
    std::atomic<int> boxHeight{ 100 };
    std::atomic<int> boxWidth{ 100 };
    // 1.42.0: box vertical offset in pixels, -40..40. 0 keeps the old box.
    std::atomic<int> boxOffsetY{ 0 };
    // 1.42.0: distance and health text size in pixels, 10..24. 17 keeps the
    // old text.
    std::atomic<int> textSize{ 17 };
    // 1.42.0: FOV ring line width, 1..4. 1 keeps the old 1.6 px ring.
    std::atomic<int> fovThickness{ 1 };
    // 1.42.0: faint fill inside the FOV ring.
    std::atomic<bool> fovFill{ false };
    // 1.43.0: trigger react delay in ms (0..500). The trigger waits this long
    // after a target enters the box before the first shot. 0 fires at once.
    std::atomic<int> triggerReactMs{ 0 };
    // 1.43.0: trigger hold time in ms (0..200). How long the mouse button
    // stays down for one shot. 0 keeps the old quick tap.
    std::atomic<int> triggerHoldMs{ 0 };
    // 1.43.0: aim jitter in pixels (0..10). Each tick adds a small random
    // offset to the aim error, so the path is not a perfect line. 0 keeps the
    // old aim.
    std::atomic<int> aimJitter{ 0 };
    // 1.43.0: box corner rounding in pixels (0..12). 0 keeps square corners.
    std::atomic<int> boxRounding{ 0 };
    // 1.43.0: scale the distance and health text with distance. Off keeps
    // one text size for every target.
    std::atomic<bool> textScale{ false };
    // 1.43.0: health bar colour: 0 auto (the old rule), 1 green, 2 red,
    // 3 white.
    std::atomic<int> healthColor{ 0 };
    // 1.44.0: trigger shot cooldown in ms (0..1000). The trigger waits this
    // long after a shot before the next one. 0 keeps the old timing.
    std::atomic<int> triggerCooldownMs{ 0 };
    // 1.44.0: trigger hit chance in percent (0..100). Each ready shot rolls
    // against this chance; 100 always fires and 0 never fires.
    std::atomic<int> triggerChance{ 100 };
    // 1.44.0: aim overshoot in percent (0..30). On a big snap the step can
    // pass the target by this share and correct back. 0 keeps the old aim.
    std::atomic<int> aimOvershoot{ 0 };
    // 1.44.0: sticky FOV in percent (0..300). The locked target stays while
    // it is inside the FOV times this share. 100 keeps the old FOV edge.
    std::atomic<int> aimStickPct{ 100 };
    // 1.44.0: dark outline under the box lines. Off draws the lines alone.
    std::atomic<bool> boxOutline{ true };
    // 1.44.0: four dark copies around the distance and health text.
    std::atomic<bool> textOutline{ false };
    // 1.45.0: aim axis: 0 both, 1 horizontal only, 2 vertical only.
    std::atomic<int> aimAxis{ 0 };
    // 1.45.0: aim flick in percent (0..100). On a new target lock there is
    // this chance to snap with smooth 1 for one tick. 0 never flicks.
    std::atomic<int> aimFlick{ 0 };
    // 1.45.0: trigger still. Fire only while the local player stands still.
    std::atomic<bool> triggerStill{ false };
    // 1.45.0: FOV ring colour: 0 gold (the old rule), 1 enemy, 2 white,
    // 3 cyan.
    std::atomic<int> fovColor{ 0 };
    // 1.45.0: radar background opacity in percent (20..100). 100 keeps the
    // old dark panel.
    std::atomic<int> radarOpacity{ 100 };
    // 1.46.0: target switch pause in ms (0..300). After the locked target
    // changes the aim waits this long before it moves. 0 moves at once.
    std::atomic<int> aimSwitchMs{ 0 };
    // 1.46.0: trigger grounded. Fire only while the local player is on the
    // ground, not jumping or falling.
    std::atomic<bool> triggerGround{ false };
    // 1.46.0: FOV ring opacity in percent (20..100). 100 keeps the old ring.
    std::atomic<int> fovOpacity{ 100 };
    // 1.47.0: lock strictness in percent (100..350). While a target is locked,
    // another target must be closer by this share to take the lock. 100 keeps
    // the old rule.
    std::atomic<int> aimLockPct{ 100 };
    // 1.47.0: aim tremor in pixels (0..5). A slow hand wobble added to the aim
    // error. 0 keeps the old aim.
    std::atomic<int> aimTremor{ 0 };
    // 1.47.0: closest bone. Aim at the bone point closest to the crosshair
    // instead of the aim point setting.
    std::atomic<bool> aimClosest{ false };
    // 1.47.0: recoil pull in percent (0..100). While the left button is held
    // the mouse moves down by this share. 0 keeps the mouse still.
    std::atomic<int> recoilPull{ 0 };
    // 1.47.0: radar trail. Enemies leave a short line of fading dots on the
    // radar, so you can see where they came from.
    std::atomic<bool> radarTrail{ false };
    // 1.47.0: low hp mark in percent (0..100). When health is at or below this
    // share the health bar turns red and blinks. 0 turns it off.
    std::atomic<int> lowHp{ 0 };
    // 1.48.0: aim start delay variance in ms (0..200). Each aim start waits
    // the start delay plus a random share of this value. 0 keeps the fixed
    // start delay.
    std::atomic<int> aimDelayVar{ 0 };
    // 1.48.0: aim hold in ms (0..300). After the aim key goes up the aim keeps
    // moving for this long. 0 stops at once.
    std::atomic<int> aimHoldMs{ 0 };
    // 1.48.0: trigger hold variance in ms (0..100). Each shot holds the button
    // for the hold time plus a random share of this value. 0 keeps the fixed
    // hold time.
    std::atomic<int> triggerHoldVar{ 0 };
    // 1.48.0: HUD corner: 0 top left (the old spot), 1 top right, 2 bottom
    // left, 3 bottom right.
    std::atomic<int> hudCorner{ 0 };
    // 1.48.0: show the closest target line in the HUD.
    std::atomic<bool> hudTarget{ true };
    // 1.48.0: show the local player speed in the HUD.
    std::atomic<bool> hudSpeed{ false };
    // 1.48.0: show the aim and trigger keys in the HUD.
    std::atomic<bool> hudKeys{ false };
    // 1.48.0: near alert in meters (0..100). When the closest enemy is inside
    // this range the HUD shows a red near line. 0 turns the alert off.
    std::atomic<int> nearAlert{ 0 };
    // 1.48.0: HUD scale in percent (80..140). 100 keeps the old size.
    std::atomic<int> hudScale{ 100 };
    // 1.48.0: draw a ring around every enemy head.
    std::atomic<bool> headRing{ false };
    // 1.49.0: trigger block key (0 = none). While this key is down the trigger
    // holds its fire.
    std::atomic<int> blockKey{ 0 };
    // 1.49.0: trigger burst: shots per burst (1..5, 1 keeps single shots) and
    // the pause after a burst in ms (0..1000).
    std::atomic<int> triggerBurst{ 1 };
    std::atomic<int> triggerBurstPause{ 0 };
    // 1.49.0: trigger magnet in percent (0..100). While the trigger is active
    // and a target is inside the trigger radius the mouse pulls toward it.
    std::atomic<int> triggerMagnet{ 0 };
    // 1.49.0: draw a ring around the crosshair with the trigger radius.
    std::atomic<bool> triggerCircle{ false };
    // 1.49.0: horizontal aim offset in pixels (-40..40). Positive aims right.
    std::atomic<int> aimOffsetX{ 0 };
    // 1.49.0: draw a dot on the predicted aim point of every enemy.
    std::atomic<bool> predictionDot{ false };
    // 1.49.0: pick a random bone for each new target lock.
    std::atomic<bool> aimRandomBone{ false };
    // 1.49.0: draw teammates in blue too when the team check is on.
    std::atomic<bool> teamEsp{ false };
    // 1.50.0: feature toggle keys (0 = none). A press flips the matching
    // switch: esp, aimbot, triggerbot, radar or crosshair.
    std::atomic<int> espKey{ 0 };
    std::atomic<int> aimbotKey{ 0 };
    std::atomic<int> triggerbotKey{ 0 };
    std::atomic<int> radarKey{ 0 };
    std::atomic<int> crosshairKey{ 0 };
    // 1.50.0: aim 360. On ignores the FOV circle and picks any target on
    // screen. Off keeps the FOV radius.
    std::atomic<bool> aim360{ false };
    // 1.50.0: team colour: 0 blue (the old rule), 1 green, 2 cyan, 3 yellow.
    std::atomic<int> teamColor{ 0 };
    // 1.50.0: show the enemy count line in the HUD.
    std::atomic<bool> hudEnemies{ false };
    // 1.51.0: feature keys hold. On: a feature switch is on only while its
    // key is down. Off: a press flips the switch.
    std::atomic<bool> featureKeysHold{ false };
    // 1.39.0: health bar side: 0 left (the old rule), 1 right.
    // 1.40.0: 2 top, 3 bottom.
    std::atomic<int> healthSide{ 0 };
    // 1.39.0: health bar width, 1..5 px. 3 keeps the old look.
    std::atomic<int> healthThickness{ 3 };
    // 1.39.0: head dot size, 2..8. 4 keeps the old look.
    std::atomic<int> headDotSize{ 4 };
    // 1.40.0: corner bracket length in percent of the box, 10..60. 28 keeps
    // the old look.
    std::atomic<int> cornerSize{ 28 };
    // 1.40.0: box fill strength in percent, 5..60. 11 keeps the old fill.
    std::atomic<int> boxFillAlpha{ 11 };
    // 1.40.0: draw at most this many enemies, nearest first. 0 draws all.
    std::atomic<int> maxTargets{ 0 };
    // 1.40.0: skip players with zero health in the ESP.
    std::atomic<bool> hideDead{ false };
    // 1.40.0: fade the ESP with distance up to max distance.
    std::atomic<bool> fadeDistance{ false };
    // 1.40.0: distance unit: 0 meters, 1 feet.
    std::atomic<int> distanceUnit{ 0 };
    // 1.40.0: snapline width, 1..4. 1 keeps the old 1.2 px line.
    std::atomic<int> snaplineWidth{ 1 };
    // 1.35.0: draw the health number above the box.
    std::atomic<bool> healthText{ false };
    // 1.35.0: draw the FOV circle only while the aim key is active.
    std::atomic<bool> fovOnlyAim{ false };
    // 1.35.0: radar north up (fixed world axes) instead of rotating with yaw.
    std::atomic<bool> radarNorth{ false };
    // 1.38.0: draw teammates on the radar as small green dots even when the
    // team filter is on.
    std::atomic<bool> radarMates{ false };
    std::atomic<int> boxStyle{ 0 }; // 0 full box, 1 corner brackets
    // 1.38.0: box line width, 1..4 px. 2 keeps the old look: 1.6 px on a
    // normal box and 2.4 px on the locked target.
    std::atomic<int> boxThickness{ 2 };
    std::atomic<bool> boxFilled{ false };
    std::atomic<float> maxDistance{ 400.f };
    std::atomic<float> triggerRadius{ 3.f };
    std::atomic<bool> radar{ true };
    std::atomic<float> radarSize{ 160.f };
    std::atomic<float> radarRange{ 120.f };
    std::atomic<bool> radarCone{ true };
    // 1.39.0: square radar frame instead of the round one.
    std::atomic<bool> radarSquare{ false };
    // 1.39.0: radar dot size, 2..8. 3 keeps the old look.
    std::atomic<int> radarDotSize{ 3 };
    // 1.40.0: radar corner: 0 bottom left (the old rule), 1 top left,
    // 2 top right, 3 bottom right.
    std::atomic<int> radarCorner{ 0 };
    // 1.40.0: draw the dark radar background and its grid.
    std::atomic<bool> radarBg{ true };
    std::atomic<bool> hud{ true };
    std::atomic<bool> fovCircle{ true };
    // The menu opens dark; the one theme row in the config page writes this.
    std::atomic<bool> dark{ true };
    // Accent palette index: 0 carbon, 1 amber, 2 lime, 3 sky, 4 rose, 5 rgb.
    std::atomic<int> accent{ 0 };
    // Menu layout: 0 simple (essentials only, the default), 1 advanced (every
    // page and every row). The rail toggle writes this and saves at once.
    std::atomic<int> uiMode{ 0 };
    std::atomic<int> triggerDelay{ 120 };
    // 1.37.0: trigger key mode. false holds the trigger while the key is down,
    // true toggles the trigger on and off on each key press.
    std::atomic<bool> triggerToggle{ false };
    // 1.37.0: random extra wait per shot, 0..200 ms, so the click timing is
    // not fixed. 0 keeps the plain delay.
    std::atomic<int> triggerJitterMs{ 0 };
    // Custom crosshair drawn at the centre of the overlay, independent of ESP.
    // Style: 0 cross, 1 dot, 2 circle, 3 T. Colour index: 0 white .. 5 yellow.
    std::atomic<bool> crosshair{ true };
    std::atomic<int> crosshairStyle{ 0 };
    std::atomic<float> crosshairLength{ 8.f };
    std::atomic<float> crosshairGap{ 4.f };
    std::atomic<float> crosshairThickness{ 2.f };
    std::atomic<bool> crosshairDot{ true };
    std::atomic<bool> crosshairOutline{ true };
    // 1.23.0: the arms breathe between 86% and 100% length once every 1.6 s.
    std::atomic<bool> crosshairBreathe{ false };
    // 1.24.0: outline edge around each arm, 1..6 px (2 is the old fixed width).
    std::atomic<int> crosshairEdge{ 2 };
    // 1.25.0: soft dark drop shadow under every arm, the ring and the dot.
    std::atomic<bool> crosshairShadow{ false };
    // 1.28.0: percent of full strength, 20..100, for the fill, the outline and
    // the drop shade.
    std::atomic<float> crosshairOpacity{ 100.f };
    // 1.26.0: rgb colour cycle speed: 0 normal (6 s), 1 fast (3 s), 2 slow (12 s).
    std::atomic<int> crosshairRgbSpeed{ 0 };
    std::atomic<int> crosshairColor{ 0 };
    // 1.52.0: watermark line on screen. It shows the name and version, plus
    // fps and local time when the switches are on. Spot: 0 top center, 1
    // bottom center.
    std::atomic<bool> watermark{ false };
    std::atomic<bool> watermarkFps{ true };
    std::atomic<bool> watermarkClock{ true };
    std::atomic<int> watermarkSpot{ 0 };
    // 1.52.0: radar offset from its corner in pixels, -400..400 x and
    // -300..300 y. 0 keeps the corner spot.
    std::atomic<int> radarOffsetX{ 0 };
    std::atomic<int> radarOffsetY{ 0 };
    // 1.52.0: crosshair lines through the radar centre.
    std::atomic<bool> radarCross{ false };
    // 1.52.0: offscreen arrow ring radius in pixels, 0..600. 0 keeps the
    // arrow on the screen edge.
    std::atomic<int> arrowRadius{ 0 };
    // 1.52.0: menu scale in percent, 80..140. 100 keeps the old size.
    std::atomic<int> menuScale{ 100 };
    // 1.52.0: overlay frame limit, 30 or 60 fps. 60 keeps the old loop.
    std::atomic<int> overlayFps{ 60 };
    // 1.53.0: health text style: 0 number (the old rule), 1 percent, 2 both.
    std::atomic<int> healthStyle{ 0 };
    // 1.53.0: distance text side: 0 below the box (the old rule), 1 above.
    std::atomic<int> distanceSide{ 0 };
    // 1.53.0: radar heading. Each enemy dot gets a small arrow that points
    // where the player is moving.
    std::atomic<bool> radarHeading{ false };
    // 1.53.0: key list panel on screen. It lists every key in use.
    std::atomic<bool> keyList{ false };
    // 1.53.0: profile key (0 = none). A press loads the next saved profile.
    std::atomic<int> profileKey{ 0 };
    // 1.54.0: stream proof hides the overlay from screen capture. Off lets
    // capture tools such as OBS and Discord see the overlay.
    std::atomic<bool> streamProof{ true };
    // 1.54.0: hold menu key keeps the menu open only while the key is down.
    std::atomic<bool> menuHold{ false };
    // 1.54.0: hide the custom crosshair while the aim key is held.
    std::atomic<bool> crosshairAimHide{ false };
    // 1.54.0: health ring around each enemy radar dot.
    std::atomic<bool> radarHealth{ false };
    // 1.55.0: radar icon style: 0 dot (the old rule), 1 arrow, 2 ring.
    std::atomic<int> radarIcon{ 0 };
    // 1.55.0: compass bar at the top of the screen. The strip shows the
    // eight main directions and marks the shown enemies by bearing.
    std::atomic<bool> compass{ false };
    // 1.56.0: radar distance rings with range labels, and a rotating sweep.
    std::atomic<bool> radarRings{ false };
    std::atomic<bool> radarSweep{ false };
    // 1.56.0: small target pill near the crosshair with distance and health.
    std::atomic<bool> targetHud{ false };
    // 1.57.0: radar look. Auto range follows the farthest shown enemy, the
    // range label shows the current range, the north mark shows north on the
    // rim and dot scale shrinks dots with distance.
    std::atomic<bool> radarAuto{ false };
    std::atomic<bool> radarRangeLabel{ false };
    std::atomic<bool> radarNorthMark{ false };
    std::atomic<bool> radarDotScale{ false };
    // 1.57.0: target look. Locked target colour 0 gold, 1 white, 2 red,
    // 3 cyan; a health bar in the target pill; the pill shows only a locked
    // aim target.
    std::atomic<int> targetColor{ 0 };
    std::atomic<bool> targetHudBar{ false };
    std::atomic<bool> targetHudLocked{ false };
    // 1.57.0: event log. A short feed of recent events in a screen corner.
    // Corner 0 top left, 1 top right, 2 bottom left, 3 bottom right.
    std::atomic<bool> eventLog{ false };
    std::atomic<int> eventLogCorner{ 0 };
    std::atomic<int> eventLogSeconds{ 6 };
    std::atomic<int> eventLogOpacity{ 100 };
    // 1.58.0: tracking marks. Radar last seen keeps a dim marker at the last
    // known radar spot; death mark draws an X where a player died; mark time
    // sets how long both marks stay.
    std::atomic<bool> radarLastSeen{ false };
    std::atomic<bool> deathMark{ false };
    std::atomic<int> markSeconds{ 4 };
    // 1.58.0: readouts. Target speed adds the target speed to the target
    // pill; hud fov adds the camera fov line to the HUD; hud offset moves the
    // HUD pill away from its corner.
    std::atomic<bool> targetHudSpeed{ false };
    std::atomic<bool> hudFov{ false };
    std::atomic<int> hudOffsetX{ 0 };
    std::atomic<int> hudOffsetY{ 0 };
    // 1.58.0: extras. Watermark scale zooms the watermark pill; menu dim
    // darkens the game behind the open menu; aim fov scale keeps the aim fov
    // angle when the camera fov changes; trigger distance limits the trigger
    // to a range in meters.
    std::atomic<int> watermarkScale{ 100 };
    std::atomic<bool> menuDim{ false };
    std::atomic<bool> aimFovScale{ false };
    std::atomic<int> triggerDistance{ 0 };
    // 1.59.0: fov page. Fov offset moves the aim fov circle and the aim pick
    // centre; fov height makes an ellipse; aim edge fades the aim near the
    // ring; line colour, opacity and dot style the aim line; marker size and
    // thickness style the target marker; arrow scale and filled style the
    // offscreen arrows; radar self shows the own facing marker.
    std::atomic<int> fovOffsetX{ 0 };
    std::atomic<int> fovOffsetY{ 0 };
    std::atomic<int> fovHeight{ 100 };
    std::atomic<int> aimEdge{ 100 };
    std::atomic<int> aimLineColor{ 0 };
    std::atomic<int> aimLineOpacity{ 100 };
    std::atomic<bool> aimLineDot{ false };
    std::atomic<int> markerSize{ 12 };
    std::atomic<int> markerThickness{ 2 };
    std::atomic<int> arrowScale{ 100 };
    std::atomic<bool> arrowFilled{ true };
    std::atomic<bool> radarSelf{ true };
    // 1.59.0: menu opacity fades the menu panel background.
    std::atomic<int> menuOpacity{ 100 };
    // 1.60.0: trail page. Esp trail draws a fading trail of the last body
    // points of each enemy on the ESP; trail dots, time and width set its
    // look. Move arrow draws a small arrow at the feet that points where the
    // enemy walks; arrow length, colour and only moving set its look. Radar
    // colour tints the radar frame, grid, ticks, rings, labels, north mark,
    // crosshair and sweep; radar frame hides the frame, ticks and grid.
    std::atomic<bool> espTrail{ false };
    std::atomic<int> trailDots{ 6 };
    std::atomic<float> trailTime{ 1.5f };
    std::atomic<int> trailWidth{ 2 };
    std::atomic<bool> moveArrow{ false };
    std::atomic<int> moveArrowLen{ 10 };
    std::atomic<int> moveArrowColor{ 0 };
    std::atomic<bool> moveArrowMove{ true };
    std::atomic<int> radarColor{ 0 };
    std::atomic<bool> radarFrame{ true };
    // 1.61.0: feel page. Aim strength scales the aim step; vertical scale
    // scales the vertical step; edge curve shapes the aim edge fade (0 soft,
    // 1 linear, 2 sharp). Spring moves the aim with a damped spring: settle
    // time sets how long a correction takes and damping how it arrives.
    // Trigger target picks the point the trigger tests (0 aim, 1 head,
    // 2 chest, 3 box); box slack adds pixels around the trigger box; react
    // var adds a random wait on top of the react delay.
    std::atomic<int> aimStrength{ 100 };
    std::atomic<int> aimVertical{ 100 };
    std::atomic<int> aimEdgeCurve{ 0 };
    std::atomic<bool> aimSpring{ false };
    std::atomic<int> aimSettle{ 160 };
    std::atomic<int> aimDamping{ 100 };
    std::atomic<int> triggerTarget{ 0 };
    std::atomic<int> triggerSlack{ 0 };
    std::atomic<int> triggerReactVar{ 0 };
    // 1.62.0: colors page. Every ESP element can pick its own tint (0 enemy,
    // 1 white, 2 cyan, 3 gold, 4 pink); rgb speed scales the enemy rgb turn;
    // trigger mark draws the trigger target in green when the trigger sees it.
    std::atomic<int> boxColor{ 0 };
    std::atomic<int> snaplineColor{ 0 };
    std::atomic<int> textColor{ 0 };
    std::atomic<int> headColor{ 0 };
    std::atomic<int> radarDotColor{ 0 };
    std::atomic<int> offscreenColor{ 0 };
    std::atomic<int> trailColor{ 0 };
    std::atomic<int> compassColor{ 0 };
    std::atomic<int> rgbSpeed{ 100 };
    std::atomic<bool> triggerMark{ false };
    // 1.63.0: filters page. focus downed lets a downed enemy be picked; min
    // distance skips enemies closer than that; health filter 0 off, 1 low
    // (health at or below filter health), 2 high (at or above); dynamic fov
    // grows the aim fov when an enemy is closer than dynamic range, up to
    // dynamic max percent; deadzone ring draws the aim deadzone; bone cycle
    // moves the aim bone through head, neck and chest every X ms.
    std::atomic<bool> focusDowned{ false };
    std::atomic<int> minDistance{ 0 };
    std::atomic<int> healthFilter{ 0 };
    std::atomic<int> filterHealth{ 50 };
    std::atomic<bool> dynamicFov{ false };
    std::atomic<int> dynamicRange{ 40 };
    std::atomic<int> dynamicMax{ 150 };
    std::atomic<bool> deadzoneRing{ false };
    std::atomic<int> boneCycle{ 0 };
    // 1.64.0: human page. aim ease 0 off, 1 ease in, 2 ease out, 3 ease in
    // out; bone blend smooths the aim point when the bone cycle changes
    // bone; precision key shrinks the aim fov to precision fov while held;
    // close lock picks enemies closer than that even outside the fov circle;
    // aim key 2 is a second aim key.
    std::atomic<int> aimEase{ 0 };
    std::atomic<int> boneBlend{ 0 };
    std::atomic<int> precisionKey{ 0 };
    std::atomic<int> precisionFov{ 120 };
    std::atomic<int> closeLock{ 0 };
    std::atomic<int> aimKey2{ 0 };
    // 1.65.0: lock page. aim once stops after one pull per key press; lock
    // one keeps the first target of the press; mouse blend only aims while
    // the hand moves the mouse; loss grace keeps the lock after a drop; max
    // speed caps the step in pixels per second; aim time limits one press;
    // hide unfocused hides the overlay when the game is not in front; the
    // active list shows the enabled features in a corner.
    std::atomic<bool> aimOnce{ false };
    std::atomic<bool> lockOne{ false };
    std::atomic<bool> mouseBlend{ false };
    std::atomic<int> lossGrace{ 0 };
    std::atomic<int> aimSpeed{ 0 };
    std::atomic<int> aimTime{ 0 };
    std::atomic<bool> hideUnfocused{ false };
    std::atomic<bool> activeList{ false };
    std::atomic<int> activeCorner{ 0 };
    // 1.66.0: trigger key 2 is a second trigger key that works like the
    // trigger key; recoil return moves the mouse back up after the left
    // button goes up, by the pulled amount over about 250 ms.
    std::atomic<int> triggerKey2{ 0 };
    std::atomic<int> recoilReturn{ 0 };
    // 1.67.0: feedback page. Hit marker draws a short mark at the crosshair
    // when an enemy loses health; damage numbers show the health drop near
    // the enemy; session stats show hits, damage, downs, locks and shots in
    // a corner; down alert adds an event log line when an enemy goes down.
    std::atomic<bool> hitMarker{ false };
    std::atomic<int> hitMarkerStyle{ 0 };
    std::atomic<int> hitMarkerSize{ 10 };
    std::atomic<int> hitMarkerTime{ 220 };
    std::atomic<bool> damageNumbers{ false };
    std::atomic<int> damageSize{ 14 };
    std::atomic<int> damageTime{ 700 };
    std::atomic<int> damageColor{ 0 };
    std::atomic<bool> sessionStats{ false };
    std::atomic<int> sessionCorner{ 0 };
    std::atomic<bool> downAlert{ false };
    // 1.68.0: alerts page. Self hp alert draws an edge frame and a low hp
    // pill when the local player health is at or below the mark; alert color
    // picks red, amber, white or cyan. Hit color tints the hit marker; fade
    // start sets the solid share of the feedback life; damage rise sets how
    // far a damage number floats up; feedback outline draws the dark edge.
    // Reset key resets the session stats from the overlay; session clock,
    // opacity and scale style the session panel.
    std::atomic<int> selfHpAlert{ 0 };
    std::atomic<bool> alertFrame{ true };
    std::atomic<bool> alertPill{ true };
    std::atomic<int> alertColor{ 0 };
    std::atomic<int> hitColor{ 0 };
    std::atomic<int> feedbackFade{ 50 };
    std::atomic<int> damageRise{ 18 };
    std::atomic<bool> feedbackOutline{ true };
    std::atomic<int> resetKey{ 0 };
    std::atomic<bool> sessionClock{ true };
    std::atomic<int> sessionOpacity{ 100 };
    std::atomic<int> sessionScale{ 100 };
};

extern Settings gSet;

} // namespace app
