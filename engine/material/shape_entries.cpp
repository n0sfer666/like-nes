#include "shape_entries.hpp"

#include "field_wgsl.hpp"
#include "mesh_wgsl.hpp"
#include "ribbon_cover_wgsl.hpp"
#include "ribbon_dash_wgsl.hpp"
#include "ribbon_segment_wgsl.hpp"
#include "ribbon_texture_wgsl.hpp"
#include "ribbon_wgsl.hpp"
#include "shape_effect_wgsl.hpp"
#include "shape_pipeline.hpp"

namespace mat {

std::string shape_prologue(WGPUTextureFormat target) {
    return render::shape_source(target) + render::FIELD_DISTANCE_WGSL + render::FIELD_SHAPE_WGSL + render::MESH_WGSL +
           render::SHAPE_EFFECT_WGSL + render::MESH_EFFECT_WGSL + render::FIELD_EFFECT_WGSL +
           render::RIBBON_SHAPE_WGSL + render::RIBBON_OUT_WGSL + render::RIBBON_SEGMENT_WGSL +
           render::RIBBON_PLACE_WGSL + render::RIBBON_VERTEX_WGSL + render::RIBBON_COVER_WGSL +
           render::RIBBON_WAY_WGSL + render::RIBBON_DASH_WGSL + render::RIBBON_TEXTURE_WGSL +
           render::RIBBON_SPOT_WGSL + render::RIBBON_EFFECT_WGSL;
}

std::string mesh_entry(const std::string& entry) { return "mesh_entry_" + entry; }

std::string field_entry(const std::string& entry) { return "field_entry_" + entry; }

std::string ribbon_entry(const std::string& entry) { return "ribbon_entry_" + entry; }

std::string once_entry(const std::string& entry) { return "ribbon_once_entry_" + entry; }

namespace {

const detail::EntryWrapper WRAPPERS[] = {
    [](const std::string& entry) {
        return "@fragment fn " + mesh_entry(entry) + "(in: MeshEffectOut) -> @location(0) vec4<f32> { return mesh_result(" +
               entry + "(mesh_sprite(in)), in); }";
    },
    [](const std::string& entry) {
        return "@fragment fn " + field_entry(entry) +
               "(in: FieldEffectOut) -> @location(0) vec4<f32> { return field_result(" + entry + "(field_sprite(in)), in); }";
    },
    [](const std::string& entry) {
        return "@fragment fn " + ribbon_entry(entry) +
               "(in: RibbonOut) -> @location(0) vec4<f32> { return ribbon_result(" + entry + "(ribbon_sprite(in)), in); }";
    },
    [](const std::string& entry) {
        return "@fragment fn " + once_entry(entry) +
               "(in: RibbonOut) -> @location(0) vec4<f32> { return ribbon_once_result(" + entry +
               "(ribbon_sprite(in)), in); }";
    }};

} // namespace

std::span<const detail::EntryWrapper> shape_wrappers(const render::PassFormat& target) {
    return std::span(WRAPPERS).first(target.stencilled() ? 4 : 3);
}

} // namespace mat
