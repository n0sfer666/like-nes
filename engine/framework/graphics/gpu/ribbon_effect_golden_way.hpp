#pragma once
#include <optional>

#include "ribbon_golden.hpp"

namespace ribbon_effect_golden {

enum class Rule { Right, Mirrored, FromVisible, Screen, LongCaps };

struct Way {
    double along = 0, off = 0;
};

double path_length(const ribbon_golden::Ribbon& ribbon);
std::optional<Way> way(const ribbon_golden::Ribbon& ribbon, field_golden::Spot at, Rule rule);

} // namespace ribbon_effect_golden
