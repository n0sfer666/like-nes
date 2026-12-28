#include "fuzz_target.hpp"
#include "tune.hpp"

namespace fuzz {
namespace {

namespace tune = framework::tune;

constexpr std::string_view SCHEMA[] = {"level", "speed"};
constexpr std::string_view TEXT =
    "# tune\r\nlevel | 3 | 0..8 step 1 | A range\r\nspeed | .5 | -2..2 step .5 | A velocity\r\n";

std::vector<uint8_t> seed_section() {
    std::vector<uint8_t> out;
    tune::Error error;
    tune::bake(TEXT, SCHEMA, out, error);
    return out;
}

std::vector<uint8_t> seed_text() {
    return {TEXT.begin(), TEXT.end()};
}

void walk(const tune::Settings& settings) {
    for (const auto& row : settings) {
        consume_str(row.key.c_str());
        consume_str(row.description.c_str());
        consume_all(row.value.raw, row.min.raw, row.max.raw, row.step.raw);
        consume(tune::find(settings, row.key) == &row);
    }
}

bool read_section(const uint8_t* data, std::size_t size) {
    tune::Settings out;
    tune::Error error;
    if (!tune::open({data, size}, SCHEMA, out, error)) return false;
    walk(out);
    return true;
}

bool read_text(const uint8_t* data, std::size_t size) {
    const std::string_view text(reinterpret_cast<const char*>(data), size);
    tune::Settings out;
    tune::Error error;
    if (!tune::parse(text, SCHEMA, out, error)) return false;
    walk(out);
    return true;
}

const Target TARGETS[] = {{"tune-section", seed_section, read_section}, {"tune-text", seed_text, read_text}};

} // namespace

const Target* tune_targets(std::size_t* count) {
    *count = sizeof TARGETS / sizeof TARGETS[0];
    return TARGETS;
}

} // namespace fuzz
