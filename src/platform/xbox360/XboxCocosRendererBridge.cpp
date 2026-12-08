#include "platform/xbox360/XboxCocosRendererBridge.h"

#include <vector>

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
    return renderer::drawIndexedTexturedTriangles(
        texture, converted.data(), vertexCount, indices, indexCount);
}

} // namespace cocos
} // namespace xbox360
} // namespace openwheels
