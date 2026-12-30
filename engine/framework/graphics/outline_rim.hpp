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
    bool convex = false;
    int64_t before = 0;
    int64_t after = 0;
    int64_t room = 0;

    std::vector<Pt> inset() const;
};

struct Wall {
    static constexpr int64_t FINE = 64;

    Pt a;
    Pt along;
    Pt normal;
    int64_t square = 0;
    int64_t size = 1;
};

using Rim = std::vector<std::vector<Corner>>;

inline constexpr int32_t UNIT_BITS = 14;
inline constexpr int64_t UNIT = int64_t{1} << UNIT_BITS;

Pt unit(Pt v);
Corner straight(Pt at, Pt normal, int64_t thick);
int64_t widest_room(const Corner& c, int64_t wanted);
Rim make_corners(const std::vector<Loop>& loops);
std::vector<Wall> walls_of(const Rim& rim);
int64_t clearance(const std::vector<Wall>& walls, Pt p);
void open_rooms(Rim& rim, int64_t wanted);
void settle_rooms(Rim& rim);

} // namespace framework::graphics::outline
