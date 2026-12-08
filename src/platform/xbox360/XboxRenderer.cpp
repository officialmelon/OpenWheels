#include "platform/xbox360/XboxRenderer.h"

#include <cstring>

#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/shader.h"

#include "OpenWheelsXboxProbe_shaders.h"

namespace openwheels {
namespace xbox360 {
namespace renderer {
namespace {

constexpr uint32_t kMaxVertices = 8192;
constexpr uint32_t kVertexStrideBytes = sizeof(SolidVertex);
constexpr uint32_t kVertexBufferBytes = kMaxVertices * kVertexStrideBytes;
constexpr uint32_t kWaitTimeoutMilliseconds = 1000;

const uint32_t kStreamStrides[] = { kVertexStrideBytes };

const XsdkVertexElement kVertexLayout[] = {
    { XSDK_USAGE_POSITION, 0, XSDK_VERTEX_FLOAT2, 0, 0,
      { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
    { XSDK_USAGE_COLOR, 0, XSDK_VERTEX_FLOAT4, 0, 2 * sizeof(float),
      { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
};

XsdkShader g_vertexShader = {};
XsdkShader g_pixelShader = {};
volatile uint32_t* g_vertices = nullptr;
uint32_t g_lastFence = 0;
bool g_initialized = false;
uint32_t g_staging[kVertexBufferBytes / sizeof(uint32_t)] = {};

void freeResources()
{
    if (g_vertices != nullptr) {
        xsdk_gpu_free(g_vertices);
        g_vertices = nullptr;
    }

    xsdk_shader_free(&g_pixelShader);
    xsdk_shader_free(&g_vertexShader);
    g_lastFence = 0;
    g_initialized = false;
}

} // namespace

bool initialize()
{
    if (g_initialized)
        return true;

    g_vertexShader.microcode = nullptr;
    g_pixelShader.microcode = nullptr;

    NTSTATUS status = xsdk_shader_load(
        &g_vertexShader, ow_quad_vert.container, ow_quad_vert.container_bytes);
    if (NT_SUCCESS(status)) {
        status = xsdk_shader_load(
            &g_pixelShader, ow_quad_frag.container, ow_quad_frag.container_bytes);
    }
    if (NT_SUCCESS(status)) {
        status = xsdk_shader_set_vertex_layout(
            &g_vertexShader,
            kVertexLayout,
            sizeof(kVertexLayout) / sizeof(kVertexLayout[0]),
            kStreamStrides);
    }

    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "OpenWheels: Xenos solid renderer shader setup failed: 0x%08X",
            static_cast<unsigned>(status));
        freeResources();
        return false;
    }

    g_vertices = xsdk_gpu_alloc(kVertexBufferBytes);
    if (g_vertices == nullptr) {
        xsdk_log_write("OpenWheels: Xenos solid renderer vertex allocation failed");
        freeResources();
        return false;
    }

    g_initialized = true;
    return true;
}

bool drawSolidTriangles(const SolidVertex* vertices, uint32_t vertexCount)
{
    if (!g_initialized || vertices == nullptr || vertexCount == 0 ||
        (vertexCount % 3) != 0 || vertexCount > kMaxVertices) {
        return false;
    }

    // Do not overwrite a stream which the GPU may still be reading.
    if (g_lastFence != 0) {
        const NTSTATUS waitStatus = xsdk_gpu_wait(g_lastFence, kWaitTimeoutMilliseconds);
        if (!NT_SUCCESS(waitStatus)) {
            xsdk_log_write(
                "OpenWheels: Xenos vertex-buffer fence wait failed: 0x%08X",
                static_cast<unsigned>(waitStatus));
            return false;
        }
    }

    const uint32_t byteCount = vertexCount * kVertexStrideBytes;
    std::memcpy(g_staging, vertices, byteCount);
    const uint32_t wordCount = byteCount / sizeof(uint32_t);
    for (uint32_t i = 0; i < wordCount; ++i)
        g_vertices[i] = g_staging[i];

    const uint32_t address = xsdk_gpu_address(g_vertices);
    xsdk_gpu_invalidate(address, byteCount);

    xsdk_gpu_set_shaders(&g_vertexShader, &g_pixelShader);
    xsdk_built_shader_set_literals(&ow_quad_vert);
    xsdk_built_shader_set_literals(&ow_quad_frag);
    xsdk_gpu_set_vertices(0, address, byteCount);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, vertexCount);

    g_lastFence = xsdk_gpu_fence();
    return true;
}

void shutdown()
{
    if (g_lastFence != 0) {
        const NTSTATUS waitStatus = xsdk_gpu_wait(g_lastFence, kWaitTimeoutMilliseconds);
        if (!NT_SUCCESS(waitStatus)) {
            xsdk_log_write(
                "OpenWheels: Xenos renderer shutdown fence wait failed: 0x%08X",
                static_cast<unsigned>(waitStatus));
        }
    }

    freeResources();
}

} // namespace renderer
} // namespace xbox360
} // namespace openwheels
