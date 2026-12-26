#include "surface_frame.hpp"

#include <cstdio>

// Аудит #21 A·3·6 и A·3·11: статус поверхности → действие петли. Устаревшая поверхность чинится
// переконфигурацией, а не ожиданием; потерянное устройство выходит при любом статусе, иначе
// переконфигурация на нём крутилась бы вечно. Без GPU: функция чистая.
namespace {

int fails = 0;

void expect(WGPUSurfaceGetCurrentTextureStatus st, bool lost, FrameAction want, const char* what) {
    if (frame_action(st, lost) != want) {
        std::printf("[surface-frame] FAIL: %s\n", what);
        ++fails;
    }
}

void expect_format(std::span<const WGPUTextureFormat> supported, WGPUTextureFormat want,
                   const char* what) {
    if (surface_format(supported) != want) {
        std::printf("[surface-frame] FAIL: %s\n", what);
        ++fails;
    }
}

void formats() {
    constexpr WGPUTextureFormat metal[] = {
        WGPUTextureFormat_BGRA8Unorm, WGPUTextureFormat_BGRA8UnormSrgb, WGPUTextureFormat_RGBA16Float};
    constexpr WGPUTextureFormat rgba_first[] = {
        WGPUTextureFormat_RGBA8UnormSrgb, WGPUTextureFormat_BGRA8UnormSrgb};
    constexpr WGPUTextureFormat plain[] = {
        WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_BGRA8Unorm};
    expect_format(metal, WGPUTextureFormat_BGRA8UnormSrgb, "sRGB wins over the first format");
    expect_format(rgba_first, WGPUTextureFormat_RGBA8UnormSrgb, "the first of two sRGB formats");
    expect_format(plain, WGPUTextureFormat_RGBA8Unorm, "no sRGB: the first format");
    expect_format({}, WGPUTextureFormat_BGRA8Unorm, "empty list");
}

} // namespace

int main() {
    formats();
    expect(WGPUSurfaceGetCurrentTextureStatus_Success, false, FrameAction::Draw, "success draws");
    expect(WGPUSurfaceGetCurrentTextureStatus_Timeout, false, FrameAction::Skip, "timeout skips");
    expect(WGPUSurfaceGetCurrentTextureStatus_Outdated, false, FrameAction::Reconfigure,
           "outdated reconfigures");
    expect(WGPUSurfaceGetCurrentTextureStatus_Lost, false, FrameAction::Reconfigure,
           "lost surface reconfigures");
    expect(WGPUSurfaceGetCurrentTextureStatus_OutOfMemory, false, FrameAction::Quit,
           "out of memory quits");
    expect(WGPUSurfaceGetCurrentTextureStatus_DeviceLost, false, FrameAction::Quit,
           "device-lost status quits");
    expect(WGPUSurfaceGetCurrentTextureStatus_Outdated, true, FrameAction::Quit,
           "lost device quits even on outdated");
    expect(WGPUSurfaceGetCurrentTextureStatus_Success, true, FrameAction::Quit,
           "lost device quits even on success");
    if (fails) {
        std::printf("surface-frame: FAIL (%d)\n", fails);
        return 1;
    }
    std::printf("surface-frame: PASS - 8 statuses, 4 format lists\n");
    return 0;
}
