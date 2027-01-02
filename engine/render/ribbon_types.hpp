#pragma once
#include <cstdint>
#include <span>

#include "field_types.hpp"

namespace render {

inline constexpr uint32_t MAX_RIBBON_STOPS = 4;

enum class RibbonJoin : uint32_t { Miter, Bevel, Round };
enum class RibbonCap : uint32_t { Butt, Square, Round };
enum class RibbonBuild : uint32_t { Auto, Cpu };
enum class RibbonProfile : uint32_t { Visible, Whole };

struct RibbonWay {
    RibbonBuild build = RibbonBuild::Auto;
    bool once = false;
};

struct RibbonStop {
    float at = 0;
    float width = 1;
    uint32_t rgba = 0xffffffffu;
};

struct RibbonDash {
    float length = 0, gap = 0, shift = 0;
};

struct RibbonTexture {
    bool along_path = false;
    float repeat = 0;
};

struct RibbonStyle {
    ShapePaint fill{};
    float width = 1;
    RibbonJoin join = RibbonJoin::Miter;
    float miter = 4;
    RibbonCap cap = RibbonCap::Butt;
    float from = 0, to = 1;
    std::span<const RibbonStop> profile{};
    RibbonProfile along = RibbonProfile::Visible;
    RibbonDash dash{};
    RibbonTexture texture{};
    bool closed = false;
    bool soft = true;
    bool once = false;
};

struct RibbonPoint {
    float x = 0, y = 0, along = 0;
    uint32_t ribbon = 0;
};
static_assert(sizeof(RibbonPoint) == 16);

struct RibbonShape {
    float place[4] = {};
    float scale = 1, half = 0, miter = 0, length = 0;
    float from = 0, to = 0, profile_from = 0, profile_rate = 0;
    float axis[4] = {};
    float texels[4] = {};
    float stop_at[MAX_RIBBON_STOPS] = {};
    float stop_width[MAX_RIBBON_STOPS] = {};
    uint32_t stop_rgba[MAX_RIBBON_STOPS] = {};
    uint32_t flags = 0, rgba = 0, rgba_end = 0, first = 0;
    uint32_t count = 0;
    float reach = 0, fade = 1, start = 0;
    float box[4] = {};
    float params[8] = {};
    float dash[4] = {};
};
static_assert(sizeof(RibbonShape) == 224);

inline constexpr uint32_t RIBBON_CLOSED = 8;
inline constexpr uint32_t RIBBON_GRAIN = 16;
inline constexpr uint32_t RIBBON_ALONG_PATH = 32;
inline constexpr uint32_t RIBBON_ONCE = 64;
inline constexpr uint32_t RIBBON_JOIN_SHIFT = 8;
inline constexpr uint32_t RIBBON_CAP_SHIFT = 12;

} // namespace render
