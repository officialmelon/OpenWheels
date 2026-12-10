#include "XboxTextInput.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "xsdk/kernel.h"
#include "xsdk/xam.h"

namespace openwheels {
namespace xbox360 {
namespace input {
namespace {

constexpr size_t kKeyboardChars = 256;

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

bool showOnScreenKeyboard(const char* title, const char* description, std::string& text)
{
    const std::vector<uint16_t> titleText =
        utf8ToUtf16(title ? title : "OpenWheels", kKeyboardChars);
    const std::vector<uint16_t> descriptionText =
        utf8ToUtf16(description ? description : "Enter text", kKeyboardChars);
    const std::vector<uint16_t> initialText = utf8ToUtf16(text, kKeyboardChars);

    uint16_t defaultText[kKeyboardChars] = {};
    uint16_t resultText[kKeyboardChars] = {};
    // Keep the title and description in their own terminated buffers.
    uint16_t titleBuffer[kKeyboardChars] = {};
    uint16_t descriptionBuffer[kKeyboardChars] = {};
    std::copy(titleText.begin(), titleText.end(), titleBuffer);
    std::copy(descriptionText.begin(), descriptionText.end(), descriptionBuffer);
    std::copy(initialText.begin(), initialText.end(), defaultText);

    uint32_t userIndex = XSDK_XAM_USER_NONE;
    char gamertag[XSDK_XAM_GAMERTAG_BYTES] = {};
    (void)xsdk_xam_signed_in_user(&userIndex, gamertag);

    XAM_OVERLAPPED overlapped = {};
    xsdk_xam_prepare(&overlapped);
    uint32_t status = xsdk_xam_keyboard(
        userIndex, titleBuffer, descriptionBuffer, defaultText,
        resultText, static_cast<uint32_t>(kKeyboardChars), &overlapped);
    status = xsdk_xam_returned(&overlapped, status);
    while (status == ERROR_IO_PENDING || status == ERROR_IO_INCOMPLETE) {
        if (overlapped.event != 0) {
            status = xsdk_xam_wait(&overlapped, 1000, nullptr);
        } else {
            // If event creation failed, xsdk_xam_wait can only poll. Yield
            // between polls while keeping the stack buffers alive for XAM.
            status = xsdk_xam_wait(&overlapped, 0, nullptr);
            if (status == ERROR_IO_PENDING || status == ERROR_IO_INCOMPLETE)
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }

    if (status != ERROR_SUCCESS || overlapped.extended_error != ERROR_SUCCESS) {
        xsdk_log_write(
            "OpenWheels Xbox: on-screen keyboard ended with status 0x%08X, extended error 0x%08X",
            static_cast<unsigned>(status),
            static_cast<unsigned>(overlapped.extended_error));
        return false;
    }

    text = utf16ToUtf8(resultText, kKeyboardChars);
    return true;
}

} // namespace input
} // namespace xbox360
} // namespace openwheels
