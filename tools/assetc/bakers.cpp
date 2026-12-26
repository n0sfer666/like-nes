#include "bakers.hpp"

#include <cstdio>

#include "baker_guid.hpp"
#include "format.hpp"
#include "platform_fs.hpp"
#include "premultiply.hpp"

namespace asset::bakers {
namespace {

uint32_t bc7_size(uint32_t w, uint32_t h) {
    return ((w + 3) / 4) * ((h + 3) / 4) * 16; // 1 BC7-блок 4x4 = 16 байт
}

bool read_file(const std::string& path, std::vector<uint8_t>& out) {
    return platform::read_bytes(path, out);
}

// Синтетический ассет (raw payload детерм. паттерна) — без внешних кодеков.
AssetInput synth_asset(const char* name, AssetType type, Codec codec, Residency res, uint32_t size,
                       uint8_t seed) {
    std::vector<uint8_t> raw(size);
    for (uint32_t i = 0; i < size; ++i) raw[i] = static_cast<uint8_t>((i + seed) * 131u);
    AssetInput a;
    a.guid = guid_of(name);
    a.type = type; a.codec = codec; a.residency = res;
    a.uncompressed_size = size;
    a.payload = std::move(raw);
    return a;
}

bool premultiplied_png(const std::string& src, const std::string& tmp, std::string& png,
                       std::string& why) {
    std::vector<uint8_t> bytes, rgba;
    uint32_t w = 0, h = 0;
    if (!read_file(src, bytes)) {
        why = "cannot read the file";
        return false;
    }
    if (!codec::png_to_rgba8(bytes, rgba, w, h, why)) return false;
    png = src;
    if (!has_transparency(rgba)) return true;
    premultiply_rgba8(rgba);
    png = tmp + ".premultiplied.png";
    if (codec::rgba8_to_png(rgba, w, h, bytes) && codec::write_file(png, bytes)) return true;
    platform::remove_file(png);
    why = "cannot write " + png;
    return false;
}

} // namespace

// Отказ печатается ОДИНАКОВО для всех: имя секции, файл, номер строки, причина словами.
// Номер строки тут несущий — он единственное, что отличает «исходник не разобрался» от «а где».
void report(const char* section, const std::string& src, int line, const std::string& message) {
    std::fprintf(stderr, "[assetc] %s %s: line %d: %s\n", section, src.c_str(), line,
                 message.c_str());
}

bool texture(const codec::Tools& t, const std::string& src, const char* name, const std::string& tmp,
             std::vector<AssetInput>& out) {
    std::vector<uint8_t> ktx2;
    uint32_t w = 0, h = 0;
    std::string png, why;
    if (!premultiplied_png(src, tmp, png, why)) {
        std::fprintf(stderr, "[assetc] texture bake failed: %s: %s\n", src.c_str(), why.c_str());
        return false;
    }
    const bool baked = codec::png_to_ktx2(t, png, tmp, ktx2, w, h);
    if (png != src) platform::remove_file(png);
    if (!baked) {
        std::fprintf(stderr, "[assetc] texture bake failed: %s\n", src.c_str());
        return false;
    }
    AssetInput a;
    a.guid = guid_of(name);
    a.type = AssetType::Texture;
    a.codec = Codec::Ktx2Uastc;
    a.residency = Residency::Stream;
    a.payload = std::move(ktx2);
    a.uncompressed_size = bc7_size(w, h); // размер BC7 в VRAM/арене
    a.tex_w = w;
    a.tex_h = h;
    a.tex_format = 0; // WGPUTextureFormat_BC7RGBAUnorm подставит рантайм
    out.push_back(std::move(a));
    return true;
}

bool shader(const codec::Tools& t, const std::string& src, const char* name, const std::string& ep,
            uint32_t stage, std::vector<AssetInput>& out) {
    std::vector<uint8_t> spv;
    if (!codec::wgsl_to_spirv(t, src, ep, spv)) {
        std::fprintf(stderr, "[assetc] shader bake failed: %s %s\n", src.c_str(), ep.c_str());
        return false;
    }
    AssetInput a;
    a.guid = guid_of(name);
    a.type = AssetType::Shader;
    a.codec = Codec::SpirV;
    a.residency = Residency::Mmap; // zero-copy в SPIRV-descriptor
    a.uncompressed_size = static_cast<uint32_t>(spv.size());
    a.tex_format = stage;   // для Shader: 0=vertex, 1=fragment (генерик meta-слот)
    a.variant_key = 0;      // on-demand variant-manifest: только фактические комбо
    a.payload = std::move(spv);
    out.push_back(std::move(a));
    return true;
}

// Аудио (спека #3): vorbis-контейнер как Mmap zero-copy (декод в рантайме stb_vorbis).
// Бейк детерминирован — копирует committed .ogg байты (энкодер не нужен в CI).
bool audio(const std::string& src, const char* name, bool loop, std::vector<AssetInput>& out) {
    std::vector<uint8_t> ogg;
    if (!read_file(src, ogg)) {
        std::fprintf(stderr, "[assetc] audio read failed: %s\n", src.c_str());
        return false;
    }
    AssetInput a;
    a.guid = guid_of(name);
    a.type = AssetType::Audio;
    a.codec = Codec::Vorbis;
    a.residency = Residency::Mmap; // zero-copy сжатые байты; PCM-декод — аудио-слой
    a.uncompressed_size = static_cast<uint32_t>(ogg.size());
    a.variant_key = loop ? AUDIO_FLAG_LOOP : 0u;
    a.payload = std::move(ogg);
    out.push_back(std::move(a));
    return true;
}

void bulk(const char* name, std::vector<AssetInput>& out) {
    // Синтетический bulk-блок (меш/сцена): детерминированный паттерн → zstd → арена.
    std::vector<uint8_t> raw(64 * 1024);
    for (size_t i = 0; i < raw.size(); ++i)
        raw[i] = static_cast<uint8_t>((i * 2654435761u) >> 24);
    AssetInput a;
    a.guid = guid_of(name);
    a.type = AssetType::Bulk;
    a.codec = Codec::Zstd;
    a.residency = Residency::Stream;
    a.uncompressed_size = static_cast<uint32_t>(raw.size());
    a.payload = codec::zstd_compress(raw, 19); // фикс. уровень → детерминизм
    out.push_back(std::move(a));
}

// Tools-free бейк (writer+zstd) для CI на всех POSIX: те же 5 guid, что реальный бейк →
// asset_test/determinism/byte-golden гоняются без tint/basisu (cross-machine детерм. writer+zstd).
void synthetic(std::vector<AssetInput>& out) {
    out.push_back(synth_asset("sprite.vs", AssetType::Shader, Codec::SpirV, Residency::Mmap, 1024, 1));
    out.push_back(synth_asset("sprite.fs", AssetType::Shader, Codec::SpirV, Residency::Mmap, 512, 2));
    out.push_back(synth_asset("hero_albedo", AssetType::Texture, Codec::Raw, Residency::Stream, 4096, 3));
    out.push_back(synth_asset("hero_normal", AssetType::Texture, Codec::Raw, Residency::Stream, 4096, 4));
    bulk("scene_bulk", out); // тот же 64KB zstd-паттерн, что реальный бейк
}

} // namespace asset::bakers
