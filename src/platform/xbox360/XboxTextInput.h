#pragma once

#include <string>

namespace openwheels {
namespace xbox360 {
namespace input {

// Opens the XAM on-screen keyboard synchronously on the title thread.
// Returns true when the user confirms; false when cancelled or unavailable.
bool showOnScreenKeyboard(const char* title, const char* description, std::string& text);

} // namespace input
} // namespace xbox360
} // namespace openwheels
