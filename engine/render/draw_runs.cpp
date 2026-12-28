#include "draw_runs.hpp"

namespace render {

uint32_t draw_runs(WGPURenderPassEncoder pass, const QuadRenderer& quads, const FieldRenderer& fields,
                   std::span<const DrawRun> runs) {
    uint32_t draws = 0;
    for (const DrawRun& run : runs) {
        draws += run.kind == DrawKind::Quads ? quads.draw(pass, std::span(&run.range, 1))
                                             : fields.draw(pass, quads, run.range);
    }
    return draws;
}

} // namespace render
