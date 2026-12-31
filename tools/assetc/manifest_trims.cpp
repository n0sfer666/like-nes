#include "manifest_trims.hpp"

#include <array>
#include <cstdio>
#include <map>

#include "bakers.hpp"
#include "trim_bake.hpp"

namespace asset::manifest {
namespace {

using framework::graphics::ClipFrameSrc;
using framework::graphics::ClipSrc;
using framework::graphics::TrimCell;
using framework::graphics::TrimCount;
using framework::graphics::TrimRow;

struct Total {
    uint32_t cells = 0, meshes = 0;
    TrimCount count;
};

std::string share(uint64_t part, uint64_t whole) {
    const uint64_t tenths = whole == 0 ? 0 : (part * 1000 + whole / 2) / whole;
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "%";
}

void report(const std::string& name, const char* what, const Total& t) {
    if (t.cells == 0) return;
    const TrimCount& c = t.count;
    std::printf("[assetc] trim %s: %s, %u of %u trimmed, empty pixels %s -> %s\n", name.c_str(), what, t.meshes, t.cells,
                share(c.cell - c.seen, c.cell).c_str(), share(c.mesh - c.seen, c.mesh).c_str());
}

class Cutter {
public:
    Cutter(const TrimSource& source, std::vector<TrimRow>& rows) : source_(source), rows_(rows) {}

    uint16_t cut(const TrimCell& cell, Total& total) {
        const auto [known, fresh] = numbers_.try_emplace({cell.x, cell.y, cell.w, cell.h}, framework::graphics::NO_TRIM);
        if (!fresh) return known->second;
        TrimRow row;
        TrimCount count;
        const bool saves = framework::graphics::trim_cell({source_.rgba, source_.w, source_.h}, cell, row, count);
        ++total.cells;
        total.count.cell += count.cell;
        total.count.seen += count.seen;
        total.count.mesh += count.mesh;
        if (!saves) return known->second;
        ++total.meshes;
        row.texture_guid = source_.guid;
        rows_.push_back(row);
        return known->second = static_cast<uint16_t>(rows_.size());
    }

private:
    const TrimSource& source_;
    std::vector<TrimRow>& rows_;
    std::map<std::array<uint32_t, 4>, uint16_t> numbers_;
};

TrimCell cell_of(const ClipFrameSrc& f) {
    return f.rotated ? TrimCell{f.x, f.y, f.h, f.w} : TrimCell{f.x, f.y, f.w, f.h};
}

} // namespace

void gather_trim(const Record& record, const AssetInput& texture, Trims& out) {
    out.push_back({record.name, record.line, texture.guid, texture.tex_w, texture.tex_h, texture.payload});
}

bool finish_trims(Bake& bake, const Trims& sources, std::span<ClipSrc> clips) {
    std::vector<TrimRow> rows;
    for (const TrimSource& s : sources) {
        Cutter cutter(s, rows);
        Total whole, frames;
        cutter.cut({0, 0, s.w, s.h}, whole);
        for (ClipSrc& c : clips) {
            if (c.texture_guid != s.guid) continue;
            for (ClipFrameSrc& f : c.frames) f.trim = cutter.cut(cell_of(f), frames);
        }
        if (rows.size() > framework::graphics::MAX_TRIMS)
            return bake_fail(bake, s.line, "the bundle needs " + std::to_string(rows.size()) +
                                               " trim meshes, allowed 65535; leave `trim` to the largest sheets");
        report(s.name, "whole picture", whole);
        report(s.name, "clip frames", frames);
    }
    if (rows.empty()) return true;
    std::vector<uint8_t> table;
    std::string why;
    if (!framework::graphics::bake_trims(rows, table, why)) return bake_fail(bake, sources.back().line, why);
    bakers::push_table("trims", std::move(table), bake.assets);
    return true;
}

} // namespace asset::manifest
