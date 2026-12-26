#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "golden_target.hpp"
#include "gpu.hpp"
#include "platform_args.hpp"
#include "premultiply.hpp"

namespace {

constexpr uint32_t W = 256;
constexpr uint32_t ROW = 8;
constexpr uint32_t ROWS = 4;
constexpr uint32_t H = ROW * ROWS;
constexpr int TOLERANCE = 2;
constexpr uint8_t CLEAR[4] = {40, 90, 160, 255};
constexpr uint32_t TINTS[ROWS] = {0xffffffffu, 0xff8040ffu, 0xffffff80u, 0x40c0ff60u};

enum class Rule { Premultiplied, TwiceMultiplied, OtherSpace };

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("alpha-golden: FAIL: %s\n", what);
    ++fails;
}

double decode(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
double encode(double v) {
    return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
}

double straight(uint32_t x, uint32_t channel) {
    constexpr uint32_t START[3] = {255, 200, 16};
    return (channel == 2 ? START[2] + x * 7 / 8 : START[channel]) / 255.0;
}

std::vector<uint8_t> ramp() {
    std::vector<uint8_t> px(std::size_t{W} * 4);
    for (uint32_t x = 0; x < W; ++x) {
        for (uint32_t c = 0; c < 3; ++c)
            px[x * 4 + c] = static_cast<uint8_t>(std::lround(straight(x, c) * 255.0));
        px[x * 4 + 3] = static_cast<uint8_t>(x);
    }
    asset::premultiply_rgba8(px);
    return px;
}

std::vector<uint8_t> reference(bool srgb, Rule rule) {
    const bool linear = srgb != (rule == Rule::OtherSpace);
    std::vector<uint8_t> px(std::size_t{W} * H * 4);
    for (uint32_t y = 0; y < H; ++y) {
        for (uint32_t x = 0; x < W; ++x) {
            const uint32_t tint = TINTS[y / ROW];
            const double alpha = x / 255.0 * ((tint & 0xffu) / 255.0);
            const double weight = rule == Rule::TwiceMultiplied ? alpha * alpha : alpha;
            uint8_t* out = &px[(std::size_t{y} * W + x) * 4];
            for (uint32_t c = 0; c < 3; ++c) {
                const double s = straight(x, c), t = ((tint >> (24 - 8 * c)) & 0xffu) / 255.0;
                const double b = CLEAR[c] / 255.0;
                const double v = linear ? encode(decode(s) * decode(t) * weight + decode(b) * (1 - alpha))
                                        : s * t * weight + b * (1 - alpha);
                out[c] = static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0));
            }
            out[3] = 255;
        }
    }
    return px;
}

uint32_t beyond(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int& worst) {
    worst = 255;
    if (a.size() != b.size()) return W * H;
    worst = 0;
    uint32_t n = 0;
    for (std::size_t i = 0; i < a.size(); i += 4) {
        int d = 0;
        for (std::size_t c = 0; c < 4; ++c) d = std::max(d, std::abs(int{a[i + c]} - int{b[i + c]}));
        worst = std::max(worst, d);
        if (d > TOLERANCE) ++n;
    }
    return n;
}

void target(GpuContext& gpu, WGPUTextureFormat format, const char* name) {
    render::QuadRenderer qr;
    const std::vector<uint8_t> texels = ramp();
    if (!qr.init(gpu.device, gpu.queue, format, ROWS) || !qr.add_texture(texels.data(), W, 1)) {
        check(false, "quad renderer");
        return;
    }
    render::Quad quads[ROWS];
    for (uint32_t i = 0; i < ROWS; ++i) {
        quads[i].y = static_cast<float>(i * ROW);
        quads[i].w = quads[i].tw = static_cast<float>(W);
        quads[i].h = static_cast<float>(ROW);
        quads[i].th = 1;
        quads[i].rgba = TINTS[i];
    }
    const render::QuadRun run{0, ROWS, 0};
    check(qr.upload(quads, W, H), "quads uploaded");
    const std::vector<uint8_t> px = golden_target::render(gpu, qr, {&run, 1}, W, H, CLEAR, format);
    const bool srgb = render::quad_target_srgb(format);
    int worst = 0, ignored = 0;
    const uint32_t bad = beyond(px, reference(srgb, Rule::Premultiplied), worst);
    const uint32_t twice = beyond(px, reference(srgb, Rule::TwiceMultiplied), ignored);
    const uint32_t other = beyond(px, reference(srgb, Rule::OtherSpace), ignored);
    std::printf("alpha-golden: %s: %u pixel(s) past %d, worst %d; control: twice %u, other space %u\n",
                name, bad, TOLERANCE, worst, twice, other);
    check(bad == 0, "GPU frame equals the reference");
    check(twice > W * H / 4 && other > W * H / 4, "broken references diverge");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("alpha-golden: FAIL: no GPU adapter\n");
        return 1;
    }
    target(gpu, WGPUTextureFormat_RGBA8Unorm, "unorm");
    target(gpu, WGPUTextureFormat_RGBA8UnormSrgb, "srgb");
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("alpha-golden: PASS\n");
    return 0;
}
