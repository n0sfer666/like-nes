#pragma once
#include "gpu.hpp"

namespace field_golden {

int check_grain(GpuContext& gpu);
int check_order(GpuContext& gpu);
int check_missing(GpuContext& gpu);
int check_long(GpuContext& gpu);
int check_load(GpuContext& gpu);

} // namespace field_golden
