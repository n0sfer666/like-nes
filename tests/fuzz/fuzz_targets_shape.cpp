#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "fuzz_target.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"

namespace fuzz {
namespace {

namespace gr = framework::graphics;

constexpr std::string_view TEXT = "scale|0.5|4\n"
                                  "shape|star|nonzero\n"
                                  "path|M 50 -5e1 L 79.4 40.5 2.4 -15.5 97.6 -15.5 20.6 40.5 Z\n"
                                  "shape|ring|evenodd\n"
                                  "path|M0 0H20V20H0Z M5,5 C5 9 9 15 15 15 Q 15 5 5 5Z\n";

bool import(std::string_view text, std::vector<uint8_t>& out) {
    std::vector<gr::ShapeSrc> shapes;
    std::string error;
    return gr::import_shapes("fuzz.shape", text, shapes, error) && gr::bake_shapes(shapes, out, error);
}

std::vector<uint8_t> seed_section() {
    std::vector<uint8_t> out;
    import(TEXT, out);
    return out;
}

std::vector<uint8_t> seed_text() { return {TEXT.begin(), TEXT.end()}; }

bool read_section(const uint8_t* data, std::size_t size) {
    gr::ShapeTable t;
    if (!t.open(data, size)) return false;
    for (uint32_t i = 0; i < t.count(); ++i) {
        consume_str(t.name(i));
        const gr::ShapeView v = t.shape(i);
        consume(t.find(t.name(i)).row != nullptr);
        for (const uint16_t at : v.indices) {
            const gr::ShapeVertex& p = v.vertices[at];
            consume(t.vertices()[v.first_vertex + at].out_x == p.out_x);
            consume(p.depth > p.thick);
        }
    }
    return true;
}

bool read_text(const uint8_t* data, std::size_t size) {
    std::vector<uint8_t> out;
    if (!import({reinterpret_cast<const char*>(data), size}, out)) return false;
    return read_section(out.data(), out.size());
}

const Target TARGETS[] = {{"shape-section", seed_section, read_section}, {"shape-text", seed_text, read_text}};

} // namespace

const Target* shape_targets(std::size_t* count) {
    *count = sizeof TARGETS / sizeof TARGETS[0];
    return TARGETS;
}

} // namespace fuzz
