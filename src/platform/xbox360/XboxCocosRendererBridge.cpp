#include "platform/xbox360/XboxCocosRendererBridge.h"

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

    // Untextured Cocos geometry samples the renderer's all-white texture. Its
    // vertex colours remain packed RGBA8 and are normalized by Xenos fetch.
    if (texture == 0 || texture == renderer::kInvalidTexture) {
        texture = renderer::solidWhiteTexture();
    }
    if (texture == renderer::kInvalidTexture)
        return false;

    renderer::setMvp(projectionMatrix);

    // Cocos 3.17.2 may submit up to 98,304 indices; XSDK's indexed draw packet
    // accepts at most 65,535. Keep complete triangles and reuse the packed
    // original vertex stream for each chunk.
    constexpr uint32_t kMaxIndicesPerDraw = 65532;
    uint32_t firstIndex = 0;
    while (firstIndex < indexCount) {
        const uint32_t remaining = indexCount - firstIndex;
        const uint32_t count = remaining > kMaxIndicesPerDraw
            ? kMaxIndicesPerDraw
            : remaining;
        if (!renderer::drawIndexedCocosTriangles(
                texture, vertices, vertexCount, indices + firstIndex, count)) {
            return false;
        }
        firstIndex += count;
    }
    return true;
}

} // namespace cocos
} // namespace xbox360
} // namespace openwheels
