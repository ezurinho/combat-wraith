// Generated from offsets.json: built-in defaults so a lone combat-wraith.exe
// starts without offsets.default.json next to it. Regenerate when offsets.json changes.
#pragma once

namespace wraith {
inline constexpr const char* kEmbeddedOffsetsJson = R"WRAITH_OFFSETS({
  "meta": {
    "game": "Combat Master (Steam app 2281730)",
    "module": "GameAssembly.dll",
    "dump_build": "21934483",
    "note": "Client 0.30.2 ships a packed GameAssembly.dll and scrambled Unity structs, so the four transform offsets are guesses until --calibrate runs in a match. PlayerRoot/PlayerHealth/CameraController fields below were cross-checked against the public 21934483 dump (AnzeLaCM/CombatMaster-Full-Offsets)."
  },

  "il2cpp": {
    "list_items": 16,
    "list_size": 24,
    "array_length": 24,
    "array_data": 32
  },

  "transform": {
    "local_rotation": 64,
    "local_position": 80,
    "local_scale": 92,
    "father": 112,
    "max_depth": 64,
    "note": "Unverified defaults. --calibrate --write replaces them with values detected in the running game. The public dump lists Transform methods only, no field layout, so this stays the one part that must come from a live match."
  },

  "player": {
    "root_static": 0,
    "my_player": 8,
    "all_players": 24,
    "head_hitbox": 88,
    "body_hitbox": 80,
    "health": 184,
    "team_id": 0,
    "max_players": 64,

    "mob_view": 0,
    "mob_head": 64,
    "mob_chest": 88,

    "player_health": 184,
    "health_value": 208,

    "position_field": 272,
    "player_movement": 176,
    "movement_pitch": 96,
    "movement_head": 112
  },

  "camera": {
    "use_head_origin": true,
    "eye_height": 0.06,
    "vertical_fov": 60.0,
    "controller_field": 72,
    "object_field": 32,
    "view_matrix": 0,
    "yaw_chain": [],
    "pitch_chain": [],
    "write_yaw_chain": [],
    "write_pitch_chain": [],
    "note": "controller_field 0x48 (_cameraController) and object_field 0x20 (_renderCamera) come from the dump; view_matrix is filled by --calibrate. While it is 0 the ESP falls back to the head-rotation approximation."
  },

  "patches": [
    {
      "name": "infinite_ammo",
      "signature": "42 89 7C C2 20",
      "original": "42 89 7C C2 20",
      "patched": "90 90 90 90 90",
      "note": "UNRESOLVED: 5-byte window from the 2024 dump, 4 matches on this build."
    },
    {
      "name": "infinite_grenades",
      "signature": "89 7C C2 20",
      "original": "89 7C C2 20",
      "patched": "90 90 90 90",
      "note": "UNRESOLVED: 4-byte window, 175 matches, never unique."
    },
    {
      "name": "posec_ammo",
      "signature": "89 7C C2 20",
      "original": "89 7C C2 20",
      "patched": "90 90 90 90",
      "note": "UNRESOLVED: identical to grenades, needs a different anchor."
    },
    {
      "name": "no_recoil_headbob",
      "signature": "44 89 77 54",
      "original": "44 89 77 54",
      "patched": "90 90 90 90",
      "note": "UNRESOLVED: no match on this build; the call site moved."
    }
  ],

  "settings": {
    "menu_key": 45,
    "aim_key": 2,
    "trigger_key": 6,
    "esp_enabled": true,
    "box": true,
    "health_bar": true,
    "distance": true,
    "snaplines": false,
    "team_check": true,
    "aimbot": false,
    "aimbot_method": 0,
    "aim_fov": 120.0,
    "aim_smooth": 8.0,
    "max_distance": 400.0,
    "triggerbot": false,
    "trigger_radius": 3.0,
    "radar": true,
    "radar_size": 160.0,
    "radar_range": 120.0
  }
}
)WRAITH_OFFSETS";
}
