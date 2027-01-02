#pragma once

#include <webgpu/webgpu.h>

#include <span>
#include <string>

#include "effect_module.hpp"
#include "pass_format.hpp"

namespace mat {

std::string shape_prologue(WGPUTextureFormat target);

std::string mesh_entry(const std::string& entry);
std::string field_entry(const std::string& entry);
std::string ribbon_entry(const std::string& entry);
std::string once_entry(const std::string& entry);

std::span<const detail::EntryWrapper> shape_wrappers(const render::PassFormat& target);

} // namespace mat
