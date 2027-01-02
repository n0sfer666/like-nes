#include "live_ribbon.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace render {
namespace {

bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }

double distance(Point a, Point b) { return std::hypot(double{b.x} - double{a.x}, double{b.y} - double{a.y}); }

} // namespace

LiveRibbon::LiveRibbon(uint32_t max_points) : room_(std::size_t{2} * max_points) {}

LiveRibbon::LiveRibbon(LiveRibbon&& other) noexcept
    : room_(std::exchange(other.room_, {})), first_(std::exchange(other.first_, 0)),
      count_(std::exchange(other.count_, 0)), travelled_(std::exchange(other.travelled_, 0)) {}

LiveRibbon& LiveRibbon::operator=(LiveRibbon other) noexcept {
    std::swap(room_, other.room_);
    std::swap(first_, other.first_);
    std::swap(count_, other.count_);
    std::swap(travelled_, other.travelled_);
    return *this;
}

bool LiveRibbon::set_points(std::span<const Point> points) {
    if (points.size() > capacity() || !std::ranges::all_of(points, finite)) return false;
    if (points.data() != room_.data()) std::ranges::copy(points, room_.begin());
    first_ = 0;
    count_ = points.size();
    travelled_ = 0;
    return true;
}

bool LiveRibbon::add_point(Point point) {
    if (capacity() == 0 || !finite(point)) return false;
    if (first_ + count_ == room_.size()) {
        std::ranges::copy(points(), room_.begin());
        first_ = 0;
    }
    room_[first_ + count_++] = point;
    if (count_ <= capacity()) return true;
    travelled_ += distance(room_[first_], room_[first_ + 1]);
    ++first_;
    --count_;
    return true;
}

void LiveRibbon::clear() {
    first_ = 0;
    count_ = 0;
    travelled_ = 0;
}

} // namespace render
