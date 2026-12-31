#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "material_bake.hpp"
#include "material_table.hpp"

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL %s\n", what.c_str());
    ++failures;
}

const char* const SOURCE = "material | plain | fs_plain | opaque\n"
                           "material | burn | fs_burn | additive | shapes\n"
                           "param | heat | scalar | fraction | 0\n"
                           "instance | blaze | burn\n"
                           "set | heat | 1\n"
                           "instance | slab | plain\n";

std::vector<uint8_t> baked() {
    std::vector<uint8_t> bytes;
    mat::BakeError error;
    check(mat::bake_materials(SOURCE, bytes, error), "the source bakes: " + error.message);
    return bytes;
}

void marked() {
    const std::vector<uint8_t> bytes = baked();
    mat::Table t;
    check(t.load(bytes.data(), bytes.size()) == mat::LoadResult::Ok && t.count() == 4, "the table opens");
    check(!t.shapes(t.find("plain")) && t.shapes(t.find("burn")), "only the marked material takes shapes");
    check(t.shapes(t.find("blaze")) && !t.shapes(t.find("slab")), "an instance takes the mark of its base");
}

void refused(const std::string& text, int line, const std::string& want) {
    std::vector<uint8_t> bytes;
    mat::BakeError error;
    const bool ok = mat::bake_materials(text, bytes, error);
    check(!ok && error.line == line && error.message == want,
          "wanted '" + want + "', got " + std::to_string(error.line) + ": '" + error.message + "'");
}

void spoiled(const char* what, std::size_t row, uint8_t flags) {
    std::vector<uint8_t> bytes = baked();
    mat::TableHeader head;
    std::memcpy(&head, bytes.data(), sizeof(head));
    bytes[head.materials_offset + row * sizeof(mat::MaterialRow) + offsetof(mat::MaterialRow, flags)] = flags;
    mat::Table t;
    check(t.load(bytes.data(), bytes.size()) == mat::LoadResult::BadEnum, what);
}

} // namespace

int main() {
    marked();
    refused("\nmaterial | a | fs_a | alpha | shape\n", 2, "unknown material option 'shape', expected shapes");
    refused("material | a | fs_a | alpha |\n", 1, "unknown material option '', expected shapes");
    refused("material | a | fs_a | opaque | shapes\n", 1,
            "shapes needs alpha or additive: an opaque material darkens the smoothed edge");
    refused("material | a | fs_a | alpha | shapes | twice\n", 1,
            "material | name | shader | blend or material | name | shader | blend | shapes");
    refused("material | a | fs_a | alpha\ninstance | b | a | shapes\n", 2, "instance | name | base");
    spoiled("an unknown flag opens", 1, mat::MATERIAL_SHAPES | 2u);
    spoiled("an unknown flag alone opens", 1, 0x80);
    spoiled("an opaque material marked for shapes opens", 0, mat::MATERIAL_SHAPES);
    std::printf("material-shapes: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
