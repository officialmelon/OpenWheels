#include "platform/xbox360/XboxGLView.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>
#include <vector>

#include "base/CCIMEDispatcher.h"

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

std::vector<uint16_t> utf8ToUtf16(const std::string& input, size_t maxChars)
{
    std::vector<uint16_t> output;
    output.reserve(std::min(input.size(), maxChars));
    for (size_t i = 0; i < input.size() && output.size() + 1 < maxChars;) {
        const uint8_t first = static_cast<uint8_t>(input[i]);
        uint32_t codepoint = 0xFFFDu;
        size_t count = 1;
        if (first < 0x80u) {
            codepoint = first;
        } else if ((first & 0xE0u) == 0xC0u && i + 1 < input.size() &&
                   (static_cast<uint8_t>(input[i + 1]) & 0xC0u) == 0x80u) {
            codepoint = ((first & 0x1Fu) << 6) |
                        (static_cast<uint8_t>(input[i + 1]) & 0x3Fu);
            count = 2;
            if (codepoint < 0x80u) codepoint = 0xFFFDu;
        } else if ((first & 0xF0u) == 0xE0u && i + 2 < input.size() &&
                   (static_cast<uint8_t>(input[i + 1]) & 0xC0u) == 0x80u &&
                   (static_cast<uint8_t>(input[i + 2]) & 0xC0u) == 0x80u) {
            codepoint = ((first & 0x0Fu) << 12) |
                        ((static_cast<uint8_t>(input[i + 1]) & 0x3Fu) << 6) |
                        (static_cast<uint8_t>(input[i + 2]) & 0x3Fu);
            count = 3;
            if (codepoint < 0x800u || (codepoint >= 0xD800u && codepoint <= 0xDFFFu))
                codepoint = 0xFFFDu;
        } else if ((first & 0xF8u) == 0xF0u && i + 3 < input.size() &&
                   (static_cast<uint8_t>(input[i + 1]) & 0xC0u) == 0x80u &&
                   (static_cast<uint8_t>(input[i + 2]) & 0xC0u) == 0x80u &&
                   (static_cast<uint8_t>(input[i + 3]) & 0xC0u) == 0x80u) {
            codepoint = ((first & 0x07u) << 18) |
                        ((static_cast<uint8_t>(input[i + 1]) & 0x3Fu) << 12) |
                        ((static_cast<uint8_t>(input[i + 2]) & 0x3Fu) << 6) |
                        (static_cast<uint8_t>(input[i + 3]) & 0x3Fu);
            count = 4;
            if (codepoint < 0x10000u || codepoint > 0x10FFFFu)
                codepoint = 0xFFFDu;
        }
        i += count;
        if (codepoint <= 0xFFFFu) {
            output.push_back(static_cast<uint16_t>(codepoint));
        } else {
            codepoint -= 0x10000u;
            if (output.size() + 2 >= maxChars)
                break;
            output.push_back(static_cast<uint16_t>(0xD800u + (codepoint >> 10)));
            output.push_back(static_cast<uint16_t>(0xDC00u + (codepoint & 0x3FFu)));
        }
    }
    output.push_back(0);
    return output;
}

void appendUtf8(std::string& output, uint32_t codepoint)
{
    if (codepoint <= 0x7Fu) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FFu) {
        output.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    } else if (codepoint <= 0xFFFFu) {
        output.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    } else {
        output.push_back(static_cast<char>(0xF0u | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
}

std::string utf16ToUtf8(const uint16_t* input, size_t maxChars)
{
    std::string output;
    for (size_t i = 0; i < maxChars && input[i] != 0; ++i) {
        uint32_t codepoint = input[i];
        if (codepoint >= 0xD800u && codepoint <= 0xDBFFu &&
            i + 1 < maxChars && input[i + 1] >= 0xDC00u && input[i + 1] <= 0xDFFFu) {
            codepoint = 0x10000u + ((codepoint - 0xD800u) << 10) +
                        (input[++i] - 0xDC00u);
        } else if (codepoint >= 0xD800u && codepoint <= 0xDFFFu) {
            codepoint = 0xFFFDu;
        }
        appendUtf8(output, codepoint);
    }
    return output;
}

const uint16_t kKeyboardTitle[] = {
    'O', 'p', 'e', 'n', 'W', 'h', 'e', 'e', 'l', 's', 0
};
const uint16_t kKeyboardDescription[] = {
    'E', 'n', 't', 'e', 'r', ' ', 't', 'e', 'x', 't', ' ', 'f', 'o', 'r', ' ',
    't', 'h', 'e', ' ', 'g', 'a', 'm', 'e', 0
};
}

GLViewXSDK::GLViewXSDK()
    : _shouldClose(false)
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
    if (!open)
        return;

    IMEDispatcher* dispatcher = IMEDispatcher::sharedDispatcher();
    if (dispatcher == nullptr || !dispatcher->isAnyDelegateAttachedWithIME())
        return;

    constexpr size_t kKeyboardChars = 256;
    const std::vector<uint16_t> initial =
        utf8ToUtf16(dispatcher->getContentText(), kKeyboardChars);
    uint16_t defaultText[kKeyboardChars] = {};
    std::copy(initial.begin(), initial.end(), defaultText);
    uint16_t text[kKeyboardChars] = {};

    uint32_t userIndex = XSDK_XAM_USER_NONE;
    char gamertag[XSDK_XAM_GAMERTAG_BYTES] = {};
    (void)xsdk_xam_signed_in_user(&userIndex, gamertag);

    XAM_OVERLAPPED overlapped = {};
    xsdk_xam_prepare(&overlapped);
    uint32_t result = xsdk_xam_keyboard(
        userIndex, kKeyboardTitle, kKeyboardDescription, defaultText,
        text, static_cast<uint32_t>(kKeyboardChars), &overlapped);
    result = xsdk_xam_returned(&overlapped, result);
    while (result == ERROR_IO_PENDING || result == ERROR_IO_INCOMPLETE)
        result = xsdk_xam_wait(&overlapped, 1000, nullptr);

    if (result != ERROR_SUCCESS) {
        xsdk_log_write("OpenWheels Xbox: on-screen keyboard failed: 0x%08X",
                       static_cast<unsigned>(result));
        return;
    }

    const std::string entered = utf16ToUtf8(text, kKeyboardChars);
    // XAM returns the complete edited value; replace the delegate's previous
    // value instead of appending the same prefix a second time.
    for (size_t i = 0; i < 256 && !dispatcher->getContentText().empty(); ++i)
        dispatcher->dispatchDeleteBackward();
    if (!entered.empty())
        dispatcher->dispatchInsertText(entered.data(), entered.size());
}

bool GLViewXSDK::windowShouldClose()
{
    return _shouldClose;
}

void GLViewXSDK::pollEvents()
{
    if (_shouldClose || _frameReady)
        return;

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
        _shouldClose = true;
        return;
    }

    // The Xenos target is cleared by resolving the frame at swapBuffers().
    // Scene commands are submitted to this eDRAM target in between.
    xsdk_gpu_set_target(_frameWidth, _frameHeight);

    // eDRAM contents are undefined until the first resolve. Seed the target
    // with an opaque black clear before Cocos writes its first scene frame.
    // The following present_end resolves the completed scene into the same
    // display buffer, so this initialization is not a separate visible frame.
    if (!_initialTargetCleared) {
        xsdk_gpu_resolve(
            _frameAddress, _frameWidth, _frameHeight, 0xFF000000u);
        xsdk_gpu_set_target(_frameWidth, _frameHeight);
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
