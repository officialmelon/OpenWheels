#pragma once

// Xbox 360 persistent storage for OpenWheels, backed by an XAM saved-game
// content package. The mounted drive is exposed through xsdk's POSIX file API.

namespace openwheels {
namespace xbox360 {
namespace storage {

// Mounts the title's save package as save: and creates save:/OpenWheels/.
// The package is owned by the current XEX title ID; it is not shared with
// the diagnostic probe or other titles.
bool mount();

// Flushes and unmounts the package. Call only after the game has closed its
// file handles.
bool unmount();

bool isMounted();

// Cocos FileUtils/UserDefault should use this as its writable directory once
// the platform FileUtils delegate is installed.
const char* writablePath();

} // namespace storage
} // namespace xbox360
} // namespace openwheels
