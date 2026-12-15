#include "platform/xbox360/XboxCocosRendererBridge.h"

#include <vector>

#include "xsdk/log.h"

namespace openwheels {
namespace xbox360 {
namespace cocos {

bool drawTriangles(
    renderer::TextureId texture,
    const Vertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount,
    const float projectionMatrix[16],
    uint32_t glBlendSource,
    uint32_t glBlendDestination)
{
    if (vertices == nullptr || indices == nullptr || projectionMatrix == nullptr ||
        vertexCount == 0 || vertexCount > 65536 || indexCount == 0 ||
        (indexCount % 3) != 0) {
        return false;
    }

    if (!renderer::setBlendFunction(glBlendSource, glBlendDestination))
        return false;

    static uint32_t batchTraceCount = 0;
    if (batchTraceCount++ < 96) {
        xsdk_log_write(
            "OpenWheels: Cocos batch texture=%u vertices=%u indices=%u solid=%u first-rgba=%u,%u,%u,%u",
            static_cast<unsigned>(texture), static_cast<unsigned>(vertexCount),
            static_cast<unsigned>(indexCount),
            static_cast<unsigned>(texture == 0 || texture == renderer::kInvalidTexture),
            static_cast<unsigned>(vertices[0].r), static_cast<unsigned>(vertices[0].g),
            static_cast<unsigned>(vertices[0].b), static_cast<unsigned>(vertices[0].a));
    }

    if (texture == 0 || texture == renderer::kInvalidTexture) {
        const renderer::TextureId white = renderer::solidWhiteTexture();
        if (white == renderer::kInvalidTexture)
            return false;

        // The Xenos sprite path is already used by the title's image assets.
        // Sampling a white texel preserves each vertex colour while avoiding
        // a separate solid-shader pipeline for DrawNode and menu geometry.
        static std::vector<renderer::TexturedVertex> solid;
        solid.resize(vertexCount);
        for (uint32_t i = 0; i < vertexCount; ++i) {
            const Vertex& source = vertices[i];
            renderer::TexturedVertex& destination = solid[i];
            destination.x = source.x;
            destination.y = source.y;
            destination.r = static_cast<float>(source.r) / 255.0f;
            destination.g = static_cast<float>(source.g) / 255.0f;
            destination.b = static_cast<float>(source.b) / 255.0f;
            destination.a = static_cast<float>(source.a) / 255.0f;
            destination.u = 0.5f;
            destination.v = 0.5f;
        }

        renderer::setMvp(projectionMatrix);
        constexpr uint32_t kMaxIndicesPerDraw = 65532;
        uint32_t firstIndex = 0;
        while (firstIndex < indexCount) {
            const uint32_t remaining = indexCount - firstIndex;
            const uint32_t count = remaining > kMaxIndicesPerDraw
                ? kMaxIndicesPerDraw
                : remaining;
            if (!renderer::drawIndexedTexturedTriangles(
                    white, solid.data(), vertexCount, indices + firstIndex, count)) {
                return false;
            }
            firstIndex += count;
        }
        return true;
    }

    // Cocos' standard V3F_C4B_T2F layout is converted to float colour channels
    // so the Xenos shader receives the same normalized 0..1 values as GL.
    static std::vector<renderer::TexturedVertex> converted;
    converted.resize(vertexCount);
    for (uint32_t i = 0; i < vertexCount; ++i) {
        const Vertex& source = vertices[i];
        renderer::TexturedVertex& destination = converted[i];
        destination.x = source.x;
        destination.y = source.y;
        destination.r = static_cast<float>(source.r) / 255.0f;
        destination.g = static_cast<float>(source.g) / 255.0f;
        destination.b = static_cast<float>(source.b) / 255.0f;
        destination.a = static_cast<float>(source.a) / 255.0f;
        destination.u = source.u;
        destination.v = source.v;
    }

    renderer::setMvp(projectionMatrix);

    // Cocos 3.17.2 allows up to 98,304 indices in its batch VBO. XSDK's
    // indexed draw packet accepts at most 65,535, so submit whole-triangle
    // chunks while retaining the same converted vertex buffer.
    constexpr uint32_t kMaxIndicesPerDraw = 65532;
    uint32_t firstIndex = 0;
    while (firstIndex < indexCount) {
        const uint32_t remaining = indexCount - firstIndex;
        const uint32_t count = remaining > kMaxIndicesPerDraw
            ? kMaxIndicesPerDraw
            : remaining;
        if (!renderer::drawIndexedTexturedTriangles(
                texture, converted.data(), vertexCount, indices + firstIndex, count)) {
            return false;
        }
        firstIndex += count;
    }
    return true;
}

} // namespace cocos
} // namespace xbox360
} // namespace openwheels
