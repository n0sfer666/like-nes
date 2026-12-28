#pragma once
#include <span>
#include <string>
#include <vector>

#include "fixed.hpp"
#include "tune_reload.hpp"

namespace pilot {

inline constexpr int ZONE_W = 640, ZONE_H = 360;
inline constexpr int ROAD_LEFT = 24, ROAD_RIGHT = 616, ROAD_NEAR = 332, ROAD_FAR = 234;

struct Fighters {
    fix32 walk_x, walk_depth, jump_vy, gravity, half_width, height, half_depth, health;
    fix32 strike_reach, strike_height, strike_half_height, strike_depth, hit_stun, final_knock;
    fix32 first_ticks, first_hit, first_open, first_damage;
    fix32 second_ticks, second_hit, second_open, second_damage;
    fix32 third_ticks, third_hit, third_damage;
    fix32 grab_reach, grab_depth, grab_ticks, throw_damage, throw_knock;
};

struct Enemies {
    fix32 walk_x, walk_depth, half_width, height, half_depth, health;
    fix32 attack_reach, attack_height, attack_half_height, attack_depth, attack_ticks, attack_hit, damage, knock, stun;
};

struct Wave {
    fix32 player_x, player_depth, partner_x, partner_depth, enemy_x, enemy_depth;
    fix32 grab_enemy_x, grab_enemy_depth, grab_other_x, grab_other_depth;
};

struct Controls { fix32 buffer_ticks, pad_deadzone; };
struct Camera { fix32 view_limit_w, view_limit_h; };

struct Balance {
    Fighters fighters;
    Enemies enemies;
    Wave wave;
    Controls controls;
    Camera camera;
};

bool decode_balance(std::span<const framework::tune::Settings> topics, Balance& out, std::string& error);
bool load_balance(const std::string& path, Balance& out, std::string& error);
std::vector<framework::tune::Source> tuning_sources();

} // namespace pilot
