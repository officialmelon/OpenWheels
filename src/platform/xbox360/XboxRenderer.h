#pragma once
#include <cstddef>
#include <cstdint>
namespace openwheels { namespace xbox360 { namespace renderer {
struct SolidVertex { float x, y, r, g, b, a; };

// Matches Cocos2d-x V3F_C4B_T2F exactly. The Xbox vertex-fetch layout reads
// position.xy, normalized RGBA8, and UV directly from this 24-byte stream.
struct CocosVertex { float x, y, z; uint8_t r, g, b, a; float u, v; };
static_assert(sizeof(CocosVertex) == 24, "Cocos vertex must remain 24 bytes");
static_assert(offsetof(CocosVertex, r) == 12, "Cocos colour offset changed");
static_assert(offsetof(CocosVertex, u) == 16, "Cocos UV offset changed");
struct TexturedVertex { float x, y, r, g, b, a, u, v; };
typedef uint32_t TextureId;
constexpr TextureId kInvalidTexture = 0;
enum TextureAddressMode {
    kTextureAddressClamp,
    kTextureAddressWrap,
    kTextureAddressMirror
};
bool initialize();
TextureId solidWhiteTexture();
bool setTextureFiltering(TextureId texture, bool linear);
bool setTextureParameters(
    TextureId texture,
    bool minLinear,
    bool magLinear,
    TextureAddressMode addressU,
    TextureAddressMode addressV);
void setScissorRect(uint32_t x, uint32_t y, uint32_t width, uint32_t height);
bool setPresentationTarget(uint32_t width, uint32_t height);
void setViewport(float x, float y, float width, float height);
bool registerRenderTarget(TextureId texture);
bool beginRenderTarget(TextureId texture, bool clearsColor);
bool clearRenderTarget(TextureId texture, float red, float green, float blue, float alpha);
bool endRenderTarget(TextureId texture);

// Selects the usual Cocos/OpenGL blend factors for subsequent draws. Returns false for unsupported factors.
bool setBlendFunction(uint32_t glSourceFactor, uint32_t glDestinationFactor);

// Sets the column-major model-view-projection matrix applied by both shader variants.
void setMvp(const float matrix[16]);
TextureId createTextureRGBA(uint32_t width, uint32_t height, const uint8_t* rgba, uint32_t rowBytes,
                            bool retainCpuCopy = false);
void destroyTexture(TextureId texture);

// Updates an RGBA subrectangle after submitted draws finish. Mutable atlas textures use a CPU shadow and upload only affected rows; other textures use the readback fallback.
bool updateTextureRGBA(
    TextureId texture,
    uint32_t offsetX,
    uint32_t offsetY,
    uint32_t width,
    uint32_t height,
    const uint8_t* rgba,
    uint32_t rowBytes);
bool drawSolidTriangles(const SolidVertex* vertices, uint32_t vertexCount);
bool drawIndexedSolidTriangles(
    const SolidVertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount);
bool drawTexturedTriangles(TextureId texture, const TexturedVertex* vertices, uint32_t vertexCount);

// Submits Cocos-style indexed triangles. Indices are 16-bit and remain unchanged.
bool drawIndexedTexturedTriangles(
    TextureId texture,
    const TexturedVertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount);

// Indexed Cocos batches keep their native packed RGBA8 vertex stream. Xenos'
// UBYTE4N fetch normalizes colour bytes in hardware, avoiding a CPU float
// conversion and temporary 32-byte-per-vertex array.
bool drawIndexedCocosTriangles(
    TextureId texture,
    const CocosVertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount);
void shutdown();
} } }
