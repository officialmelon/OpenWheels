// OpenWheels Xbox 360 application entry point.
//
// This is the game entry path, distinct from xbox360/main.cpp (the diagnostic
// probe). It initializes Xenos, starts presentation, then lets the Cocos
// Application drive the Director and the actual OpenWheels AppDelegate.

#include <cstdint>

#include "AppDelegate.h"

#include "cocos2d.h"
#include "platform/xbox360/XboxRenderer.h"

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"

namespace {

constexpr uint32_t kSplashMilliseconds = 1000;
constexpr uint32_t kBufferCount = 2;
constexpr uint32_t kSwapInterval = 1;
constexpr uint32_t kGpuWaitTimeoutMilliseconds = 1000;

} // namespace

int main()
{
    xsdk_log_write("OpenWheelsXbox: starting game application");

    const NTSTATUS splashStatus = xsdk_splash_show(kSplashMilliseconds);
    if (!NT_SUCCESS(splashStatus)) {
        xsdk_log_write(
            "OpenWheelsXbox: splash failed: 0x%08X",
            static_cast<unsigned>(splashStatus));
    }

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXbox: xsdk_gpu_open failed: 0x%08X",
            static_cast<unsigned>(status));
        return 1;
    }

    if (!openwheels::xbox360::renderer::initialize()) {
        (void)xsdk_gpu_close();
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(
        XSDK_DISPLAY_720P,
        kBufferCount,
        kSwapInterval,
        &width,
        &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXbox: xsdk_present_open failed: 0x%08X",
            static_cast<unsigned>(status));
        openwheels::xbox360::renderer::shutdown();
        (void)xsdk_gpu_close();
        return 1;
    }

    xsdk_log_write(
        "OpenWheelsXbox: display is %ux%u",
        static_cast<unsigned>(width),
        static_cast<unsigned>(height));

    int result = 1;
    {
        // AppDelegate mounts the XAM save package, installs Xbox FileUtils,
        // creates GLViewXSDK, then launches the existing OpenWheels scenes.
        AppDelegate app;
        result = cocos2d::Application::getInstance()->run();
    }

    // Application::run has ended the Director and released the GLView. Drain
    // all outstanding command buffers before freeing renderer-owned resources.
    status = xsdk_gpu_wait(
        xsdk_gpu_fence(), kGpuWaitTimeoutMilliseconds);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXbox: final GPU wait failed: 0x%08X",
            static_cast<unsigned>(status));
        result = 1;
    }

    openwheels::xbox360::renderer::shutdown();
    xsdk_present_close();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXbox: xsdk_gpu_close failed: 0x%08X",
            static_cast<unsigned>(status));
        result = 1;
    }

    xsdk_log_write("OpenWheelsXbox: stopped with status %d", result);
    return result;
}
