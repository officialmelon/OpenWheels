#pragma once

namespace openwheels {
namespace xbox360 {
namespace platform {

// Install the Xbox-specific FileUtils delegate after the XAM save package
// has been mounted and before constructing AppDelegate or UserDefault.
bool installFileUtils();

} // namespace platform
} // namespace xbox360
} // namespace openwheels
