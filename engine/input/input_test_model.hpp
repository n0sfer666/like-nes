#pragma once
#include <cstdint>
#include "hash.hpp"
#include "fixed.hpp"
#include "input_types.hpp"

// Модель теста сравнивает запись и воспроизведение событий по хешу результата.
namespace input::test {

enum TestAction { A_Primary = 0, A_Secondary = 1 };
enum TestAxis { AX_MoveX = 0, AX_MoveY = 1, AX_AimX = 2, AX_AimY = 3 };

struct TestState {
    fix32 x, y, aim;
    uint32_t primary_presses = 0, secondary_presses = 0;
};

inline void test_step(TestState& s, const InputFrame& f) {
    fix32 step = fix32::from_float(0.25);
    s.x = s.x + f.axes[AX_MoveX] * step;
    s.y = s.y + f.axes[AX_MoveY] * step;
    s.aim = s.aim + f.axes[AX_AimX] * step;
    if (f.action_pressed(A_Primary)) ++s.primary_presses;
    if (f.action_pressed(A_Secondary)) ++s.secondary_presses;
}

inline uint64_t hash_state(const TestState& s, const InputFrame& f, uint64_t h) {
    h = asset::fnv1a(&s.x.raw, sizeof(s.x.raw), h);
    h = asset::fnv1a(&s.y.raw, sizeof(s.y.raw), h);
    h = asset::fnv1a(&s.aim.raw, sizeof(s.aim.raw), h);
    h = asset::fnv1a(&s.primary_presses, sizeof(s.primary_presses), h);
    h = asset::fnv1a(&s.secondary_presses, sizeof(s.secondary_presses), h);
    h = asset::fnv1a(&f.held, sizeof(f.held), h);
    h = asset::fnv1a(&f.pressed, sizeof(f.pressed), h);
    h = asset::fnv1a(&f.released, sizeof(f.released), h);
    for (int a = 0; a < MAX_AXES; ++a) h = asset::fnv1a(&f.axes[a].raw, sizeof(f.axes[a].raw), h);
    return h;
}

} // namespace input::test
