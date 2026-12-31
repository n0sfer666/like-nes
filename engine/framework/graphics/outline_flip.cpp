#include <algorithm>
#include <array>
#include <unordered_map>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

constexpr std::size_t MAX_FLIPS_PER_TRIANGLE = 64;

uint64_t key(uint32_t from, uint32_t to) { return uint64_t{from} << 32 | to; }

struct Flipper {
    std::span<uint32_t> order;
    std::unordered_map<uint32_t, Pt> spots;
    std::unordered_map<uint64_t, std::size_t> owner;
    std::vector<uint64_t> pending;

    void own(std::size_t triangle) {
        for (std::size_t k = 0; k < 3; ++k) {
            const uint64_t edge = key(order[triangle + k], order[triangle + (k + 1) % 3]);
            owner[edge] = triangle;
            pending.push_back(edge);
        }
    }

    uint32_t opposite(std::size_t triangle, uint32_t from, uint32_t to) const {
        for (std::size_t k = 0; k < 2; ++k)
            if (order[triangle + k] != from && order[triangle + k] != to) return order[triangle + k];
        return order[triangle + 2];
    }

    bool flip(uint64_t edge) {
        const auto from = static_cast<uint32_t>(edge >> 32);
        const auto to = static_cast<uint32_t>(edge & 0xffffffffu);
        const auto left = owner.find(edge);
        const auto right = owner.find(key(to, from));
        if (left == owner.end() || right == owner.end()) return false;
        const std::size_t one = left->second;
        const std::size_t two = right->second;
        const uint32_t over = opposite(one, from, to);
        const uint32_t under = opposite(two, from, to);
        const Pt a = spots[from], b = spots[to], c = spots[over], d = spots[under];
        if (dot(d - c, d - c) >= dot(b - a, b - a) || turn(d, b, c) <= 0 || turn(c, a, d) <= 0) return false;
        owner.erase(edge);
        owner.erase(key(to, from));
        std::ranges::copy(std::array{under, to, over}, order.begin() + static_cast<std::ptrdiff_t>(one));
        std::ranges::copy(std::array{over, from, under}, order.begin() + static_cast<std::ptrdiff_t>(two));
        own(one);
        own(two);
        return true;
    }
};

} // namespace

void shorten_diagonals(const Ring& ring, std::span<uint32_t> order) {
    Flipper f{order, {}, {}, {}};
    for (const Node& n : ring) f.spots[n.vertex] = n.at;
    for (std::size_t t = 0; t < order.size(); t += 3) f.own(t);
    std::size_t left = order.size() / 3 * MAX_FLIPS_PER_TRIANGLE;
    while (!f.pending.empty() && left > 0) {
        const uint64_t edge = f.pending.back();
        f.pending.pop_back();
        if (f.flip(edge)) --left;
    }
}

} // namespace framework::graphics::outline
