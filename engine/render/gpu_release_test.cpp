#include <cstdio>

#include "gpu.hpp"
#include "gpu_release_fake.hpp"
#include "tick_slot.hpp"

namespace {

using gpu_release_fake::calls;

int fails = 0;

void expect(bool ok, const char* what) {
    if (ok) return;
    ++fails;
    std::printf("gpu-release: %s\n", what);
}

bool empty(const GpuContext& gpu) { return !gpu.queue && !gpu.device && !gpu.adapter && !gpu.instance; }

void idle_device() {
    calls() = {};
    GpuContext gpu;
    expect(gpu.init(nullptr), "a device to close");
    gpu.shutdown();
    expect(calls().waits == 1, "closing waits for the GPU");
    expect(calls().context_releases == 4 && empty(gpu), "an idle device is released");
    gpu.shutdown();
    expect(calls().waits == 1 && calls().context_releases == 4, "closing twice does nothing");
}

void busy_device() {
    calls() = {.idle = false};
    GpuContext gpu;
    expect(gpu.init(nullptr), "a device to abandon");
    gpu.shutdown();
    expect(calls().context_releases == 0, "a device in use is not released");
    expect(empty(gpu), "an abandoned context is empty");
    calls().idle = true;
    expect(gpu.init(nullptr), "an abandoned context starts again");
    gpu.shutdown();
    expect(calls().context_releases == 4, "the new device is released");
}

bool send(render::TickSlot& slot, const GpuContext& gpu) {
    if (!slot.init(gpu.device, gpu.queue, 1)) return false;
    slot.open();
    return slot.stamp() != nullptr;
}

void measured_slot(const GpuContext& gpu) {
    calls() = {};
    render::TickSlot slot;
    expect(send(slot, gpu) && slot.wait(), "the ticks arrive");
    expect(slot.ticks().size() == 2 && slot.ticks()[0] == 7 && slot.ticks()[1] == 9, "the ticks are the ones read back");
}

void stuck_slot(const GpuContext& gpu) {
    calls() = {.idle = false};
    render::TickSlot slot;
    expect(send(slot, gpu) && !slot.wait() && !slot.ready(), "a stuck GPU gives no ticks");
    expect(calls().waits == 1, "a stuck GPU is waited for once");
    slot.shutdown();
    expect(calls().waits == 1 && calls().slot_releases == 3, "closing a slot does not wait");
    expect(slot.init(gpu.device, gpu.queue, 1), "a closed slot starts again");
    slot.open();
    gpu_release_fake::finish_work();
    expect(slot.recording(), "a late answer does not reach the new frame");
}

void reopened_slot(const GpuContext& gpu) {
    calls() = {.idle = false};
    render::TickSlot slot;
    expect(send(slot, gpu) && !slot.wait(), "a slot to open again");
    const auto late = calls();
    slot.open();
    expect(slot.stamp() != nullptr, "a slot in use opens for a new frame");
    slot.sent();
    late.work_done(WGPUQueueWorkDoneStatus_Success, late.work_done_data);
    slot.step();
    expect(!calls().mapped, "the old answer does not finish the new frame");
    calls().idle = true;
    expect(slot.wait() && slot.ticks().size() == 2, "the new frame gets its own ticks");
}

void closed_slot(const GpuContext& gpu) {
    calls() = {.idle = false};
    render::TickSlot slot;
    expect(send(slot, gpu) && !slot.wait(), "a slot to close");
    slot.close();
    slot.shutdown();
    expect(slot.init(gpu.device, gpu.queue, 1), "a slot closed in use starts again");
    slot.open();
    gpu_release_fake::finish_work();
    expect(slot.recording(), "the closed frame does not reach the new one");
}

void stuck_map(const GpuContext& gpu) {
    calls() = {};
    render::TickSlot slot;
    expect(send(slot, gpu), "a slot to map");
    slot.sent();
    gpu_release_fake::finish_work();
    slot.step();
    expect(calls().mapped, "the slot is mapping");
    slot.shutdown();
    expect(!calls().mapped && slot.free(), "releasing the buffer ends the map");
    expect(send(slot, gpu) && slot.wait(), "a slot closed while mapping measures again");
}

void failed_map(const GpuContext& gpu) {
    calls() = {};
    render::TickSlot slot;
    expect(send(slot, gpu), "a slot whose map fails");
    slot.sent();
    gpu_release_fake::finish_work();
    slot.step();
    gpu_release_fake::finish_map(WGPUBufferMapAsyncStatus_DeviceLost);
    slot.step();
    expect(slot.free() && slot.ticks().empty(), "a failed map gives no ticks");
}

void gone_slot(const GpuContext& gpu) {
    calls() = {};
    {
        render::TickSlot slot;
        expect(send(slot, gpu), "a slot to destroy");
        slot.sent();
    }
    gpu_release_fake::finish_work();
}

} // namespace

int main() {
    idle_device();
    busy_device();
    GpuContext gpu;
    expect(gpu.init(nullptr), "a device for the slots");
    measured_slot(gpu);
    stuck_slot(gpu);
    reopened_slot(gpu);
    closed_slot(gpu);
    stuck_map(gpu);
    failed_map(gpu);
    gone_slot(gpu);
    calls() = {};
    gpu.shutdown();
    if (fails) {
        std::printf("gpu-release: FAIL (%d)\n", fails);
        return 1;
    }
    std::printf("gpu-release: PASS - 2 devices, 7 slots\n");
    return 0;
}
