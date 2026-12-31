#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "outline_rim.hpp"

namespace framework::graphics::outline {

inline constexpr int64_t WIDEST = int64_t{1} << 20;
inline constexpr int64_t CLOSEST_PROBE = 32;

struct Probe {
    int64_t at = 0;
    int64_t radius = 0;
};

struct Profile {
    int64_t length = 0;
    std::vector<Probe> probes;
};

class Prober {
public:
    explicit Prober(const std::vector<Wall>& walls);

    int64_t length(std::size_t own) const;
    Pt spot(std::size_t own, int64_t at) const;
    int64_t radius(std::size_t own, int64_t at);
    Profile profile(std::size_t own);

private:
    struct Box {
        Pt low;
        Pt high;
    };

    const std::vector<Wall>& walls_;
    std::vector<Box> boxes_;
    std::size_t nearest_ = 0;
};

} // namespace framework::graphics::outline
