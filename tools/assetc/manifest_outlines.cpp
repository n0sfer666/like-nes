#include "manifest_outlines.hpp"

#include <cstdio>
#include <string_view>
#include <utility>

#include "bakers.hpp"
#include "platform_fs.hpp"
#include "shape_import.hpp"

namespace asset::manifest {
namespace {

constexpr size_t MAX_SHAPE_BYTES = 4u << 20;

void report(const framework::graphics::ShapeSrc& s) {
    std::printf("[assetc] shape %s: points %u -> %u, %zu vertices, %zu triangles\n", s.name.c_str(), s.points_drawn,
                s.points_kept, s.vertices.size(), s.indices.size() / 3);
}

}

bool gather_outlines(Bake& b, const Record& r, const std::string& file, Outlines& out) {
    out.line = r.line;
    std::vector<uint8_t> bytes;
    if (!platform::read_bytes_capped(file, bytes, MAX_SHAPE_BYTES))
        return bake_fail(b, r.line, "cannot read " + file + " (missing, unreadable or over 4 MiB)");
    std::vector<framework::graphics::ShapeSrc> got;
    std::string why;
    if (!framework::graphics::import_shapes(file, std::string(bytes.begin(), bytes.end()), got, why))
        return bake_fail(b, r.line, why);
    for (framework::graphics::ShapeSrc& s : got) {
        const auto [first, fresh] = out.files.emplace(s.name, file);
        if (!fresh)
            return bake_fail(b, r.line, file + ": shape '" + s.name + "' is already declared in " + first->second);
        report(s);
        out.shapes.push_back(std::move(s));
    }
    return true;
}

bool finish_outlines(Bake& b, const Outlines& outlines) {
    if (outlines.shapes.empty()) return true;
    std::vector<uint8_t> table;
    std::string why;
    if (!framework::graphics::bake_shapes(outlines.shapes, table, why)) return bake_fail(b, outlines.line, why);
    bakers::push_table("shapes", std::move(table), b.assets);
    return true;
}
}
