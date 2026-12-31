#pragma once
#include <webgpu/webgpu.h>

#include <atomic>
#include <cstdint>
#include <span>
#include <vector>

namespace render {

class TickSlot {
public:
    TickSlot() = default;
    TickSlot(const TickSlot&) = delete;
    TickSlot& operator=(const TickSlot&) = delete;
    ~TickSlot() { shutdown(); }

    bool init(WGPUDevice device, WGPUQueue queue, uint32_t passes);
    void shutdown();

    void open();
    const WGPURenderPassTimestampWrites* stamp();
    void sent();
    void step();
    bool wait();
    void close();

    bool free() const { return state_ == State::Free; }
    bool recording() const { return state_ == State::Open; }
    bool ready() const { return state_ == State::Ready; }
    uint32_t used() const { return used_; }
    std::span<const uint64_t> ticks() const { return std::span(ticks_).first(ready() ? used_ * 2 : 0); }

private:
    enum class State : uint8_t { Free, Open, Sent, Done, Mapping, Mapped, Ready, Failed };

    void resolve();
    void take();
    uint64_t bytes() const { return uint64_t{used_} * 2 * sizeof(uint64_t); }

    WGPUDevice device_ = nullptr;
    WGPUQueue queue_ = nullptr;
    WGPUQuerySet set_ = nullptr;
    WGPUBuffer resolved_ = nullptr;
    WGPUBuffer mapped_ = nullptr;
    std::vector<WGPURenderPassTimestampWrites> writes_;
    std::vector<uint64_t> ticks_;
    uint32_t used_ = 0;
    std::atomic<State> state_{State::Free};
};

} // namespace render
