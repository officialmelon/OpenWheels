// Non-graphics Xbox 360 runtime probe for Xenia and hardware.
//
// This title deliberately avoids VdInitializeEngines, ring buffers, Xenos
// presentation and the custom renderer. It isolates the XSDK services the
// game needs before the first rendered frame: modified Box2D, XAM saved-game
// storage, FAudio/SDL3 output and XAM controller input.

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "Box2D/Box2D.h"
#include "FAudio.h"

#include "xsdk/kernel.h"
#include "xsdk/log.h"

#include "platform/xbox360/XboxSaveStore.h"

namespace {

constexpr uint32_t kAudioSampleRate = 48000;
constexpr uint32_t kAudioChannels = 2;
constexpr uint32_t kAudioFrames = kAudioSampleRate * 2;
constexpr float kAudioFrequency = 523.25f;
constexpr uint32_t kControllerPollMilliseconds = 20;
constexpr uint32_t kControllerObservationSeconds = 18;

bool runBox2DCheck()
{
    b2World world(b2Vec2(0.0f, -10.0f));

    b2BodyDef groundDefinition;
    b2Body* const ground = world.CreateBody(&groundDefinition);
    b2PolygonShape groundShape;
    groundShape.SetAsBox(50.0f, 0.5f);
    ground->CreateFixture(&groundShape, 0.0f);

    b2BodyDef fallingDefinition;
    fallingDefinition.type = b2_dynamicBody;
    fallingDefinition.position.Set(0.0f, 4.0f);
    b2Body* const falling = world.CreateBody(&fallingDefinition);

    b2CircleShape circle;
    circle.m_radius = 0.5f;

    b2FixtureDef fixtureDefinition;
    fixtureDefinition.shape = &circle;
    fixtureDefinition.density = 1.0f;
    fixtureDefinition.friction = 0.3f;
    falling->CreateFixture(&fixtureDefinition);

    for (int32_t step = 0; step < 180; ++step)
        world.Step(1.0f / 60.0f, 8, 3);

    const float32 finalHeight = falling->GetPosition().y;
    const float32 finalVelocity = falling->GetLinearVelocity().y;
    const bool passed =
        std::isfinite(finalHeight) &&
        std::isfinite(finalVelocity) &&
        finalHeight > 0.75f &&
        finalHeight < 1.25f &&
        std::fabs(finalVelocity) < 0.2f;

    xsdk_log_write(
        "OpenWheelsXboxRuntimeProbe: Box2D floor test %s (height %.4f, velocity %.4f)",
        passed ? "PASS" : "FAIL",
        static_cast<double>(finalHeight),
        static_cast<double>(finalVelocity));
    return passed;
}

bool runStorageCheck()
{
    const bool mounted = openwheels::xbox360::storage::mount();
    const std::string root = openwheels::xbox360::storage::writablePath();
    if (root.empty()) {
        xsdk_log_write(
            "OpenWheelsXboxRuntimeProbe: storage unavailable (save mount %s, no writable fallback)",
            mounted ? "PASS" : "unavailable");
        if (mounted)
            (void)openwheels::xbox360::storage::unmount();
        return false;
    }

    const std::string path = root + "xenia_runtime_probe.tmp";
    bool passed = false;
    FILE* output = std::fopen(path.c_str(), "wb");
    if (output != nullptr) {
        const bool wrote = std::fputs("OpenWheels Xbox runtime storage probe\n", output) >= 0;
        const bool flushed = std::fflush(output) == 0;
        const bool closed = std::fclose(output) == 0;
        if (wrote && flushed && closed) {
            FILE* input = std::fopen(path.c_str(), "rb");
            if (input != nullptr) {
                char buffer[96] = {};
                const bool read = std::fgets(buffer, sizeof(buffer), input) != nullptr;
                const bool closedInput = std::fclose(input) == 0;
                passed = read && closedInput &&
                    std::strcmp(buffer, "OpenWheels Xbox runtime storage probe\n") == 0;
            }
        }
    }

    const bool removed = std::remove(path.c_str()) == 0;
    passed = passed && removed;
    const bool flushedPackage = !mounted || openwheels::xbox360::storage::unmount();
    passed = passed && flushedPackage;

    xsdk_log_write(
        "OpenWheelsXboxRuntimeProbe: storage read/write %s (save package %s, path %s)",
        passed ? "PASS" : "FAIL",
        mounted ? (flushedPackage ? "mounted and flushed" : "flush failed") : "fallback",
        root.c_str());
    return passed;
}

bool runAudioCheck()
{
    static int16_t samples[kAudioFrames * kAudioChannels] = {};
    for (uint32_t frame = 0; frame < kAudioFrames; ++frame) {
        const float phase =
            6.28318530718f * kAudioFrequency *
            static_cast<float>(frame) / static_cast<float>(kAudioSampleRate);
        const int16_t sample = static_cast<int16_t>(std::sin(phase) * 6000.0f);
        samples[frame * kAudioChannels] = sample;
        samples[frame * kAudioChannels + 1] = sample;
    }

    FAudio* audio = nullptr;
    FAudioVoice* masterVoice = nullptr;
    FAudioSourceVoice* sourceVoice = nullptr;
    bool passed = false;

    uint32_t result = FAudioCreate(&audio, 0, FAUDIO_DEFAULT_PROCESSOR);
    if (result != FAUDIO_OK) {
        xsdk_log_write(
            "OpenWheelsXboxRuntimeProbe: FAudioCreate FAIL (0x%08X)",
            static_cast<unsigned>(result));
        return false;
    }

    result = FAudio_CreateMasteringVoice(
        audio, &masterVoice, kAudioChannels, kAudioSampleRate, 0, 0, nullptr);
    if (result != FAUDIO_OK) {
        xsdk_log_write(
            "OpenWheelsXboxRuntimeProbe: mastering voice FAIL (0x%08X)",
            static_cast<unsigned>(result));
        FAudio_Release(audio);
        return false;
    }

    result = FAudio_StartEngine(audio);
    if (result != FAUDIO_OK) {
        xsdk_log_write(
            "OpenWheelsXboxRuntimeProbe: FAudio_StartEngine FAIL (0x%08X)",
            static_cast<unsigned>(result));
        FAudioVoice_DestroyVoice(masterVoice);
        FAudio_Release(audio);
        return false;
    }

    FAudioWaveFormatEx format = {};
    format.wFormatTag = FAUDIO_FORMAT_PCM;
    format.nChannels = static_cast<uint16_t>(kAudioChannels);
    format.nSamplesPerSec = kAudioSampleRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<uint16_t>(kAudioChannels * sizeof(int16_t));
    format.nAvgBytesPerSec = kAudioSampleRate * format.nBlockAlign;
    format.cbSize = 0;

    result = FAudio_CreateSourceVoice(
        audio, &sourceVoice, &format, 0, 2.0f, nullptr, nullptr, nullptr);
    if (result == FAUDIO_OK) {
        FAudioBuffer buffer = {};
        buffer.Flags = FAUDIO_END_OF_STREAM;
        buffer.AudioBytes = sizeof(samples);
        buffer.pAudioData = reinterpret_cast<const uint8_t*>(samples);
        buffer.PlayLength = kAudioFrames;

        result = FAudioSourceVoice_SubmitSourceBuffer(sourceVoice, &buffer, nullptr);
        if (result == FAUDIO_OK)
            result = FAudioSourceVoice_Start(sourceVoice, 0, FAUDIO_COMMIT_NOW);

        if (result == FAUDIO_OK) {
            const auto deadline = std::chrono::steady_clock::now() +
                std::chrono::seconds(6);
            do {
                FAudioVoiceState state = {};
                FAudioSourceVoice_GetState(sourceVoice, &state, 0);
                if (state.BuffersQueued == 0) {
                    passed = true;
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            } while (std::chrono::steady_clock::now() < deadline);
        }
    }

    if (sourceVoice != nullptr) {
        (void)FAudioSourceVoice_Stop(sourceVoice, 0, FAUDIO_COMMIT_NOW);
        (void)FAudioSourceVoice_FlushSourceBuffers(sourceVoice);
        FAudioVoice_DestroyVoice(sourceVoice);
    }
    FAudioVoice_DestroyVoice(masterVoice);
    (void)FAudio_StopEngine(audio);
    FAudio_Release(audio);

    xsdk_log_write(
        "OpenWheelsXboxRuntimeProbe: FAudio stereo PCM tone %s (2 seconds, 48 kHz)",
        passed ? "PASS" : "FAIL");
    return passed;
}

void observeController()
{
    bool seenController = false;
    bool lastA = false;
    bool lastBack = false;
    int16_t lastLeftX = 0;
    const auto deadline = std::chrono::steady_clock::now() +
        std::chrono::seconds(kControllerObservationSeconds);

    xsdk_log_write(
        "OpenWheelsXboxRuntimeProbe: controller observation started (port 0, press A or BACK)");
    do {
        INPUT_STATE input = {};
        const uint32_t result = XamInputGetState(0, 0, &input);
        if (result == ERROR_SUCCESS) {
            if (!seenController) {
                xsdk_log_write("OpenWheelsXboxRuntimeProbe: controller connected on port 0");
                seenController = true;
            }

            const bool a = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
            const bool back = (input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0;
            if (a != lastA) {
                xsdk_log_write(
                    "OpenWheelsXboxRuntimeProbe: controller A %s",
                    a ? "pressed" : "released");
                lastA = a;
            }
            if (input.gamepad.thumb_lx != lastLeftX) {
                xsdk_log_write(
                    "OpenWheelsXboxRuntimeProbe: controller left_x %d",
                    static_cast<int>(input.gamepad.thumb_lx));
                lastLeftX = input.gamepad.thumb_lx;
            }
            if (back && !lastBack) {
                xsdk_log_write("OpenWheelsXboxRuntimeProbe: controller BACK received");
                break;
            }
            lastBack = back;
        }
        std::this_thread::sleep_for(
            std::chrono::milliseconds(kControllerPollMilliseconds));
    } while (std::chrono::steady_clock::now() < deadline);

    xsdk_log_write(
        "OpenWheelsXboxRuntimeProbe: controller observation %s",
        seenController ? "complete with input device" : "complete; no controller connected");
}

} // namespace

int main()
{
    xsdk_log_write("OpenWheelsXboxRuntimeProbe: starting (no Xenos GPU calls)");

    const bool box2dPassed = runBox2DCheck();
    const bool storagePassed = runStorageCheck();
    const bool audioPassed = runAudioCheck();
    observeController();

    const bool passed = box2dPassed && storagePassed && audioPassed;
    xsdk_log_write(
        "OpenWheelsXboxRuntimeProbe: checks %s (Box2D %s, storage %s, FAudio %s)",
        passed ? "PASS" : "FAIL",
        box2dPassed ? "PASS" : "FAIL",
        storagePassed ? "PASS" : "FAIL",
        audioPassed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
}
