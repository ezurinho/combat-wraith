#include "app.hpp"
#include "fileio.hpp"
#include "jsonfields.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace app {

std::atomic<bool> gStop{ false };
std::atomic<int> gScreenWidth{ 0 };
std::atomic<int> gScreenHeight{ 0 };
std::atomic<uintptr_t> gAimTarget{ 0 };
std::atomic<bool> gAimActive{ false };
std::atomic<int> gAimBone{ 0 };
std::atomic<int> gAimBonePrev{ -1 };
std::atomic<int> gAimBoneBlend{ 100 };
std::atomic<long long> gRawMouseDx{ 0 };
std::atomic<long long> gRawMouseDy{ 0 };
std::atomic<bool> gCameraMatrix{ false };
std::atomic<bool> gMenuOpen{ false };
std::atomic<bool> gPanic{ false };
std::atomic<int> gSessionHits{ 0 };
std::atomic<int> gSessionDamage{ 0 };
std::atomic<int> gSessionDowns{ 0 };
std::atomic<int> gSessionLocks{ 0 };
std::atomic<int> gSessionShots{ 0 };
std::atomic<double> gSessionStart{ 0.0 };

void resetSessionStats()
{
    gSessionHits = 0;
    gSessionDamage = 0;
    gSessionDowns = 0;
    gSessionLocks = 0;
    gSessionShots = 0;
    gSessionStart = 0.0;
}

Snapshot gSnapshot;
std::vector<Patch> gPatches;

// ---- util ------------------------------------------------------------------

std::string toNarrow(const std::wstring& wide)
{
    if (wide.empty()) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
        out.data(), needed, nullptr, nullptr);
    return out;
}

std::string exeDir()
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring wide(path);
    const size_t slash = wide.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::string(".");
    return toNarrow(wide.substr(0, slash + 1));
}

std::wstring widen(const std::string& text)
{
    if (text.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
        static_cast<int>(text.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
        out.data(), needed);
    return out;
}

bool keyDown(int vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

// ---- settings --------------------------------------------------------------

// One JSON object with every setting the menu can write. saveSettings keeps
// unknown top-level keys from the old file; export writes a fresh document.
nlohmann::json settingsMap()
{
    return {
        { "menu_key", gSet.menuKey.load() },
        { "aim_key", gSet.aimKey.load() },
        { "trigger_key", gSet.triggerKey.load() },
        { "overlay_key", gSet.overlayKey.load() },
        { "panic_key", gSet.panicKey.load() },
        { "esp_enabled", gSet.esp.load() },
        { "box", gSet.box.load() },
        { "box_style", gSet.boxStyle.load() },
        { "box_thickness", gSet.boxThickness.load() },
        { "box_filled", gSet.boxFilled.load() },
        { "corner_size", gSet.cornerSize.load() },
        { "box_fill_alpha", gSet.boxFillAlpha.load() },
        { "max_targets", gSet.maxTargets.load() },
        { "hide_dead", gSet.hideDead.load() },
        { "fade_distance", gSet.fadeDistance.load() },
        { "distance_unit", gSet.distanceUnit.load() },
        { "snapline_width", gSet.snaplineWidth.load() },
        { "health_bar", gSet.healthBar.load() },
        { "distance", gSet.distance.load() },
        { "snaplines", gSet.snaplines.load() },
        { "team_check", gSet.teamCheck.load() },
        { "offscreen", gSet.offscreen.load() },
        { "aimbot", gSet.aimbot.load() },
        { "aimbot_method", gSet.aimMethod.load() },
        { "aim_priority", gSet.aimPriority.load() },
        { "aim_toggle", gSet.aimToggle.load() },
        { "aim_fov", gSet.aimFov.load() },
        { "aim_smooth", gSet.aimSmooth.load() },
        { "aim_smooth_y", gSet.aimSmoothY.load() },
        { "aim_max_step", gSet.aimMaxStep.load() },
        { "aim_deadzone", gSet.aimDeadzone.load() },
        { "aim_point", gSet.aimPoint.load() },
        { "aim_sticky_ms", gSet.aimStickyMs.load() },
        { "aim_delay_ms", gSet.aimDelayMs.load() },
        { "snapline_origin", gSet.snaplineOrigin.load() },
        { "aim_offset_y", gSet.aimOffsetY.load() },
        { "aim_smooth_var", gSet.aimSmoothVar.load() },
        { "aim_prediction", gSet.aimPrediction.load() },
        { "aim_mode", gSet.aimMode.load() },
        { "aim_curve", gSet.aimCurve.load() },
        { "aim_distance", gSet.aimDistance.load() },
        { "esp_color", gSet.espColor.load() },
        { "aim_line", gSet.aimLine.load() },
        { "aim_line_from", gSet.aimLineFrom.load() },
        { "aim_line_width", gSet.aimLineWidth.load() },
        { "target_marker", gSet.targetMarker.load() },
        { "aim_smooth_mode", gSet.aimSmoothMode.load() },
        { "trigger_mode", gSet.triggerMode.load() },
        { "trigger_entry", gSet.triggerEntry.load() },
        { "box_height", gSet.boxHeight.load() },
        { "box_width", gSet.boxWidth.load() },
        { "box_offset_y", gSet.boxOffsetY.load() },
        { "text_size", gSet.textSize.load() },
        { "fov_thickness", gSet.fovThickness.load() },
        { "fov_fill", gSet.fovFill.load() },
        { "trigger_react_ms", gSet.triggerReactMs.load() },
        { "trigger_hold_ms", gSet.triggerHoldMs.load() },
        { "aim_jitter", gSet.aimJitter.load() },
        { "box_rounding", gSet.boxRounding.load() },
        { "text_scale", gSet.textScale.load() },
        { "health_color", gSet.healthColor.load() },
        { "trigger_cooldown_ms", gSet.triggerCooldownMs.load() },
        { "trigger_chance", gSet.triggerChance.load() },
        { "aim_overshoot", gSet.aimOvershoot.load() },
        { "aim_stick_pct", gSet.aimStickPct.load() },
        { "box_outline", gSet.boxOutline.load() },
        { "text_outline", gSet.textOutline.load() },
        { "aim_axis", gSet.aimAxis.load() },
        { "aim_flick", gSet.aimFlick.load() },
        { "trigger_still", gSet.triggerStill.load() },
        { "fov_color", gSet.fovColor.load() },
        { "radar_opacity", gSet.radarOpacity.load() },
        { "aim_switch_ms", gSet.aimSwitchMs.load() },
        { "trigger_ground", gSet.triggerGround.load() },
        { "fov_opacity", gSet.fovOpacity.load() },
        { "aim_lock_pct", gSet.aimLockPct.load() },
        { "aim_tremor", gSet.aimTremor.load() },
        { "aim_closest", gSet.aimClosest.load() },
        { "recoil_pull", gSet.recoilPull.load() },
        { "radar_trail", gSet.radarTrail.load() },
        { "low_hp", gSet.lowHp.load() },
        { "aim_delay_var", gSet.aimDelayVar.load() },
        { "aim_hold_ms", gSet.aimHoldMs.load() },
        { "trigger_hold_var", gSet.triggerHoldVar.load() },
        { "hud_corner", gSet.hudCorner.load() },
        { "hud_target", gSet.hudTarget.load() },
        { "hud_speed", gSet.hudSpeed.load() },
        { "hud_keys", gSet.hudKeys.load() },
        { "near_alert", gSet.nearAlert.load() },
        { "hud_scale", gSet.hudScale.load() },
        { "head_ring", gSet.headRing.load() },
        { "block_key", gSet.blockKey.load() },
        { "trigger_burst", gSet.triggerBurst.load() },
        { "trigger_burst_pause", gSet.triggerBurstPause.load() },
        { "trigger_magnet", gSet.triggerMagnet.load() },
        { "trigger_circle", gSet.triggerCircle.load() },
        { "aim_offset_x", gSet.aimOffsetX.load() },
        { "prediction_dot", gSet.predictionDot.load() },
        { "aim_random_bone", gSet.aimRandomBone.load() },
        { "team_esp", gSet.teamEsp.load() },
        { "esp_key", gSet.espKey.load() },
        { "aimbot_key", gSet.aimbotKey.load() },
        { "triggerbot_key", gSet.triggerbotKey.load() },
        { "radar_key", gSet.radarKey.load() },
        { "crosshair_key", gSet.crosshairKey.load() },
        { "aim_360", gSet.aim360.load() },
        { "team_color", gSet.teamColor.load() },
        { "hud_enemies", gSet.hudEnemies.load() },
        { "feature_keys_hold", gSet.featureKeysHold.load() },
        { "watermark", gSet.watermark.load() },
        { "watermark_fps", gSet.watermarkFps.load() },
        { "watermark_clock", gSet.watermarkClock.load() },
        { "watermark_spot", gSet.watermarkSpot.load() },
        { "radar_offset_x", gSet.radarOffsetX.load() },
        { "radar_offset_y", gSet.radarOffsetY.load() },
        { "radar_cross", gSet.radarCross.load() },
        { "arrow_radius", gSet.arrowRadius.load() },
        { "menu_scale", gSet.menuScale.load() },
        { "overlay_fps", gSet.overlayFps.load() },
        { "health_style", gSet.healthStyle.load() },
        { "distance_side", gSet.distanceSide.load() },
        { "radar_heading", gSet.radarHeading.load() },
        { "key_list", gSet.keyList.load() },
        { "profile_key", gSet.profileKey.load() },
        { "stream_proof", gSet.streamProof.load() },
        { "menu_hold", gSet.menuHold.load() },
        { "crosshair_aim_hide", gSet.crosshairAimHide.load() },
        { "radar_health", gSet.radarHealth.load() },
        { "radar_icon", gSet.radarIcon.load() },
        { "compass", gSet.compass.load() },
        { "radar_rings", gSet.radarRings.load() },
        { "radar_sweep", gSet.radarSweep.load() },
        { "target_hud", gSet.targetHud.load() },
        { "radar_auto", gSet.radarAuto.load() },
        { "radar_range_label", gSet.radarRangeLabel.load() },
        { "radar_north_mark", gSet.radarNorthMark.load() },
        { "radar_dot_scale", gSet.radarDotScale.load() },
        { "target_color", gSet.targetColor.load() },
        { "target_hud_bar", gSet.targetHudBar.load() },
        { "target_hud_locked", gSet.targetHudLocked.load() },
        { "event_log", gSet.eventLog.load() },
        { "event_log_corner", gSet.eventLogCorner.load() },
        { "event_log_seconds", gSet.eventLogSeconds.load() },
        { "event_log_opacity", gSet.eventLogOpacity.load() },
        { "radar_last_seen", gSet.radarLastSeen.load() },
        { "death_mark", gSet.deathMark.load() },
        { "mark_seconds", gSet.markSeconds.load() },
        { "target_hud_speed", gSet.targetHudSpeed.load() },
        { "hud_fov", gSet.hudFov.load() },
        { "hud_offset_x", gSet.hudOffsetX.load() },
        { "hud_offset_y", gSet.hudOffsetY.load() },
        { "watermark_scale", gSet.watermarkScale.load() },
        { "menu_dim", gSet.menuDim.load() },
        { "aim_fov_scale", gSet.aimFovScale.load() },
        { "trigger_distance", gSet.triggerDistance.load() },
        { "fov_offset_x", gSet.fovOffsetX.load() },
        { "fov_offset_y", gSet.fovOffsetY.load() },
        { "fov_height", gSet.fovHeight.load() },
        { "aim_edge", gSet.aimEdge.load() },
        { "aim_line_color", gSet.aimLineColor.load() },
        { "aim_line_opacity", gSet.aimLineOpacity.load() },
        { "aim_line_dot", gSet.aimLineDot.load() },
        { "marker_size", gSet.markerSize.load() },
        { "marker_thickness", gSet.markerThickness.load() },
        { "arrow_scale", gSet.arrowScale.load() },
        { "arrow_filled", gSet.arrowFilled.load() },
        { "radar_self", gSet.radarSelf.load() },
        { "menu_opacity", gSet.menuOpacity.load() },
        { "esp_trail", gSet.espTrail.load() },
        { "trail_dots", gSet.trailDots.load() },
        { "trail_time", gSet.trailTime.load() },
        { "trail_width", gSet.trailWidth.load() },
        { "move_arrow", gSet.moveArrow.load() },
        { "move_arrow_len", gSet.moveArrowLen.load() },
        { "move_arrow_color", gSet.moveArrowColor.load() },
        { "move_arrow_move", gSet.moveArrowMove.load() },
        { "radar_color", gSet.radarColor.load() },
        { "radar_frame", gSet.radarFrame.load() },
        { "aim_strength", gSet.aimStrength.load() },
        { "aim_vertical", gSet.aimVertical.load() },
        { "aim_edge_curve", gSet.aimEdgeCurve.load() },
        { "aim_spring", gSet.aimSpring.load() },
        { "aim_settle", gSet.aimSettle.load() },
        { "aim_damping", gSet.aimDamping.load() },
        { "trigger_target", gSet.triggerTarget.load() },
        { "trigger_slack", gSet.triggerSlack.load() },
        { "trigger_react_var", gSet.triggerReactVar.load() },
        { "box_color", gSet.boxColor.load() },
        { "snapline_color", gSet.snaplineColor.load() },
        { "text_color", gSet.textColor.load() },
        { "head_color", gSet.headColor.load() },
        { "radar_dot_color", gSet.radarDotColor.load() },
        { "offscreen_color", gSet.offscreenColor.load() },
        { "trail_color", gSet.trailColor.load() },
        { "compass_color", gSet.compassColor.load() },
        { "rgb_speed", gSet.rgbSpeed.load() },
        { "trigger_mark", gSet.triggerMark.load() },
        { "focus_downed", gSet.focusDowned.load() },
        { "min_distance", gSet.minDistance.load() },
        { "health_filter", gSet.healthFilter.load() },
        { "filter_health", gSet.filterHealth.load() },
        { "dynamic_fov", gSet.dynamicFov.load() },
        { "dynamic_range", gSet.dynamicRange.load() },
        { "dynamic_max", gSet.dynamicMax.load() },
        { "deadzone_ring", gSet.deadzoneRing.load() },
        { "bone_cycle", gSet.boneCycle.load() },
        { "aim_ease", gSet.aimEase.load() },
        { "bone_blend", gSet.boneBlend.load() },
        { "precision_key", gSet.precisionKey.load() },
        { "precision_fov", gSet.precisionFov.load() },
        { "close_lock", gSet.closeLock.load() },
        { "aim_key2", gSet.aimKey2.load() },
        { "aim_once", gSet.aimOnce.load() },
        { "lock_one", gSet.lockOne.load() },
        { "mouse_blend", gSet.mouseBlend.load() },
        { "loss_grace", gSet.lossGrace.load() },
        { "aim_speed", gSet.aimSpeed.load() },
        { "aim_time", gSet.aimTime.load() },
        { "hide_unfocused", gSet.hideUnfocused.load() },
        { "active_list", gSet.activeList.load() },
        { "active_corner", gSet.activeCorner.load() },
        { "trigger_key2", gSet.triggerKey2.load() },
        { "recoil_return", gSet.recoilReturn.load() },
        { "hit_marker", gSet.hitMarker.load() },
        { "hit_marker_style", gSet.hitMarkerStyle.load() },
        { "hit_marker_size", gSet.hitMarkerSize.load() },
        { "hit_marker_time", gSet.hitMarkerTime.load() },
        { "damage_numbers", gSet.damageNumbers.load() },
        { "damage_size", gSet.damageSize.load() },
        { "damage_time", gSet.damageTime.load() },
        { "damage_color", gSet.damageColor.load() },
        { "session_stats", gSet.sessionStats.load() },
        { "session_corner", gSet.sessionCorner.load() },
        { "down_alert", gSet.downAlert.load() },
        { "self_hp_alert", gSet.selfHpAlert.load() },
        { "alert_frame", gSet.alertFrame.load() },
        { "alert_pill", gSet.alertPill.load() },
        { "alert_color", gSet.alertColor.load() },
        { "hit_color", gSet.hitColor.load() },
        { "feedback_fade", gSet.feedbackFade.load() },
        { "damage_rise", gSet.damageRise.load() },
        { "feedback_outline", gSet.feedbackOutline.load() },
        { "reset_key", gSet.resetKey.load() },
        { "session_clock", gSet.sessionClock.load() },
        { "session_opacity", gSet.sessionOpacity.load() },
        { "session_scale", gSet.sessionScale.load() },
        { "head_dot", gSet.headDot.load() },
        { "head_dot_size", gSet.headDotSize.load() },
        { "health_side", gSet.healthSide.load() },
        { "health_thickness", gSet.healthThickness.load() },
        { "health_text", gSet.healthText.load() },
        { "fov_only_aim", gSet.fovOnlyAim.load() },
        { "radar_north", gSet.radarNorth.load() },
        { "radar_mates", gSet.radarMates.load() },
        { "max_distance", gSet.maxDistance.load() },
        { "triggerbot", gSet.triggerbot.load() },
        { "trigger_radius", gSet.triggerRadius.load() },
        { "radar", gSet.radar.load() },
        { "radar_size", gSet.radarSize.load() },
        { "radar_range", gSet.radarRange.load() },
        { "radar_cone", gSet.radarCone.load() },
        { "radar_square", gSet.radarSquare.load() },
        { "radar_dot_size", gSet.radarDotSize.load() },
        { "radar_corner", gSet.radarCorner.load() },
        { "radar_bg", gSet.radarBg.load() },
        { "fov_circle", gSet.fovCircle.load() },
        { "trigger_delay_ms", gSet.triggerDelay.load() },
        { "trigger_toggle", gSet.triggerToggle.load() },
        { "trigger_jitter_ms", gSet.triggerJitterMs.load() },
        { "hud", gSet.hud.load() },
        { "dark", gSet.dark.load() },
        { "accent", gSet.accent.load() },
        { "ui_mode", gSet.uiMode.load() },
        { "crosshair", gSet.crosshair.load() },
        { "crosshair_style", gSet.crosshairStyle.load() },
        { "crosshair_length", gSet.crosshairLength.load() },
        { "crosshair_gap", gSet.crosshairGap.load() },
        { "crosshair_thickness", gSet.crosshairThickness.load() },
        { "crosshair_dot", gSet.crosshairDot.load() },
        { "crosshair_outline", gSet.crosshairOutline.load() },
        { "crosshair_breathe", gSet.crosshairBreathe.load() },
        { "crosshair_edge", gSet.crosshairEdge.load() },
        { "crosshair_shadow", gSet.crosshairShadow.load() },
        { "crosshair_opacity", gSet.crosshairOpacity.load() },
        { "crosshair_rgb_speed", gSet.crosshairRgbSpeed.load() },
        { "crosshair_color", gSet.crosshairColor.load() }
    };
}

// Every key the loader reads. A file can also carry a key this build does not
// know, and a typo (`radar_sise`) used to look exactly like a clean file: the
// loader skipped it and the check said every value was in range.
std::string unknownSettingKeys(const nlohmann::json& j)
{
    static constexpr const char* known[] = {
        "menu_key", "aim_key", "trigger_key", "overlay_key", "panic_key", "esp_enabled", "box",
        "health_bar", "distance", "snaplines", "team_check", "offscreen", "aimbot",
        "aimbot_method", "aim_priority", "aim_toggle", "aim_fov",
        "aim_smooth", "aim_smooth_y", "aim_max_step", "aim_deadzone", "aim_point",
        "aim_sticky_ms", "aim_delay_ms", "snapline_origin", "health_text", "fov_only_aim",
        "radar_north", "radar_mates", "aim_offset_y", "aim_smooth_var", "aim_prediction",
        "aim_mode", "aim_curve", "aim_distance", "esp_color",
        "aim_line", "aim_line_from", "aim_line_width", "target_marker", "aim_smooth_mode",
        "trigger_mode", "trigger_entry", "box_height", "box_width", "box_offset_y",
        "text_size", "fov_thickness", "fov_fill",
        "trigger_react_ms", "trigger_hold_ms", "aim_jitter", "box_rounding", "text_scale",
        "health_color", "trigger_cooldown_ms", "trigger_chance", "aim_overshoot",
        "aim_stick_pct", "box_outline", "text_outline",
        "aim_axis", "aim_flick", "trigger_still", "fov_color", "radar_opacity",
        "aim_switch_ms", "trigger_ground", "fov_opacity",
        "aim_lock_pct", "aim_tremor", "aim_closest", "recoil_pull", "radar_trail", "low_hp",
        "aim_delay_var", "aim_hold_ms", "trigger_hold_var", "hud_corner", "hud_target",
        "hud_speed", "hud_keys", "near_alert", "hud_scale", "head_ring",
        "block_key", "trigger_burst", "trigger_burst_pause", "trigger_magnet",
        "trigger_circle", "aim_offset_x", "prediction_dot", "aim_random_bone", "team_esp",
        "esp_key", "aimbot_key", "triggerbot_key", "radar_key", "crosshair_key",
        "aim_360", "team_color", "hud_enemies", "feature_keys_hold",
        "watermark", "watermark_fps", "watermark_clock", "watermark_spot",
        "radar_offset_x", "radar_offset_y", "radar_cross", "arrow_radius",
        "menu_scale", "overlay_fps", "health_style", "distance_side", "radar_heading",
        "key_list", "profile_key", "stream_proof", "menu_hold", "crosshair_aim_hide",
        "radar_health", "radar_icon", "compass", "radar_rings", "radar_sweep",
        "target_hud", "radar_auto", "radar_range_label", "radar_north_mark",
        "radar_dot_scale", "target_color", "target_hud_bar", "target_hud_locked",
        "event_log", "event_log_corner", "event_log_seconds", "event_log_opacity",
        "radar_last_seen", "death_mark", "mark_seconds", "target_hud_speed", "hud_fov",
        "hud_offset_x", "hud_offset_y", "watermark_scale", "menu_dim", "aim_fov_scale",
        "trigger_distance",
        "fov_offset_x", "fov_offset_y", "fov_height", "aim_edge", "aim_line_color",
        "aim_line_opacity", "aim_line_dot", "marker_size", "marker_thickness",
        "arrow_scale", "arrow_filled", "radar_self", "menu_opacity",
        "esp_trail", "trail_dots", "trail_time", "trail_width", "move_arrow",
        "move_arrow_len", "move_arrow_color", "move_arrow_move", "radar_color",
        "radar_frame",
        "aim_strength", "aim_vertical", "aim_edge_curve", "aim_spring", "aim_settle",
        "aim_damping", "trigger_target", "trigger_slack", "trigger_react_var",
        "box_color", "snapline_color", "text_color", "head_color", "radar_dot_color",
        "offscreen_color", "trail_color", "compass_color", "rgb_speed", "trigger_mark",
        "focus_downed", "min_distance", "health_filter", "filter_health", "dynamic_fov",
        "dynamic_range", "dynamic_max", "deadzone_ring", "bone_cycle",
        "aim_ease", "bone_blend", "precision_key", "precision_fov", "close_lock",
        "aim_key2",
        "aim_once", "lock_one", "mouse_blend", "loss_grace", "aim_speed", "aim_time",
        "hide_unfocused", "active_list", "active_corner",
        "trigger_key2", "recoil_return",
        "hit_marker", "hit_marker_style", "hit_marker_size", "hit_marker_time",
        "damage_numbers", "damage_size", "damage_time", "damage_color",
        "session_stats", "session_corner", "down_alert",
        "self_hp_alert", "alert_frame", "alert_pill", "alert_color", "hit_color",
        "feedback_fade", "damage_rise", "feedback_outline", "reset_key",
        "session_clock", "session_opacity", "session_scale",
        "head_dot", "head_dot_size", "health_side", "health_thickness", "max_distance",
        "triggerbot", "trigger_radius", "radar",
        "radar_size", "radar_range", "radar_cone", "radar_square", "radar_dot_size",
        "fov_circle", "trigger_delay_ms",
        "trigger_toggle", "trigger_jitter_ms",
        "hud", "dark", "accent", "box_style", "box_thickness", "box_filled", "ui_mode",
        "crosshair", "crosshair_style", "crosshair_length", "crosshair_gap",
        "crosshair_thickness", "crosshair_dot", "crosshair_outline", "crosshair_breathe",
        "crosshair_edge", "crosshair_shadow", "crosshair_opacity", "crosshair_rgb_speed",
        "crosshair_color",
        "corner_size", "box_fill_alpha", "max_targets", "hide_dead", "fade_distance",
        "distance_unit", "snapline_width", "radar_corner", "radar_bg"
    };
    std::string out;
    if (!j.is_object() || !j.contains("settings") || !j["settings"].is_object()) return out;
    for (const auto& item : j["settings"].items()) {
        bool found = false;
        for (const char* key : known) if (item.key() == key) { found = true; break; }
        if (!found) out += "  " + item.key() + ": unknown key\n";
    }
    return out;
}

void loadSettings(const nlohmann::json& j, std::string* report, std::string* ignored)
{
    // The loader reads a `settings` object. A file that puts a list or a string
    // there leaves every value at its default; the check used to call it clean.
    const auto noteBlockIgnored = [ignored](const nlohmann::json& block) {
        if (!ignored) return;
        *ignored += "  settings: ignored (" + std::string(block.type_name()) + ")\n";
    };
    if (!j.is_object()) { noteBlockIgnored(j); return; }
    if (!j.contains("settings")) return;
    if (!j["settings"].is_object()) { noteBlockIgnored(j["settings"]); return; }
    const auto& s = j["settings"];

    // A hand-edited or older file can hold a number the menu cannot produce:
    // a negative radar size, a zero smooth value, a key code outside 1..255.
    // The overlay used those values raw, so the radar drew off screen and a
    // bad key made the menu impossible to open. Clamp every number to the
    // slider range and say which fields changed when a caller asks.
    char line[128]{};
    const auto note = [report, &line](const char* name, double before, double after) {
        if (!report || before == after) return;
        std::snprintf(line, sizeof(line), "  %s: %g -> %g\n", name, before, after);
        *report += line;
    };
    const auto noteIgnored = [&](const char* name, const char* key, bool used) {
        if (!ignored || used || !s.contains(key)) return;
        char text[160]{};
        std::snprintf(text, sizeof(text), "  %s: ignored (%s)\n", name,
            s[key].type_name());
        *ignored += text;
    };
    const auto loadInt = [&](const char* name, const char* key, std::atomic<int>& slot,
                             int low, int high) {
        bool used = false;
        const int before = jsonInt(s, key, slot.load(), &used);
        noteIgnored(name, key, used);
        const int after = std::clamp(before, low, high);
        slot = after;
        note(name, before, after);
    };
    const auto loadFloat = [&](const char* name, const char* key, std::atomic<float>& slot,
                               float low, float high) {
        bool used = false;
        const float before = jsonFloat(s, key, slot.load(), &used);
        noteIgnored(name, key, used);
        const float after = std::clamp(before, low, high);
        slot = after;
        note(name, before, after);
    };
    const auto loadBool = [&](const char* name, const char* key, std::atomic<bool>& slot) {
        bool used = false;
        const bool value = jsonBool(s, key, slot.load(), &used);
        noteIgnored(name, key, used);
        slot = value;
    };

    loadInt("menu_key", "menu_key", gSet.menuKey, limits::keyMin, limits::keyMax);
    loadInt("aim_key", "aim_key", gSet.aimKey, limits::keyMin, limits::keyMax);
    loadInt("trigger_key", "trigger_key", gSet.triggerKey, limits::keyMin, limits::keyMax);
    loadInt("overlay_key", "overlay_key", gSet.overlayKey, limits::keyMin, limits::keyMax);
    loadInt("panic_key", "panic_key", gSet.panicKey, limits::keyMin, limits::keyMax);
    loadBool("esp_enabled", "esp_enabled", gSet.esp);
    loadBool("box", "box", gSet.box);
    loadBool("health_bar", "health_bar", gSet.healthBar);
    loadBool("distance", "distance", gSet.distance);
    loadBool("snaplines", "snaplines", gSet.snaplines);
    loadBool("team_check", "team_check", gSet.teamCheck);
    loadBool("offscreen", "offscreen", gSet.offscreen);
    loadBool("aimbot", "aimbot", gSet.aimbot);
    loadBool("aim_toggle", "aim_toggle", gSet.aimToggle);
    loadInt("aimbot_method", "aimbot_method", gSet.aimMethod,
        limits::aimMethodMin, limits::aimMethodMax);
    loadInt("aim_priority", "aim_priority", gSet.aimPriority,
        limits::aimPriorityMin, limits::aimPriorityMax);
    loadFloat("aim_fov", "aim_fov", gSet.aimFov, limits::aimFovMin, limits::aimFovMax);
    loadFloat("aim_smooth", "aim_smooth", gSet.aimSmooth,
        limits::aimSmoothMin, limits::aimSmoothMax);
    loadFloat("aim_smooth_y", "aim_smooth_y", gSet.aimSmoothY,
        limits::aimSmoothMin, limits::aimSmoothMax);
    loadFloat("aim_max_step", "aim_max_step", gSet.aimMaxStep,
        limits::aimMaxStepMin, limits::aimMaxStepMax);
    loadFloat("aim_deadzone", "aim_deadzone", gSet.aimDeadzone,
        limits::aimDeadzoneMin, limits::aimDeadzoneMax);
    loadInt("aim_point", "aim_point", gSet.aimPoint,
        limits::aimPointMin, limits::aimPointMax);
    loadInt("aim_sticky_ms", "aim_sticky_ms", gSet.aimStickyMs,
        limits::aimStickyMin, limits::aimStickyMax);
    loadInt("aim_delay_ms", "aim_delay_ms", gSet.aimDelayMs,
        limits::aimDelayMin, limits::aimDelayMax);
    loadInt("snapline_origin", "snapline_origin", gSet.snaplineOrigin,
        limits::snaplineOriginMin, limits::snaplineOriginMax);
    loadInt("aim_offset_y", "aim_offset_y", gSet.aimOffsetY,
        limits::aimOffsetMin, limits::aimOffsetMax);
    loadInt("aim_smooth_var", "aim_smooth_var", gSet.aimSmoothVar,
        limits::aimSmoothVarMin, limits::aimSmoothVarMax);
    loadInt("aim_prediction", "aim_prediction", gSet.aimPrediction,
        limits::aimPredictionMin, limits::aimPredictionMax);
    loadInt("aim_mode", "aim_mode", gSet.aimMode, limits::aimModeMin, limits::aimModeMax);
    loadInt("aim_curve", "aim_curve", gSet.aimCurve, limits::aimCurveMin, limits::aimCurveMax);
    loadFloat("aim_distance", "aim_distance", gSet.aimDistance,
        limits::aimDistanceMin, limits::aimDistanceMax);
    loadInt("esp_color", "esp_color", gSet.espColor, limits::espColorMin, limits::espColorMax);
    loadBool("aim_line", "aim_line", gSet.aimLine);
    loadInt("aim_line_from", "aim_line_from", gSet.aimLineFrom,
        limits::aimLineFromMin, limits::aimLineFromMax);
    loadInt("aim_line_width", "aim_line_width", gSet.aimLineWidth,
        limits::aimLineWidthMin, limits::aimLineWidthMax);
    loadBool("target_marker", "target_marker", gSet.targetMarker);
    loadInt("aim_smooth_mode", "aim_smooth_mode", gSet.aimSmoothMode,
        limits::aimSmoothModeMin, limits::aimSmoothModeMax);
    loadInt("trigger_mode", "trigger_mode", gSet.triggerMode,
        limits::triggerModeMin, limits::triggerModeMax);
    loadBool("trigger_entry", "trigger_entry", gSet.triggerEntry);
    loadInt("box_height", "box_height", gSet.boxHeight,
        limits::boxHeightMin, limits::boxHeightMax);
    loadInt("box_width", "box_width", gSet.boxWidth, limits::boxWidthMin, limits::boxWidthMax);
    loadInt("box_offset_y", "box_offset_y", gSet.boxOffsetY,
        limits::boxOffsetMin, limits::boxOffsetMax);
    loadInt("text_size", "text_size", gSet.textSize, limits::textSizeMin, limits::textSizeMax);
    loadInt("fov_thickness", "fov_thickness", gSet.fovThickness,
        limits::fovThicknessMin, limits::fovThicknessMax);
    loadBool("fov_fill", "fov_fill", gSet.fovFill);
    loadInt("trigger_react_ms", "trigger_react_ms", gSet.triggerReactMs,
        limits::triggerReactMin, limits::triggerReactMax);
    loadInt("trigger_hold_ms", "trigger_hold_ms", gSet.triggerHoldMs,
        limits::triggerHoldMin, limits::triggerHoldMax);
    loadInt("aim_jitter", "aim_jitter", gSet.aimJitter, limits::aimJitterMin, limits::aimJitterMax);
    loadInt("box_rounding", "box_rounding", gSet.boxRounding,
        limits::boxRoundingMin, limits::boxRoundingMax);
    loadBool("text_scale", "text_scale", gSet.textScale);
    loadInt("health_color", "health_color", gSet.healthColor,
        limits::healthColorMin, limits::healthColorMax);
    loadInt("trigger_cooldown_ms", "trigger_cooldown_ms", gSet.triggerCooldownMs,
        limits::triggerCooldownMin, limits::triggerCooldownMax);
    loadInt("trigger_chance", "trigger_chance", gSet.triggerChance,
        limits::triggerChanceMin, limits::triggerChanceMax);
    loadInt("aim_overshoot", "aim_overshoot", gSet.aimOvershoot,
        limits::aimOvershootMin, limits::aimOvershootMax);
    loadInt("aim_stick_pct", "aim_stick_pct", gSet.aimStickPct,
        limits::aimStickMin, limits::aimStickMax);
    loadBool("box_outline", "box_outline", gSet.boxOutline);
    loadBool("text_outline", "text_outline", gSet.textOutline);
    loadInt("aim_axis", "aim_axis", gSet.aimAxis, limits::aimAxisMin, limits::aimAxisMax);
    loadInt("aim_flick", "aim_flick", gSet.aimFlick, limits::aimFlickMin, limits::aimFlickMax);
    loadBool("trigger_still", "trigger_still", gSet.triggerStill);
    loadInt("fov_color", "fov_color", gSet.fovColor, limits::fovColorMin, limits::fovColorMax);
    loadInt("radar_opacity", "radar_opacity", gSet.radarOpacity,
        limits::radarOpacityMin, limits::radarOpacityMax);
    loadInt("aim_switch_ms", "aim_switch_ms", gSet.aimSwitchMs,
        limits::aimSwitchMin, limits::aimSwitchMax);
    loadBool("trigger_ground", "trigger_ground", gSet.triggerGround);
    loadInt("fov_opacity", "fov_opacity", gSet.fovOpacity,
        limits::fovOpacityMin, limits::fovOpacityMax);
    loadInt("aim_lock_pct", "aim_lock_pct", gSet.aimLockPct,
        limits::aimLockMin, limits::aimLockMax);
    loadInt("aim_tremor", "aim_tremor", gSet.aimTremor,
        limits::aimTremorMin, limits::aimTremorMax);
    loadBool("aim_closest", "aim_closest", gSet.aimClosest);
    loadInt("recoil_pull", "recoil_pull", gSet.recoilPull,
        limits::recoilPullMin, limits::recoilPullMax);
    loadBool("radar_trail", "radar_trail", gSet.radarTrail);
    loadInt("low_hp", "low_hp", gSet.lowHp, limits::lowHpMin, limits::lowHpMax);
    loadInt("aim_delay_var", "aim_delay_var", gSet.aimDelayVar,
        limits::aimDelayVarMin, limits::aimDelayVarMax);
    loadInt("aim_hold_ms", "aim_hold_ms", gSet.aimHoldMs,
        limits::aimHoldMin, limits::aimHoldMax);
    loadInt("trigger_hold_var", "trigger_hold_var", gSet.triggerHoldVar,
        limits::triggerHoldVarMin, limits::triggerHoldVarMax);
    loadInt("hud_corner", "hud_corner", gSet.hudCorner,
        limits::hudCornerMin, limits::hudCornerMax);
    loadBool("hud_target", "hud_target", gSet.hudTarget);
    loadBool("hud_speed", "hud_speed", gSet.hudSpeed);
    loadBool("hud_keys", "hud_keys", gSet.hudKeys);
    loadInt("near_alert", "near_alert", gSet.nearAlert,
        limits::nearAlertMin, limits::nearAlertMax);
    loadInt("hud_scale", "hud_scale", gSet.hudScale,
        limits::hudScaleMin, limits::hudScaleMax);
    loadBool("head_ring", "head_ring", gSet.headRing);
    loadInt("block_key", "block_key", gSet.blockKey, limits::blockKeyMin, limits::blockKeyMax);
    loadInt("trigger_burst", "trigger_burst", gSet.triggerBurst,
        limits::triggerBurstMin, limits::triggerBurstMax);
    loadInt("trigger_burst_pause", "trigger_burst_pause", gSet.triggerBurstPause,
        limits::triggerBurstPauseMin, limits::triggerBurstPauseMax);
    loadInt("trigger_magnet", "trigger_magnet", gSet.triggerMagnet,
        limits::triggerMagnetMin, limits::triggerMagnetMax);
    loadBool("trigger_circle", "trigger_circle", gSet.triggerCircle);
    loadInt("aim_offset_x", "aim_offset_x", gSet.aimOffsetX,
        limits::aimOffsetXMin, limits::aimOffsetXMax);
    loadBool("prediction_dot", "prediction_dot", gSet.predictionDot);
    loadBool("aim_random_bone", "aim_random_bone", gSet.aimRandomBone);
    loadBool("team_esp", "team_esp", gSet.teamEsp);
    loadInt("esp_key", "esp_key", gSet.espKey, limits::blockKeyMin, limits::blockKeyMax);
    loadInt("aimbot_key", "aimbot_key", gSet.aimbotKey, limits::blockKeyMin, limits::blockKeyMax);
    loadInt("triggerbot_key", "triggerbot_key", gSet.triggerbotKey,
        limits::blockKeyMin, limits::blockKeyMax);
    loadInt("radar_key", "radar_key", gSet.radarKey, limits::blockKeyMin, limits::blockKeyMax);
    loadInt("crosshair_key", "crosshair_key", gSet.crosshairKey,
        limits::blockKeyMin, limits::blockKeyMax);
    loadBool("aim_360", "aim_360", gSet.aim360);
    loadInt("team_color", "team_color", gSet.teamColor,
        limits::teamColorMin, limits::teamColorMax);
    loadBool("hud_enemies", "hud_enemies", gSet.hudEnemies);
    loadBool("feature_keys_hold", "feature_keys_hold", gSet.featureKeysHold);
    loadBool("watermark", "watermark", gSet.watermark);
    loadBool("watermark_fps", "watermark_fps", gSet.watermarkFps);
    loadBool("watermark_clock", "watermark_clock", gSet.watermarkClock);
    loadInt("watermark_spot", "watermark_spot", gSet.watermarkSpot,
        limits::watermarkSpotMin, limits::watermarkSpotMax);
    loadInt("radar_offset_x", "radar_offset_x", gSet.radarOffsetX,
        limits::radarOffsetXMin, limits::radarOffsetXMax);
    loadInt("radar_offset_y", "radar_offset_y", gSet.radarOffsetY,
        limits::radarOffsetYMin, limits::radarOffsetYMax);
    loadBool("radar_cross", "radar_cross", gSet.radarCross);
    loadInt("arrow_radius", "arrow_radius", gSet.arrowRadius,
        limits::arrowRadiusMin, limits::arrowRadiusMax);
    loadInt("menu_scale", "menu_scale", gSet.menuScale,
        limits::menuScaleMin, limits::menuScaleMax);
    loadInt("overlay_fps", "overlay_fps", gSet.overlayFps,
        limits::overlayFpsMin, limits::overlayFpsMax);
    loadInt("health_style", "health_style", gSet.healthStyle,
        limits::healthStyleMin, limits::healthStyleMax);
    loadInt("distance_side", "distance_side", gSet.distanceSide,
        limits::distanceSideMin, limits::distanceSideMax);
    loadBool("radar_heading", "radar_heading", gSet.radarHeading);
    loadBool("key_list", "key_list", gSet.keyList);
    loadInt("profile_key", "profile_key", gSet.profileKey,
        limits::profileKeyMin, limits::profileKeyMax);
    loadBool("stream_proof", "stream_proof", gSet.streamProof);
    loadBool("menu_hold", "menu_hold", gSet.menuHold);
    loadBool("crosshair_aim_hide", "crosshair_aim_hide", gSet.crosshairAimHide);
    loadBool("radar_health", "radar_health", gSet.radarHealth);
    loadInt("radar_icon", "radar_icon", gSet.radarIcon,
        limits::radarIconMin, limits::radarIconMax);
    loadBool("compass", "compass", gSet.compass);
    loadBool("radar_rings", "radar_rings", gSet.radarRings);
    loadBool("radar_sweep", "radar_sweep", gSet.radarSweep);
    loadBool("target_hud", "target_hud", gSet.targetHud);
    loadBool("radar_auto", "radar_auto", gSet.radarAuto);
    loadBool("radar_range_label", "radar_range_label", gSet.radarRangeLabel);
    loadBool("radar_north_mark", "radar_north_mark", gSet.radarNorthMark);
    loadBool("radar_dot_scale", "radar_dot_scale", gSet.radarDotScale);
    loadInt("target_color", "target_color", gSet.targetColor,
        limits::targetColorMin, limits::targetColorMax);
    loadBool("target_hud_bar", "target_hud_bar", gSet.targetHudBar);
    loadBool("target_hud_locked", "target_hud_locked", gSet.targetHudLocked);
    loadBool("event_log", "event_log", gSet.eventLog);
    loadInt("event_log_corner", "event_log_corner", gSet.eventLogCorner,
        limits::eventLogCornerMin, limits::eventLogCornerMax);
    loadInt("event_log_seconds", "event_log_seconds", gSet.eventLogSeconds,
        limits::eventLogSecondsMin, limits::eventLogSecondsMax);
    loadInt("event_log_opacity", "event_log_opacity", gSet.eventLogOpacity,
        limits::eventLogOpacityMin, limits::eventLogOpacityMax);
    loadBool("radar_last_seen", "radar_last_seen", gSet.radarLastSeen);
    loadBool("death_mark", "death_mark", gSet.deathMark);
    loadInt("mark_seconds", "mark_seconds", gSet.markSeconds,
        limits::markSecondsMin, limits::markSecondsMax);
    loadBool("target_hud_speed", "target_hud_speed", gSet.targetHudSpeed);
    loadBool("hud_fov", "hud_fov", gSet.hudFov);
    loadInt("hud_offset_x", "hud_offset_x", gSet.hudOffsetX,
        limits::hudOffsetXMin, limits::hudOffsetXMax);
    loadInt("hud_offset_y", "hud_offset_y", gSet.hudOffsetY,
        limits::hudOffsetYMin, limits::hudOffsetYMax);
    loadInt("watermark_scale", "watermark_scale", gSet.watermarkScale,
        limits::watermarkScaleMin, limits::watermarkScaleMax);
    loadBool("menu_dim", "menu_dim", gSet.menuDim);
    loadBool("aim_fov_scale", "aim_fov_scale", gSet.aimFovScale);
    loadInt("trigger_distance", "trigger_distance", gSet.triggerDistance,
        limits::triggerDistanceMin, limits::triggerDistanceMax);
    // 1.59.0: fov page and look extras.
    loadInt("fov_offset_x", "fov_offset_x", gSet.fovOffsetX,
        limits::fovOffsetXMin, limits::fovOffsetXMax);
    loadInt("fov_offset_y", "fov_offset_y", gSet.fovOffsetY,
        limits::fovOffsetYMin, limits::fovOffsetYMax);
    loadInt("fov_height", "fov_height", gSet.fovHeight,
        limits::fovHeightMin, limits::fovHeightMax);
    loadInt("aim_edge", "aim_edge", gSet.aimEdge,
        limits::aimEdgeMin, limits::aimEdgeMax);
    loadInt("aim_line_color", "aim_line_color", gSet.aimLineColor,
        limits::aimLineColorMin, limits::aimLineColorMax);
    loadInt("aim_line_opacity", "aim_line_opacity", gSet.aimLineOpacity,
        limits::aimLineOpacityMin, limits::aimLineOpacityMax);
    loadBool("aim_line_dot", "aim_line_dot", gSet.aimLineDot);
    loadInt("marker_size", "marker_size", gSet.markerSize,
        limits::markerSizeMin, limits::markerSizeMax);
    loadInt("marker_thickness", "marker_thickness", gSet.markerThickness,
        limits::markerThicknessMin, limits::markerThicknessMax);
    loadInt("arrow_scale", "arrow_scale", gSet.arrowScale,
        limits::arrowScaleMin, limits::arrowScaleMax);
    loadBool("arrow_filled", "arrow_filled", gSet.arrowFilled);
    loadBool("radar_self", "radar_self", gSet.radarSelf);
    loadInt("menu_opacity", "menu_opacity", gSet.menuOpacity,
        limits::menuOpacityMin, limits::menuOpacityMax);
    // 1.60.0: trail page.
    loadBool("esp_trail", "esp_trail", gSet.espTrail);
    loadInt("trail_dots", "trail_dots", gSet.trailDots,
        limits::trailDotsMin, limits::trailDotsMax);
    loadFloat("trail_time", "trail_time", gSet.trailTime,
        limits::trailTimeMin, limits::trailTimeMax);
    loadInt("trail_width", "trail_width", gSet.trailWidth,
        limits::trailWidthMin, limits::trailWidthMax);
    loadBool("move_arrow", "move_arrow", gSet.moveArrow);
    loadInt("move_arrow_len", "move_arrow_len", gSet.moveArrowLen,
        limits::moveArrowLenMin, limits::moveArrowLenMax);
    loadInt("move_arrow_color", "move_arrow_color", gSet.moveArrowColor,
        limits::moveArrowColorMin, limits::moveArrowColorMax);
    loadBool("move_arrow_move", "move_arrow_move", gSet.moveArrowMove);
    loadInt("radar_color", "radar_color", gSet.radarColor,
        limits::radarColorMin, limits::radarColorMax);
    loadBool("radar_frame", "radar_frame", gSet.radarFrame);
    // 1.61.0: feel page.
    loadInt("aim_strength", "aim_strength", gSet.aimStrength,
        limits::aimStrengthMin, limits::aimStrengthMax);
    loadInt("aim_vertical", "aim_vertical", gSet.aimVertical,
        limits::aimVerticalMin, limits::aimVerticalMax);
    loadInt("aim_edge_curve", "aim_edge_curve", gSet.aimEdgeCurve,
        limits::aimEdgeCurveMin, limits::aimEdgeCurveMax);
    loadBool("aim_spring", "aim_spring", gSet.aimSpring);
    loadInt("aim_settle", "aim_settle", gSet.aimSettle,
        limits::aimSettleMin, limits::aimSettleMax);
    loadInt("aim_damping", "aim_damping", gSet.aimDamping,
        limits::aimDampingMin, limits::aimDampingMax);
    loadInt("trigger_target", "trigger_target", gSet.triggerTarget,
        limits::triggerTargetMin, limits::triggerTargetMax);
    loadInt("trigger_slack", "trigger_slack", gSet.triggerSlack,
        limits::triggerSlackMin, limits::triggerSlackMax);
    loadInt("trigger_react_var", "trigger_react_var", gSet.triggerReactVar,
        limits::triggerReactVarMin, limits::triggerReactVarMax);
    // 1.62.0: colors page.
    loadInt("box_color", "box_color", gSet.boxColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("snapline_color", "snapline_color", gSet.snaplineColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("text_color", "text_color", gSet.textColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("head_color", "head_color", gSet.headColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("radar_dot_color", "radar_dot_color", gSet.radarDotColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("offscreen_color", "offscreen_color", gSet.offscreenColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("trail_color", "trail_color", gSet.trailColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("compass_color", "compass_color", gSet.compassColor,
        limits::elementColorMin, limits::elementColorMax);
    loadInt("rgb_speed", "rgb_speed", gSet.rgbSpeed,
        limits::rgbSpeedMin, limits::rgbSpeedMax);
    loadBool("trigger_mark", "trigger_mark", gSet.triggerMark);
    // 1.63.0: filters page.
    loadBool("focus_downed", "focus_downed", gSet.focusDowned);
    loadInt("min_distance", "min_distance", gSet.minDistance,
        limits::minDistanceMin, limits::minDistanceMax);
    loadInt("health_filter", "health_filter", gSet.healthFilter,
        limits::healthFilterMin, limits::healthFilterMax);
    loadInt("filter_health", "filter_health", gSet.filterHealth,
        limits::filterHealthMin, limits::filterHealthMax);
    loadBool("dynamic_fov", "dynamic_fov", gSet.dynamicFov);
    loadInt("dynamic_range", "dynamic_range", gSet.dynamicRange,
        limits::dynamicRangeMin, limits::dynamicRangeMax);
    loadInt("dynamic_max", "dynamic_max", gSet.dynamicMax,
        limits::dynamicMaxMin, limits::dynamicMaxMax);
    loadBool("deadzone_ring", "deadzone_ring", gSet.deadzoneRing);
    loadInt("bone_cycle", "bone_cycle", gSet.boneCycle,
        limits::boneCycleMin, limits::boneCycleMax);
    // 1.64.0: human page.
    loadInt("aim_ease", "aim_ease", gSet.aimEase, limits::aimEaseMin, limits::aimEaseMax);
    loadInt("bone_blend", "bone_blend", gSet.boneBlend,
        limits::boneBlendMin, limits::boneBlendMax);
    loadInt("precision_key", "precision_key", gSet.precisionKey,
        limits::blockKeyMin, limits::blockKeyMax);
    loadInt("precision_fov", "precision_fov", gSet.precisionFov,
        limits::precisionFovMin, limits::precisionFovMax);
    loadInt("close_lock", "close_lock", gSet.closeLock,
        limits::closeLockMin, limits::closeLockMax);
    loadInt("aim_key2", "aim_key2", gSet.aimKey2, limits::blockKeyMin, limits::blockKeyMax);
    // 1.65.0: lock page.
    loadBool("aim_once", "aim_once", gSet.aimOnce);
    loadBool("lock_one", "lock_one", gSet.lockOne);
    loadBool("mouse_blend", "mouse_blend", gSet.mouseBlend);
    loadInt("loss_grace", "loss_grace", gSet.lossGrace,
        limits::lossGraceMin, limits::lossGraceMax);
    loadInt("aim_speed", "aim_speed", gSet.aimSpeed,
        limits::aimSpeedMin, limits::aimSpeedMax);
    loadInt("aim_time", "aim_time", gSet.aimTime,
        limits::aimTimeMin, limits::aimTimeMax);
    loadBool("hide_unfocused", "hide_unfocused", gSet.hideUnfocused);
    loadBool("active_list", "active_list", gSet.activeList);
    loadInt("active_corner", "active_corner", gSet.activeCorner,
        limits::activeCornerMin, limits::activeCornerMax);
    // 1.66.0: trigger key 2 and recoil return.
    loadInt("trigger_key2", "trigger_key2", gSet.triggerKey2,
        limits::blockKeyMin, limits::blockKeyMax);
    loadInt("recoil_return", "recoil_return", gSet.recoilReturn,
        limits::recoilReturnMin, limits::recoilReturnMax);
    // 1.67.0: feedback page.
    loadBool("hit_marker", "hit_marker", gSet.hitMarker);
    loadInt("hit_marker_style", "hit_marker_style", gSet.hitMarkerStyle,
        limits::hitMarkerStyleMin, limits::hitMarkerStyleMax);
    loadInt("hit_marker_size", "hit_marker_size", gSet.hitMarkerSize,
        limits::hitMarkerSizeMin, limits::hitMarkerSizeMax);
    loadInt("hit_marker_time", "hit_marker_time", gSet.hitMarkerTime,
        limits::hitMarkerTimeMin, limits::hitMarkerTimeMax);
    loadBool("damage_numbers", "damage_numbers", gSet.damageNumbers);
    loadInt("damage_size", "damage_size", gSet.damageSize,
        limits::damageSizeMin, limits::damageSizeMax);
    loadInt("damage_time", "damage_time", gSet.damageTime,
        limits::damageTimeMin, limits::damageTimeMax);
    loadInt("damage_color", "damage_color", gSet.damageColor,
        limits::damageColorMin, limits::damageColorMax);
    loadBool("session_stats", "session_stats", gSet.sessionStats);
    loadInt("session_corner", "session_corner", gSet.sessionCorner,
        limits::sessionCornerMin, limits::sessionCornerMax);
    loadBool("down_alert", "down_alert", gSet.downAlert);
    // 1.68.0: alerts page.
    loadInt("self_hp_alert", "self_hp_alert", gSet.selfHpAlert,
        limits::selfHpAlertMin, limits::selfHpAlertMax);
    loadBool("alert_frame", "alert_frame", gSet.alertFrame);
    loadBool("alert_pill", "alert_pill", gSet.alertPill);
    loadInt("alert_color", "alert_color", gSet.alertColor,
        limits::alertColorMin, limits::alertColorMax);
    loadInt("hit_color", "hit_color", gSet.hitColor,
        limits::hitColorMin, limits::hitColorMax);
    loadInt("feedback_fade", "feedback_fade", gSet.feedbackFade,
        limits::feedbackFadeMin, limits::feedbackFadeMax);
    loadInt("damage_rise", "damage_rise", gSet.damageRise,
        limits::damageRiseMin, limits::damageRiseMax);
    loadBool("feedback_outline", "feedback_outline", gSet.feedbackOutline);
    loadInt("reset_key", "reset_key", gSet.resetKey,
        limits::blockKeyMin, limits::blockKeyMax);
    loadBool("session_clock", "session_clock", gSet.sessionClock);
    loadInt("session_opacity", "session_opacity", gSet.sessionOpacity,
        limits::sessionOpacityMin, limits::sessionOpacityMax);
    loadInt("session_scale", "session_scale", gSet.sessionScale,
        limits::sessionScaleMin, limits::sessionScaleMax);
    loadBool("head_dot", "head_dot", gSet.headDot);
    loadInt("head_dot_size", "head_dot_size", gSet.headDotSize,
        limits::headDotSizeMin, limits::headDotSizeMax);
    loadInt("health_side", "health_side", gSet.healthSide,
        limits::healthSideMin, limits::healthSideMax);
    loadInt("health_thickness", "health_thickness", gSet.healthThickness,
        limits::healthThicknessMin, limits::healthThicknessMax);
    loadBool("health_text", "health_text", gSet.healthText);
    loadBool("fov_only_aim", "fov_only_aim", gSet.fovOnlyAim);
    loadBool("radar_north", "radar_north", gSet.radarNorth);
    loadBool("radar_mates", "radar_mates", gSet.radarMates);
    loadInt("box_style", "box_style", gSet.boxStyle,
        limits::boxStyleMin, limits::boxStyleMax);
    loadInt("box_thickness", "box_thickness", gSet.boxThickness,
        limits::boxThicknessMin, limits::boxThicknessMax);
    loadBool("box_filled", "box_filled", gSet.boxFilled);
    loadInt("corner_size", "corner_size", gSet.cornerSize,
        limits::cornerSizeMin, limits::cornerSizeMax);
    loadInt("box_fill_alpha", "box_fill_alpha", gSet.boxFillAlpha,
        limits::boxFillAlphaMin, limits::boxFillAlphaMax);
    loadInt("max_targets", "max_targets", gSet.maxTargets,
        limits::maxTargetsMin, limits::maxTargetsMax);
    loadBool("hide_dead", "hide_dead", gSet.hideDead);
    loadBool("fade_distance", "fade_distance", gSet.fadeDistance);
    loadInt("distance_unit", "distance_unit", gSet.distanceUnit,
        limits::distanceUnitMin, limits::distanceUnitMax);
    loadInt("snapline_width", "snapline_width", gSet.snaplineWidth,
        limits::snaplineWidthMin, limits::snaplineWidthMax);
    loadFloat("max_distance", "max_distance", gSet.maxDistance,
        limits::maxDistanceMin, limits::maxDistanceMax);
    loadBool("triggerbot", "triggerbot", gSet.triggerbot);
    loadFloat("trigger_radius", "trigger_radius", gSet.triggerRadius,
        limits::triggerRadiusMin, limits::triggerRadiusMax);
    loadBool("radar", "radar", gSet.radar);
    loadFloat("radar_size", "radar_size", gSet.radarSize,
        limits::radarSizeMin, limits::radarSizeMax);
    loadFloat("radar_range", "radar_range", gSet.radarRange,
        limits::radarRangeMin, limits::radarRangeMax);
    loadBool("radar_cone", "radar_cone", gSet.radarCone);
    loadBool("radar_square", "radar_square", gSet.radarSquare);
    loadInt("radar_dot_size", "radar_dot_size", gSet.radarDotSize,
        limits::radarDotSizeMin, limits::radarDotSizeMax);
    loadInt("radar_corner", "radar_corner", gSet.radarCorner,
        limits::radarCornerMin, limits::radarCornerMax);
    loadBool("radar_bg", "radar_bg", gSet.radarBg);
    loadBool("fov_circle", "fov_circle", gSet.fovCircle);
    loadInt("trigger_delay_ms", "trigger_delay_ms", gSet.triggerDelay,
        limits::triggerDelayMin, limits::triggerDelayMax);
    loadBool("trigger_toggle", "trigger_toggle", gSet.triggerToggle);
    loadInt("trigger_jitter_ms", "trigger_jitter_ms", gSet.triggerJitterMs,
        limits::triggerJitterMin, limits::triggerJitterMax);
    loadBool("hud", "hud", gSet.hud);
    loadBool("dark", "dark", gSet.dark);
    loadInt("accent", "accent", gSet.accent, limits::accentMin, limits::accentMax);
    loadInt("ui_mode", "ui_mode", gSet.uiMode, limits::uiModeMin, limits::uiModeMax);
    loadBool("crosshair", "crosshair", gSet.crosshair);
    loadInt("crosshair_style", "crosshair_style", gSet.crosshairStyle,
        limits::crosshairStyleMin, limits::crosshairStyleMax);
    loadFloat("crosshair_length", "crosshair_length", gSet.crosshairLength,
        limits::crosshairLengthMin, limits::crosshairLengthMax);
    loadFloat("crosshair_gap", "crosshair_gap", gSet.crosshairGap,
        limits::crosshairGapMin, limits::crosshairGapMax);
    loadFloat("crosshair_thickness", "crosshair_thickness", gSet.crosshairThickness,
        limits::crosshairThicknessMin, limits::crosshairThicknessMax);
    loadBool("crosshair_dot", "crosshair_dot", gSet.crosshairDot);
    loadBool("crosshair_outline", "crosshair_outline", gSet.crosshairOutline);
    loadBool("crosshair_breathe", "crosshair_breathe", gSet.crosshairBreathe);
    loadInt("crosshair_edge", "crosshair_edge", gSet.crosshairEdge,
        limits::crosshairEdgeMin, limits::crosshairEdgeMax);
    loadBool("crosshair_shadow", "crosshair_shadow", gSet.crosshairShadow);
    loadFloat("crosshair_opacity", "crosshair_opacity", gSet.crosshairOpacity,
        limits::crosshairOpacityMin, limits::crosshairOpacityMax);
    loadInt("crosshair_rgb_speed", "crosshair_rgb_speed", gSet.crosshairRgbSpeed,
        limits::crosshairRgbSpeedMin, limits::crosshairRgbSpeedMax);
    loadInt("crosshair_color", "crosshair_color", gSet.crosshairColor,
        limits::crosshairColorMin, limits::crosshairColorMax);
}

bool saveSettings(const std::string& path)
{
    // Settings live beside offsets.json, not inside it: extracting a release
    // over the folder must not take the user's keys and sliders with it. A
    // missing file is the first save, not an error.
    nlohmann::json j = nlohmann::json::object();
    bool broken = false;
    {
        std::ifstream in(path);
        if (in) {
            try {
                nlohmann::json parsed;
                in >> parsed;
                if (parsed.is_object()) j = std::move(parsed);
                else broken = true;
            } catch (const std::exception&) {
                broken = true;
            }
        }
    }
    if (broken) {
        // A corrupt file used to make every later save return false, so the
        // sliders never persisted again. Keep the bytes for inspection and
        // write a fresh document over the broken name.
        std::error_code ignored;
        std::filesystem::rename(path, path + ".invalid", ignored);
    }

    j["settings"] = settingsMap();

    return writeFileAtomic(path, j.dump(2));
}

namespace {

// 1.51.0: one import path for a file and for clipboard text. Both read the
// same document shape and report the same clamp and skip counts.
bool applySettingsDoc(const nlohmann::json& doc, const char* okWord, const char* failWord,
    std::string& status)
{
    if (!doc.is_object() || !doc.contains("settings") || !doc["settings"].is_object()) {
        status = std::string(failWord) + ": no settings block";
        return false;
    }
    std::string report;
    std::string ignored;
    loadSettings(doc, &report, &ignored);
    const std::string unknown = unknownSettingKeys(doc);
    const auto lines = [](const std::string& text) {
        int count = 0;
        for (char c : text) if (c == '\n') ++count;
        return count;
    };
    const int clamped = lines(report);
    const int skipped = lines(ignored) + lines(unknown);
    status = okWord;
    if (clamped > 0) status += ", " + std::to_string(clamped) + " clamped";
    if (skipped > 0) status += ", " + std::to_string(skipped) + " skipped";
    return true;
}

} // namespace

bool exportSettingsText(std::string& out, std::string& status)
{
    nlohmann::json doc = nlohmann::json::object();
    doc["app"] = "combat-wraith";
    doc["settings"] = settingsMap();
    out = doc.dump(2);
    status = "copied config";
    return true;
}

bool importSettingsText(const std::string& text, std::string& status)
{
    if (text.empty()) {
        status = "paste failed: clipboard is empty";
        return false;
    }
    nlohmann::json doc;
    try {
        doc = nlohmann::json::parse(text);
    } catch (const std::exception&) {
        status = "paste failed: not valid JSON";
        return false;
    }
    return applySettingsDoc(doc, "pasted config", "paste failed", status);
}

bool exportSettingsToFile(const std::string& path, std::string& status)
{
    std::string text;
    if (!exportSettingsText(text, status)) return false;
    if (!writeFileAtomic(path, text)) {
        status = "export failed: cannot write file";
        return false;
    }
    status = "exported config";
    return true;
}

bool importSettingsFromFile(const std::string& path, std::string& status)
{
    std::ifstream in(path);
    if (!in) {
        status = "import failed: no settings file";
        return false;
    }
    nlohmann::json doc;
    try {
        in >> doc;
    } catch (const std::exception&) {
        status = "import failed: not valid JSON";
        return false;
    }
    return applySettingsDoc(doc, "imported", "import failed", status);
}

// 1.52.0: read settings.json again while the app runs. A hand edit or a file
// copied over the folder lands without a restart, and the same clamp report
// names any value the loader had to fix.
bool reloadSettingsFromFile(const std::string& path, std::string& status)
{
    std::ifstream in(path);
    if (!in) {
        status = "reload failed: no settings file";
        return false;
    }
    nlohmann::json doc;
    try {
        in >> doc;
    } catch (const std::exception&) {
        status = "reload failed: not valid JSON";
        return false;
    }
    return applySettingsDoc(doc, "config reloaded", "reload failed", status);
}

std::string keyConflictReport(int menuKey, int aimKey, int triggerKey, int overlayKey,
    int panicKey, int blockKey, int espKey, int aimbotKey, int triggerbotKey, int radarKey,
    int crosshairKey, int profileKey, int aimKey2, int precisionKey, int triggerKey2,
    int resetKey)
{
    // 1.50.0: every key pair is checked from one table, so the five feature
    // keys are covered against the six core keys and against each other.
    // 1.53.0: the profile key joins the same table.
    // 1.68.0: the reset stats key joins the same table.
    struct NamedKey {
        const char* name;
        int key;
    };
    const NamedKey keys[] = {
        { "menu_key", menuKey }, { "aim_key", aimKey }, { "trigger_key", triggerKey },
        { "overlay_key", overlayKey }, { "panic_key", panicKey }, { "block_key", blockKey },
        { "esp_key", espKey }, { "aimbot_key", aimbotKey }, { "triggerbot_key", triggerbotKey },
        { "radar_key", radarKey }, { "crosshair_key", crosshairKey },
        { "profile_key", profileKey }, { "aim_key2", aimKey2 },
        { "precision_key", precisionKey }, { "trigger_key2", triggerKey2 },
        { "reset_key", resetKey },
    };
    std::string out;
    char line[128]{};
    const int count = static_cast<int>(sizeof(keys) / sizeof(keys[0]));
    for (int i = 0; i < count; ++i) {
        if (keys[i].key <= 0) continue;
        for (int j = i + 1; j < count; ++j) {
            if (keys[j].key != keys[i].key) continue;
            std::snprintf(line, sizeof(line), "  %s and %s share 0x%02X\n",
                keys[i].name, keys[j].name, keys[i].key);
            out += line;
        }
    }
    return out;
}

// ---- presets ---------------------------------------------------------------

// Three starting points, not magic: each one only moves the sliders that exist
// today. "Legit" keeps the aim slow and the ESP lean, "rage" spends everything.
void applyPreset(int preset)
{
    gSet.esp = true;
    gSet.box = true;
    gSet.teamCheck = preset != 2;

    switch (preset) {
    case 0: // legit
        gSet.aimbot = true;
        gSet.aimMethod = 0;
        gSet.aimFov = 90.f;
        gSet.aimSmooth = 14.f;
        gSet.fovCircle = false;
        gSet.triggerbot = false;
        gSet.triggerDelay = 200;
        gSet.triggerRadius = 2.5f;
        gSet.healthBar = false;
        gSet.distance = true;
        gSet.snaplines = false;
        gSet.maxDistance = 250.f;
        gSet.radar = true;
        gSet.radarRange = 60.f;
        gSet.radarCone = true;
        break;
    case 1: // semi-rage
        gSet.aimbot = true;
        gSet.aimMethod = 0;
        gSet.aimFov = 200.f;
        gSet.aimSmooth = 6.f;
        gSet.fovCircle = true;
        gSet.triggerbot = true;
        gSet.triggerDelay = 80;
        gSet.triggerRadius = 4.f;
        gSet.healthBar = true;
        gSet.distance = true;
        gSet.snaplines = false;
        gSet.maxDistance = 400.f;
        gSet.radar = true;
        gSet.radarRange = 120.f;
        gSet.radarCone = true;
        break;
    default: // rage
        gSet.aimbot = true;
        gSet.aimMethod = 0;
        gSet.aimFov = 420.f;
        gSet.aimSmooth = 1.5f;
        gSet.fovCircle = true;
        gSet.triggerbot = true;
        gSet.triggerDelay = 0;
        gSet.triggerRadius = 8.f;
        gSet.healthBar = true;
        gSet.distance = true;
        gSet.snaplines = true;
        gSet.maxDistance = 1000.f;
        gSet.radar = true;
        gSet.radarRange = 200.f;
        gSet.radarCone = true;
        break;
    }

    // Both axes share the preset's smoothing; the menu lets them diverge later.
    gSet.aimSmoothY = gSet.aimSmooth.load();
    // 1.35.0: the tuning rows start at their defaults on every preset.
    gSet.aimPoint = 0;
    gSet.aimStickyMs = 0;
    gSet.aimDelayMs = 0;
    gSet.snaplineOrigin = 0;
    gSet.healthText = false;
    gSet.fovOnlyAim = false;
    gSet.radarNorth = false;
    gSet.aimOffsetY = 0;
    gSet.aimSmoothVar = 0;
    gSet.aimPrediction = 0;
    gSet.headDot = false;
    gSet.headDotSize = 4;
    gSet.healthSide = 0;
    gSet.healthThickness = 3;
    gSet.triggerToggle = false;
    gSet.triggerJitterMs = 0;
    gSet.boxThickness = 2;
    gSet.radarMates = false;
    gSet.radarSquare = false;
    gSet.radarDotSize = 3;
    // 1.40.0: the new esp and radar rows also start at their defaults.
    gSet.cornerSize = 28;
    gSet.boxFillAlpha = 11;
    gSet.maxTargets = 0;
    gSet.hideDead = false;
    gSet.fadeDistance = false;
    gSet.distanceUnit = 0;
    gSet.snaplineWidth = 1;
    gSet.radarCorner = 0;
    gSet.radarBg = true;
    // 1.41.0: the new aim and colour rows also start at their defaults.
    gSet.aimCurve = 0;
    gSet.aimDistance = 0.f;
    gSet.espColor = 0;
    // 1.42.0: the extras rows also start at their defaults.
    gSet.aimLine = false;
    gSet.aimLineFrom = 1;
    gSet.aimLineWidth = 1;
    gSet.targetMarker = false;
    gSet.aimSmoothMode = 0;
    gSet.triggerMode = 0;
    gSet.triggerEntry = false;
    gSet.boxHeight = 100;
    gSet.boxWidth = 100;
    gSet.boxOffsetY = 0;
    gSet.textSize = 17;
    gSet.fovThickness = 1;
    gSet.fovFill = false;
    // 1.43.0: the new trigger, aim and overlay rows also start at defaults.
    gSet.triggerReactMs = 0;
    gSet.triggerHoldMs = 0;
    gSet.aimJitter = 0;
    gSet.boxRounding = 0;
    gSet.textScale = false;
    gSet.healthColor = 0;
    // 1.44.0: the new trigger, aim and overlay rows also start at defaults.
    gSet.triggerCooldownMs = 0;
    gSet.triggerChance = 100;
    gSet.aimOvershoot = 0;
    gSet.aimStickPct = 100;
    gSet.boxOutline = true;
    gSet.textOutline = false;
    gSet.aimAxis = 0;
    gSet.aimFlick = 0;
    gSet.triggerStill = false;
    gSet.fovColor = 0;
    gSet.radarOpacity = 100;
    gSet.aimSwitchMs = 0;
    gSet.triggerGround = false;
    gSet.fovOpacity = 100;
    // 1.47.0: the new aim, recoil, radar and health rows start at defaults.
    gSet.aimLockPct = 100;
    gSet.aimTremor = 0;
    gSet.aimClosest = false;
    gSet.recoilPull = 0;
    gSet.radarTrail = false;
    gSet.lowHp = 0;
    // 1.48.0: the new timing, HUD and head rows start at defaults too.
    gSet.aimDelayVar = 0;
    gSet.aimHoldMs = 0;
    gSet.triggerHoldVar = 0;
    gSet.hudCorner = 0;
    gSet.hudTarget = true;
    gSet.hudSpeed = false;
    gSet.hudKeys = false;
    gSet.nearAlert = 0;
    gSet.hudScale = 100;
    gSet.headRing = false;
    // 1.49.0: the new trigger, aim and team rows start at defaults too.
    gSet.blockKey = 0;
    gSet.triggerBurst = 1;
    gSet.triggerBurstPause = 0;
    gSet.triggerMagnet = 0;
    gSet.triggerCircle = false;
    gSet.aimOffsetX = 0;
    gSet.predictionDot = false;
    gSet.aimRandomBone = false;
    gSet.teamEsp = false;
    // 1.50.0: the feature keys, aim 360, team colour and HUD enemies start at
    // defaults too.
    gSet.espKey = 0;
    gSet.aimbotKey = 0;
    gSet.triggerbotKey = 0;
    gSet.radarKey = 0;
    gSet.crosshairKey = 0;
    gSet.aim360 = false;
    gSet.teamColor = 0;
    gSet.hudEnemies = false;

    // A preset is just a batch of ordinary settings, so saving here is enough for
    // the next launch to come back on the same profile.
    saveSettings(exeDir() + "settings.json");
}

const char* presetName(int preset)
{
    switch (preset) {
    case 0: return "legit";
    case 1: return "semi-rage";
    case 2: return "rage";
    default: return "custom";
    }
}

int detectPreset()
{
    // Not "near": windef.h leaves that as an empty macro.
    const auto closeTo = [](float a, float b) { return std::fabs(a - b) < 0.01f; };

    if (!gSet.esp.load() || !gSet.box.load() || !gSet.aimbot.load()) return -1;
    // Every preset turns the radar on with its cone and uses aim method 0. The
    // scan ignored these, so a file with the radar off still matched "legit"
    // and the check claimed a preset was applied.
    if (!gSet.radar.load() || !gSet.radarCone.load() || gSet.aimMethod.load() != 0)
        return -1;

    const float fov = gSet.aimFov.load();
    const float smooth = gSet.aimSmooth.load();
    const float radius = gSet.triggerRadius.load();
    const int delay = gSet.triggerDelay.load();
    const bool trigger = gSet.triggerbot.load();
    const bool health = gSet.healthBar.load();
    const bool snaplines = gSet.snaplines.load();
    const float distance = gSet.maxDistance.load();
    const float radarRange = gSet.radarRange.load();

    const float smoothY = gSet.aimSmoothY.load();
    if (!closeTo(smoothY, smooth)) return -1;

    if (!trigger && closeTo(fov, 90.f) && closeTo(smooth, 14.f) && delay == 200 && closeTo(radius, 2.5f)
        && !health && !snaplines && gSet.distance.load() && closeTo(distance, 250.f)
        && closeTo(radarRange, 60.f) && gSet.teamCheck.load())
        return 0;

    if (trigger && closeTo(fov, 200.f) && closeTo(smooth, 6.f) && delay == 80 && closeTo(radius, 4.f)
        && health && !snaplines && gSet.distance.load() && closeTo(distance, 400.f)
        && closeTo(radarRange, 120.f) && gSet.teamCheck.load() && gSet.fovCircle.load())
        return 1;

    if (trigger && closeTo(fov, 420.f) && closeTo(smooth, 1.5f) && delay == 0 && closeTo(radius, 8.f)
        && health && snaplines && gSet.distance.load() && closeTo(distance, 1000.f)
        && closeTo(radarRange, 200.f) && !gSet.teamCheck.load() && gSet.fovCircle.load())
        return 2;

    return -1;
}

std::string presetCustomReason()
{
    if (detectPreset() >= 0) return {};
    if (!gSet.radar.load()) return "the radar is off";
    if (!gSet.radarCone.load()) return "the radar cone is off";
    if (std::fabs(gSet.aimSmoothY.load() - gSet.aimSmooth.load()) > 0.01f)
        return "the vertical smoothing is off the preset";
    return {};
}

// 1.38.0: reset every setting to its default. The simple / advanced view mode
// stays, so the menu does not jump away from the page the button sits on.
void resetSettings()
{
    gSet.menuKey = key::insert;
    gSet.aimKey = key::mouseRight;
    gSet.triggerKey = key::mouse5;
    gSet.overlayKey = key::f8;
    gSet.panicKey = key::end;
    gSet.esp = true;
    gSet.box = true;
    gSet.healthBar = true;
    gSet.distance = true;
    gSet.snaplines = false;
    gSet.teamCheck = true;
    gSet.aimbot = false;
    gSet.triggerbot = false;
    gSet.aimMethod = 0;
    gSet.aimPriority = 0;
    gSet.offscreen = false;
    gSet.aimToggle = false;
    gSet.aimFov = 140.f;
    gSet.aimSmooth = 8.f;
    gSet.aimSmoothY = 8.f;
    gSet.aimMaxStep = 0.f;
    gSet.aimDeadzone = 0.f;
    gSet.aimPoint = 0;
    gSet.aimStickyMs = 0;
    gSet.aimDelayMs = 0;
    gSet.snaplineOrigin = 0;
    gSet.aimOffsetY = 0;
    gSet.aimSmoothVar = 0;
    gSet.aimPrediction = 0;
    gSet.headDot = false;
    gSet.headDotSize = 4;
    gSet.healthSide = 0;
    gSet.healthThickness = 3;
    gSet.healthText = false;
    gSet.fovOnlyAim = false;
    gSet.radarNorth = false;
    gSet.radarMates = false;
    gSet.radarSquare = false;
    gSet.radarDotSize = 3;
    gSet.boxStyle = 0;
    gSet.boxThickness = 2;
    gSet.boxFilled = false;
    gSet.cornerSize = 28;
    gSet.boxFillAlpha = 11;
    gSet.maxTargets = 0;
    gSet.hideDead = false;
    gSet.fadeDistance = false;
    gSet.distanceUnit = 0;
    gSet.snaplineWidth = 1;
    gSet.radarCorner = 0;
    gSet.radarBg = true;
    gSet.aimMode = 0;
    gSet.aimCurve = 0;
    gSet.aimDistance = 0.f;
    gSet.espColor = 0;
    gSet.aimLine = false;
    gSet.aimLineFrom = 1;
    gSet.aimLineWidth = 1;
    gSet.targetMarker = false;
    gSet.aimSmoothMode = 0;
    gSet.triggerMode = 0;
    gSet.triggerEntry = false;
    gSet.boxHeight = 100;
    gSet.boxWidth = 100;
    gSet.boxOffsetY = 0;
    gSet.textSize = 17;
    gSet.fovThickness = 1;
    gSet.fovFill = false;
    gSet.triggerReactMs = 0;
    gSet.triggerHoldMs = 0;
    gSet.aimJitter = 0;
    gSet.boxRounding = 0;
    gSet.textScale = false;
    gSet.healthColor = 0;
    gSet.triggerCooldownMs = 0;
    gSet.triggerChance = 100;
    gSet.aimOvershoot = 0;
    gSet.aimStickPct = 100;
    gSet.boxOutline = true;
    gSet.textOutline = false;
    gSet.aimAxis = 0;
    gSet.aimFlick = 0;
    gSet.triggerStill = false;
    gSet.fovColor = 0;
    gSet.radarOpacity = 100;
    gSet.aimSwitchMs = 0;
    gSet.triggerGround = false;
    gSet.fovOpacity = 100;
    gSet.aimLockPct = 100;
    gSet.aimTremor = 0;
    gSet.aimClosest = false;
    gSet.recoilPull = 0;
    gSet.radarTrail = false;
    gSet.lowHp = 0;
    gSet.aimDelayVar = 0;
    gSet.aimHoldMs = 0;
    gSet.triggerHoldVar = 0;
    gSet.hudCorner = 0;
    gSet.hudTarget = true;
    gSet.hudSpeed = false;
    gSet.hudKeys = false;
    gSet.nearAlert = 0;
    gSet.hudScale = 100;
    gSet.headRing = false;
    // 1.49.0: the new trigger, aim and team rows start at defaults too.
    gSet.blockKey = 0;
    gSet.triggerBurst = 1;
    gSet.triggerBurstPause = 0;
    gSet.triggerMagnet = 0;
    gSet.triggerCircle = false;
    gSet.aimOffsetX = 0;
    gSet.predictionDot = false;
    gSet.aimRandomBone = false;
    gSet.teamEsp = false;
    // 1.50.0: the feature keys, aim 360, team colour and HUD enemies start at
    // defaults too.
    gSet.espKey = 0;
    gSet.aimbotKey = 0;
    gSet.triggerbotKey = 0;
    gSet.radarKey = 0;
    gSet.crosshairKey = 0;
    gSet.aim360 = false;
    gSet.teamColor = 0;
    gSet.hudEnemies = false;
    // 1.51.0: feature keys start in toggle mode.
    gSet.featureKeysHold = false;
    // 1.52.0: the layout page starts with the watermark off, the radar in its
    // corner, the arrows on the screen edge, a 100 % menu and 60 fps.
    gSet.watermark = false;
    gSet.watermarkFps = true;
    gSet.watermarkClock = true;
    gSet.watermarkSpot = 0;
    gSet.radarOffsetX = 0;
    gSet.radarOffsetY = 0;
    gSet.radarCross = false;
    gSet.arrowRadius = 0;
    gSet.menuScale = 100;
    gSet.overlayFps = 60;
    // 1.53.0: number health text, distance below the box, no radar heading,
    // no key list panel and no profile key.
    gSet.healthStyle = 0;
    gSet.distanceSide = 0;
    gSet.radarHeading = false;
    gSet.keyList = false;
    gSet.profileKey = 0;
    // 1.54.0: stream proof on, menu key toggles, crosshair stays while
    // aiming and no radar health ring.
    gSet.streamProof = true;
    gSet.menuHold = false;
    gSet.crosshairAimHide = false;
    gSet.radarHealth = false;
    // 1.55.0: radar dots stay dots and the compass bar starts off.
    gSet.radarIcon = 0;
    gSet.compass = false;
    // 1.56.0: no radar rings, no sweep and no target pill.
    gSet.radarRings = false;
    gSet.radarSweep = false;
    gSet.targetHud = false;
    // 1.57.0: radar look, target look and event log start at defaults.
    gSet.radarAuto = false;
    gSet.radarRangeLabel = false;
    gSet.radarNorthMark = false;
    gSet.radarDotScale = false;
    gSet.targetColor = 0;
    gSet.targetHudBar = false;
    gSet.targetHudLocked = false;
    gSet.eventLog = false;
    gSet.eventLogCorner = 0;
    gSet.eventLogSeconds = 6;
    gSet.eventLogOpacity = 100;
    // 1.58.0: tracking marks, readouts and extras start at defaults.
    gSet.radarLastSeen = false;
    gSet.deathMark = false;
    gSet.markSeconds = 4;
    gSet.targetHudSpeed = false;
    gSet.hudFov = false;
    gSet.hudOffsetX = 0;
    gSet.hudOffsetY = 0;
    gSet.watermarkScale = 100;
    gSet.menuDim = false;
    gSet.aimFovScale = false;
    gSet.triggerDistance = 0;
    // 1.59.0: fov page and look extras start at defaults.
    gSet.fovOffsetX = 0;
    gSet.fovOffsetY = 0;
    gSet.fovHeight = 100;
    gSet.aimEdge = 100;
    gSet.aimLineColor = 0;
    gSet.aimLineOpacity = 100;
    gSet.aimLineDot = false;
    gSet.markerSize = 12;
    gSet.markerThickness = 2;
    gSet.arrowScale = 100;
    gSet.arrowFilled = true;
    gSet.radarSelf = true;
    gSet.menuOpacity = 100;
    // 1.60.0: trail page starts at defaults.
    gSet.espTrail = false;
    gSet.trailDots = 6;
    gSet.trailTime = 1.5f;
    gSet.trailWidth = 2;
    gSet.moveArrow = false;
    gSet.moveArrowLen = 10;
    gSet.moveArrowColor = 0;
    gSet.moveArrowMove = true;
    gSet.radarColor = 0;
    gSet.radarFrame = true;
    // 1.61.0: feel page starts at defaults.
    gSet.aimStrength = 100;
    gSet.aimVertical = 100;
    gSet.aimEdgeCurve = 0;
    gSet.aimSpring = false;
    gSet.aimSettle = 160;
    gSet.aimDamping = 100;
    gSet.triggerTarget = 0;
    gSet.triggerSlack = 0;
    gSet.triggerReactVar = 0;
    // 1.62.0: colors page starts at defaults.
    gSet.boxColor = 0;
    gSet.snaplineColor = 0;
    gSet.textColor = 0;
    gSet.headColor = 0;
    gSet.radarDotColor = 0;
    gSet.offscreenColor = 0;
    gSet.trailColor = 0;
    gSet.compassColor = 0;
    gSet.rgbSpeed = 100;
    gSet.triggerMark = false;
    // 1.63.0: filters page starts at defaults.
    gSet.focusDowned = false;
    gSet.minDistance = 0;
    gSet.healthFilter = 0;
    gSet.filterHealth = 50;
    gSet.dynamicFov = false;
    gSet.dynamicRange = 40;
    gSet.dynamicMax = 150;
    gSet.deadzoneRing = false;
    gSet.boneCycle = 0;
    // 1.64.0: human page starts at defaults.
    gSet.aimEase = 0;
    gSet.boneBlend = 0;
    gSet.precisionKey = 0;
    gSet.precisionFov = 120;
    gSet.closeLock = 0;
    gSet.aimKey2 = 0;
    // 1.65.0: lock page starts at defaults.
    gSet.aimOnce = false;
    gSet.lockOne = false;
    gSet.mouseBlend = false;
    gSet.lossGrace = 0;
    gSet.aimSpeed = 0;
    gSet.aimTime = 0;
    gSet.hideUnfocused = false;
    gSet.activeList = false;
    gSet.activeCorner = 0;
    // 1.66.0: trigger key 2 and recoil return start at defaults.
    gSet.triggerKey2 = 0;
    gSet.recoilReturn = 0;
    // 1.67.0: feedback page starts at defaults.
    gSet.hitMarker = false;
    gSet.hitMarkerStyle = 0;
    gSet.hitMarkerSize = 10;
    gSet.hitMarkerTime = 220;
    gSet.damageNumbers = false;
    gSet.damageSize = 14;
    gSet.damageTime = 700;
    gSet.damageColor = 0;
    gSet.sessionStats = false;
    gSet.sessionCorner = 0;
    gSet.downAlert = false;
    // 1.68.0: alerts page starts at defaults.
    gSet.selfHpAlert = 0;
    gSet.alertFrame = true;
    gSet.alertPill = true;
    gSet.alertColor = 0;
    gSet.hitColor = 0;
    gSet.feedbackFade = 50;
    gSet.damageRise = 18;
    gSet.feedbackOutline = true;
    gSet.resetKey = 0;
    gSet.sessionClock = true;
    gSet.sessionOpacity = 100;
    gSet.sessionScale = 100;
    gSet.maxDistance = 400.f;
    gSet.triggerRadius = 3.f;
    gSet.triggerDelay = 120;
    gSet.triggerToggle = false;
    gSet.triggerJitterMs = 0;
    gSet.radar = true;
    gSet.radarSize = 160.f;
    gSet.radarRange = 120.f;
    gSet.radarCone = true;
    gSet.hud = true;
    gSet.fovCircle = true;
    gSet.dark = true;
    gSet.accent = 0;
    gSet.crosshair = true;
    gSet.crosshairStyle = 0;
    gSet.crosshairLength = 8.f;
    gSet.crosshairGap = 4.f;
    gSet.crosshairThickness = 2.f;
    gSet.crosshairDot = true;
    gSet.crosshairOutline = true;
    gSet.crosshairBreathe = false;
    gSet.crosshairEdge = 2;
    gSet.crosshairShadow = false;
    gSet.crosshairOpacity = 100.f;
    gSet.crosshairRgbSpeed = 0;
    gSet.crosshairColor = 0;
}

// ---- profiles --------------------------------------------------------------

// 1.53.0: the next profile in the sorted list, wrapping at the end. A
// current name that is not in the list starts at the first profile.
std::string nextProfileName(const std::vector<std::string>& names, const std::string& current)
{
    if (names.empty()) return {};
    for (size_t i = 0; i < names.size(); ++i) {
        if (names[i] == current) return names[(i + 1) % names.size()];
    }
    return names.front();
}

// 1.39.0: a profile name is 1..16 characters: letters, digits, space, dash or
// underscore. Anything else is dropped, so a name is always safe as a JSON key
// and on screen.
std::string cleanProfileName(const std::string& raw)
{
    std::string out;
    for (char ch : raw) {
        const unsigned char c = static_cast<unsigned char>(ch);
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = c >= '0' && c <= '9';
        const bool extra = c == ' ' || c == '-' || c == '_';
        if (!letter && !digit && !extra) continue;
        if (out.size() >= 16) break;
        out.push_back(ch);
    }
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

namespace {

bool readSettingsDoc(const std::string& path, nlohmann::json& doc)
{
    doc = nlohmann::json::object();
    std::ifstream in(path);
    if (!in) return true;
    try {
        nlohmann::json parsed;
        in >> parsed;
        if (parsed.is_object()) doc = std::move(parsed);
    } catch (const std::exception&) {
        return false;
    }
    return true;
}

} // namespace

std::vector<std::string> profileNames(const std::string& path)
{
    std::vector<std::string> names;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return names;
    if (!doc.contains("profiles") || !doc["profiles"].is_object()) return names;
    for (const auto& item : doc["profiles"].items()) names.push_back(item.key());
    std::sort(names.begin(), names.end());
    return names;
}

bool saveProfile(const std::string& path, const std::string& name)
{
    const std::string clean = cleanProfileName(name);
    if (clean.empty()) return false;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) doc = nlohmann::json::object();
    if (!doc.contains("profiles") || !doc["profiles"].is_object())
        doc["profiles"] = nlohmann::json::object();
    doc["profiles"][clean] = settingsMap();
    return writeFileAtomic(path, doc.dump(2));
}

bool loadProfile(const std::string& path, const std::string& name)
{
    const std::string clean = cleanProfileName(name);
    if (clean.empty()) return false;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return false;
    if (!doc.contains("profiles") || !doc["profiles"].is_object()) return false;
    if (!doc["profiles"].contains(clean) || !doc["profiles"][clean].is_object()) return false;
    nlohmann::json wrapper = nlohmann::json::object();
    wrapper["settings"] = doc["profiles"][clean];
    loadSettings(wrapper);
    return saveSettings(path);
}

bool deleteProfile(const std::string& path, const std::string& name)
{
    const std::string clean = cleanProfileName(name);
    if (clean.empty()) return false;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return false;
    if (!doc.contains("profiles") || !doc["profiles"].is_object()) return false;
    if (!doc["profiles"].contains(clean)) return false;
    doc["profiles"].erase(clean);
    // 1.49.0: deleting the default profile clears the default too.
    if (doc.contains("default_profile") && doc["default_profile"].is_string()
        && cleanProfileName(doc["default_profile"].get<std::string>()) == clean)
        doc.erase("default_profile");
    return writeFileAtomic(path, doc.dump(2));
}

// 1.55.0: rename a saved profile. The old name must exist, the new name must
// be free, and the default profile follows the new name.
bool renameProfile(const std::string& path, const std::string& oldName,
    const std::string& newName)
{
    const std::string from = cleanProfileName(oldName);
    const std::string to = cleanProfileName(newName);
    if (from.empty() || to.empty() || from == to) return false;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return false;
    if (!doc.contains("profiles") || !doc["profiles"].is_object()) return false;
    if (!doc["profiles"].contains(from) || !doc["profiles"][from].is_object()) return false;
    if (doc["profiles"].contains(to)) return false;
    doc["profiles"][to] = doc["profiles"][from];
    doc["profiles"].erase(from);
    if (doc.contains("default_profile") && doc["default_profile"].is_string()
        && cleanProfileName(doc["default_profile"].get<std::string>()) == from)
        doc["default_profile"] = to;
    return writeFileAtomic(path, doc.dump(2));
}

// 1.55.0: copy a saved profile under a new name. The source must exist and
// the new name must be free.
bool duplicateProfile(const std::string& path, const std::string& oldName,
    const std::string& newName)
{
    const std::string from = cleanProfileName(oldName);
    const std::string to = cleanProfileName(newName);
    if (from.empty() || to.empty() || from == to) return false;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return false;
    if (!doc.contains("profiles") || !doc["profiles"].is_object()) return false;
    if (!doc["profiles"].contains(from) || !doc["profiles"][from].is_object()) return false;
    if (doc["profiles"].contains(to)) return false;
    doc["profiles"][to] = doc["profiles"][from];
    return writeFileAtomic(path, doc.dump(2));
}

// 1.49.0: the default profile. One saved profile can be marked as the default
// with the star on the profiles page; the overlay loads it at start.
std::string defaultProfileName(const std::string& path)
{
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return {};
    if (!doc.contains("default_profile") || !doc["default_profile"].is_string()) return {};
    return cleanProfileName(doc["default_profile"].get<std::string>());
}

int toggleDefaultProfile(const std::string& path, const std::string& name)
{
    const std::string clean = cleanProfileName(name);
    if (clean.empty()) return -1;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) doc = nlohmann::json::object();
    const std::string current = doc.contains("default_profile") && doc["default_profile"].is_string()
        ? cleanProfileName(doc["default_profile"].get<std::string>()) : std::string();
    if (current == clean) {
        doc.erase("default_profile");
        if (!writeFileAtomic(path, doc.dump(2))) return -1;
        return 0;
    }
    doc["default_profile"] = clean;
    if (!writeFileAtomic(path, doc.dump(2))) return -1;
    return 1;
}

bool applyDefaultProfile(const std::string& path)
{
    const std::string name = defaultProfileName(path);
    if (name.empty()) return false;
    return loadProfile(path, name);
}

namespace {

// 1.45.0: a favorite is a row name: lower case letters, digits, space, dash
// or underscore, at most 32 characters.
std::string cleanFavoriteName(const std::string& raw)
{
    std::string out;
    for (char ch : raw) {
        const unsigned char c = static_cast<unsigned char>(ch);
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = c >= '0' && c <= '9';
        const bool extra = c == ' ' || c == '-' || c == '_';
        if (!letter && !digit && !extra) continue;
        if (out.size() >= 32) break;
        out.push_back(ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch);
    }
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

} // namespace

std::vector<std::string> favoriteNames(const std::string& path)
{
    std::vector<std::string> names;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) return names;
    if (!doc.contains("favorites") || !doc["favorites"].is_array()) return names;
    for (const auto& item : doc["favorites"]) {
        if (!item.is_string()) continue;
        const std::string clean = cleanFavoriteName(item.get<std::string>());
        if (clean.empty()) continue;
        if (std::find(names.begin(), names.end(), clean) != names.end()) continue;
        names.push_back(clean);
        if (names.size() >= 24) break;
    }
    return names;
}

int toggleFavorite(const std::string& path, const std::string& name)
{
    const std::string clean = cleanFavoriteName(name);
    if (clean.empty()) return -1;
    nlohmann::json doc;
    if (!readSettingsDoc(path, doc)) doc = nlohmann::json::object();
    if (!doc.contains("favorites") || !doc["favorites"].is_array())
        doc["favorites"] = nlohmann::json::array();
    auto& list = doc["favorites"];
    bool found = false;
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (it->is_string() && cleanFavoriteName(it->get<std::string>()) == clean) {
            list.erase(it);
            found = true;
            break;
        }
    }
    if (!found) {
        if (list.size() >= 24) return -1;
        list.push_back(clean);
    }
    if (!writeFileAtomic(path, doc.dump(2))) return -1;
    return found ? 0 : 1;
}

// ---- patches ---------------------------------------------------------------

bool loadPatches(const nlohmann::json& j)
{
    gPatches.clear();
    if (!j.contains("patches") || !j["patches"].is_array()) return false;

    for (const auto& entry : j["patches"]) {
        Patch p;
        p.name = jsonString(entry, "name", "unnamed");
        p.signature = jsonString(entry, "signature", "");
        p.note = jsonString(entry, "note", "");
        p.rva = static_cast<uintptr_t>(jsonInt(entry, "rva", 0));
        p.original = wraith::parseBytes(jsonString(entry, "original", ""));
        p.patched = wraith::parseBytes(jsonString(entry, "patched", ""));
        if (p.original.empty() || p.patched.size() != p.original.size()) continue;
        gPatches.push_back(std::move(p));
    }
    return !gPatches.empty();
}

// A signature is authoritative; a lone RVA is trusted only while the bytes on
// disk still match the expected original.
bool resolvePatch(wraith::Process& process, const std::vector<uint8_t>& image, Patch& patch)
{
    if (!patch.signature.empty()) {
        const auto found = wraith::findPattern(image, patch.signature);
        patch.matches = found.size();
        patch.hits.assign(found.begin(), found.end());
        if (found.size() == 1) {
            patch.rva = found[0];
            patch.status = "signature";
            return true;
        }
        patch.status = found.empty() ? "signature: no match" : "signature: ambiguous";
        return false;
    }

    if (patch.rva == 0) {
        patch.status = "no signature, no rva";
        return false;
    }

    std::vector<uint8_t> current(patch.original.size());
    if (!process.read(process.base() + patch.rva, current.data(), current.size())) {
        patch.status = "rva unreadable";
        return false;
    }
    if (current != patch.original) {
        patch.status = "rva bytes changed";
        return false;
    }
    patch.status = "rva verified";
    return true;
}

bool applyPatch(wraith::Process& process, Patch& patch, bool enable)
{
    if (patch.rva == 0) {
        patch.state = 2;
        return false;
    }

    std::vector<uint8_t> current(patch.original.size());
    if (!process.read(process.base() + patch.rva, current.data(), current.size())) {
        patch.state = 2;
        return false;
    }

    if (enable) {
        if (current != patch.original) {
            patch.state = 2;
            return false;
        }
        if (!process.enableWrite()) {
            patch.state = 2;
            return false;
        }
        if (!process.write(process.base() + patch.rva, patch.patched.data(), patch.patched.size())) {
            patch.state = 2;
            return false;
        }
        patch.state = 1;
        return true;
    }

    if (current == patch.original) {
        patch.state = 0;
        return true;
    }
    if (current != patch.patched) {
        patch.state = 2;
        return false;
    }
    if (!process.enableWrite()) {
        patch.state = 2;
        return false;
    }
    if (!process.write(process.base() + patch.rva, patch.original.data(), patch.original.size())) {
        patch.state = 2;
        return false;
    }
    patch.state = 0;
    return true;
}

} // namespace app
