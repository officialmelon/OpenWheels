#pragma once

#include <functional>
#include <string>

namespace openwheels {
namespace xbox360 {
namespace input {

using KeyboardCompletion = std::function<void(bool accepted, const std::string& text)>;

// Starts XAM's overlapped on-screen keyboard. The title must keep presenting
// frames; call pollOnScreenKeyboard() once per frame from the GLView loop.
bool beginOnScreenKeyboard(
    const char* title,
    const char* description,
    const std::string& initialText,
    KeyboardCompletion completion);

// Polls XAM without blocking. Completion runs on the title/render thread.
void pollOnScreenKeyboard();

// Drops the completion callback without invalidating buffers still owned by XAM.
void cancelOnScreenKeyboard();
bool isOnScreenKeyboardActive();

} // namespace input
} // namespace xbox360
} // namespace openwheels
