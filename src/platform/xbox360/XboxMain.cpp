#include "AppDelegate.h"

#include "platform/xbox360/XboxRenderer.h"
#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/present.h"

namespace {
constexpr uint32_t kDisplayWidth = 1280;
constexpr uint32_t kDisplayHeight = 720;
constexpr uint32_t kPresentBuffers = 2;
constexpr uint32_t kSwapInterval = 1;
}

int main()
{
    xsdk_log_write("OpenWheels: XSDK Cocos runtime starting");

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheels: xsdk_gpu_open failed: 0x%08X",
                       static_cast<unsigned>(status));
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(
        XSDK_DISPLAY_720P,
        kPresentBuffers,
        kSwapInterval,
        &width,
        &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheels: xsdk_present_open failed: 0x%08X",
                       static_cast<unsigned>(status));
        (void)xsdk_gpu_close();
        return 1;
    }

    if (width != kDisplayWidth || height != kDisplayHeight) {
        xsdk_log_write("OpenWheels: unexpected display size %ux%u",
                       static_cast<unsigned>(width),
                       static_cast<unsigned>(height));
    }

    if (!openwheels::xbox360::renderer::initialize()) {
        xsdk_present_close();
        (void)xsdk_gpu_close();
        return 1;
    }

    int result = 1;
    {
        AppDelegate app;
        result = cocos2d::Application::getInstance()->run();
    }

    openwheels::xbox360::renderer::shutdown();
    xsdk_present_close();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheels: xsdk_gpu_close failed: 0x%08X",
                       static_cast<unsigned>(status));
        return 1;
    }

    xsdk_log_write("OpenWheels: XSDK Cocos runtime stopped (%d)", result);
    return result;
}
