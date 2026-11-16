#pragma once
#include <cstddef>
#include <utility>

#include "tune.hpp"

namespace framework::tune::detail {

constexpr std::size_t MAX_TEXT_SIZE = 1024 * 1024;
constexpr std::size_t MAX_KEYS = 4096;

bool sort_schema(Schema schema, std::vector<std::string_view>& keys, Error& error);

inline bool fail(Error& error, uint32_t line, std::string message) {
    error.line = line;
    error.message = std::move(message);
    return false;
}

inline const char* value_error(fix32 value, fix32 min, fix32 max, fix32 step) {
    if (min.raw > max.raw) return "min exceeds max";
    if (step.raw <= 0) return "step must be positive";
    if (value.raw < min.raw || value.raw > max.raw) return "value is outside the range";
    if ((int64_t{value.raw} - min.raw) % step.raw != 0) return "value is off the step grid";
    return nullptr;
}

} // namespace framework::tune::detail
