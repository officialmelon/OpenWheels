#pragma once

#include <cstdint>

namespace openwheels {
namespace xbox360 {
namespace renderer {

struct SolidVertex
{
    float x;
    float y;
    float r;
    float g;
    float b;
    float a;
};

// Creates the Xenos shaders and a reusable GPU vertex buffer. Call after xsdk_gpu_open().
bool initialize();

// Submits one untextured triangle-list batch in clip-space coordinates.
// The renderer waits for its previous batch before reusing the vertex buffer.
bool drawSolidTriangles(const SolidVertex* vertices, uint32_t vertexCount);

// Releases the vertex buffer and shader microcode. Call before xsdk_gpu_close().
void shutdown();

} // namespace renderer
} // namespace xbox360
} // namespace openwheels
