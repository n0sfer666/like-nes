#include "effect_golden_frame.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>

namespace effect_golden {
namespace {

constexpr int TOLERANCE = 2;
constexpr uint32_t CONTROL_PIXELS = 24;
constexpr std::size_t SECOND_SET_FROM = 5;

int fails = 0;

const char* material_name(Effect e) {
    if (e == Effect::Flash) return "flash";
    if (e == Effect::Outline) return "outline";
    if (e == Effect::Tone) return "tone";
    return "dissolve";
}

} // namespace

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("effect-golden: FAIL: %s\n", what);
    ++fails;
}

int failures() { return fails; }

Frame frame_of(std::span<const Item> items, std::span<const render::MaterialSet> sets) {
    Frame f;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        const render::MaterialSet& set = i < SECOND_SET_FROM ? sets.front() : sets.back();
        const auto at = static_cast<uint32_t>(f.quads.size());
        const uint32_t material = it.effect == Effect::Plain
                                      ? render::NO_MATERIAL
                                      : set.find(material_name(it.effect)).value_or(render::NO_MATERIAL);
        if (f.runs.empty() || f.runs.back().material != material)
            f.runs.push_back({at, 0, 0, material, static_cast<uint32_t>(f.params.size())});
        ++f.runs.back().count;
        f.quads.push_back(it.quad);
        if (it.effect != Effect::Plain) f.params.push_back(it.params);
    }
    return f;
}

uint32_t differing(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size()) return W * H;
    uint32_t n = 0;
    for (std::size_t i = 0; i < a.size(); i += 4) {
        bool same = true;
        for (std::size_t c = 0; c < 4; ++c) same = same && std::abs(int{a[i + c]} - int{b[i + c]}) <= TOLERANCE;
        n += same ? 0 : 1;
    }
    return n;
}

void controls(std::initializer_list<Broken> broken, const Pictures& from, std::span<const Item> items,
              const std::vector<uint8_t>& px, bool srgb, const char* name) {
    for (const Broken& b : broken) {
        const uint32_t n = differing(px, reference(from, items, srgb, b.rule));
        std::printf("effect-golden: %s: control: %s %u\n", name, b.name, n);
        check(n > CONTROL_PIXELS, "a broken reference diverges");
    }
}

} // namespace effect_golden
