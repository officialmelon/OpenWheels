#include "input/Tilt.h"

#include "xsdk/log.h"

namespace openwheels {
namespace tilt {

// Xbox 360 has no motion sensor exposed by the current XSDK input API.
// Keep the shared tilt-steering setting inert and report that enabling it
// cannot provide motion input on this platform.
void enableSensor(bool enabled)
{
    if (enabled)
        xsdk_log_write("OpenWheels: tilt steering is unsupported on Xbox 360 (no motion sensor API)");
}

} // namespace tilt
} // namespace openwheels
