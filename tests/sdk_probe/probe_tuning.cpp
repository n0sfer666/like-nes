#include "probe_tuning.hpp"

#include "probe_world.hpp"

namespace probe {

bool decode(std::span<const framework::tune::Settings> topics, Tuning& out, std::string& error) {
    if (topics.size() != TOPICS.size()) {
        error = "incomplete tuning set";
        return false;
    }
    Tuning next;
    for (std::size_t i = 0; i < TOPICS.size(); ++i) {
        for (const Field& field : TOPICS[i].fields) {
            const framework::tune::Setting* setting = framework::tune::find(topics[i], field.key);
            if (setting == nullptr) {
                error = std::string(TOPICS[i].filename) + ": no value for " + std::string(field.key);
                return false;
            }
            next.*field.member = setting->value;
        }
    }
    if (next.width < next.spacing * fix32::from_int(BODY_COUNT)) {
        error = "layout.tune: bodies do not fit the width";
        return false;
    }
    out = next;
    return true;
}

std::vector<framework::tune::Source> tuning_sources() {
    std::vector<framework::tune::Source> sources;
    for (const Topic& topic : TOPICS)
        sources.push_back({std::string(topic.filename), {topic.keys.begin(), topic.keys.end()}});
    return sources;
}

} // namespace probe
