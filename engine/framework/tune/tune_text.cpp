#include "tune_detail.hpp"

#include <algorithm>

#include "platform_fs.hpp"
#include "text_fields.hpp"

namespace framework::tune {
namespace {

using detail::fail;

bool key_ok(std::string_view key) {
    const auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
    return !key.empty() && lower(key.front()) && std::all_of(key.begin(), key.end(), [&](char c) {
        return lower(c) || (c >= '0' && c <= '9') || c == '_';
    });
}

bool range_fields(const std::string& field, Setting& setting) {
    const std::size_t dots = field.find("..");
    if (dots == std::string::npos) return false;
    const std::string after = core::trim(field.substr(dots + 2));
    const std::size_t max_end = after.find_first_of(" \t");
    if (max_end == std::string::npos) return false;
    const std::string step = core::trim(after.substr(max_end));
    if (!step.starts_with("step") || step.size() < 6 || (step[4] != ' ' && step[4] != '\t')) return false;
    return core::parse_fix_full_range(core::trim(field.substr(0, dots)), setting.min) &&
           core::parse_fix_full_range(after.substr(0, max_end), setting.max) &&
           core::parse_fix_full_range(core::trim(step.substr(4)), setting.step);
}

struct ValueLocation {
    std::size_t start = 0, length = 0;
    uint32_t line = 0;
};

bool read_file(const std::string& path, std::string& text, Error& error) {
    if (platform::read_text(path, text, detail::MAX_TEXT_SIZE)) return true;
    error = {path, 0, "cannot read tune file (missing, unreadable or over 1 MiB)"};
    return false;
}

bool read_rows(std::string_view text, Schema schema, Settings& out, Error& error,
               std::string_view edit_key = {}, ValueLocation* location = nullptr) {
    error = {};
    if (text.size() > detail::MAX_TEXT_SIZE) return fail(error, 1, "tune file exceeds 1 MiB");
    std::vector<std::string_view> keys;
    if (!detail::sort_schema(schema, keys, error)) return false;

    Settings rows(keys.size());
    std::size_t start = 0;
    uint32_t line_number = 1;
    while (start < text.size()) {
        const std::size_t newline = text.find('\n', start);
        const std::size_t end = std::min(newline, text.size());
        const std::string line(text.substr(start, end - start));
        const std::string trimmed = core::trim(line);
        if (line.find('\0') != std::string::npos)
            return fail(error, line_number, "unexpected NUL in tune file");
        if (!trimmed.empty() && !trimmed.starts_with('#')) {
            if (trimmed.find_first_of("#\r") != std::string::npos)
                return fail(error, line_number, "unexpected character inside a setting");
            auto fields = core::split_fields(line);
            if (fields.size() != 4 || !key_ok(fields[0]))
                return fail(error, line_number, "expected key | value | min..max step s | description");
            const auto it = std::lower_bound(keys.begin(), keys.end(), fields[0]);
            if (it == keys.end() || *it != fields[0])
                return fail(error, line_number, "key '" + fields[0] + "' is absent from the schema");
            auto& row = rows[static_cast<std::size_t>(it - keys.begin())];
            if (!row.key.empty()) return fail(error, line_number, "duplicate key '" + fields[0] + "'");
            if (!core::parse_fix_full_range(fields[1], row.value) || !range_fields(fields[2], row))
                return fail(error, line_number, "invalid decimal value, bounds or step");
            if (const char* reason = detail::value_error(row.value, row.min, row.max, row.step))
                return fail(error, line_number, reason);
            if (location && fields[0] == edit_key) {
                const auto value = line.find_first_not_of(" \t\r", line.find('|') + 1);
                *location = {start + value, fields[1].size(), line_number};
            }
            row.key = std::move(fields[0]);
            row.description = std::move(fields[3]);
        }
        start = end;
        if (newline != std::string_view::npos) {
            ++start;
            ++line_number;
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].key.empty())
            return fail(error, line_number, "missing key '" + std::string(keys[i]) + "' at end of file");
    }
    out = std::move(rows);
    return true;
}

} // namespace

bool detail::sort_schema(Schema schema, std::vector<std::string_view>& keys, Error& error) {
    if (schema.empty() || schema.size() > MAX_KEYS)
        return fail(error, 1, "the tune schema must have 1 to 4096 keys");
    keys.assign(schema.begin(), schema.end());
    std::sort(keys.begin(), keys.end());
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (!key_ok(keys[i])) return fail(error, 1, "invalid key in tune schema");
        if (i != 0 && keys[i - 1] == keys[i]) return fail(error, 1, "duplicate key in tune schema");
    }
    return true;
}

bool parse(std::string_view text, Schema schema, Settings& out, Error& error) {
    return read_rows(text, schema, out, error);
}

bool load(const std::string& path, Schema schema, Settings& out, Error& error) {
    std::string text;
    if (!read_file(path, text, error)) return false;
    if (parse(text, schema, out, error)) return true;
    error.path = path;
    return false;
}

const Setting* find(const Settings& settings, std::string_view key) {
    const auto it = std::lower_bound(settings.begin(), settings.end(), key,
                                     [](const Setting& row, std::string_view k) { return row.key < k; });
    return it == settings.end() || it->key != key ? nullptr : &*it;
}

std::string format_value(fix32 value) {
    const int64_t raw = value.raw;
    const int64_t magnitude = raw < 0 ? -raw : raw;
    // Six decimal places round-trip every Q16.16 value through the decimal reader.
    constexpr int64_t scale = 1000000;
    const int64_t decimal = (magnitude * scale + fix32::ONE / 2) / fix32::ONE;
    std::string out = raw < 0 ? "-" : "";
    out += std::to_string(decimal / scale);
    if (const int64_t fraction = decimal % scale; fraction != 0) {
        std::string digits = std::to_string(scale + fraction).substr(1);
        while (digits.back() == '0') digits.pop_back();
        out += "." + digits;
    }
    return out;
}

bool edit_value(std::string_view text, Schema schema, std::string_view key, fix32 value,
                std::string& out, Error& error) {
    ValueLocation location;
    Settings parsed;
    if (!read_rows(text, schema, parsed, error, key, &location)) return false;
    const Setting* row = find(parsed, key);
    if (!row) return fail(error, 1, "key to edit is absent from the schema");
    if (const char* reason = detail::value_error(value, row->min, row->max, row->step))
        return fail(error, location.line, reason);
    std::string edited(text);
    if (value != row->value) edited.replace(location.start, location.length, format_value(value));
    if (edited.size() > detail::MAX_TEXT_SIZE) return fail(error, location.line, "tune file exceeds 1 MiB");
    out = std::move(edited);
    return true;
}

bool save_value(const std::string& path, Schema schema, std::string_view key, fix32 value, Error& error) {
    std::string text, edited;
    if (!read_file(path, text, error)) return false;
    if (!edit_value(text, schema, key, value, edited, error)) {
        error.path = path;
        return false;
    }
    if (edited == text) return true;
    const auto* bytes = reinterpret_cast<const uint8_t*>(edited.data());
    if (platform::write_atomic(path, {bytes, edited.size()})) return true;
    error = {path, 0, "cannot atomically save tune file"};
    return false;
}

} // namespace framework::tune
