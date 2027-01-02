#pragma once
#include <concepts>
#include <cstddef>
#include <ranges>

#include "field_types.hpp"

namespace render {

template <typename P>
concept PathPoint = std::same_as<decltype(P::x), float> && std::same_as<decltype(P::y), float>;

class RibbonPath {
public:
    RibbonPath() = default;

    template <PathPoint P>
    RibbonPath(const P* points, std::size_t size, double start = 0)
        : points_(points), size_(size), start_(start), read_(&read<P>) {}

    template <std::ranges::contiguous_range R>
        requires PathPoint<std::ranges::range_value_t<R>>
    RibbonPath(const R& points)
        : RibbonPath(std::ranges::data(points), std::ranges::size(points)) {}

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    double start() const { return start_; }
    Point operator[](std::size_t index) const { return read_(points_, index); }

private:
    template <PathPoint P>
    static Point read(const void* points, std::size_t index) {
        const P& p = static_cast<const P*>(points)[index];
        return {p.x, p.y};
    }

    const void* points_ = nullptr;
    std::size_t size_ = 0;
    double start_ = 0;
    Point (*read_)(const void*, std::size_t) = nullptr;
};

} // namespace render
