#include "platform/xbox360/XboxGLView.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>

#include "base/CCIMEDispatcher.h"
#include "XboxTextInput.h"

#include "platform/xbox360/XboxRenderer.h"

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/xam.h"

namespace cocos2d {
namespace {
constexpr uint32_t kPresentWaitMilliseconds = 5000;
constexpr uint32_t kExitButtonChord =
    INPUT_GAMEPAD_BACK | INPUT_GAMEPAD_START | INPUT_GAMEPAD_GUIDE;


}

GLViewXSDK::GLViewXSDK()
    : _shouldClose(false)
    , _fatalError(false)
    , _frameReady(false)
    , _frameAddress(0)
    , _frameWidth(1280)
    , _frameHeight(720)
    , _initialTargetCleared(false)
    , _scissorEnabled(false)
    , _scissorRect(0.0f, 0.0f, 1280.0f, 720.0f)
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
    // Application::run() calls mainLoop() before pollEvents() on its first
    // iteration, so acquire the first Xenos target here.
    pollEvents();
    return _frameReady;
}

void GLViewXSDK::end()
{
    openwheels::xbox360::input::cancelOnScreenKeyboard();
    _shouldClose = true;
}

bool GLViewXSDK::isOpenGLReady()
{
    // Legacy Cocos lifecycle check. Xenos is initialized by XboxMain before
    // Application::run() and does not have an OpenGL context.
    return true;
}

void GLViewXSDK::setIMEKeyboardState(bool open)
{
    if (!open) {
        openwheels::xbox360::input::cancelOnScreenKeyboard();
        return;
    }

    IMEDispatcher* dispatcher = IMEDispatcher::sharedDispatcher();
    if (dispatcher == nullptr || !dispatcher->isAnyDelegateAttachedWithIME())
        return;

    const std::string initial = dispatcher->getContentText();
    (void)openwheels::xbox360::input::beginOnScreenKeyboard(
        "OpenWheels",
        "Enter text for the game",
        initial,
        [dispatcher](bool accepted, const std::string& entered) {
            if (!accepted)
                return;

            // XAM returns the complete edited value; replace the delegate's
            // previous value instead of appending the prefix a second time.
            for (size_t i = 0; i < 256 && !dispatcher->getContentText().empty(); ++i)
                dispatcher->dispatchDeleteBackward();

            // Cocos' SearchField and account TextInput use a newline as the
            // on-screen keyboard's Done/submit signal. XAM returns text only,
            // so synthesize that terminator after the accepted value.
            std::string completed = entered;
            completed.push_back('\n');
            dispatcher->dispatchInsertText(completed.data(), completed.size());
        });
}

bool GLViewXSDK::windowShouldClose()
{
    return _shouldClose;
}

void GLViewXSDK::pollEvents()
{
    if (_shouldClose || _frameReady)
        return;

    openwheels::xbox360::input::pollOnScreenKeyboard();
    const bool systemUiOpen = xsdk_system_ui_open();
    INPUT_STATE input = {};
    if (!systemUiOpen && XamInputGetState(0, 0, &input) == ERROR_SUCCESS &&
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
        _fatalError = true;
        _shouldClose = true;
        return;
    }

    // The Xenos target is cleared by resolving the frame at swapBuffers().
    // Scene commands are submitted to this eDRAM target in between.
    if (!openwheels::xbox360::renderer::setPresentationTarget(_frameWidth, _frameHeight)) {
        xsdk_log_write("OpenWheels: failed to bind Xenos presentation target");
        // A successful present_begin() must always be paired with present_end(),
        // including fatal setup failures, or the presentation queue stays held.
        xsdk_present_end();
        _frameAddress = 0;
        _fatalError = true; _shouldClose = true; return;
    }

    // eDRAM contents are undefined until the first resolve. Seed the target
    // with an opaque black clear before Cocos writes its first scene frame.
    // The following present_end resolves the completed scene into the same
    // display buffer, so this initialization is not a separate visible frame.
    if (!_initialTargetCleared) {
        xsdk_gpu_resolve(
            _frameAddress, _frameWidth, _frameHeight, 0xFF000000u);
        if (!openwheels::xbox360::renderer::setPresentationTarget(_frameWidth, _frameHeight)) {
            xsdk_log_write("OpenWheels: failed to restore Xenos presentation target after initial clear");
            xsdk_present_end();
            _frameAddress = 0;
            _fatalError = true; _shouldClose = true; return;
        }
        _initialTargetCleared = true;
    }

    // Each present buffer begins a fresh frame with no inherited clip.
    _scissorEnabled = false;
    _scissorRect = Rect(0.0f, 0.0f,
        static_cast<float>(_frameWidth), static_cast<float>(_frameHeight));
    openwheels::xbox360::renderer::setScissorRect(0, 0, _frameWidth, _frameHeight);
    _frameReady = true;
}

void GLViewXSDK::setScissorInPoints(float x, float y, float width, float height)
{
    if (width <= 0.0f || height <= 0.0f) {
        // OpenGL keeps scissoring enabled for a zero-area rectangle; it clips
        // every fragment. Do the same on Xenos instead of expanding to full-screen.
        _scissorEnabled = true;
        _scissorRect = Rect(x, y, std::max(0.0f, width), std::max(0.0f, height));
        openwheels::xbox360::renderer::setScissorRect(0, 0, 0, 0);
        return;
    }

    _scissorEnabled = true;
    _scissorRect = Rect(x, y, width, height);

    const float left = x * _scaleX + _viewPortRect.origin.x;
    const float bottom = y * _scaleY + _viewPortRect.origin.y;
    const float pixelWidth = width * _scaleX;
    const float pixelHeight = height * _scaleY;

    // Cocos rectangles are lower-left based; Xenos scissor coordinates are
    // top-left based.
    const int32_t px = static_cast<int32_t>(std::floor(left));
    const int32_t py = static_cast<int32_t>(
        std::floor(static_cast<float>(_frameHeight) - bottom - pixelHeight));
    const int32_t right = static_cast<int32_t>(std::ceil(left + pixelWidth));
    const int32_t bottomPixel = static_cast<int32_t>(
        std::ceil(static_cast<float>(_frameHeight) - bottom));

    const int32_t clippedLeft = std::max<int32_t>(0, std::min<int32_t>(px, _frameWidth));
    const int32_t clippedTop = std::max<int32_t>(0, std::min<int32_t>(py, _frameHeight));
    const int32_t clippedRight = std::max<int32_t>(clippedLeft, std::min<int32_t>(right, _frameWidth));
    const int32_t clippedBottom = std::max<int32_t>(clippedTop, std::min<int32_t>(bottomPixel, _frameHeight));

    openwheels::xbox360::renderer::setScissorRect(
        static_cast<uint32_t>(clippedLeft),
        static_cast<uint32_t>(clippedTop),
        static_cast<uint32_t>(clippedRight - clippedLeft),
        static_cast<uint32_t>(clippedBottom - clippedTop));
}

void GLViewXSDK::disableScissor()
{
    _scissorEnabled = false;
    _scissorRect = Rect(0.0f, 0.0f,
        static_cast<float>(_frameWidth), static_cast<float>(_frameHeight));
    openwheels::xbox360::renderer::setScissorRect(
        0, 0, _frameWidth, _frameHeight);
}

bool GLViewXSDK::isScissorEnabled()
{
    return _scissorEnabled;
}

Rect GLViewXSDK::getScissorRect() const
{
    return _scissorRect;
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
