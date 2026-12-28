#include "tuning_schema.hpp"

#include "bundle_lookup.hpp"
#include "hash.hpp"
#include "platform_fs.hpp"

namespace pilot {
namespace {

using framework::tune::Settings;

template <typename T, std::size_t N>
bool read_fields(const Settings& data, const Topic& topic, const Field<T> (&fields)[N], T& out, std::string& error) {
    for (const auto& field : fields) {
        const auto* setting = framework::tune::find(data, field.key);
        if (!setting || setting->value < fix32::from_int(field.min) ||
            fix32::from_int(field.max) < setting->value || (field.whole && setting->value.raw % fix32::ONE != 0)) {
            error = std::string(topic.filename) + ": invalid game value for " + std::string(field.key);
            return false;
        }
        out.*field.member = setting->value;
    }
    return true;
}

} // namespace

bool decode_balance(std::span<const Settings> topics, Balance& out, std::string& error) {
    Balance b;
    if (topics.size() != std::size(TOPICS)) {
        error = "incomplete tuning set";
        return false;
    }
    if (!read_fields(topics[0], TOPICS[0], FIGHTER_FIELDS, b.fighters, error) ||
        !read_fields(topics[1], TOPICS[1], ENEMY_FIELDS, b.enemies, error) || !read_fields(topics[2], TOPICS[2], WAVE_FIELDS, b.wave, error) ||
        !read_fields(topics[3], TOPICS[3], CONTROL_FIELDS, b.controls, error) || !read_fields(topics[4], TOPICS[4], CAMERA_FIELDS, b.camera, error))
        return false;
    const auto& f = b.fighters;
    if (f.gravity.raw <= 0 || f.jump_vy.raw / f.gravity.raw > 90) {
        error = "fighters.tune: jump_vy/gravity exceeds the jump duration limit";
        return false;
    }
    if (f.first_open.raw <= f.first_hit.raw || f.first_open.raw >= f.first_ticks.raw ||
        f.second_open.raw <= f.second_hit.raw || f.second_open.raw >= f.second_ticks.raw ||
        f.third_hit.raw >= f.third_ticks.raw) {
        error = "fighters.tune: strike windows must be within the attack and open after contact";
        return false;
    }
    if (b.enemies.attack_hit.raw >= b.enemies.attack_ticks.raw) {
        error = "enemies.tune: attack_hit must be earlier than attack_ticks";
        return false;
    }
    if (b.controls.pad_deadzone.raw >= fix32::ONE) {
        error = "controls.tune: pad_deadzone must be below 1";
        return false;
    }
    out = b;
    error.clear();
    return true;
}

bool load_balance(const std::string& path, Balance& out, std::string& error) {
    std::vector<uint8_t> bytes;
    asset::BundleView bundle;
    if (!platform::read_bytes_capped(path, bytes, 2 * 1024 * 1024) || !bundle.open(bytes.data(), bytes.size(), false)) {
        error = path + ": cannot read Pilot bundle";
        return false;
    }
    std::array<Settings, std::size(TOPICS)> topics;
    for (std::size_t i = 0; i < topics.size(); ++i) {
        const auto& topic = TOPICS[i];
        const uint8_t* data = nullptr;
        std::size_t size = 0;
        framework::tune::Error issue;
        if (asset::raw_table(bundle, asset::fnv1a(topic.name.data(), topic.name.size()), data, size) != asset::LookupFault::Ok ||
            !framework::tune::open({data, size}, topic.keys, topics[i], issue)) {
            error = path + ": " + std::string(topic.name) + ": " +
                    (issue.message.empty() ? "missing tune section" : issue.message);
            return false;
        }
    }
    if (decode_balance(topics, out, error)) return true;
    error = path + ": " + error;
    return false;
}

std::vector<framework::tune::Source> tuning_sources() {
    std::vector<framework::tune::Source> sources;
    for (const auto& topic : TOPICS) {
        auto& source = sources.emplace_back();
        source.filename = topic.filename;
        source.keys.assign(topic.keys.begin(), topic.keys.end());
    }
    return sources;
}

} // namespace pilot
