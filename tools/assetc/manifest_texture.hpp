#pragma once
#include <string>

#include "assetc_manifest.hpp"
#include "level_source.hpp"
#include "manifest_bake.hpp"

namespace asset::manifest {

bool bake_texture(Bake& b, const Record& r, const std::string& file, Textures& textures);

} // namespace asset::manifest
