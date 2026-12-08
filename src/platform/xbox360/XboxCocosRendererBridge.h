#pragma once

#include <cstdint>

#include "platform/xbox360/XboxRenderer.h"

namespace openwheels {
namespace xbox360 {
namespace cocos {

struct Vertex
{
    float x;
    float y;
    float z;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
    float u;
    float v;
};

static_assert(sizeof(Vertex) == 24, "Cocos V3F_C4B_T2F vertex must be 24 bytes");

// Bridges a Cocos V3F_C4B_T2F vertex buffer and 16-bit index buffer to Xenos.
// Positions must already have the command's model-view transform applied;
// projectionMatrix is Cocos' column-major projection matrix.
bool drawTriangles(
    renderer::TextureId texture,
    const Vertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount,
    const float projectionMatrix[16],
    uint32_t glBlendSource,
    uint32_t glBlendDestination);

} // namespace cocos
} // namespace xbox360
} // namespace openwheels
