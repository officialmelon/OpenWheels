// OpenWheels Xbox 360 bootstrap probe.
//
// This is a platform/toolchain smoke test, not the OpenWheels game. It proves
// that the xsdk C++ toolchain can build and run OpenWheels' modified Box2D,
// open Xenos presentation, draw text, read a controller and exit cleanly.
//
// Keep this target independent of cocos2d-x until an Xbox renderer and the
// required Cocos platform services have been implemented.

#include <chrono>
#include <cmath>
#include <cstdint>
#include <thread>

#include "Box2D/Box2D.h"
#include "FAudio.h"

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"


#include "platform/xbox360/XboxRenderer.h"
#include "platform/xbox360/XboxSaveStore.h"

namespace {

constexpr uint32_t kSplashMilliseconds = 1200;
constexpr uint32_t kBufferCount = 2;
constexpr uint32_t kSwapInterval = 1;
constexpr uint32_t kPresentTimeoutMilliseconds = 5000;
constexpr uint32_t kGpuWaitTimeoutMilliseconds = 1000;
constexpr uint16_t kRumbleSpeed = 0x4000;

constexpr uint32_t kDemoTextureWidth = 32;
constexpr uint32_t kDemoTextureHeight = 32;

openwheels::xbox360::renderer::TextureId g_demoTexture =
    openwheels::xbox360::renderer::kInvalidTexture;
openwheels::xbox360::renderer::TextureId g_renderTargetTexture =
    openwheels::xbox360::renderer::kInvalidTexture;

bool createDemoTexture()
{
    static uint8_t rgba[kDemoTextureWidth * kDemoTextureHeight * 4];
    for (uint32_t y = 0; y < kDemoTextureHeight; ++y) {
        for (uint32_t x = 0; x < kDemoTextureWidth; ++x) {
            const bool light = ((x / 8) + (y / 8)) % 2 == 0;
            const uint32_t offset = (y * kDemoTextureWidth + x) * 4;
            rgba[offset + 0] = light ? 245 : 55;
            rgba[offset + 1] = static_cast<uint8_t>(40 + y * 6);
            rgba[offset + 2] = light ? 80 : 225;
            rgba[offset + 3] = 255;
        }
    }

    g_demoTexture = openwheels::xbox360::renderer::createTextureRGBA(
        kDemoTextureWidth, kDemoTextureHeight, rgba, kDemoTextureWidth * 4);
    if (g_demoTexture == openwheels::xbox360::renderer::kInvalidTexture) {
        xsdk_log_write("OpenWheelsXboxProbe: checker texture creation failed");
        return false;
    }
    return true;
}

bool createRenderTargetTexture()
{
    static uint8_t initialPixels[64 * 64 * 4] = {};
    g_renderTargetTexture = openwheels::xbox360::renderer::createTextureRGBA(
        64, 64, initialPixels, 64 * 4);
    if (g_renderTargetTexture == openwheels::xbox360::renderer::kInvalidTexture ||
        !openwheels::xbox360::renderer::registerRenderTarget(g_renderTargetTexture)) {
        xsdk_log_write("OpenWheelsXboxProbe: Xenos render target registration FAIL");
        openwheels::xbox360::renderer::destroyTexture(g_renderTargetTexture);
        g_renderTargetTexture = openwheels::xbox360::renderer::kInvalidTexture;
        return false;
    }
    xsdk_log_write("OpenWheelsXboxProbe: Xenos render target registered before presentation");
    return true;
}

bool drawDemoQuad()
{
    static const openwheels::xbox360::renderer::TexturedVertex textured[] = {
        { -0.62f,  0.48f, 1, 1, 1, 1, 0, 0 },
        {  0.62f,  0.48f, 1, 1, 1, 1, 1, 0 },
        { -0.62f, -0.48f, 1, 1, 1, 1, 0, 1 },
        { -0.62f, -0.48f, 1, 1, 1, 1, 0, 1 },
        {  0.62f,  0.48f, 1, 1, 1, 1, 1, 0 },
        {  0.62f, -0.48f, 1, 1, 1, 1, 1, 1 },
    };
    static const openwheels::xbox360::renderer::SolidVertex solid[] = {
        { -0.62f,  0.48f, 1.0f, 0.25f, 0.15f, 1.0f },
        {  0.62f,  0.48f, 0.15f, 0.85f, 0.35f, 1.0f },
        { -0.62f, -0.48f, 0.20f, 0.35f, 1.0f, 1.0f },
        { -0.62f, -0.48f, 0.20f, 0.35f, 1.0f, 1.0f },
        {  0.62f,  0.48f, 0.15f, 0.85f, 0.35f, 1.0f },
        {  0.62f, -0.48f, 1.0f, 0.80f, 0.15f, 1.0f },
    };

    if (g_demoTexture != openwheels::xbox360::renderer::kInvalidTexture) {
        return openwheels::xbox360::renderer::drawTexturedTriangles(
            g_demoTexture, textured, sizeof(textured) / sizeof(textured[0]));
    }

    return openwheels::xbox360::renderer::drawSolidTriangles(
        solid, sizeof(solid) / sizeof(solid[0]));
}

bool runBox2DCheck()
{
    // This compiles and executes the Box2D revision and browser-physics
    // modifications maintained by OpenWheels, rather than a system copy.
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

    for (int32_t step = 0; step < 180; ++step) {
        world.Step(1.0f / 60.0f, 8, 3);
    }

    const float32 finalHeight = falling->GetPosition().y;
    const float32 finalVelocity = falling->GetLinearVelocity().y;
    const bool passed =
        std::isfinite(finalHeight) &&
        std::isfinite(finalVelocity) &&
        finalHeight > 0.75f &&
        finalHeight < 1.25f &&
        std::fabs(finalVelocity) < 0.2f;

    xsdk_log_write(
        "OpenWheelsXboxProbe: Box2D floor test %s (height %.4f, velocity %.4f)",
        passed ? "PASS" : "FAIL",
        static_cast<double>(finalHeight),
        static_cast<double>(finalVelocity));
    return passed;
}

bool runAudioCheck()
{
    // Generate a short stereo PCM tone through the same FAudio-Xenon/SDL3
    // backend linked into the game. CI captures the emulator's host audio
    // monitor, so this proves more than merely constructing the audio engine.
    constexpr uint32_t sampleRate = 48000;
    constexpr uint32_t channels = 2;
    constexpr uint32_t frames = sampleRate;
    constexpr float frequency = 523.25f;
    static int16_t samples[frames * channels] = {};

    for (uint32_t frame = 0; frame < frames; ++frame) {
        const float phase = 6.28318530718f * frequency *
            static_cast<float>(frame) / static_cast<float>(sampleRate);
        const int16_t sample = static_cast<int16_t>(std::sin(phase) * 6000.0f);
        samples[frame * channels] = sample;
        samples[frame * channels + 1] = sample;
    }

    FAudio* audio = nullptr;
    FAudioVoice* masterVoice = nullptr;
    FAudioSourceVoice* sourceVoice = nullptr;
    bool passed = false;

    if (FAudioCreate(&audio, 0, FAUDIO_DEFAULT_PROCESSOR) != FAUDIO_OK) {
        xsdk_log_write("OpenWheelsXboxProbe: FAudioCreate FAIL");
        return false;
    }

    if (FAudio_CreateMasteringVoice(
            audio, &masterVoice, channels, sampleRate, 0, 0, nullptr) != FAUDIO_OK) {
        xsdk_log_write("OpenWheelsXboxProbe: FAudio mastering voice FAIL");
        FAudio_Release(audio);
        return false;
    }

    if (FAudio_StartEngine(audio) != FAUDIO_OK) {
        xsdk_log_write("OpenWheelsXboxProbe: FAudio_StartEngine FAIL");
        FAudioVoice_DestroyVoice(masterVoice);
        FAudio_Release(audio);
        return false;
    }

    FAudioWaveFormatEx format = {};
    format.wFormatTag = FAUDIO_FORMAT_PCM;
    format.nChannels = static_cast<uint16_t>(channels);
    format.nSamplesPerSec = sampleRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<uint16_t>(channels * sizeof(int16_t));
    format.nAvgBytesPerSec = sampleRate * format.nBlockAlign;
    format.cbSize = 0;

    if (FAudio_CreateSourceVoice(
            audio, &sourceVoice, &format, 0, 2.0f, nullptr, nullptr, nullptr) != FAUDIO_OK) {
        xsdk_log_write("OpenWheelsXboxProbe: FAudio source voice FAIL");
    } else {
        FAudioBuffer buffer = {};
        buffer.Flags = FAUDIO_END_OF_STREAM;
        buffer.AudioBytes = sizeof(samples);
        buffer.pAudioData = reinterpret_cast<const uint8_t*>(samples);
        buffer.PlayBegin = 0;
        buffer.PlayLength = frames;
        buffer.LoopBegin = 0;
        buffer.LoopLength = 0;
        buffer.LoopCount = 0;
        buffer.pContext = nullptr;

        if (FAudioSourceVoice_SubmitSourceBuffer(sourceVoice, &buffer, nullptr) == FAUDIO_OK &&
            FAudioSourceVoice_Start(sourceVoice, 0, FAUDIO_COMMIT_NOW) == FAUDIO_OK) {
            FAudioVoiceState state = {};
            const auto deadline = std::chrono::steady_clock::now() +
                std::chrono::seconds(4);
            do {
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
        "OpenWheelsXboxProbe: FAudio stereo PCM tone %s",
        passed ? "PASS" : "FAIL");
    return passed;
}

uint32_t channelFromStick(int16_t value)
{
    const int32_t shifted = static_cast<int32_t>(value) + 32768;
    return static_cast<uint32_t>(shifted) >> 8;
}

bool runRenderTargetCheck()
{
    using namespace openwheels::xbox360::renderer;
    // createRenderTargetTexture() deliberately ran before xsdk_present_open()
    // and before the first presentation target was bound.
    if (g_renderTargetTexture == kInvalidTexture) {
        xsdk_log_write("OpenWheelsXboxProbe: early render target registration was not available");
        return false;
    }
    if (!beginRenderTarget(g_renderTargetTexture, true)) {
        xsdk_log_write("OpenWheelsXboxProbe: Xenos render target begin FAIL");
        destroyTexture(g_renderTargetTexture);
        g_renderTargetTexture = kInvalidTexture;
        return false;
    }

    const float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    const SolidVertex fill[] = {
        { -1.0f, -1.0f, 0.10f, 0.75f, 0.25f, 1.0f },
        { -1.0f,  1.0f, 0.10f, 0.75f, 0.25f, 1.0f },
        {  1.0f, -1.0f, 0.10f, 0.75f, 0.25f, 1.0f },
        {  1.0f, -1.0f, 0.10f, 0.75f, 0.25f, 1.0f },
        { -1.0f,  1.0f, 0.10f, 0.75f, 0.25f, 1.0f },
        {  1.0f,  1.0f, 0.10f, 0.75f, 0.25f, 1.0f },
    };
    setMvp(identity);
    const bool cleared = clearRenderTarget(g_renderTargetTexture, 0.0f, 0.0f, 0.0f, 1.0f);
    const bool blendReady = setBlendFunction(0x0001u, 0x0000u);
    const bool drawn = cleared && blendReady && drawSolidTriangles(fill, 6);
    (void)setBlendFunction(0x0302u, 0x0303u);
    const bool resolved = endRenderTarget(g_renderTargetTexture);
    if (!drawn || !resolved) {
        xsdk_log_write("OpenWheelsXboxProbe: Xenos render target draw/resolve FAIL");
        destroyTexture(g_renderTargetTexture);
        g_renderTargetTexture = kInvalidTexture;
        return false;
    }
    xsdk_log_write("OpenWheelsXboxProbe: Xenos colour render target PASS (64x64)");
    return true;
}

bool drawRenderTargetPreview()
{
    using namespace openwheels::xbox360::renderer;
    if (g_renderTargetTexture == kInvalidTexture) return false;
    static const TexturedVertex quad[] = {
        { 0.48f, -0.70f, 1,1,1,1, 0,0 },
        { 0.48f,  0.70f, 1,1,1,1, 0,1 },
        { 0.92f, -0.70f, 1,1,1,1, 1,0 },
        { 0.92f, -0.70f, 1,1,1,1, 1,0 },
        { 0.48f,  0.70f, 1,1,1,1, 0,1 },
        { 0.92f,  0.70f, 1,1,1,1, 1,1 },
    };
    const float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    setMvp(identity);
    return setBlendFunction(0x0001u, 0x0000u) &&
        drawTexturedTriangles(g_renderTargetTexture, quad, 6);
}

uint32_t backgroundColour(const INPUT_GAMEPAD& pad)
{
    // Follow the same stick/trigger colour mapping as xsdk's hello sample.
    const uint32_t dim = 255u - pad.left_trigger;
    const uint32_t red = channelFromStick(pad.thumb_lx);
    const uint32_t green = channelFromStick(pad.thumb_ry);
    const uint32_t blue = pad.right_trigger;

    return 0xFF000000u
        | ((red * dim / 255u) << 16)
        | ((green * dim / 255u) << 8)
        | (blue * dim / 255u);
}

void setRumble(bool enabled)
{
    const uint16_t speed = enabled ? kRumbleSpeed : 0u;
    const INPUT_VIBRATION vibration = { speed, speed };

    const uint32_t result = XamInputSetState(0, 0, &vibration);
    if (result != ERROR_SUCCESS) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: XamInputSetState failed: 0x%08X",
            static_cast<unsigned>(result));
    }
}

bool run(uint32_t width, uint32_t height)
{
    uint32_t lastInputResult = ERROR_SUCCESS;
    bool rumbling = false;
    bool frameLoopHealthy = true;

    for (;;) {
        INPUT_STATE input = {};
        const uint32_t inputResult = XamInputGetState(0, 0, &input);

        if (inputResult != lastInputResult) {
            xsdk_log_write(
                "OpenWheelsXboxProbe: XamInputGetState returned 0x%08X",
                static_cast<unsigned>(inputResult));
            lastInputResult = inputResult;
        }

        if (inputResult != ERROR_SUCCESS) {
            input = {};
        }

        if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0) {
            break;
        }

        const bool requestRumble =
            (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
        if (requestRumble != rumbling) {
            setRumble(requestRumble);
            rumbling = requestRumble;
        }

        uint32_t frameAddress = 0;
        const NTSTATUS beginStatus = xsdk_present_begin(
            &frameAddress, kPresentTimeoutMilliseconds);
        if (!NT_SUCCESS(beginStatus)) {
            xsdk_log_write(
                "OpenWheelsXboxProbe: xsdk_present_begin failed: 0x%08X",
                static_cast<unsigned>(beginStatus));
            frameLoopHealthy = false;
            break;
        }

        // Establish renderer state for the presentation target before drawing.
        if (!openwheels::xbox360::renderer::setPresentationTarget(width, height)) {
            xsdk_log_write("OpenWheelsXboxProbe: presentation target bind failed");
            // Close the buffer acquired above before leaving the frame loop.
            xsdk_present_end();
            frameLoopHealthy = false;
            break;
        }
        // Exercise eDRAM allocation, clear, draw, resolve and texture sampling
        // once before relying on this path from Cocos RenderTexture.
        static bool renderTargetChecked = false;
        if (!renderTargetChecked) {
            if (!runRenderTargetCheck()) frameLoopHealthy = false;
            renderTargetChecked = true;
        }
        if (!drawDemoQuad()) {
            xsdk_log_write("OpenWheelsXboxProbe: demo geometry submission failed");
            frameLoopHealthy = false;
        }
        if (g_renderTargetTexture != openwheels::xbox360::renderer::kInvalidTexture && !drawRenderTargetPreview()) {
            xsdk_log_write("OpenWheelsXboxProbe: render target preview draw failed");
            frameLoopHealthy = false;
        }
        xsdk_text_draw(
            48, 48, 2, 0xFFFFFFFFu,
            "OpenWheels\n"
            "Xbox 360 xsdk bootstrap\n"
            "\n"
            "OpenWheels Box2D: tested\n"
            "GPU presentation: active\n"
            "Text rendering: active\n"
            "Controller: active when connected\n"
            "Storage package: "
        );
        xsdk_text_draw(
            48, 48 + 9 * 40, 2, 0xFFFFFFFFu,
            openwheels::xbox360::storage::isMounted() ? "mounted" : "unavailable"
        );
        xsdk_text_draw(
            48, 48 + 11 * 40, 2, 0xFFFFFFFFu,
            "Move the left stick to change the background.\n"
            "Hold A to test controller vibration.\n"
            "Press BACK to exit."
        );

        xsdk_gpu_resolve(
            frameAddress,
            width,
            height,
            backgroundColour(input.gamepad));
        xsdk_present_end();

        // Present the diagnostic failure frame once, then return a failing
        // process status instead of reporting success or waiting for BACK.
        if (!frameLoopHealthy)
            break;
    }

    if (rumbling) {
        setRumble(false);
    }

    return frameLoopHealthy;
}

} // namespace

int main()
{
    xsdk_log_write("OpenWheelsXboxProbe: starting");

    if (!runBox2DCheck()) {
        xsdk_log_write("OpenWheelsXboxProbe: Box2D check failed");
        return 1;
    }

    // The current title ID owns this diagnostic save package. The final game
    // will keep its own title ID and therefore its own persistent save space.
    const bool storageMounted = openwheels::xbox360::storage::mount();
    if (!storageMounted) {
        xsdk_log_write("OpenWheelsXboxProbe: continuing without persistent storage");
    }

    // xsdk_splash_show owns the display temporarily and must run before the
    // title opens the GPU.
    const NTSTATUS splashStatus = xsdk_splash_show(kSplashMilliseconds);
    if (!NT_SUCCESS(splashStatus)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_splash_show failed: 0x%08X",
            static_cast<unsigned>(splashStatus));
    }

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_gpu_open failed: 0x%08X",
            static_cast<unsigned>(status));
        if (storageMounted)
            (void)openwheels::xbox360::storage::unmount();
        return 1;
    }

    if (!openwheels::xbox360::renderer::initialize()) {
        (void)xsdk_gpu_close();
        if (storageMounted)
            (void)openwheels::xbox360::storage::unmount();
        return 1;
    }
    (void)createDemoTexture();
    if (!createRenderTargetTexture()) {
        openwheels::xbox360::renderer::destroyTexture(g_renderTargetTexture);
        openwheels::xbox360::renderer::destroyTexture(g_demoTexture);
        openwheels::xbox360::renderer::shutdown();
        (void)xsdk_gpu_close();
        if (storageMounted)
            (void)openwheels::xbox360::storage::unmount();
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(
        XSDK_DISPLAY_720P,
        kBufferCount,
        kSwapInterval,
        &width,
        &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_present_open failed: 0x%08X",
            static_cast<unsigned>(status));
        openwheels::xbox360::renderer::destroyTexture(g_renderTargetTexture);
        openwheels::xbox360::renderer::destroyTexture(g_demoTexture);
        openwheels::xbox360::renderer::shutdown();
        (void)xsdk_gpu_close();
        if (storageMounted)
            (void)openwheels::xbox360::storage::unmount();
        return 1;
    }

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_text_open failed: 0x%08X",
            static_cast<unsigned>(status));
        xsdk_present_close();
        openwheels::xbox360::renderer::destroyTexture(g_renderTargetTexture);
        openwheels::xbox360::renderer::destroyTexture(g_demoTexture);
        openwheels::xbox360::renderer::shutdown();
        (void)xsdk_gpu_close();
        if (storageMounted)
            (void)openwheels::xbox360::storage::unmount();
        return 1;
    }

    xsdk_log_write(
        "OpenWheelsXboxProbe: display is %ux%u",
        static_cast<unsigned>(width),
        static_cast<unsigned>(height));

    const bool audioPassed = runAudioCheck();
    const bool ran = run(width, height);

    // Drain queued draws before releasing the text resources they reference.
    status = xsdk_gpu_wait(
        xsdk_gpu_fence(), kGpuWaitTimeoutMilliseconds);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_gpu_wait failed: 0x%08X",
            static_cast<unsigned>(status));
    }

    xsdk_text_close();
    xsdk_present_close();
    openwheels::xbox360::renderer::destroyTexture(g_renderTargetTexture);
    openwheels::xbox360::renderer::destroyTexture(g_demoTexture);
    openwheels::xbox360::renderer::shutdown();

    status = xsdk_gpu_close();
    const bool gpuClosed = NT_SUCCESS(status);
    if (!gpuClosed) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_gpu_close failed: 0x%08X",
            static_cast<unsigned>(status));
    }

    const bool storageFlushed = !storageMounted || openwheels::xbox360::storage::unmount();
    xsdk_log_write("OpenWheelsXboxProbe: stopped");
    return ran && audioPassed && gpuClosed && storageFlushed ? 0 : 1;
}
