#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "fixed.hpp"

namespace framework::tune {

using Schema = std::span<const std::string_view>;

struct Setting {
    std::string key;
    fix32 value, min, max, step;
    std::string description;
};

using Settings = std::vector<Setting>;

struct Error {
    std::string path;
    uint32_t line = 0;
    std::string message;
};

// A successful read publishes settings sorted by key. On failure, out is left intact.
bool parse(std::string_view text, Schema schema, Settings& out, Error& error);
bool load(const std::string& path, Schema schema, Settings& out, Error& error);
const Setting* find(const Settings& settings, std::string_view key);

// The locale-independent decimal spelling rounds back to the same Q16.16 value.
std::string format_value(fix32 value);
bool edit_value(std::string_view text, Schema schema, std::string_view key, fix32 value,
                std::string& out, Error& error);
// The editor is the single writer of a topic. Replace the file atomically after validating it.
bool save_value(const std::string& path, Schema schema, std::string_view key, fix32 value, Error& error);

bool bake(std::string_view text, Schema schema, std::vector<uint8_t>& out, Error& error);
bool open(std::span<const uint8_t> bytes, Schema schema, Settings& out, Error& error);

} // namespace framework::tune
