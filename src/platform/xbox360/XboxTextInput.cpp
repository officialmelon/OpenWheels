#include "XboxTextInput.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/xam.h"

namespace openwheels {
namespace xbox360 {
namespace input {
namespace {

constexpr size_t kKeyboardChars = 256;

struct KeyboardRequest
{
    bool active = false;
    XAM_OVERLAPPED overlapped = {};
    std::array<uint16_t, kKeyboardChars> title = {};
    std::array<uint16_t, kKeyboardChars> description = {};
    std::array<uint16_t, kKeyboardChars> defaultText = {};
    std::array<uint16_t, kKeyboardChars> resultText = {};
    KeyboardCompletion completion;
};

KeyboardRequest& request()
{
    static KeyboardRequest value;
    return value;
}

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

} // namespace

bool beginOnScreenKeyboard(
    const char* title,
    const char* description,
    const std::string& initialText,
    KeyboardCompletion completion)
{
    KeyboardRequest& pending = request();
    if (pending.active)
        return false;

    const std::vector<uint16_t> titleText =
        utf8ToUtf16(title ? title : "OpenWheels", kKeyboardChars);
    const std::vector<uint16_t> descriptionText =
        utf8ToUtf16(description ? description : "Enter text", kKeyboardChars);
    const std::vector<uint16_t> initial =
        utf8ToUtf16(initialText, kKeyboardChars);

    pending.title.fill(0);
    pending.description.fill(0);
    pending.defaultText.fill(0);
    pending.resultText.fill(0);
    std::copy(titleText.begin(), titleText.end(), pending.title.begin());
    std::copy(descriptionText.begin(), descriptionText.end(), pending.description.begin());
    std::copy(initial.begin(), initial.end(), pending.defaultText.begin());
    pending.completion = std::move(completion);

    uint32_t userIndex = XSDK_XAM_USER_NONE;
    char gamertag[XSDK_XAM_GAMERTAG_BYTES] = {};
    (void)xsdk_xam_signed_in_user(&userIndex, gamertag);

    // xsdk_xam_keyboard owns overlapped preparation and synchronous/
    // asynchronous completion normalization; do not wrap it a second time.
    const uint32_t status = xsdk_xam_keyboard(
        userIndex, pending.title.data(), pending.description.data(),
        pending.defaultText.data(), pending.resultText.data(),
        static_cast<uint32_t>(kKeyboardChars), &pending.overlapped);

    if (status == ERROR_IO_PENDING || status == ERROR_IO_INCOMPLETE) {
        pending.active = true;
        return true;
    }

    const bool accepted =
        status == ERROR_SUCCESS &&
        pending.overlapped.extended_error == ERROR_SUCCESS;
    const std::string result = accepted
        ? utf16ToUtf8(pending.resultText.data(), kKeyboardChars)
        : std::string();
    KeyboardCompletion callback = std::move(pending.completion);
    pending.active = false;
    if (callback)
        callback(accepted, result);
    return true;
}

void pollOnScreenKeyboard()
{
    KeyboardRequest& pending = request();
    if (!pending.active)
        return;

    // XAM dialogs are presented over the title; never wait here. Cocos'
    // Application loop calls GLView::pollEvents after every presented frame.
    const uint32_t status = xsdk_xam_wait(&pending.overlapped, 0, nullptr);
    if (status == ERROR_IO_INCOMPLETE || status == ERROR_IO_PENDING)
        return;

    const bool accepted =
        status == ERROR_SUCCESS &&
        pending.overlapped.extended_error == ERROR_SUCCESS;
    const std::string result = accepted
        ? utf16ToUtf8(pending.resultText.data(), kKeyboardChars)
        : std::string();
    KeyboardCompletion callback = std::move(pending.completion);
    pending.active = false;

    if (!accepted) {
        xsdk_log_write(
            "OpenWheels Xbox: on-screen keyboard ended with status 0x%08X, extended error 0x%08X",
            static_cast<unsigned>(status),
            static_cast<unsigned>(pending.overlapped.extended_error));
    }
    if (callback)
        callback(accepted, result);
}

void cancelOnScreenKeyboard()
{
    // Do not free or reuse the XAM buffers until its overlapped request ends.
    request().completion = KeyboardCompletion();
}

bool isOnScreenKeyboardActive()
{
    return request().active;
}

} // namespace input
} // namespace xbox360
} // namespace openwheels
