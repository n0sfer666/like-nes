#pragma once
#include <array>
#include <string_view>

#include "balance.hpp"

namespace pilot {

template <typename Topic>
struct Field {
    std::string_view key;
    fix32 Topic::*member;
    // Bounds that remain true even if the author's editable .tune range is widened.
    int min, max;
    bool whole = false;
};

inline constexpr Field<Fighters> FIGHTER_FIELDS[] = {
    {"walk_x", &Fighters::walk_x, 0, 12}, {"walk_depth", &Fighters::walk_depth, 0, 12},
    {"jump_vy", &Fighters::jump_vy, 1, 24}, {"gravity", &Fighters::gravity, 0, 8},
    {"half_width", &Fighters::half_width, 1, 40}, {"height", &Fighters::height, 1, 160},
    {"half_depth", &Fighters::half_depth, 1, 30}, {"health", &Fighters::health, 1, 1000, true},
    {"strike_reach", &Fighters::strike_reach, 1, 100}, {"strike_height", &Fighters::strike_height, 1, 160},
    {"strike_half_height", &Fighters::strike_half_height, 1, 80},
    {"strike_depth", &Fighters::strike_depth, 1, 50}, {"hit_stun", &Fighters::hit_stun, 1, 180, true},
    {"final_knock", &Fighters::final_knock, 0, 80},
    {"first_ticks", &Fighters::first_ticks, 2, 180, true}, {"first_hit", &Fighters::first_hit, 0, 179, true},
    {"first_open", &Fighters::first_open, 1, 179, true}, {"first_damage", &Fighters::first_damage, 1, 1000, true},
    {"second_ticks", &Fighters::second_ticks, 2, 180, true}, {"second_hit", &Fighters::second_hit, 0, 179, true},
    {"second_open", &Fighters::second_open, 1, 179, true}, {"second_damage", &Fighters::second_damage, 1, 1000, true},
    {"third_ticks", &Fighters::third_ticks, 2, 180, true}, {"third_hit", &Fighters::third_hit, 0, 179, true},
    {"third_damage", &Fighters::third_damage, 1, 1000, true},
    {"grab_reach", &Fighters::grab_reach, 1, 100}, {"grab_depth", &Fighters::grab_depth, 1, 50},
    {"grab_ticks", &Fighters::grab_ticks, 1, 600, true}, {"throw_damage", &Fighters::throw_damage, 1, 1000, true},
    {"throw_knock", &Fighters::throw_knock, 1, 100},
};

inline constexpr Field<Enemies> ENEMY_FIELDS[] = {
    {"walk_x", &Enemies::walk_x, 0, 12}, {"walk_depth", &Enemies::walk_depth, 0, 12},
    {"half_width", &Enemies::half_width, 1, 40}, {"height", &Enemies::height, 1, 160},
    {"half_depth", &Enemies::half_depth, 1, 30}, {"health", &Enemies::health, 1, 1000, true},
    {"attack_reach", &Enemies::attack_reach, 1, 100}, {"attack_height", &Enemies::attack_height, 1, 160},
    {"attack_half_height", &Enemies::attack_half_height, 1, 80},
    {"attack_depth", &Enemies::attack_depth, 1, 50}, {"attack_ticks", &Enemies::attack_ticks, 1, 180, true},
    {"attack_hit", &Enemies::attack_hit, 0, 179, true}, {"damage", &Enemies::damage, 1, 1000, true},
    {"knock", &Enemies::knock, 0, 80}, {"stun", &Enemies::stun, 1, 180, true},
};

inline constexpr Field<Wave> WAVE_FIELDS[] = {
    {"player_x", &Wave::player_x, ROAD_LEFT, ROAD_RIGHT}, {"player_depth", &Wave::player_depth, ROAD_FAR, ROAD_NEAR},
    {"partner_x", &Wave::partner_x, ROAD_LEFT, ROAD_RIGHT}, {"partner_depth", &Wave::partner_depth, ROAD_FAR, ROAD_NEAR},
    {"enemy_x", &Wave::enemy_x, ROAD_LEFT, ROAD_RIGHT}, {"enemy_depth", &Wave::enemy_depth, ROAD_FAR, ROAD_NEAR},
    {"grab_enemy_x", &Wave::grab_enemy_x, ROAD_LEFT, ROAD_RIGHT},
    {"grab_enemy_depth", &Wave::grab_enemy_depth, ROAD_FAR, ROAD_NEAR},
    {"grab_other_x", &Wave::grab_other_x, ROAD_LEFT, ROAD_RIGHT},
    {"grab_other_depth", &Wave::grab_other_depth, ROAD_FAR, ROAD_NEAR},
};

inline constexpr Field<Controls> CONTROL_FIELDS[] = {
    {"buffer_ticks", &Controls::buffer_ticks, 1, 60, true}, {"pad_deadzone", &Controls::pad_deadzone, 0, 1},
};
inline constexpr Field<Camera> CAMERA_FIELDS[] = {
    {"view_limit_w", &Camera::view_limit_w, ZONE_W, 1920, true},
    {"view_limit_h", &Camera::view_limit_h, ZONE_H, 1080, true},
};

template <typename Topic, std::size_t N>
constexpr auto keys_of(const Field<Topic> (&fields)[N]) {
    std::array<std::string_view, N> keys{};
    for (std::size_t i = 0; i < N; ++i) keys[i] = fields[i].key;
    return keys;
}

inline constexpr auto FIGHTER_KEYS = keys_of(FIGHTER_FIELDS);
inline constexpr auto ENEMY_KEYS = keys_of(ENEMY_FIELDS);
inline constexpr auto WAVE_KEYS = keys_of(WAVE_FIELDS);
inline constexpr auto CONTROL_KEYS = keys_of(CONTROL_FIELDS);
inline constexpr auto CAMERA_KEYS = keys_of(CAMERA_FIELDS);

struct Topic {
    std::string_view name;
    std::string_view filename;
    framework::tune::Schema keys;
};

inline constexpr Topic TOPICS[] = {
    {"fighters", "fighters.tune", FIGHTER_KEYS}, {"enemies", "enemies.tune", ENEMY_KEYS},
    {"wave", "wave.tune", WAVE_KEYS}, {"controls", "controls.tune", CONTROL_KEYS},
    {"camera", "camera.tune", CAMERA_KEYS},
};

} // namespace pilot
