// OpenWheels Xbox 360 bootstrap probe.
//
// This is a platform/toolchain smoke test, not the OpenWheels game. It proves
// that the xsdk C++ toolchain can build and run OpenWheels' modified Box2D,
// open Xenos presentation, draw text, read a controller and exit cleanly.
//
// Keep this target independent of cocos2d-x until an Xbox renderer and the
// required Cocos platform services have been implemented.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "Box2D/Box2D.h"

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"

#include "OpenWheelsXboxProbe_shaders.h"

#include "platform/xbox360/XboxSaveStore.h"

namespace {

constexpr uint32_t kSplashMilliseconds = 1200;
constexpr uint32_t kBufferCount = 2;
constexpr uint32_t kSwapInterval = 1;
constexpr uint32_t kPresentTimeoutMilliseconds = 5000;
constexpr uint32_t kGpuWaitTimeoutMilliseconds = 1000;
constexpr uint16_t kRumbleSpeed = 0x4000;

struct QuadVertex {
    float x;
    float y;
    float r;
    float g;
    float b;
    float a;
};

constexpr uint32_t kQuadVertexCount = 6;
constexpr uint32_t kQuadVertexBytes = kQuadVertexCount * sizeof(QuadVertex);
constexpr uint32_t kQuadStrideBytes = sizeof(QuadVertex);
const uint32_t kQuadStreamStrides[] = { kQuadStrideBytes };

XsdkShader g_quadVertexShader = {};
XsdkShader g_quadPixelShader = {};
volatile uint32_t* g_quadVertices = nullptr;

const XsdkVertexElement kQuadVertexLayout[] = {
    { XSDK_USAGE_POSITION, 0, XSDK_VERTEX_FLOAT2, 0, 0, { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN,
        XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
    { XSDK_USAGE_COLOR, 0, XSDK_VERTEX_FLOAT4, 0, 2 * sizeof(float), { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN,
        XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
};

bool openQuadRenderer()
{
    g_quadVertexShader.microcode = nullptr;
    g_quadPixelShader.microcode = nullptr;

    NTSTATUS status = xsdk_shader_load(
        &g_quadVertexShader, ow_quad_vert.container, ow_quad_vert.container_bytes);
    if (NT_SUCCESS(status)) {
        status = xsdk_shader_load(
            &g_quadPixelShader, ow_quad_frag.container, ow_quad_frag.container_bytes);
    }
    if (NT_SUCCESS(status)) {
        status = xsdk_shader_set_vertex_layout(
            &g_quadVertexShader,
            kQuadVertexLayout,
            sizeof(kQuadVertexLayout) / sizeof(kQuadVertexLayout[0]),
            kQuadStreamStrides);
    }
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheelsXboxProbe: 2D shader setup failed: 0x%08X",
            static_cast<unsigned>(status));
        xsdk_shader_free(&g_quadPixelShader);
        xsdk_shader_free(&g_quadVertexShader);
        return false;
    }

    g_quadVertices = xsdk_gpu_alloc(kQuadVertexBytes);
    if (!g_quadVertices) {
        xsdk_log_write("OpenWheelsXboxProbe: 2D vertex allocation failed");
        xsdk_shader_free(&g_quadPixelShader);
        xsdk_shader_free(&g_quadVertexShader);
        return false;
    }

    // A central colour-gradient quad, split into two triangles. Coordinates are
    // already in clip space; this is the same basic primitive shape Cocos batches.
    const QuadVertex vertices[kQuadVertexCount] = {
        { -0.62f,  0.48f, 1.0f, 0.25f, 0.15f, 1.0f },
        {  0.62f,  0.48f, 0.15f, 0.85f, 0.35f, 1.0f },
        { -0.62f, -0.48f, 0.20f, 0.35f, 1.0f, 1.0f },
        { -0.62f, -0.48f, 0.20f, 0.35f, 1.0f, 1.0f },
        {  0.62f,  0.48f, 0.15f, 0.85f, 0.35f, 1.0f },
        {  0.62f, -0.48f, 1.0f, 0.80f, 0.15f, 1.0f },
    };
    uint32_t words[kQuadVertexBytes / sizeof(uint32_t)] = {};
    std::memcpy(words, vertices, sizeof(vertices));
    for (uint32_t i = 0; i < kQuadVertexBytes / sizeof(uint32_t); ++i) {
        g_quadVertices[i] = words[i];
    }
    xsdk_gpu_invalidate(xsdk_gpu_address(g_quadVertices), kQuadVertexBytes);
    return true;
}

void closeQuadRenderer()
{
    if (g_quadVertices) {
        xsdk_gpu_free(g_quadVertices);
        g_quadVertices = nullptr;
    }
    xsdk_shader_free(&g_quadPixelShader);
    xsdk_shader_free(&g_quadVertexShader);
}

void drawQuad()
{
    xsdk_gpu_set_shaders(&g_quadVertexShader, &g_quadPixelShader);
    xsdk_built_shader_set_literals(&ow_quad_vert);
    xsdk_built_shader_set_literals(&ow_quad_frag);
    xsdk_gpu_set_vertices(0, xsdk_gpu_address(g_quadVertices), kQuadVertexBytes);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, kQuadVertexCount);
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

uint32_t channelFromStick(int16_t value)
{
    const int32_t shifted = static_cast<int32_t>(value) + 32768;
    return static_cast<uint32_t>(shifted) >> 8;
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

        // A resolve copies the previous eDRAM frame to the front buffer and
        // clears eDRAM to this frame's colour. The second frame is therefore
        // the first fully initialized one, as in xsdk's hello sample.
        xsdk_gpu_set_target(width, height);
        drawQuad();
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
        return 1;
    }

    if (!openQuadRenderer()) {
        (void)xsdk_gpu_close();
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
        closeQuadRenderer();
        (void)xsdk_gpu_close();
        return 1;
    }

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_text_open failed: 0x%08X",
            static_cast<unsigned>(status));
        xsdk_present_close();
        closeQuadRenderer();
        (void)xsdk_gpu_close();
        return 1;
    }

    xsdk_log_write(
        "OpenWheelsXboxProbe: display is %ux%u",
        static_cast<unsigned>(width),
        static_cast<unsigned>(height));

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
    closeQuadRenderer();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheelsXboxProbe: xsdk_gpu_close failed: 0x%08X",
            static_cast<unsigned>(status));
        return 1;
    }

    const bool storageFlushed = !storageMounted || openwheels::xbox360::storage::unmount();
    xsdk_log_write("OpenWheelsXboxProbe: stopped cleanly");
    return ran && storageFlushed ? 0 : 1;
}
