#include "draw_runs.hpp"

namespace render {

uint32_t draw_runs(WGPURenderPassEncoder pass, const QuadRenderer& quads, const FieldRenderer& fields,
                   const MeshRenderer& meshes, std::span<const DrawRun> runs) {
    uint32_t draws = 0;
    for (const DrawRun& run : runs) {
        switch (run.kind) {
            case DrawKind::Quads: draws += quads.draw(pass, std::span(&run.range, 1)); break;
            case DrawKind::Fields: draws += fields.draw(pass, quads, run.range); break;
            case DrawKind::Meshes: draws += meshes.draw(pass, quads, run.range); break;
        }
    }
    return draws;
}

} // namespace render
