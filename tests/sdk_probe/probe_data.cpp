#include "probe_data.hpp"

#include "bundle_lookup.hpp"
#include "hash.hpp"
#include "platform_fs.hpp"

namespace probe {
namespace {

constexpr std::size_t MAX_BUNDLE = 1024 * 1024;

bool section(const asset::BundleView& bundle, std::string_view name, std::span<const uint8_t>& out,
             std::string& error) {
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    if (asset::raw_table(bundle, asset::fnv1a(name.data(), name.size()), data, size) != asset::LookupFault::Ok) {
        error = "no section " + std::string(name);
        return false;
    }
    out = {data, size};
    return true;
}

} // namespace

bool Data::open(const std::string& path, std::string& error) {
    if (!platform::read_bytes_capped(path, bytes_, MAX_BUNDLE) || !bundle_.open(bytes_.data(), bytes_.size(), false)) {
        error = "cannot read " + path;
        return false;
    }
    std::span<const uint8_t> raw;
    std::array<framework::tune::Settings, TOPICS.size()> topics;
    for (std::size_t i = 0; i < TOPICS.size(); ++i) {
        framework::tune::Error issue;
        if (!section(bundle_, TOPICS[i].name, raw, error)) return false;
        if (!framework::tune::open(raw, TOPICS[i].keys, topics[i], issue)) {
            error = std::string(TOPICS[i].name) + ": " + issue.message;
            return false;
        }
    }
    if (!decode(topics, tuning_, error) || !section(bundle_, "clips", raw, error)) return false;
    if (!clips_.open(raw.data(), raw.size())) {
        error = clips_.last_error();
        return false;
    }
    if (!section(bundle_, "trims", raw, error)) return false;
    if (trims_.open(raw.data(), raw.size())) return true;
    error = "the trims section is broken";
    return false;
}

} // namespace probe
