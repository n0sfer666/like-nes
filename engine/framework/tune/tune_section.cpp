#include "tune_detail.hpp"

#include <cstring>
#include <utility>

#include "section_bake.hpp"
#include "section_open.hpp"

namespace framework::tune {
namespace {

using detail::fail;

constexpr uint8_t MAGIC[4] = {'L', 'N', 'T', 'U'};
constexpr uint32_t VERSION = 1;

struct Row {
    uint32_t key, description;
    int32_t value, min, max, step;
};
static_assert(sizeof(Row) == 24);

bool read_string(const core::SectionView& section, uint32_t offset, std::string_view& out) {
    if (!section.text(offset) || (offset != 0 && section.strings[offset - 1] != '\0')) return false;
    const char* text = section.strings + offset;
    const auto* end = static_cast<const char*>(std::memchr(text, '\0', section.strings_size - offset));
    if (!end) return false;
    out = {text, static_cast<std::size_t>(end - text)};
    return true;
}

} // namespace

bool bake(std::string_view text, Schema schema, std::vector<uint8_t>& out, Error& error) {
    Settings parsed;
    if (!parse(text, schema, parsed, error)) return false;
    core::SectionBuilder section(parsed.size() * sizeof(Row));
    std::vector<Row> rows;
    rows.reserve(parsed.size());
    for (const auto& s : parsed)
        rows.push_back({section.text(s.key), section.text(s.description), s.value.raw, s.min.raw, s.max.raw, s.step.raw});
    return section.finish(MAGIC, VERSION, static_cast<uint32_t>(rows.size()), rows.data(), out, error.message);
}

bool open(std::span<const uint8_t> bytes, Schema schema, Settings& out, Error& error) {
    error = {};
    std::vector<std::string_view> keys;
    if (!detail::sort_schema(schema, keys, error)) return false;

    core::SectionView section;
    if (!core::open_section(bytes.data(), bytes.size(), MAGIC, VERSION, sizeof(Row), alignof(Row), section))
        return fail(error, 0, "invalid tune section header");
    const auto& h = *section.header;
    if (h.total_size != bytes.size() || h.strings_offset != section.rows_end || section.strings[0] != '\0' ||
        section.strings_size > detail::MAX_TEXT_SIZE)
        return fail(error, 0, "invalid tune section layout");
    if (h.count != keys.size()) return fail(error, 0, "tune section does not match the schema");

    Settings parsed;
    parsed.reserve(keys.size());
    std::size_t string_bytes = 0;
    for (const Row& row : section.at<Row>(h.rows_offset, h.count)) {
        std::string_view key, description;
        if (!read_string(section, row.key, key) || key != keys[parsed.size()])
            return fail(error, 0, "invalid or unexpected key in tune section");
        if (!read_string(section, row.description, description) || description.find_first_of("|#\r\n") != description.npos)
            return fail(error, 0, "invalid description in tune section");
        string_bytes += key.size() + description.size();
        if (string_bytes > detail::MAX_TEXT_SIZE)
            return fail(error, 0, "decoded tune strings exceed 1 MiB");
        const fix32 value = fix32::from_raw(row.value), min = fix32::from_raw(row.min);
        const fix32 max = fix32::from_raw(row.max), step = fix32::from_raw(row.step);
        if (const char* reason = detail::value_error(value, min, max, step)) return fail(error, 0, reason);
        parsed.push_back({std::string(key), value, min, max, step, std::string(description)});
    }
    out = std::move(parsed);
    return true;
}

} // namespace framework::tune
