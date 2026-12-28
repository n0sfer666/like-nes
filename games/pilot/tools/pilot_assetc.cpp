#include "assetc_manifest_mode.hpp"
#include "assetc_tune.hpp"
#include "platform_args.hpp"
#include "tuning_schema.hpp"

namespace {

bool bake_topic(const char* name, const std::string& text, std::span<const framework::graphics::ClipSrc>,
                std::vector<uint8_t>& table, asset::manifest::KindError& error) {
    for (const auto& topic : pilot::TOPICS)
        if (topic.name == name) return asset::manifest::bake_tune(text, topic.keys, table, error);
    error = {0, "unknown Pilot tune topic"};
    return false;
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    const asset::manifest::Kind kinds[] = {{"tune", ".tune", bake_topic}};
    return asset::manifest::run_manifest(argc, argv, kinds);
}
