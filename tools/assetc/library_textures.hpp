#pragma once
#include <string>
#include <vector>

#include "bundle_writer.hpp"

namespace asset::bakers {

bool material_textures(const std::string& manifest, const std::string& tmp,
                       std::vector<AssetInput>& out, std::vector<std::string>& deps,
                       std::string& error);

bool check_material_textures(const std::vector<AssetInput>& assets, std::string& error);

} // namespace asset::bakers
