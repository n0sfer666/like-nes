#include "map_read.hpp"

#include <algorithm>
#include <cstring>
#include <map>

#include "section_names.hpp"
#include "tile_flag_words.hpp"

namespace framework::tilemap {
namespace {

bool name_offset_ok(const core::SectionView& section, uint32_t offset) {
    return offset != 0 && section.text(offset) && section.strings[offset - 1] == '\0' &&
           section.strings[offset] != '\0';
}

bool valid_tags(const core::SectionView& section, const MapRow& row, uint64_t tiles_end,
                std::optional<core::SectionNameRanks>& ranks) {
    if (row.tag_count == 0) return row.tags_offset == 0;
    if (row.tags_offset < tiles_end) return false;
    std::span<const TileTagRecord> tags;
    if (!section.take(row.tags_offset, row.tag_count, tags)) return false;
    const uint64_t tile_count = uint64_t{row.width} * row.height;
    // Validate and rank each pooled name once, even if every tile carries it.
    if (!ranks && !core::section_name_ranks(section, ranks.emplace())) return false;

    std::pair<uint32_t, std::size_t> previous{};
    for (const auto& tag : tags) {
        const auto found = ranks->find(tag.name_offset);
        if (tag.tile >= tile_count || found == ranks->end()) return false;
        const auto key = std::pair{tag.tile, found->second};
        if (key <= previous) return false;
        previous = key;
    }
    return true;
}

bool valid_rows(const core::SectionView& section, std::span<const MapRow> rows) {
    if (rows.empty() || section.strings[0] != '\0') return false;
    uint64_t previous_end = section.rows_end;
    std::optional<core::SectionNameRanks> ranks;
    for (const MapRow& row : rows) {
        const auto tile_count = uint64_t{row.width} * row.height;
        if (tile_count == 0 || tile_count > MAX_MAP_TILES || row.tile_size_raw < 2 ||
            (row.tile_size_raw & 1) != 0 || !name_offset_ok(section, row.name_offset)) return false;
        if (row.tiles_offset < previous_end || row.tiles_offset % alignof(MapRow) != 0) return false;
        std::span<const TileFlags> flags;
        if (!section.take(row.tiles_offset, static_cast<uint32_t>(tile_count), flags) ||
            !std::ranges::all_of(flags, valid_tile_flags)) return false;
        const uint64_t tiles_end = row.tiles_offset + tile_count * sizeof(TileFlags);
        if (!valid_tags(section, row, tiles_end, ranks)) return false;
        previous_end = row.tag_count == 0 ? tiles_end :
            row.tags_offset + uint64_t{row.tag_count} * sizeof(TileTagRecord);
    }
    return true;
}

} // namespace

bool TileMapTable::open(const void* data, std::size_t size) {
    *this = TileMapTable{};
    error_ = "malformed tilemap v2 section";
    uint32_t version = 0;
    if (core::section_version(data, size, MAP_MAGIC, version) && version != MAP_VERSION) {
        error_ = version == 1 ? "tilemap section v1; rebuild the bundle from sources" :
                                 "unsupported tilemap section version";
        return false;
    }
    core::SectionView section;
    if (!core::open_section(data, size, MAP_MAGIC, MAP_VERSION, sizeof(MapRow), alignof(MapRow), section))
        return false;
    const auto rows = section.at<MapRow>(section.header->rows_offset, section.header->count);
    if (!valid_rows(section, rows)) return false;
    section_ = section;
    rows_ = rows;
    error_ = "";
    return true;
}

const char* TileMapTable::name(uint32_t index) const {
    return index < rows_.size() ? section_.strings + rows_[index].name_offset : "";
}

std::optional<TileGrid> TileMapTable::build(uint32_t index) const {
    if (index >= rows_.size()) return std::nullopt;
    const MapRow& row = rows_[index];
    TileGrid grid(Vec2{fix32::from_raw(row.origin_x_raw), fix32::from_raw(row.origin_y_raw)},
                  fix32::from_raw(row.tile_size_raw), row.width, row.height);
    const auto flags = section_.at<TileFlags>(row.tiles_offset, row.width * row.height);
    std::copy(flags.begin(), flags.end(), grid.flags_.begin());
    if (row.tag_count != 0) {
        // Сетка владеет именами, нужными ей после выгрузки секции. Повторы используют одну строку.
        std::map<uint32_t, uint32_t> offsets;
        grid.tags_.reserve(row.tag_count);
        for (const auto& tag : section_.at<TileTagRecord>(row.tags_offset, row.tag_count)) {
            const auto [it, fresh] = offsets.try_emplace(tag.name_offset, static_cast<uint32_t>(grid.tag_strings_.size()));
            if (fresh) {
                grid.tag_strings_.append(section_.strings + tag.name_offset);
                grid.tag_strings_.push_back('\0');
            }
            grid.tags_.push_back({tag.tile, it->second});
        }
    }
    return grid;
}

std::optional<TileGrid> TileMapTable::find(const char* name_wanted) const {
    if (name_wanted == nullptr) return std::nullopt;
    for (uint32_t i = 0; i < count(); ++i)
        if (std::strcmp(name(i), name_wanted) == 0) return build(i);
    return std::nullopt;
}

} // namespace framework::tilemap
