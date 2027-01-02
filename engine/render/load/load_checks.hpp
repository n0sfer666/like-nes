#pragma once

#include "gpu.hpp"
#include "load_device.hpp"

namespace renderload::checks {

void check(bool ok, const char* what);
int failures();

void adapters_are_picked_by_name();
void times_follow_the_ticks();
void prices_follow_the_slope();
void report_never_invents_a_time();
void overdraw_is_summarized();
void device_checks();
void shapes_are_drawn(const GpuContext& gpu);
void effects_are_timed(const GpuContext& gpu);
void prices_are_measured(const Device& device);
void surface_keeps_the_colors(const GpuContext& gpu);

} // namespace renderload::checks
