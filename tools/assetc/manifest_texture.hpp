#pragma once
#include <string>

#include "assetc_manifest.hpp"
#include "level_source.hpp"
#include "manifest_bake.hpp"
#include "manifest_trims.hpp"

namespace asset::manifest {

bool bake_texture(Bake& b, const Record& r, const std::string& file, Textures& textures,
                  Trims& trims);

} // namespace asset::manifest
