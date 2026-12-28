#pragma once
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "fixed.hpp"
#include "tune.hpp"
#include "tune_reload.hpp"

namespace probe {

struct Tuning {
    fix32 gravity, bounce, kick, push;
    fix32 width, height, spacing;
};

struct Field {
    std::string_view key;
    fix32 Tuning::*member;
};

inline constexpr std::array MOTION = {
    Field{"gravity", &Tuning::gravity}, Field{"bounce", &Tuning::bounce},
    Field{"kick", &Tuning::kick}, Field{"push", &Tuning::push},
};
inline constexpr std::array LAYOUT = {
    Field{"width", &Tuning::width}, Field{"height", &Tuning::height}, Field{"spacing", &Tuning::spacing},
};

template <std::size_t N>
constexpr std::array<std::string_view, N> keys_of(const std::array<Field, N>& fields) {
    std::array<std::string_view, N> keys{};
    for (std::size_t i = 0; i < N; ++i) keys[i] = fields[i].key;
    return keys;
}

inline constexpr auto MOTION_KEYS = keys_of(MOTION);
inline constexpr auto LAYOUT_KEYS = keys_of(LAYOUT);

struct Topic {
    std::string_view name;
    std::string_view filename;
    std::span<const Field> fields;
    framework::tune::Schema keys;
};

inline constexpr std::array TOPICS = {
    Topic{"motion", "motion.tune", MOTION, MOTION_KEYS},
    Topic{"layout", "layout.tune", LAYOUT, LAYOUT_KEYS},
};

bool decode(std::span<const framework::tune::Settings> topics, Tuning& out, std::string& error);
std::vector<framework::tune::Source> tuning_sources();

} // namespace probe
