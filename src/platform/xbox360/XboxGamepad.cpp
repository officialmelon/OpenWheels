// Xbox 360 controller provider for OpenWheels' platform-neutral pad layer.
#include "input/Gamepad.h"
#include "input/Tilt.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "xsdk/kernel.h"
#include "xsdk/log.h"

namespace openwheels {
namespace pad {
namespace {

// Keep the controller structures' XAM ABI sizes explicit. A layout change here
// would silently corrupt button, trigger or stick state at the kernel boundary.
static_assert(sizeof(INPUT_GAMEPAD) == 12, "Unexpected XAM INPUT_GAMEPAD layout");
static_assert(sizeof(INPUT_STATE) == 16, "Unexpected XAM INPUT_STATE layout");
static_assert(sizeof(INPUT_VIBRATION) == 4, "Unexpected XAM INPUT_VIBRATION layout");

constexpr uint32_t kControllerCount = 4;

bool pressed(const INPUT_GAMEPAD& pad, uint16_t mask)
{
    return (pad.buttons & mask) != 0;
}

float positive(float value)
{
    return value > 0.0f ? std::min(1.0f, value) : 0.0f;
}

float negative(float value)
{
    return value < 0.0f ? std::min(1.0f, -value) : 0.0f;
}

float normalizedAxis(int16_t value)
{
    // The signed range is asymmetric: -32768..32767.
    return value < 0
        ? static_cast<float>(value) / 32768.0f
        : static_cast<float>(value) / 32767.0f;
}

void appendControllerState(uint32_t port, const INPUT_GAMEPAD& pad, std::vector<State>& states)
{
    State state;
    state.id = static_cast<int>(port);
    state.name = "Xbox 360 Controller " + std::to_string(port + 1);

    float* control = state.control;
    control[kA] = pressed(pad, INPUT_GAMEPAD_A) ? 1.0f : 0.0f;
    control[kB] = pressed(pad, INPUT_GAMEPAD_B) ? 1.0f : 0.0f;
    control[kX] = pressed(pad, INPUT_GAMEPAD_X) ? 1.0f : 0.0f;
    control[kY] = pressed(pad, INPUT_GAMEPAD_Y) ? 1.0f : 0.0f;
    control[kLB] = pressed(pad, INPUT_GAMEPAD_LEFT_SHOULDER) ? 1.0f : 0.0f;
    control[kRB] = pressed(pad, INPUT_GAMEPAD_RIGHT_SHOULDER) ? 1.0f : 0.0f;
    control[kLT] = static_cast<float>(pad.left_trigger) / 255.0f;
    control[kRT] = static_cast<float>(pad.right_trigger) / 255.0f;
    control[kBack] = pressed(pad, INPUT_GAMEPAD_BACK) ? 1.0f : 0.0f;
    control[kStart] = pressed(pad, INPUT_GAMEPAD_START) ? 1.0f : 0.0f;
    control[kGuide] = pressed(pad, INPUT_GAMEPAD_GUIDE) ? 1.0f : 0.0f;
    control[kLS] = pressed(pad, INPUT_GAMEPAD_LEFT_THUMB) ? 1.0f : 0.0f;
    control[kRS] = pressed(pad, INPUT_GAMEPAD_RIGHT_THUMB) ? 1.0f : 0.0f;

    control[kDUp] = pressed(pad, INPUT_GAMEPAD_DPAD_UP) ? 1.0f : 0.0f;
    control[kDDown] = pressed(pad, INPUT_GAMEPAD_DPAD_DOWN) ? 1.0f : 0.0f;
    control[kDLeft] = pressed(pad, INPUT_GAMEPAD_DPAD_LEFT) ? 1.0f : 0.0f;
    control[kDRight] = pressed(pad, INPUT_GAMEPAD_DPAD_RIGHT) ? 1.0f : 0.0f;

    // OpenWheels' state convention uses positive Y for up; XInput uses positive Y for up too.
    const float leftX = normalizedAxis(pad.thumb_lx);
    const float leftY = normalizedAxis(pad.thumb_ly);
    const float rightX = normalizedAxis(pad.thumb_rx);
    const float rightY = normalizedAxis(pad.thumb_ry);
    control[kLUp] = positive(leftY);
    control[kLDown] = negative(leftY);
    control[kLLeft] = negative(leftX);
    control[kLRight] = positive(leftX);
    control[kRUp] = positive(rightY);
    control[kRDown] = negative(rightY);
    control[kRLeft] = negative(rightX);
    control[kRRight] = positive(rightX);

    states.push_back(std::move(state));
}

void pollControllers(std::vector<State>& states)
{
    for (uint32_t port = 0; port < kControllerCount; ++port)
    {
        INPUT_STATE input = {};
        if (XamInputGetState(port, 0, &input) == ERROR_SUCCESS)
        {
            appendControllerState(port, input.gamepad, states);
        }
    }
}

void setControllerRumble(float strength, float seconds)
{
    (void)seconds; // The shared pad core sends a second callback when the rumble expires.
    const float amount = std::max(0.0f, std::min(1.0f, strength));
    INPUT_VIBRATION vibration = {};
    vibration.left_motor_speed = static_cast<uint16_t>(amount * 65535.0f + 0.5f);
    vibration.right_motor_speed = static_cast<uint16_t>(amount * 0.7f * 65535.0f + 0.5f);

    for (uint32_t port = 0; port < kControllerCount; ++port)
    {
        const uint32_t result = XamInputSetState(port, 0, &vibration);
        if (result != ERROR_SUCCESS && result != ERROR_DEVICE_NOT_CONNECTED)
        {
            xsdk_log_write(
                "OpenWheels: XamInputSetState(%u) failed: 0x%08X",
                static_cast<unsigned>(port),
                static_cast<unsigned>(result));
        }
    }
}

} // namespace

void installPlatformProvider()
{
    setPoll(pollControllers);
    setRumbleOutput(setControllerRumble);
}

} // namespace pad

namespace tilt {

// The Xbox controller has no motion sensor exposed by XAM.
void enableSensor(bool)
{
}

} // namespace tilt
} // namespace openwheels
