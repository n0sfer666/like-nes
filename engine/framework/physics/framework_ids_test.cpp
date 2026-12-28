#include <array>
#include <cstdio>

#include "ent_id.hpp"
#include "platform_args.hpp"
#include "world_rng.hpp"

// Идентификаторы сущностей и закреплённая последовательность ГСЧ мира.
namespace {

using framework::core::EntId;
using framework::core::WorldRng;

int fails = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++fails;
    }
}

void test_ent_id_compares_seq() {
    check(EntId{3} == EntId{3} && EntId{3} != EntId{4}, "EntId compares by seq");
    check(EntId{} == EntId{0}, "the default EntId is seq 0, the empty one");
}

using Rng4 = std::array<uint32_t, 4>;

constexpr Rng4 PINNED{0x09f1fd9du, 0x55327416u, 0x5d5bca46u, 4u};

// Сломанная копия: без второго перемешивания. Закреплённая последовательность обязана её отбить.
uint32_t next_u32_unmixed(WorldRng& rng) {
    rng.state += 0x9e3779b97f4a7c15ULL;
    uint64_t z = rng.state;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    return static_cast<uint32_t>((z ^ (z >> 31)) >> 32);
}

template <typename Next>
Rng4 draw(Next next) {
    WorldRng r{0x5eed};
    const uint32_t a = next(r);
    const uint32_t b = next(r);
    const uint32_t c = next(r);
    return Rng4{a, b, c, below(r, 10)};
}

void test_rng_is_pinned() {
    const Rng4 got = draw([](WorldRng& r) { return next_u32(r); });
    for (uint32_t v : got) std::printf("  rng %08x\n", v);
    check(got == PINNED, "the world RNG sequence is the pinned one on every OS");
    check(draw(next_u32_unmixed) != PINNED, "control: an RNG without the second mix misses the pin");
    WorldRng z;
    for (int i = 0; i < 1000; ++i) check(below(z, 7) < 7, "below stays in range");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    std::printf("framework ids: entity ids, world RNG\n");
    test_ent_id_compares_seq();
    test_rng_is_pinned();
    std::printf("framework-ids: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
