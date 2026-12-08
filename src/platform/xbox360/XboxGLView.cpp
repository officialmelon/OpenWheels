#include "platform/xbox360/XboxGLView.h"

#include <new>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"

namespace cocos2d {
namespace {
constexpr uint32_t kPresentWaitMilliseconds = 5000;
constexpr uint32_t kExitButtonChord =
    INPUT_GAMEPAD_BACK | INPUT_GAMEPAD_START | INPUT_GAMEPAD_GUIDE;
}

GLViewXSDK::GLViewXSDK()
    : _shouldClose(false)
    , _frameReady(false)
    , _frameAddress(0)
    , _frameWidth(1280)
    , _frameHeight(720)
{
}

GLViewXSDK* GLViewXSDK::create()
{
    GLViewXSDK* view = new (std::nothrow) GLViewXSDK();
    if (view == nullptr)
        return nullptr;

    if (!view->init()) {
        delete view;
        return nullptr;
    }

    view->autorelease();
    return view;
}

bool GLViewXSDK::init()
{
    setViewName("OpenWheels Xbox 360");
    setFrameSize(static_cast<float>(_frameWidth), static_cast<float>(_frameHeight));
    return true;
}

void GLViewXSDK::end()
{
    _shouldClose = true;
}

bool GLViewXSDK::isOpenGLReady()
{
    // Legacy Cocos lifecycle check. Xenos is initialized by XboxMain before
    // Application::run() and does not have an OpenGL context.
    return true;
}

void GLViewXSDK::setIMEKeyboardState(bool)
{
    // Xbox 360 has no software IME in this target.
}

bool GLViewXSDK::windowShouldClose()
{
    return _shouldClose;
}

void GLViewXSDK::pollEvents()
{
    if (_shouldClose || _frameReady)
        return;

    INPUT_STATE input = {};
    if (XamInputGetState(0, 0, &input) == ERROR_SUCCESS &&
        (input.gamepad.buttons & kExitButtonChord) == kExitButtonChord) {
        _shouldClose = true;
        return;
    }

    const NTSTATUS status = xsdk_present_begin(
        &_frameAddress, kPresentWaitMilliseconds);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheels: Xenos present begin failed: 0x%08X",
            static_cast<unsigned>(status));
        _shouldClose = true;
        return;
    }

    // The Xenos target is cleared by resolving the frame at swapBuffers().
    // Scene commands are submitted to this eDRAM target in between.
    xsdk_gpu_set_target(_frameWidth, _frameHeight);
    _frameReady = true;
}

void GLViewXSDK::swapBuffers()
{
    if (!_frameReady)
        return;

    xsdk_gpu_resolve(
        _frameAddress, _frameWidth, _frameHeight, 0xFF000000u);
    xsdk_present_end();

    _frameReady = false;
    _frameAddress = 0;
}

} // namespace cocos2d
