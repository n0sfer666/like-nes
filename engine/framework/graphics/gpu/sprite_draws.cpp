#include "sprite_draws.hpp"

namespace framework::graphics {
namespace {

Batch same_layer(const SpriteList& list, const Batch& batch, uint32_t first) {
    const uint32_t end = batch.first + batch.count;
    uint32_t last = first + 1;
    while (last < end && list.drawn(last).layer == list.drawn(first).layer) ++last;
    return {first, last - first, batch.material};
}

} // namespace

QuadStats draw_sprites(render::DrawList& draws, const SpriteList& list, std::span<const Batch> batches,
                       const tilemap::VisualMap& map, std::span<const TextureSize> sizes,
                       std::span<render::Quad> quads, uint32_t base) {
    QuadStats total;
    for (const Batch& batch : batches) {
        for (uint32_t at = batch.first; at < batch.first + batch.count;) {
            const Batch part = same_layer(list, batch, at);
            at += part.count;
            render::QuadRun run;
            const QuadStats one =
                layer_quads(list, {&part, 1}, map, sizes, quads.subspan(total.quads), {&run, 1});
            total.dropped += one.dropped;
            total.rejected += one.rejected;
            if (one.runs == 0) continue;
            run.first = base + total.quads;
            if (!draws.push(render::DrawKind::Quads, list.drawn(part.first).layer, run)) {
                total.dropped += one.quads;
                continue;
            }
            total.quads += one.quads;
            ++total.runs;
        }
    }
    return total;
}

} // namespace framework::graphics
