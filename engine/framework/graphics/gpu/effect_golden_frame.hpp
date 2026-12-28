#pragma once
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

#include "effect_golden.hpp"
#include "material_set.hpp"
#include "quad_types.hpp"

namespace effect_golden {

struct Frame {
    std::vector<render::Quad> quads;
    std::vector<render::QuadParams> params;
    std::vector<render::QuadRun> runs;
};

struct Broken {
    Rule rule;
    const char* name;
};

void check(bool ok, const char* what);
int failures();
Frame frame_of(std::span<const Item> items, std::span<const render::MaterialSet> sets);
uint32_t differing(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b);
void controls(std::initializer_list<Broken> broken, const Pictures& from, std::span<const Item> items,
              const std::vector<uint8_t>& px, bool srgb, const char* name);

} // namespace effect_golden
