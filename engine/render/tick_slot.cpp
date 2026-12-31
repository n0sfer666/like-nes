#include "tick_slot.hpp"

#include <webgpu/wgpu.h>

#include <cstring>
#include <utility>

#include "gpu_wait.hpp"

namespace render {
namespace {

WGPUBuffer make_buffer(WGPUDevice device, uint64_t size, WGPUBufferUsageFlags usage) {
    WGPUBufferDescriptor bd = {};
    bd.size = size;
    bd.usage = usage;
    return wgpuDeviceCreateBuffer(device, &bd);
}

} // namespace

bool TickSlot::init(WGPUDevice device, WGPUQueue queue, uint32_t passes) {
    shutdown();
    if (passes == 0 || !wgpuDeviceHasFeature(device, WGPUFeatureName_TimestampQuery)) return false;
    device_ = device;
    queue_ = queue;
    WGPUQuerySetDescriptor qd = {};
    qd.type = WGPUQueryType_Timestamp;
    qd.count = passes * 2;
    set_ = wgpuDeviceCreateQuerySet(device, &qd);
    const uint64_t size = uint64_t{passes} * 2 * sizeof(uint64_t);
    resolved_ = make_buffer(device, size, WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc);
    mapped_ = make_buffer(device, size, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst);
    for (uint32_t i = 0; i < passes; ++i)
        writes_.push_back(WGPURenderPassTimestampWrites{set_, i * 2, i * 2 + 1});
    ticks_.resize(std::size_t{passes} * 2);
    return set_ && resolved_ && mapped_;
}

void TickSlot::answer(void* cell, State state) {
    const std::shared_ptr<Cell> alive = std::move(static_cast<Cell*>(cell)->self);
    alive->state = state;
}

void TickSlot::reset(State state) {
    if (in_flight()) cell_ = std::make_shared<Cell>();
    used_ = 0;
    cell_->state = state;
}

void TickSlot::open() { reset(State::Open); }

const WGPURenderPassTimestampWrites* TickSlot::stamp() {
    if (!recording() || used_ == writes_.size()) return nullptr;
    return &writes_[used_++];
}

void TickSlot::sent() {
    if (!recording()) return;
    if (used_ == 0) {
        close();
        return;
    }
    cell_->state = State::Sent;
    cell_->self = cell_;
    wgpuQueueOnSubmittedWorkDone(
        queue_,
        [](WGPUQueueWorkDoneStatus status, void* ud) {
            answer(ud, status == WGPUQueueWorkDoneStatus_Success ? State::Done : State::Failed);
        },
        cell_.get());
}

void TickSlot::resolve() {
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, nullptr);
    wgpuCommandEncoderResolveQuerySet(enc, set_, 0, used_ * 2, resolved_, 0);
    wgpuCommandEncoderCopyBufferToBuffer(enc, resolved_, 0, mapped_, 0, bytes());
    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
    wgpuQueueSubmit(queue_, 1, &cmd);
    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);
    cell_->state = State::Mapping;
    cell_->self = cell_;
    wgpuBufferMapAsync(
        mapped_, WGPUMapMode_Read, 0, bytes(),
        [](WGPUBufferMapAsyncStatus status, void* ud) {
            answer(ud, status == WGPUBufferMapAsyncStatus_Success ? State::Mapped : State::Failed);
        },
        cell_.get());
}

void TickSlot::take() {
    std::memcpy(ticks_.data(), wgpuBufferGetConstMappedRange(mapped_, 0, bytes()), bytes());
    wgpuBufferUnmap(mapped_);
    cell_->state = State::Ready;
}

void TickSlot::step() {
    if (state() == State::Done) resolve();
    else if (state() == State::Mapped) take();
    else if (state() == State::Failed) close();
}

bool TickSlot::wait() {
    sent();
    while (!ready() && !free()) {
        if (!wait_idle(device_)) return false;
        step();
    }
    return ready();
}

void TickSlot::close() { reset(State::Free); }

void TickSlot::shutdown() {
    if (mapped_) wgpuBufferRelease(mapped_);
    if (resolved_) wgpuBufferRelease(resolved_);
    if (set_) wgpuQuerySetRelease(set_);
    mapped_ = resolved_ = nullptr;
    set_ = nullptr;
    device_ = nullptr;
    queue_ = nullptr;
    writes_.clear();
    ticks_.clear();
    close();
}

} // namespace render
