#pragma once
#include <cstdint>
#include <span>

#include "quad_types.hpp"

namespace render {

inline constexpr uint32_t ANY_TEXTURE = 0xffffffffu;

enum class DrawKind : uint8_t { Quads, Fields, Meshes, Passes, Ribbons };
inline constexpr uint32_t DRAW_KINDS = 5;
enum class DrawBreak : uint8_t { First, Kind, Texture, Material, Range };
inline constexpr uint32_t DRAW_BREAKS = 5;

const char* draw_break_name(DrawBreak cause);

struct DrawItem {
    QuadRun range{};
    DrawKind kind = DrawKind::Quads;
    int16_t layer = 0;
};

struct DrawRun {
    QuadRun range{};
    DrawKind kind = DrawKind::Quads;
    DrawBreak cause = DrawBreak::First;
    int16_t layer = 0;
};

class DrawList {
public:
    DrawList(std::span<DrawItem> items, std::span<uint64_t> keys);

    void clear();
    bool push(DrawKind kind, int16_t layer, const QuadRun& range);
    uint32_t build(std::span<DrawRun> out);

    bool built() const { return built_; }
    uint32_t count() const { return count_; }
    uint32_t dropped() const { return dropped_ + undrawn_; }
    uint32_t breaks(DrawBreak cause) const { return breaks_[static_cast<uint32_t>(cause)]; }
    const DrawItem& drawn(uint32_t i) const;

private:
    std::span<DrawItem> items_;
    std::span<uint64_t> keys_;
    uint32_t count_ = 0;
    uint32_t dropped_ = 0;
    uint32_t undrawn_ = 0;
    uint32_t breaks_[DRAW_BREAKS] = {};
    bool built_ = false;
};

} // namespace render
