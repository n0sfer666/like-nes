#include "slot_pass.hpp"

#include "pipeline.hpp"
#include "quad_gpu.hpp"
#include "quad_types.hpp"
#include "shaders_slot.hpp"
#include "slot_encoding.hpp"

namespace slotgfx {
namespace {

WGPUBuffer make_buffer(WGPUDevice device, WGPUBufferUsageFlags usage, std::size_t size) {
    WGPUBufferDescriptor bd = {};
    bd.usage = usage | WGPUBufferUsage_CopyDst;
    bd.size = size;
    return wgpuDeviceCreateBuffer(device, &bd);
}

} // namespace

Desc normals_of(const slotgold::Bank& bank) {
    // Цвет очистки ВЫВОДИТСЯ из того же пикселя, что лежит в 1x1 текстуре банка: написанный
    // числами рядом, он был бы второй записью одного значения и разошёлся бы молча.
    return Desc{"normal", "fs_normal", slotenc::clear_of(slotenc::FLAT_NORMAL), bank.flat()};
}

Desc occluders_of(const slotgold::Bank& bank) {
    return Desc{"occlusion", "fs_occluder", slotenc::clear_of(slotenc::OPEN_OCC), bank.open()};
}

bool Pass::init(WGPUDevice device, WGPUQueue queue, const mat::Table& table,
                const slotgold::Bank& bank, const Desc& desc, uint32_t w, uint32_t h,
                WGPUTextureView albedo, WGPUTextureFormat fmt) {
    // Повторный старт обязан начинаться с чистого состояния: группы удвоились бы, а счётчики
    // слотов продолжили бы счёт предыдущего прогона — и именно их дословно грепает шаг CI.
    shutdown();
    device_ = device;
    queue_ = queue;
    clear_ = desc.clear;

    quad_layout_ = render::make_quad_layout(device);
    map_layout_ = mat::detail::make_aux_layout(device);
    const WGPUBindGroupLayout layouts[] = {quad_layout_, map_layout_};
    WGPUPipelineLayoutDescriptor pld = {};
    pld.bindGroupLayoutCount = 2;
    pld.bindGroupLayouts = layouts;
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &pld);
    WGPUShaderModule module = mat::detail::make_module(device, slot_pass_wgsl().c_str());
    pipe_ = mat::detail::make_pipeline(device, layout, module, desc.entry,
                                       static_cast<uint8_t>(mat::Blend::Alpha), fmt);
    wgpuShaderModuleRelease(module);
    wgpuPipelineLayoutRelease(layout);
    // Неуспешный `init` не оставляет за собой ничего: контракт «false ⇒ звать `shutdown()` не
    // нужно» иначе держался бы на дисциплине вызывающего, а объект выглядел бы живым.
    if (!pipe_) { shutdown(); return false; }

    reserve(std::size_t{table.count()} * matgold::PER_MATERIAL);
    const float screen[4] = {static_cast<float>(w), static_cast<float>(h), 0.0f, 0.0f};
    screen_ = make_buffer(device, WGPUBufferUsage_Uniform, sizeof(screen));
    wgpuQueueWriteBuffer(queue, screen_, 0, screen, sizeof(screen));
    WGPUBindGroupEntry a[2] = {};
    a[0].binding = 0; a[0].buffer = screen_; a[0].size = sizeof(screen);
    a[1].binding = 1; a[1].textureView = albedo;
    WGPUBindGroupDescriptor ad = {};
    ad.layout = quad_layout_; ad.entryCount = 2; ad.entries = a;
    albedo_ = wgpuDeviceCreateBindGroup(device, &ad);
    if (!albedo_) { shutdown(); return false; }

    // Слот адресуется ИМЕНЕМ из описания, а ассет — guid'ом из той же строки таблицы. Ни номер
    // слота, ни имя ассета в этот файл не зашиты: обе величины приходят из `library.mat`.
    for (uint32_t m = 0; m < table.count(); ++m) {
        Group g;
        const int32_t ti = table.texture_of(m, desc.slot);
        WGPUTextureView map = nullptr;
        if (ti < 0) {
            ++flat_;
        } else if ((map = bank.view(table.texture(static_cast<uint32_t>(ti)).guid)) != nullptr) {
            g.asset = bank.name(table.texture(static_cast<uint32_t>(ti)).guid);
            ++mapped_;
        } else {
            ++missing_;
        }

        WGPUBindGroupEntry b = {};
        b.binding = 0;
        b.textureView = map ? map : desc.fallback;
        WGPUBindGroupDescriptor bgd = {};
        bgd.layout = map_layout_; bgd.entryCount = 1; bgd.entries = &b;
        g.bg = wgpuDeviceCreateBindGroup(device, &bgd);
        groups_.push_back(g);
        if (!g.bg) { shutdown(); return false; }
    }
    return true;
}

void Pass::build(const matgold::Scene& scene) {
    std::vector<render::Quad> quads;
    std::vector<render::QuadParams> params;
    quads.reserve(scene.items().size());
    params.reserve(scene.items().size());
    for (uint32_t m = 0; m < groups_.size(); ++m) {
        Group& g = groups_[m];
        g.first = static_cast<uint32_t>(quads.size());
        g.count = 0;
        for (uint32_t i = 0; i < scene.instances(); ++i) {
            if (scene.item_material(i) != m) continue;
            quads.push_back(scene.items()[i]);
            params.push_back(scene.params()[i]);
            ++g.count;
        }
    }
    instances_ = static_cast<uint32_t>(quads.size());
    if (instances_ == 0) return;
    // Буфер РАСТЁТ под сцену, а не отбивает её: сцена шире выделенной ёмкости иначе писала бы за
    // границу — WGPU отбил бы запись валидацией, но `build()` вернулся бы молча, а `run()` выставил
    // бы диапазон за размером буфера, и кадр уехал бы мусором без единой строки в логе.
    if (quads.size() > capacity_) reserve(quads.size());
    wgpuQueueWriteBuffer(queue_, quads_, 0, quads.data(), quads.size() * sizeof(render::Quad));
    wgpuQueueWriteBuffer(queue_, params_, 0, params.data(),
                         params.size() * sizeof(render::QuadParams));
}

void Pass::reserve(std::size_t count) {
    if (quads_) wgpuBufferRelease(quads_);
    if (params_) wgpuBufferRelease(params_);
    quads_ = make_buffer(device_, WGPUBufferUsage_Vertex, count * sizeof(render::Quad));
    params_ = make_buffer(device_, WGPUBufferUsage_Vertex, count * sizeof(render::QuadParams));
    capacity_ = count;
}

void Pass::run(WGPUCommandEncoder enc, WGPUTextureView dst) {
    WGPURenderPassColorAttachment att = {};
    att.view = dst;
    att.loadOp = WGPULoadOp_Clear;
    att.storeOp = WGPUStoreOp_Store;
    att.clearValue = clear_;
    WGPURenderPassDescriptor pd = {};
    pd.colorAttachmentCount = 1;
    pd.colorAttachments = &att;
    WGPURenderPassEncoder rp = wgpuCommandEncoderBeginRenderPass(enc, &pd);
    if (instances_ != 0) {
        wgpuRenderPassEncoderSetPipeline(rp, pipe_);
        wgpuRenderPassEncoderSetBindGroup(rp, 0, albedo_, 0, nullptr);
        wgpuRenderPassEncoderSetVertexBuffer(rp, 0, quads_, 0, instances_ * sizeof(render::Quad));
        wgpuRenderPassEncoderSetVertexBuffer(rp, 1, params_, 0,
                                             instances_ * sizeof(render::QuadParams));
        for (const Group& g : groups_) {
            if (g.count == 0) continue;
            wgpuRenderPassEncoderSetBindGroup(rp, 1, g.bg, 0, nullptr);
            wgpuRenderPassEncoderDraw(rp, 6, g.count, 0, g.first);
        }
    }
    wgpuRenderPassEncoderEnd(rp);
    wgpuRenderPassEncoderRelease(rp);
}

const char* Pass::asset(uint32_t material) const {
    return material < groups_.size() ? groups_[material].asset : nullptr;
}

void Pass::shutdown() {
    for (Group& g : groups_)
        if (g.bg) wgpuBindGroupRelease(g.bg);
    groups_.clear();
    if (albedo_) wgpuBindGroupRelease(albedo_);
    if (screen_) wgpuBufferRelease(screen_);
    if (params_) wgpuBufferRelease(params_);
    if (quads_) wgpuBufferRelease(quads_);
    if (pipe_) wgpuRenderPipelineRelease(pipe_);
    if (map_layout_) wgpuBindGroupLayoutRelease(map_layout_);
    if (quad_layout_) wgpuBindGroupLayoutRelease(quad_layout_);
    albedo_ = nullptr; screen_ = nullptr; params_ = nullptr; quads_ = nullptr;
    pipe_ = nullptr; map_layout_ = nullptr; quad_layout_ = nullptr;
    // Счётчики слотов обнуляются здесь же: остановленный проход, отдающий числа прошлого прогона,
    // ассертится шагом CI дословно — и совпал бы по инерции, а не по факту.
    capacity_ = 0;
    instances_ = 0;
    mapped_ = 0;
    flat_ = 0;
    missing_ = 0;
}

} // namespace slotgfx
