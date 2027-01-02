#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "ribbon_path.hpp"

namespace render {

class LiveRibbon {
public:
    explicit LiveRibbon(uint32_t max_points);
    LiveRibbon(const LiveRibbon&) = default;
    LiveRibbon(LiveRibbon&& other) noexcept;
    LiveRibbon& operator=(LiveRibbon other) noexcept;
    ~LiveRibbon() = default;

    bool set_points(std::span<const Point> points);
    bool add_point(Point point);
    void clear();

    uint32_t capacity() const { return static_cast<uint32_t>(room_.size() / 2); }
    std::span<const Point> points() const { return std::span(room_).subspan(first_, count_); }
    RibbonPath path() const { return {points().data(), count_, travelled_}; }

private:
    std::vector<Point> room_;
    std::size_t first_ = 0;
    std::size_t count_ = 0;
    double travelled_ = 0;
};

} // namespace render
