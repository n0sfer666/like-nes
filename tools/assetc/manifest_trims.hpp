#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "assetc_manifest.hpp"
#include "clip_bake.hpp"
#include "manifest_bake.hpp"

namespace asset::manifest {

struct TrimSource {
    std::string name;
    uint32_t line = 0;
    uint64_t guid = 0;
    uint32_t w = 0;
    uint32_t h = 0;
    std::vector<uint8_t> rgba;
};
using Trims = std::vector<TrimSource>;

void gather_trim(const Record& record, const AssetInput& texture, Trims& out);
bool finish_trims(Bake& bake, const Trims& sources, std::span<framework::graphics::ClipSrc> clips);

} // namespace asset::manifest
