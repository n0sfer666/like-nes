#include "material_bundle.hpp"

#include <algorithm>
#include <cstddef>

#include "bundle_lookup.hpp"
#include "hash.hpp"

namespace render {
namespace {

using asset::LookupFault;

bool read_table(const asset::BundleView& bundle, const std::string& name, const uint8_t*& data,
                size_t& size, std::string& error) {
    const LookupFault fault =
        asset::raw_table(bundle, asset::fnv1a(name.data(), name.size()), data, size);
    if (fault == LookupFault::Ok) return true;
    error = "section `" + name + "`: " + asset::lookup_fault_name(fault);
    return false;
}

const char* use_name(bool data) { return data ? "data" : "colour"; }

std::string slot_label(const mat::Table& table, uint32_t row, const mat::TextureRow& wanted) {
    return std::string("`") + table.name(table.row(row).name_off) + "`: slot `" + table.name(wanted.name_off) + "`";
}

bool read_texture(const asset::BundleView& own, const asset::BundleView* library, uint32_t row,
                  const mat::TextureRow& wanted, BundleMaterials& out, std::string& error) {
    const bool drawn = wanted.binding == AUX_BINDING;
    asset::RgbaView view;
    LookupFault fault = asset::raw_rgba8(own, wanted.guid, view);
    if (fault == LookupFault::Missing && library != nullptr)
        fault = asset::raw_rgba8(*library, wanted.guid, view);
    if (fault == LookupFault::Missing && !drawn) return true;
    if (fault != LookupFault::Ok) {
        error = slot_label(out.table, row, wanted) + ": texture is " + asset::lookup_fault_name(fault);
        return false;
    }
    if (!same_use(out.table, row, wanted, view.data, error)) return false;
    const bool known = std::ranges::any_of(
        out.textures, [&](const MaterialTexture& t) { return t.guid == wanted.guid; });
    if (drawn && !known)
        out.textures.push_back({wanted.guid, view.pixels, view.width, view.height, view.data});
    return true;
}

} // namespace

bool same_use(const mat::Table& table, uint32_t row, const mat::TextureRow& wanted, bool data,
              std::string& error) {
    const bool wants_data = (wanted.flags & mat::TEXTURE_DATA) != 0;
    if (wants_data == data) return true;
    error = slot_label(table, row, wanted) + " expects a " + use_name(wants_data) +
            " texture, the bundle has a " + use_name(data) + " one";
    return false;
}

bool read_materials(const asset::BundleView& own, const asset::BundleView* library,
                    BundleMaterials& out, std::string& error) {
    out = BundleMaterials{};
    const uint8_t* table = nullptr;
    const uint8_t* wgsl = nullptr;
    size_t table_size = 0;
    size_t wgsl_size = 0;
    if (!read_table(own, "materials", table, table_size, error)) return false;
    if (!read_table(own, "effects.wgsl", wgsl, wgsl_size, error)) return false;
    if (wgsl_size == 0 || wgsl[wgsl_size - 1] != 0) {
        error = "section `effects.wgsl` has no terminating zero";
        return false;
    }
    const mat::LoadResult loaded = out.table.load(table, table_size);
    if (loaded != mat::LoadResult::Ok) {
        error = std::string("section `materials`: ") + mat::load_reason(loaded);
        return false;
    }
    out.wgsl = reinterpret_cast<const char*>(wgsl);
    for (uint32_t row = 0; row < out.table.count(); ++row) {
        for (uint8_t binding = AUX_BINDING; binding < mat::MAX_TEXTURES; ++binding) {
            const int32_t at = out.table.texture_at(row, binding);
            if (at < 0) continue;
            const mat::TextureRow& wanted = out.table.texture(static_cast<uint32_t>(at));
            if (!read_texture(own, library, row, wanted, out, error)) return false;
        }
    }
    return true;
}

} // namespace render
