#include <cstdio>
#include <string_view>

#include "assetc_manifest_mode.hpp"
#include "assetc_tune.hpp"
#include "bundle_lookup.hpp"
#include "hash.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"

namespace {

constexpr std::string_view KEYS[] = {"level"};

bool bake_topic(const char* name, const std::string& text, std::span<const framework::graphics::ClipSrc>,
                std::vector<uint8_t>& table, asset::manifest::KindError& error) {
    if (std::string_view(name) != "demo") {
        error = {0, "unknown tune topic"};
        return false;
    }
    return asset::manifest::bake_tune(text, KEYS, table, error);
}

bool read_topic(const char* path) {
    std::vector<uint8_t> bytes;
    asset::BundleView bundle;
    if (!platform::read_bytes(path, bytes) || !bundle.open(bytes.data(), bytes.size(), false)) return false;
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    if (asset::raw_table(bundle, asset::fnv1a_str("demo"), data, size) != asset::LookupFault::Ok) return false;
    framework::tune::Settings values;
    framework::tune::Error error;
    if (!framework::tune::open({data, size}, KEYS, values, error)) return false;
    const auto* setting = framework::tune::find(values, "level");
    return setting && setting->value == fix32::from_int(3);
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    if (argc == 3 && std::string_view(argv[1]) == "--read") {
        const bool ok = read_topic(argv[2]);
        std::printf("assetc-tune: %s\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }
    const asset::manifest::Kind kinds[] = {{"tune", ".tune", bake_topic}};
    return asset::manifest::run_manifest(argc, argv, kinds);
}
