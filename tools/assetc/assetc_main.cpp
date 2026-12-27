#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "assetc_depfile.hpp"
#include "assetc_emit.hpp"
#include "assetc_manifest_mode.hpp"
#include "bakers.hpp"
#include "library_textures.hpp"
#include "platform_args.hpp"
#include "validate_materials.hpp"

#include <webgpu/webgpu.h>

// Литерал в bakers.hpp — чтобы пекарь и его тесты не тянули webgpu; совпадение держит сборка.
static_assert(asset::bakers::TEX_FORMAT_RGBA8_UNORM == WGPUTextureFormat_RGBA8Unorm);

// Headless CLI-бейкер (спека #5): source (png+wgsl+bulk) → детерм. bundle.
// Один код бейка (CI + IDE-watch поверх). Печатает golden bundle_hash (гейт #1).

using namespace asset;

namespace {
int usage() {
    std::fprintf(stderr,
                 "usage: assetc --manifest <manifest> <out.bundle> [--depfile D] [--basisu P] [--strict]\n"
                 "       assetc --materials <library.mat> <effects.wgsl> <out.bundle> [--lights L.txt]"
                 " [--textures T.manifest] [--depfile D]\n"
                 "       assetc --synthetic <out.bundle>\n");
    return 2;
}

int materials_usage() {
    std::fprintf(stderr,
                 "usage: assetc --materials <library.mat> <effects.wgsl> <out.bundle>"
                 " [--lights <lights.txt>] [--textures <textures.manifest>] [--depfile <file.d>]\n");
    return 2;
}
} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    if (argc < 3) return usage();
    if (std::strcmp(argv[1], "--manifest") == 0) return manifest::run_manifest(argc, argv, {});
    // Tools-free синтетический бейк (CI): writer+zstd, без tint/basisu.
    if (std::strcmp(argv[1], "--synthetic") == 0) {
        std::vector<AssetInput> synth;
        bakers::synthetic(synth);
        return emit("synthetic", argv[2], std::move(synth));
    }
    if (std::strcmp(argv[1], "--materials") == 0) {
        if (argc < 5) return materials_usage();
        // Светы едут ИМЕНОВАННЫМ флагом, а не четвёртым позиционным путём: у этого режима уже был
        // трёхаргументный вид, где третий путь был выходом, и устаревший бинарь написал бандл
        // ПОВЕРХ исходника шейдера. Позиция, меняющая смысл, — тот же капкан по второму разу.
        const char* lights_src = nullptr;
        const char* textures_src = nullptr;
        const char* depfile_out = nullptr;
        // Хвост разбирается ПО ОДНОМУ аргументу с отказом на неузнанном: шаг через два и условие
        // `i + 1 < argc` проглатывали и флаг без значения, и флаг, поставленный не на свою
        // позицию, — молча, кодом 0 и бандлом БЕЗ секции света. Тишина здесь стоит дороже отказа:
        // отсутствие таблицы всплывает у потребителя, а не у того, кто её не положил.
        for (int i = 5; i < argc; ++i) {
            const char** value = nullptr;
            if (std::strcmp(argv[i], "--lights") == 0) value = &lights_src;
            else if (std::strcmp(argv[i], "--textures") == 0) value = &textures_src;
            else if (std::strcmp(argv[i], "--depfile") == 0) value = &depfile_out;
            if (value == nullptr || i + 1 >= argc || std::strncmp(argv[i + 1], "--", 2) == 0) {
                std::fprintf(stderr, "assetc --materials: unexpected argument '%s'\n", argv[i]);
                return materials_usage();
            }
            *value = argv[++i];
        }

        std::vector<std::string> deps{argv[2], argv[3]};
        if (lights_src) deps.emplace_back(lights_src);
        std::vector<AssetInput> massets;
        if (!bakers::materials(argv[2], argv[3], massets)) return 1;
        if (lights_src && !bakers::lights(lights_src, massets)) return 1;
        std::string why;
        if (textures_src &&
            !bakers::material_textures(textures_src, std::string(argv[4]) + ".ktx2.tmp", massets, deps, why)) {
            std::fprintf(stderr, "[assetc] %s\n", why.c_str());
            return 1;
        }
        if (!bakers::check_material_textures(massets, why)) {
            std::fprintf(stderr, "[assetc] %s: %s\n", argv[2], why.c_str());
            return 1;
        }
        // Валидация стоит МЕЖДУ бейком и записью: отвергнутая библиотека не должна оставлять на
        // диске бандл, которым потом кто-то нарисует кадр (гейт 2 спеки #18).
        if (!validate_materials(massets, argv[3])) return 1;
        if (const int rc = emit("materials", argv[4], std::move(massets)); rc != 0) return rc;
        return depfile_out == nullptr || depfile::write(depfile_out, argv[4], deps) ? 0 : 1;
    }

    return usage();
}
