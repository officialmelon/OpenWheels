#include "input/Tilt.h"

namespace openwheels {
namespace tilt {

// Xbox 360 has no motion sensor exposed by the current XSDK input API.
// Keep the shared tilt-steering setting inert without an Android/iOS sensor.
void enableSensor(bool)
{
}

} // namespace tilt
} // namespace openwheels
