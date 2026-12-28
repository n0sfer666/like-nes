#include "map_bake.hpp"

#include <algorithm>

#include "platform_fs.hpp"
#include "section_bake.hpp"
#include "text_fields.hpp"
#include "tile_flag_words.hpp"

namespace framework::tilemap {
namespace {

bool refuse(MapBakeError& err, const std::string& message) {
    err.line = 0;
    err.message = message;
    return false;
}

bool check_maps(std::span<const ParsedMap> maps, MapBakeError& err) {
    if (maps.empty()) return refuse(err, "no map to bake");
    if (maps.size() > (UINT32_MAX - sizeof(MapHeader)) / sizeof(MapRow))
        return refuse(err, "too many maps for the section");
    for (std::size_t i = 0; i < maps.size(); ++i) {
        const ParsedMap& m = maps[i];
        if (m.name.empty() || m.name.find('\0') != std::string::npos)
            return refuse(err, "a map needs a name without NUL bytes");
        for (std::size_t j = 0; j < i; ++j)
            if (maps[j].name == m.name) return refuse(err, "map '" + m.name + "' is declared twice");
        const uint64_t tiles = static_cast<uint64_t>(m.width) * m.height;
        if (m.width == 0 || m.height == 0 || tiles > MAX_MAP_TILES)
            return refuse(err, "map '" + m.name + "' has a size the format cannot hold");
        if (m.flags.size() != static_cast<std::size_t>(m.width) * m.height)
            return refuse(err, "map '" + m.name + "' has flags for a different size");
        if (m.tile_size.raw < 2 || (m.tile_size.raw & 1) != 0)
            return refuse(err, "map '" + m.name + "' has a tile size the grid would change");
        if (!std::all_of(m.flags.begin(), m.flags.end(), valid_tile_flags))
            return refuse(err, "map '" + m.name + "' contains invalid collision flags");
    }
    return true;
}

bool add_tags(const ParsedMap& map, core::SectionBuilder& builder, MapRow& row, MapBakeError& error) {
    if (map.tags.empty()) return true;
    std::vector<std::pair<uint32_t, std::size_t>> ordered;
    std::vector<const std::string*> names;
    for (const auto& [name, tiles] : map.tags) {
        if (!core::ascii_identifier(name))
            return refuse(error, "map '" + map.name + "' has an invalid tile tag '" + name + "'");
        if (tiles.size() > UINT32_MAX / sizeof(TileTagRecord) - ordered.size())
            return refuse(error, "map '" + map.name + "' has too many tile tags");
        for (uint32_t tile : tiles) {
            if (tile >= map.flags.size())
                return refuse(error, "map '" + map.name + "' has a tile tag outside the grid");
            ordered.emplace_back(tile, names.size());
        }
        names.push_back(&name);
    }
    if (ordered.empty()) return true;
    std::sort(ordered.begin(), ordered.end());

    std::vector<uint32_t> offsets(names.size());
    std::vector<TileTagRecord> tags;
    tags.reserve(ordered.size());
    for (const auto& [tile, rank] : ordered) {
        uint32_t& offset = offsets[rank];
        if (offset == 0) offset = builder.text(*names[rank]);
        if (!tags.empty() && tags.back().tile == tile && tags.back().name_offset == offset)
            return refuse(error, "map '" + map.name + "' repeats tile tag '" + *names[rank] + "'");
        tags.push_back({tile, offset});
    }
    row.tags_offset = builder.block(tags.data(), tags.size() * sizeof(TileTagRecord), alignof(TileTagRecord));
    row.tag_count = static_cast<uint32_t>(tags.size());
    return true;
}

} // namespace

bool bake_maps(const std::string& text, std::vector<uint8_t>& out, MapBakeError& err) {
    std::vector<ParsedMap> maps;
    if (!parse_maps(text, maps, err)) return false;
    return bake_maps(std::span<const ParsedMap>(maps), out, err);
}

bool bake_maps(std::span<const ParsedMap> maps, std::vector<uint8_t>& out, MapBakeError& err) {
    if (!check_maps(maps, err)) return false;
    core::SectionBuilder builder(maps.size() * sizeof(MapRow));
    std::vector<MapRow> rows;
    rows.reserve(maps.size());
    for (const auto& map : maps) {
        MapRow row{};
        row.name_offset = builder.text(map.name);
        row.origin_x_raw = map.origin.x.raw;
        row.origin_y_raw = map.origin.y.raw;
        row.tile_size_raw = map.tile_size.raw;
        row.width = map.width;
        row.height = map.height;
        row.tiles_offset = builder.block(map.flags.data(), map.flags.size() * sizeof(TileFlags), alignof(MapRow));
        if (!add_tags(map, builder, row, err)) return false;
        rows.push_back(row);
    }
    err.line = 0;
    return builder.finish(MAP_MAGIC, MAP_VERSION, static_cast<uint32_t>(rows.size()), rows.data(), out, err.message);
}

namespace {

bool read_source(const std::string& path, std::string& text, MapBakeError& err) {
    if (platform::read_text(path, text)) return true;
    err.line = 0;
    err.message = "cannot read " + path;
    return false;
}

} // namespace

bool bake_maps_file(const std::string& path, std::vector<uint8_t>& out, MapBakeError& err) {
    std::string text;
    if (!read_source(path, text, err)) return false;
    return bake_maps(text, out, err);
}

// Разбор файла без сборки байтов: гейт живого бандла сверяет сетку с ИСХОДНИКОМ, и таблица ему для
// этого не нужна — а перепечь её ради сверки значило бы сверять бандл с бандлом.
bool parse_maps_file(const std::string& path, std::vector<ParsedMap>& out, MapBakeError& err) {
    std::string text;
    if (!read_source(path, text, err)) return false;
    return parse_maps(text, out, err);
}

} // namespace framework::tilemap
