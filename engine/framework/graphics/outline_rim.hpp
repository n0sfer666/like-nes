#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "outline.hpp"

namespace framework::graphics::outline {

struct Corner {
    Pt at;
    std::vector<Pt> outward;
    std::vector<Pt> inward;
    Pt axis;
    int64_t thick = 0;
    int64_t room = 0;

    std::vector<Pt> inset() const;
};

struct Wall {
    Pt a;
    Pt along;
    Pt normal;
    int64_t square = 0;
    const Corner* from = nullptr;
    const Corner* to = nullptr;
};

using Rim = std::vector<std::vector<Corner>>;

inline constexpr int32_t UNIT_BITS = 14;
inline constexpr int64_t UNIT = int64_t{1} << UNIT_BITS;

Pt unit(Pt v);
Rim make_corners(const std::vector<Loop>& loops);
std::vector<Wall> walls_of(const Rim& rim);
int64_t clearance(const std::vector<Wall>& walls, Pt p);
void measure_thickness(Rim& rim, const std::vector<Wall>& walls);
void settle_rooms(Rim& rim, int64_t wanted);

} // namespace framework::graphics::outline
