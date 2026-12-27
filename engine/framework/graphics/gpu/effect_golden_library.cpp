#include "effect_golden_library.hpp"

#include <algorithm>

#include "material_bake.hpp"
#include "platform_fs.hpp"

namespace effect_golden {
namespace {

constexpr const char* REVERSED = R"(material | dissolve | fs_dissolve | alpha
param | edge_color | color | raw | 1, 1, 1, 1
param | threshold | scalar | fraction | 0
param | edge | scalar | fraction | 0.1
tex | noise | noise_rgba | 1 | data

material | outline | fs_outline | alpha
param | color | color | raw | 1, 1, 1, 1
param | thickness | scalar | pixels | 1

material | flash | fs_flash | alpha
param | tint | color | raw | 1, 1, 1, 1
param | strength | scalar | fraction | 0
)";

bool bake(const std::string& source, const std::string& dir, Library& out) {
    mat::BakeError err;
    return platform::read_text(dir + "/sprite_effects.wgsl", out.wgsl) &&
           mat::bake_materials(source, out.bytes, err) &&
           out.table.load(out.bytes.data(), out.bytes.size()) == mat::LoadResult::Ok;
}

} // namespace

bool load(const std::string& dir, Library& out) {
    std::string source;
    return platform::read_text(dir + "/library.mat", source) && bake(source, dir, out);
}

bool load_reversed(const std::string& dir, Library& out) { return bake(REVERSED, dir, out); }

bool load_unmarked(const std::string& dir, Library& out) {
    std::string source = REVERSED;
    const std::string mark = " | data";
    const std::size_t at = source.find(mark);
    return at != std::string::npos && bake(source.erase(at, mark.size()), dir, out);
}

bool load_mixed(const std::string& dir, Library& out) {
    const std::string source = REVERSED;
    return bake(source + "\nmaterial | glow | fs_flash | alpha\ntex | noise | noise_rgba | 1\n", dir, out);
}

void spoil(Library& library) {
    std::fill(library.bytes.begin(), library.bytes.end(), uint8_t{0xff});
    std::fill(library.wgsl.begin(), library.wgsl.end(), '?');
}

} // namespace effect_golden
