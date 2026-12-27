#include "library_textures.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "baker_guid.hpp"
#include "manifest_bake.hpp"
#include "material_table.hpp"

namespace asset::bakers {
namespace {

const AssetInput* find(const std::vector<AssetInput>& assets, uint64_t guid) {
    const auto it = std::ranges::find(assets, guid, &AssetInput::guid);
    return it == assets.end() ? nullptr : &*it;
}

const char* use_name(bool data) { return data ? "data" : "colour"; }

bool fits(const AssetInput& texture, const mat::TextureRow& row, std::string& error) {
    if (texture.type != AssetType::Texture) {
        error = "the bundle entry is not a texture";
        return false;
    }
    if (texture.codec != Codec::Raw) {
        error = "the texture is baked with codec hd, materials read pixel textures only";
        return false;
    }
    const bool wanted = (row.flags & mat::TEXTURE_DATA) != 0;
    const bool given = (texture.variant_key & TEXTURE_FLAG_DATA) != 0;
    if (wanted == given) return true;
    error = std::string("the slot expects a ") + use_name(wanted) + " texture, the manifest has a " +
            use_name(given) + " one";
    return false;
}

} // namespace

bool material_textures(const std::string& manifest, const std::string& tmp,
                       std::vector<AssetInput>& out, std::vector<std::string>& deps,
                       std::string& error) {
    manifest::Bake b;
    b.manifest = manifest;
    b.tools = codec::Tools{"tint", "basisu"};
    b.tmp = tmp;
    if (!manifest::bake(b)) {
        error = b.error;
        return false;
    }
    for (const AssetInput& a : b.assets) {
        if (a.type != AssetType::Texture) {
            error = manifest + ": --textures takes texture records only";
            return false;
        }
        if (find(out, a.guid) != nullptr) {
            error = manifest + ": a texture name is reserved for a section of the material bundle "
                               "(materials, effects.wgsl, lights)";
            return false;
        }
    }
    std::ranges::move(b.assets, std::back_inserter(out));
    std::ranges::move(b.deps, std::back_inserter(deps));
    return true;
}

bool check_material_textures(const std::vector<AssetInput>& assets, std::string& error) {
    const AssetInput* section = find(assets, guid_of("materials"));
    mat::Table table;
    if (section == nullptr ||
        table.load(section->payload.data(), section->payload.size()) != mat::LoadResult::Ok) {
        error = "the material table does not load";
        return false;
    }
    for (uint32_t m = 0; m < table.count(); ++m) {
        const mat::MaterialRow& material = table.row(m);
        for (uint32_t k = 0; k < material.texture_count; ++k) {
            const mat::TextureRow& row = table.texture(material.texture_first + k);
            const AssetInput* texture = find(assets, row.guid);
            if (texture == nullptr || fits(*texture, row, error)) continue;
            error = std::string("material `") + table.name(material.name_off) + "`, slot `" +
                    table.name(row.name_off) + "`: " + error;
            return false;
        }
    }
    return true;
}

} // namespace asset::bakers
