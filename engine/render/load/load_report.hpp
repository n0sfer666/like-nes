#pragma once
#include <span>
#include <string>

#include "load_effects.hpp"
#include "load_measure.hpp"
#include "load_overdraw.hpp"
#include "load_prices.hpp"

namespace renderload {

inline constexpr double TARGET_MS = 16.6;

std::string no_gpu_time_text();
std::string passes_text(const char* scene, std::span<const char* const> names, const Measured& measured);
std::string prices_text(const char* name, std::span<const Price> prices);
std::string effects_text(const EffectTimes& times);
std::string overdraw_text(const Overdraw& overdraw);

} // namespace renderload
