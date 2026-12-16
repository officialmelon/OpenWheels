#include "platform/xbox360/XboxRenderer.h"
#include <cstring>
#include <limits>
#include <new>
#include <vector>
#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"
#include "OpenWheelsXboxRenderer_shaders.h"

namespace openwheels { namespace xbox360 { namespace renderer {
namespace {
constexpr uint32_t kMaxVertices = 65536;
constexpr uint32_t kMaxIndices = 65535;
constexpr uint32_t kVertexBufferBytes = kMaxVertices * sizeof(TexturedVertex);
constexpr uint32_t kIndexBufferBytes = ((kMaxIndices * sizeof(uint16_t) + 3u) & ~3u);
constexpr uint32_t kWaitTimeoutMilliseconds = 1000;
constexpr uint32_t kTextureSlots = 2048;
const uint32_t kTexturedStreamStrides[] = { sizeof(TexturedVertex) };
const uint32_t kCocosTexturedStreamStrides[] = { sizeof(CocosVertex) };
const XsdkVertexElement kTexturedVertexLayout[] = {
    { XSDK_USAGE_POSITION, 0, XSDK_VERTEX_FLOAT2, 0, 0, { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
    { XSDK_USAGE_COLOR, 0, XSDK_VERTEX_FLOAT4, 0, 2 * sizeof(float), { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
    { XSDK_USAGE_TEXCOORD, 0, XSDK_VERTEX_FLOAT2, 0, 6 * sizeof(float), { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
};
const XsdkVertexElement kCocosTexturedVertexLayout[] = {
    { XSDK_USAGE_POSITION, 0, XSDK_VERTEX_FLOAT2, 0, 0, { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
    { XSDK_USAGE_COLOR, 0, XSDK_VERTEX_UBYTE4N, 0, offsetof(CocosVertex, r), { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
    { XSDK_USAGE_TEXCOORD, 0, XSDK_VERTEX_FLOAT2, 0, offsetof(CocosVertex, u), { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN }, false },
};
struct TextureRecord {
    bool used;
    bool renderTarget;
    bool minLinear;
    bool magLinear;
    TextureAddressMode addressU;
    TextureAddressMode addressV;
    XsdkTexture texture;
    XsdkSamplerState sampler;
    // Draw-ring slots that still reference this texture.
    uint8_t pendingDrawMask;
    // Resolve of this render target is queued; wait only before CPU reuse/free.
    uint32_t pendingResolveFence;
    // CPU copy is retained only for CPU-mutated atlases (not render targets).
    uint8_t* cpuShadow;
};

uint32_t xenosAddressMode(TextureAddressMode mode)
{
    switch (mode) {
    case kTextureAddressWrap: return XSDK_ADDRESS_WRAP;
    case kTextureAddressMirror: return XSDK_ADDRESS_MIRROR;
    case kTextureAddressClamp:
    default: return XSDK_ADDRESS_CLAMP;
    }
}

void updateSamplerState(TextureRecord& record)
{
    const XsdkSampler sampler = {
        record.magLinear ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT,
        record.minLinear ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT,
        XSDK_FILTER_POINT,
        xenosAddressMode(record.addressU),
        xenosAddressMode(record.addressV),
        0.0f,
        1,
        0,
        1,
        XSDK_ADDRESS_CLAMP,
        XSDK_BORDER_BLACK
    };
    xsdk_texture_sampler_state(&record.sampler, &sampler);
}
XsdkShader g_texturedVertexShader = {}, g_texturedPixelShader = {};
XsdkShader g_cocosTexturedVertexShader = {};
XsdkBlendState g_alphaBlend = {};
// Each submitted batch owns one buffer slot until its GPU fence signals. The
// ring lets the CPU fill the next batch without overwriting vertices/indices
// still consumed asynchronously by Xenos.
constexpr uint32_t kDrawBufferCount = 3;
volatile uint32_t* g_vertexBuffers[kDrawBufferCount] = {};
volatile uint32_t* g_indexBuffers[kDrawBufferCount] = {};
uint32_t g_drawFences[kDrawBufferCount] = {};
uint32_t g_currentDrawBuffer = kDrawBufferCount - 1;
bool g_drawBufferAcquired = false;
bool g_initialized = false;
TextureId g_solidWhiteTexture = kInvalidTexture;
float g_mvp[16] = {
    1, 0, 0, 0,
    0, 1, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1
};
TextureRecord g_textures[kTextureSlots] = {};
struct RenderTargetState {
    bool valid;
    bool presentation;
    uint32_t width;
    uint32_t height;
    uint32_t samples;
    uint32_t colorTile;
    uint32_t depthTile;
    TextureId texture;
    float viewportX;
    float viewportY;
    float viewportWidth;
    float viewportHeight;
    uint32_t scissorX;
    uint32_t scissorY;
    uint32_t scissorWidth;
    uint32_t scissorHeight;
};
RenderTargetState g_currentTarget = {};
RenderTargetState g_parentTarget = {};
bool g_renderTargetActive = false;

bool waitForFence(uint32_t slot)
{
    uint32_t& fence = g_drawFences[slot];
    if (fence == 0)
        return true;
    const NTSTATUS status = xsdk_gpu_wait(fence, kWaitTimeoutMilliseconds);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheels: Xenos renderer fence wait failed: 0x%08X", static_cast<unsigned>(status));
        return false;
    }
    fence = 0;
    return true;
}

bool waitForTexture(TextureRecord& record)
{
    // A render-target resolve reads/writes the texture after its preceding
    // draw-buffer fence. Keep normal transitions asynchronous, but wait before
    // CPU upload/free so the allocation cannot be reused while resolve runs.
    if (record.pendingResolveFence != 0) {
        const NTSTATUS status = xsdk_gpu_wait(record.pendingResolveFence, kWaitTimeoutMilliseconds);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("OpenWheels: render-target resolve fence wait failed: 0x%08X",
                           static_cast<unsigned>(status));
            return false;
        }
        record.pendingResolveFence = 0;
    }

    // Wait only on fences for buffers that sampled this texture. A fence may
    // already have been retired by the ring allocator, so clear the bit after
    // waitForFence either way.
    for (uint32_t i = 0; i < kDrawBufferCount; ++i) {
        const uint8_t bit = static_cast<uint8_t>(1u << i);
        if ((record.pendingDrawMask & bit) == 0)
            continue;
        if (!waitForFence(i))
            return false;
        record.pendingDrawMask &= static_cast<uint8_t>(~bit);
    }
    return true;
}

bool waitForAllDraws()
{
    for (uint32_t i = 0; i < kDrawBufferCount; ++i) {
        if (!waitForFence(i))
            return false;
    }
    for (uint32_t i = 0; i < kTextureSlots; ++i) {
        TextureRecord& record = g_textures[i];
        if (record.pendingResolveFence != 0) {
            const NTSTATUS status = xsdk_gpu_wait(record.pendingResolveFence, kWaitTimeoutMilliseconds);
            if (!NT_SUCCESS(status)) {
                xsdk_log_write("OpenWheels: render-target resolve fence wait failed during teardown: 0x%08X",
                               static_cast<unsigned>(status));
                return false;
            }
            record.pendingResolveFence = 0;
        }
        record.pendingDrawMask = 0;
    }
    g_drawBufferAcquired = false;
    return true;
}

bool acquireDrawBuffer()
{
    const uint32_t next = (g_currentDrawBuffer + 1) % kDrawBufferCount;
    if (!waitForFence(next))
        return false;
    g_currentDrawBuffer = next;
    g_drawBufferAcquired = true;
    return true;
}

void retireDrawBuffer()
{
    if (!g_drawBufferAcquired)
        return;
    g_drawFences[g_currentDrawBuffer] = xsdk_gpu_fence();
    g_drawBufferAcquired = false;
}

volatile uint32_t* currentVertexBuffer()
{
    return g_vertexBuffers[g_currentDrawBuffer];
}

volatile uint32_t* currentIndexBuffer()
{
    return g_indexBuffers[g_currentDrawBuffer];
}

void freeResources()
{
    // Do not release GPU memory while any submitted draw can still read it.
    if (!waitForAllDraws())
        return;

    for (uint32_t i = 0; i < kTextureSlots; ++i) {
        if (g_textures[i].used) {
            xsdk_texture_free(&g_textures[i].texture);
            delete[] g_textures[i].cpuShadow;
            std::memset(&g_textures[i], 0, sizeof(g_textures[i]));
        }
    }
    for (uint32_t i = 0; i < kDrawBufferCount; ++i) {
        if (g_vertexBuffers[i]) {
            xsdk_gpu_free(g_vertexBuffers[i]);
            g_vertexBuffers[i] = nullptr;
        }
        if (g_indexBuffers[i]) {
            xsdk_gpu_free(g_indexBuffers[i]);
            g_indexBuffers[i] = nullptr;
        }
        g_drawFences[i] = 0;
    }
    xsdk_shader_free(&g_texturedPixelShader);
    xsdk_shader_free(&g_texturedVertexShader);
    xsdk_shader_free(&g_cocosTexturedVertexShader);
    g_drawBufferAcquired = false;
    g_currentDrawBuffer = kDrawBufferCount - 1;
    std::memset(&g_currentTarget, 0, sizeof(g_currentTarget));
    std::memset(&g_parentTarget, 0, sizeof(g_parentTarget));
    g_renderTargetActive = false;
    g_solidWhiteTexture = kInvalidTexture;
    g_initialized = false;
}

bool uploadVertices(const void* vertices, uint32_t byteCount)
{
    if (!g_drawBufferAcquired || !currentVertexBuffer() ||
        vertices == nullptr || byteCount == 0 || byteCount > kVertexBufferBytes ||
        (byteCount % sizeof(uint32_t)) != 0)
        return false;

    // xsdk_gpu_alloc memory is write-combined and must be written with
    // volatile 32-bit stores. Copy each source word straight to the GPU
    // buffer; the former full-size staging array added another pass over every
    // vertex batch and consumed 2 MiB of permanent RAM.
    const uint8_t* source = static_cast<const uint8_t*>(vertices);
    const uint32_t words = byteCount / sizeof(uint32_t);
    volatile uint32_t* target = currentVertexBuffer();
    for (uint32_t i = 0; i < words; ++i) {
        uint32_t word = 0;
        std::memcpy(&word, source + i * sizeof(uint32_t), sizeof(word));
        target[i] = word;
    }
    xsdk_gpu_invalidate(xsdk_gpu_address(target), byteCount);
    return true;
}

bool uploadIndices(const uint16_t* indices, uint32_t indexCount)
{
    if (!g_drawBufferAcquired || !currentIndexBuffer() ||
        indices == nullptr || indexCount == 0 || indexCount > kMaxIndices)
        return false;

    const uint32_t indexBytes = indexCount * sizeof(uint16_t);
    const uint32_t alignedIndexBytes = (indexBytes + 3u) & ~3u;
    if (alignedIndexBytes > kIndexBufferBytes)
        return false;

    // The final word may contain one padded 16-bit index. Zero-initialize
    // each local word so the aligned GPU write preserves the old zero-padding
    // behaviour without a separate 128 KiB staging array.
    const uint8_t* source = reinterpret_cast<const uint8_t*>(indices);
    const uint32_t indexWords = alignedIndexBytes / sizeof(uint32_t);
    volatile uint32_t* target = currentIndexBuffer();
    for (uint32_t i = 0; i < indexWords; ++i) {
        uint32_t word = 0;
        const uint32_t offset = i * sizeof(uint32_t);
        const uint32_t remaining = indexBytes - offset;
        const uint32_t copyBytes = remaining < sizeof(word) ? remaining : sizeof(word);
        std::memcpy(&word, source + offset, copyBytes);
        target[i] = word;
    }
    xsdk_gpu_invalidate(xsdk_gpu_address(target), alignedIndexBytes);
    return true;
}

} // namespace

bool setBlendFunction(uint32_t glSourceFactor, uint32_t glDestinationFactor)
{
    const auto convert = [](uint32_t factor, uint32_t* result) -> bool {
        switch (factor) {
        case 0x0000: *result = XSDK_BLEND_ZERO; return true; // GL_ZERO
        case 0x0001: *result = XSDK_BLEND_ONE; return true; // GL_ONE
        case 0x0300: *result = XSDK_BLEND_SRC_COLOR; return true; // GL_SRC_COLOR
        case 0x0301: *result = XSDK_BLEND_ONE_MINUS_SRC_COLOR; return true;
        case 0x0302: *result = XSDK_BLEND_SRC_ALPHA; return true;
        case 0x0303: *result = XSDK_BLEND_ONE_MINUS_SRC_ALPHA; return true;
        case 0x0304: *result = XSDK_BLEND_DST_ALPHA; return true;
        case 0x0305: *result = XSDK_BLEND_ONE_MINUS_DST_ALPHA; return true;
        case 0x0306: *result = XSDK_BLEND_DST_COLOR; return true;
        case 0x0307: *result = XSDK_BLEND_ONE_MINUS_DST_COLOR; return true;
        case 0x0308: *result = XSDK_BLEND_SRC_ALPHA_SATURATE; return true;
        // Blend constants need an explicit xsdk_gpu_set_blend_constants value.
        // The Cocos bridge does not expose GL blend-colour state yet; reject
        // these factors instead of drawing with an unrelated constant.
        default: return false;
        }
    };

    uint32_t source = 0;
    uint32_t destination = 0;
    if (!convert(glSourceFactor, &source) || !convert(glDestinationFactor, &destination) ||
        glDestinationFactor == 0x0308) { // GL_SRC_ALPHA_SATURATE is source-only.
        return false;
    }

    if (!g_initialized)
        return false;

    const uint32_t alphaSource = source == static_cast<uint32_t>(XSDK_BLEND_SRC_ALPHA_SATURATE)
        ? static_cast<uint32_t>(XSDK_BLEND_ONE)
        : source;
    const XsdkBlend blend = {
        source,
        destination,
        XSDK_BLEND_OP_ADD,
        alphaSource,
        destination,
        XSDK_BLEND_OP_ADD,
        XSDK_WRITE_ALL,
        false
    };
    xsdk_gpu_blend_state(&g_alphaBlend, &blend);
    return true;
}

bool initialize()
{
    if (g_initialized) return true;
    g_texturedVertexShader.microcode = nullptr;
    g_texturedPixelShader.microcode = nullptr;
    g_cocosTexturedVertexShader.microcode = nullptr;

    NTSTATUS status = xsdk_shader_load(
        &g_texturedVertexShader, ow_textured_vert.container, ow_textured_vert.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_load(
            &g_texturedPixelShader, ow_textured_frag.container, ow_textured_frag.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_set_vertex_layout(
            &g_texturedVertexShader, kTexturedVertexLayout,
            sizeof(kTexturedVertexLayout) / sizeof(kTexturedVertexLayout[0]),
            kTexturedStreamStrides);
    if (NT_SUCCESS(status))
        status = xsdk_shader_load(
            &g_cocosTexturedVertexShader, ow_textured_vert.container, ow_textured_vert.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_set_vertex_layout(
            &g_cocosTexturedVertexShader, kCocosTexturedVertexLayout,
            sizeof(kCocosTexturedVertexLayout) / sizeof(kCocosTexturedVertexLayout[0]),
            kCocosTexturedStreamStrides);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheels: Xenos 2D shader setup failed: 0x%08X", static_cast<unsigned>(status));
        freeResources();
        return false;
    }

    g_currentDrawBuffer = kDrawBufferCount - 1;
    g_drawBufferAcquired = false;
    for (uint32_t i = 0; i < kDrawBufferCount; ++i) {
        g_vertexBuffers[i] = xsdk_gpu_alloc(kVertexBufferBytes);
        g_indexBuffers[i] = xsdk_gpu_alloc(kIndexBufferBytes);
        if (!g_vertexBuffers[i] || !g_indexBuffers[i]) {
            xsdk_log_write("OpenWheels: Xenos renderer ring buffer allocation failed at slot %u", i);
            freeResources();
            return false;
        }
    }

    const XsdkBlend blend = {
        XSDK_BLEND_SRC_ALPHA, XSDK_BLEND_ONE_MINUS_SRC_ALPHA, XSDK_BLEND_OP_ADD,
        XSDK_BLEND_ONE, XSDK_BLEND_ONE_MINUS_SRC_ALPHA, XSDK_BLEND_OP_ADD,
        XSDK_WRITE_ALL, false
    };
    xsdk_gpu_blend_state(&g_alphaBlend, &blend);
    g_initialized = true;

    // DrawNode, menu backgrounds and controller focus use untextured Cocos
    // triangles. Route them through the textured shader with a white texel so
    // they share the known-good sprite path instead of depending on a second
    // shader/input-layout path.
    static uint8_t whitePixels[8 * 8 * 4];
    std::memset(whitePixels, 0xFF, sizeof(whitePixels));
    g_solidWhiteTexture = createTextureRGBA(8, 8, whitePixels, 8 * 4);
    if (g_solidWhiteTexture == kInvalidTexture) {
        xsdk_log_write("OpenWheels: failed to create white fallback texture for solid geometry");
        freeResources();
        return false;
    }
    xsdk_log_write("OpenWheels: solid geometry uses textured white fallback (texture %u)",
                   static_cast<unsigned>(g_solidWhiteTexture));
    return true;
}

TextureId solidWhiteTexture()
{
    return g_solidWhiteTexture;
}

void setMvp(const float matrix[16])
{
    if (matrix != nullptr)
        std::memcpy(g_mvp, matrix, sizeof(g_mvp));
}

void setViewport(float x, float y, float width, float height)
{
    if (!g_initialized || !g_currentTarget.valid || width <= 0.0f || height <= 0.0f)
        return;

    // Keep the viewport with the active target so endRenderTarget() can restore
    // the presentation target's viewport after an offscreen pass.
    g_currentTarget.viewportX = x;
    g_currentTarget.viewportY = y;
    g_currentTarget.viewportWidth = width;
    g_currentTarget.viewportHeight = height;
    xsdk_gpu_set_viewport(x, y, width, height, 0.0f, 1.0f);
}

void setScissorRect(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    if (!g_initialized) return;
    if (g_currentTarget.valid) {
        g_currentTarget.scissorX = x; g_currentTarget.scissorY = y;
        g_currentTarget.scissorWidth = width; g_currentTarget.scissorHeight = height;
    }
    xsdk_gpu_set_scissor(x, y, width, height);
}

bool setPresentationTarget(uint32_t width, uint32_t height)
{
    if (!g_initialized || width == 0 || height == 0 || g_renderTargetActive) return false;

    // GLViewXSDK calls this every frame. The previous present resolve clears
    // eDRAM, so the target must be set again even when its dimensions match.
    // Do not wait for all draw fences here: xsdk_gpu_set_target is queued after
    // the previous frame's commands, and the draw-buffer ring waits on a slot's
    // fence before the CPU reuses that slot's vertex/index memory.

    // Keep the presentation target at 1x until the Xenos EDRAM layout accounts
    // for BOTH depth and colour surfaces, plus any concurrently allocated
    // offscreen RenderTexture. Checking only one sample surface against the
    // total EDRAM budget is insufficient: color_info() places the colour
    // surface after depth and asserts that the combined ranges fit.
    const uint32_t targetTiles = xsdk_gpu_target_tiles(width, height);
    if (targetTiles == 0 || targetTiles > XSDK_EDRAM_TILES / 2u) {
        xsdk_log_write("OpenWheels: presentation target %ux%u requires %u tiles per surface; depth+colour exceed %u EDRAM tiles",
                       static_cast<unsigned>(width), static_cast<unsigned>(height),
                       static_cast<unsigned>(targetTiles), static_cast<unsigned>(XSDK_EDRAM_TILES));
        return false;
    }

    xsdk_gpu_set_target(width, height);
    std::memset(&g_currentTarget, 0, sizeof(g_currentTarget));
    g_currentTarget.valid = true; g_currentTarget.presentation = true;
    g_currentTarget.width = width; g_currentTarget.height = height;
    g_currentTarget.samples = 1;
    g_currentTarget.viewportWidth = static_cast<float>(width); g_currentTarget.viewportHeight = static_cast<float>(height);
    g_currentTarget.scissorWidth = width; g_currentTarget.scissorHeight = height;
    xsdk_gpu_set_viewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);
    xsdk_gpu_set_scissor(0, 0, width, height);
    return true;
}

bool registerRenderTarget(TextureId texture)
{
    // Registration only changes CPU-side texture metadata. A newly-created
    // render texture has not been submitted to the GPU yet, so a global draw
    // fence here would only serialize scene construction with the last frame.
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots) return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || record.texture.format != XSDK_FORMAT_R8G8B8A8 ||
        record.texture.width < 8 || record.texture.height < 8 ||
        record.texture.width > 1280 || record.texture.height > 720) return false;

    // Cocos may construct RenderTexture resources while loading a scene, before
    // the first presentation frame has bound the display target. Registration
    // must therefore validate the texture itself only; the combined eDRAM
    // budget is checked in beginRenderTarget(), when the active display size is
    // known and the target is actually about to be bound.
    const uint32_t tiles = xsdk_gpu_target_tiles(record.texture.width, record.texture.height);
    if (tiles == 0 || tiles > XSDK_EDRAM_TILES / 2u) {
        xsdk_log_write("OpenWheels: Xenos render texture is too large for eDRAM");
        return false;
    }
    xsdk_texture_base_at_corner(&record.texture);
    record.renderTarget = true;
    return true;
}

bool beginRenderTarget(TextureId texture, bool clearsColor)
{
    // The port's callers use beginWithClear(); preserving prior contents or
    // drawing an uncleared target is not implemented by this initial path.
    // XSDK queues target binds, draws and resolves in one ordered command
    // stream. The new target command follows previous frame draws; only CPU
    // writes to texture memory need a fence (waitForTexture handles those).
    if (!g_initialized || !clearsColor || !g_currentTarget.valid || !g_currentTarget.presentation ||
        g_renderTargetActive || texture == kInvalidTexture || texture > kTextureSlots) return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || !record.renderTarget) return false;
    const uint32_t width = record.texture.width, height = record.texture.height;
    const uint32_t tiles = xsdk_gpu_target_tiles(width, height);
    const uint32_t parentTiles = xsdk_gpu_target_tiles(g_currentTarget.width, g_currentTarget.height);
    // The presentation target is unplaced: XSDK allocates its depth at tile 0
    // and its colour immediately after it. Allocate this target after both
    // parent surfaces, with its own colour and depth ranges non-overlapping.
    if (tiles == 0 || parentTiles == 0 || parentTiles > XSDK_EDRAM_TILES / 2u)
        return false;
    const uint32_t colorTile = parentTiles * 2u;
    const uint32_t depthTile = colorTile + tiles;
    if (depthTile > XSDK_EDRAM_TILES || tiles > XSDK_EDRAM_TILES - depthTile) {
        xsdk_log_write("OpenWheels: Xenos render target does not fit alongside the presentation surface");
        return false;
    }
    g_parentTarget = g_currentTarget;
    g_renderTargetActive = true;
    xsdk_gpu_set_target_at(width, height, colorTile, depthTile);
    std::memset(&g_currentTarget, 0, sizeof(g_currentTarget));
    g_currentTarget.valid = true; g_currentTarget.width = width; g_currentTarget.height = height;
    g_currentTarget.samples = 1;
    g_currentTarget.colorTile = colorTile; g_currentTarget.depthTile = depthTile; g_currentTarget.texture = texture;
    g_currentTarget.viewportWidth = static_cast<float>(width); g_currentTarget.viewportHeight = static_cast<float>(height);
    g_currentTarget.scissorWidth = width; g_currentTarget.scissorHeight = height;
    xsdk_gpu_set_viewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);
    xsdk_gpu_set_scissor(0, 0, width, height);
    return true;
}

bool clearRenderTarget(TextureId texture, float red, float green, float blue, float alpha)
{
    // The resolve is queued after the draws that produced this target. GPU
    // FIFO ordering makes a CPU-side wait unnecessary here.
    if (!g_initialized || !g_renderTargetActive || !g_currentTarget.valid || g_currentTarget.texture != texture ||
        texture == kInvalidTexture || texture > kTextureSlots) return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || !record.renderTarget) return false;
    const auto channel = [](float value) -> uint32_t {
        if (!(value > 0.0f)) return 0;
        if (value >= 1.0f) return 255;
        return static_cast<uint32_t>(value * 255.0f + 0.5f);
    };
    const uint32_t clearArgb = (channel(alpha) << 24) | (channel(red) << 16) | (channel(green) << 8) | channel(blue);
    xsdk_gpu_resolve_texture(&record.texture, clearArgb);
    // A resolve clears/undoes the active eDRAM target; bind it again before drawing.
    xsdk_gpu_set_target_at(g_currentTarget.width, g_currentTarget.height, g_currentTarget.colorTile, g_currentTarget.depthTile);
    xsdk_gpu_set_viewport(g_currentTarget.viewportX, g_currentTarget.viewportY, g_currentTarget.viewportWidth, g_currentTarget.viewportHeight, 0.0f, 1.0f);
    xsdk_gpu_set_scissor(g_currentTarget.scissorX, g_currentTarget.scissorY, g_currentTarget.scissorWidth, g_currentTarget.scissorHeight);
    return true;
}

bool endRenderTarget(TextureId texture)
{
    // Queue the target resolve and presentation-target restore behind the
    // render-target draws; the Xenos command processor executes them in order.
    if (!g_initialized || !g_renderTargetActive || !g_currentTarget.valid || g_currentTarget.texture != texture ||
        texture == kInvalidTexture || texture > kTextureSlots) return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || !record.renderTarget) return false;
    xsdk_gpu_resolve_texture(&record.texture, 0x00000000u);
    // Record the resolve even if restoring the parent target fails below.
    record.pendingResolveFence = xsdk_gpu_fence();
    const RenderTargetState parent = g_parentTarget;
    g_renderTargetActive = false;
    std::memset(&g_parentTarget, 0, sizeof(g_parentTarget));
    if (!parent.valid || !parent.presentation) { std::memset(&g_currentTarget, 0, sizeof(g_currentTarget)); return false; }
    // Presentation targets currently remain 1x; restore with the matching
    // depth+colour EDRAM layout after every offscreen pass.
    xsdk_gpu_set_target(parent.width, parent.height);
    g_currentTarget = parent;
    xsdk_gpu_set_viewport(parent.viewportX, parent.viewportY, parent.viewportWidth, parent.viewportHeight, 0.0f, 1.0f);
    xsdk_gpu_set_scissor(parent.scissorX, parent.scissorY, parent.scissorWidth, parent.scissorHeight);
    // The texture remains usable for subsequent GPU draws, but CPU update/free
    // paths must wait for its resolve fence before reusing its memory.
    return true;
}

bool setTextureFiltering(TextureId texture, bool linear)
{
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots)
        return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || !waitForTexture(record))
        return false;

    record.minLinear = linear;
    record.magLinear = linear;
    updateSamplerState(record);
    return true;
}

bool setTextureParameters(
    TextureId texture,
    bool minLinear,
    bool magLinear,
    TextureAddressMode addressU,
    TextureAddressMode addressV)
{
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots)
        return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || !waitForTexture(record))
        return false;

    record.minLinear = minLinear;
    record.magLinear = magLinear;
    record.addressU = addressU;
    record.addressV = addressV;
    updateSamplerState(record);
    return true;
}

TextureId createTextureRGBA(uint32_t width, uint32_t height, const uint8_t* rgba, uint32_t rowBytes,
                            bool retainCpuCopy)
{
    if (!g_initialized || !rgba || width == 0 || height == 0 ||
        width > XSDK_TEXTURE_MAX_SIZE || height > XSDK_TEXTURE_MAX_SIZE ||
        width > (UINT32_MAX / 4u) || rowBytes < width * 4u)
        return kInvalidTexture;

    // XSDK's row copier uses 32-bit y * row_bytes arithmetic. Validate the
    // final byte it will read before allowing caller-controlled pitches.
    const uint64_t sourceBytes =
        static_cast<uint64_t>(height - 1u) * rowBytes +
        static_cast<uint64_t>(width) * 4u;
    if (sourceBytes > std::numeric_limits<uint32_t>::max() ||
        sourceBytes > std::numeric_limits<size_t>::max()) {
        xsdk_log_write("OpenWheels: texture source pitch overflows addressable memory");
        return kInvalidTexture;
    }

    uint32_t slot = kTextureSlots;
    for (uint32_t i = 0; i < kTextureSlots; ++i)
        if (!g_textures[i].used) { slot = i; break; }
    if (slot == kTextureSlots) return kInvalidTexture;

    TextureRecord& record = g_textures[slot];
    std::memset(&record, 0, sizeof(record));
    const NTSTATUS status = xsdk_texture_create(
        &record.texture, XSDK_FORMAT_R8G8B8A8, width, height, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("OpenWheels: xsdk_texture_create failed: 0x%08X", static_cast<unsigned>(status));
        return kInvalidTexture;
    }

    static uint32_t textureTraceCount = 0;
    if (textureTraceCount++ < 96) {
        xsdk_log_write(
            "OpenWheels: RGBA texture upload id=%u size=%ux%u row=%u first=%u,%u,%u,%u",
            static_cast<unsigned>(slot + 1), static_cast<unsigned>(width),
            static_cast<unsigned>(height), static_cast<unsigned>(rowBytes),
            static_cast<unsigned>(rgba[0]), static_cast<unsigned>(rgba[1]),
            static_cast<unsigned>(rgba[2]), static_cast<unsigned>(rgba[3]));
    }
    xsdk_texture_upload(&record.texture, 0, rgba, rowBytes);
    xsdk_gpu_invalidate(record.texture.address, record.texture.size_bytes);

    if (retainCpuCopy) {
        const uint64_t shadowBytes = static_cast<uint64_t>(width) * 4u * height;
        if (shadowBytes <= std::numeric_limits<size_t>::max()) {
            record.cpuShadow = new (std::nothrow) uint8_t[static_cast<size_t>(shadowBytes)];
            if (record.cpuShadow != nullptr) {
                const uint32_t fullRowBytes = width * 4u;
                for (uint32_t row = 0; row < height; ++row) {
                    std::memcpy(record.cpuShadow + static_cast<size_t>(row) * fullRowBytes,
                                rgba + static_cast<size_t>(row) * rowBytes, fullRowBytes);
                }
            } else {
                xsdk_log_write("OpenWheels: CPU shadow allocation failed for mutable texture %ux%u; using GPU readback fallback",
                               static_cast<unsigned>(width), static_cast<unsigned>(height));
            }
        }
    }

    record.minLinear = true;
    record.magLinear = true;
    record.addressU = kTextureAddressClamp;
    record.addressV = kTextureAddressClamp;
    updateSamplerState(record);
    record.used = true;
    return slot + 1;
}

void destroyTexture(TextureId texture)
{
    if (texture == kInvalidTexture || texture > kTextureSlots) return;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || !waitForTexture(record)) return;
    xsdk_texture_free(&record.texture);
    delete[] record.cpuShadow;
    std::memset(&record, 0, sizeof(record));
}

bool updateTextureRGBA(
    TextureId texture,
    uint32_t offsetX,
    uint32_t offsetY,
    uint32_t width,
    uint32_t height,
    const uint8_t* rgba,
    uint32_t rowBytes)
{
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots ||
        rgba == nullptr || width == 0 || height == 0 ||
        width > (UINT32_MAX / 4u)) {
        return false;
    }

    // The update source has the same 32-bit pitch contract as a full upload.
    // Check it before pointer arithmetic in either this adapter or XSDK.
    const uint64_t sourceBytes =
        static_cast<uint64_t>(height - 1u) * rowBytes +
        static_cast<uint64_t>(width) * 4u;
    if (sourceBytes > std::numeric_limits<uint32_t>::max() ||
        sourceBytes > std::numeric_limits<size_t>::max()) {
        xsdk_log_write("OpenWheels: texture update source pitch overflows addressable memory");
        return false;
    }

    TextureRecord& record = g_textures[texture - 1];
    if (!record.used || offsetX > record.texture.width || offsetY > record.texture.height ||
        width > record.texture.width - offsetX || height > record.texture.height - offsetY ||
        rowBytes < width * 4u || !waitForTexture(record)) {
        return false;
    }

    const uint32_t fullRowBytes = record.texture.width * 4u;
    if (record.cpuShadow != nullptr) {
        // FontAtlas updates normally touch a few glyph rows. XSDK can upload
        // only those rows; retaining their CPU source avoids a slow GPU
        // readback of the entire 1024x1024 atlas on every label update.
        for (uint32_t row = 0; row < height; ++row) {
            uint8_t* destination = record.cpuShadow
                + static_cast<size_t>(offsetY + row) * fullRowBytes + offsetX * 4u;
            const uint8_t* source = rgba + static_cast<size_t>(row) * rowBytes;
            std::memcpy(destination, source, width * 4u);
        }
        xsdk_texture_upload_rows(
            &record.texture, 0, offsetY, height,
            record.cpuShadow + static_cast<size_t>(offsetY) * fullRowBytes,
            fullRowBytes);
        xsdk_gpu_invalidate(record.texture.address, record.texture.size_bytes);
        return true;
    }

    std::vector<uint8_t> fullImage(
        static_cast<size_t>(fullRowBytes) * record.texture.height);
    xsdk_texture_download_rows(
        &record.texture, 0, 0, record.texture.height, fullImage.data(), fullRowBytes);

    for (uint32_t row = 0; row < height; ++row) {
        uint8_t* destination = fullImage.data()
            + static_cast<size_t>(offsetY + row) * fullRowBytes + offsetX * 4u;
        const uint8_t* source = rgba + static_cast<size_t>(row) * rowBytes;
        std::memcpy(destination, source, width * 4u);
    }

    xsdk_texture_upload(&record.texture, 0, fullImage.data(), fullRowBytes);
    xsdk_gpu_invalidate(record.texture.address, record.texture.size_bytes);
    return true;
}

bool drawSolidTriangles(const SolidVertex* vertices, uint32_t vertexCount)
{
    if (!g_initialized || vertices == nullptr || vertexCount == 0 ||
        vertexCount % 3 != 0 || vertexCount > kMaxVertices ||
        g_solidWhiteTexture == kInvalidTexture) {
        return false;
    }

    // Route all solid game geometry through the same Xenos textured pipeline
    // used by ordinary sprites. Sampling the all-white fallback texel preserves
    // vertex colour while avoiding a second shader/input-layout implementation.
    static std::vector<TexturedVertex> converted;
    converted.resize(vertexCount);
    for (uint32_t i = 0; i < vertexCount; ++i) {
        const SolidVertex& source = vertices[i];
        TexturedVertex& destination = converted[i];
        destination.x = source.x;
        destination.y = source.y;
        destination.r = source.r;
        destination.g = source.g;
        destination.b = source.b;
        destination.a = source.a;
        destination.u = 0.5f;
        destination.v = 0.5f;
    }
    return drawTexturedTriangles(g_solidWhiteTexture, converted.data(), vertexCount);
}

bool drawIndexedSolidTriangles(
    const SolidVertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount)
{
    if (!g_initialized || vertices == nullptr || indices == nullptr ||
        vertexCount == 0 || vertexCount > kMaxVertices ||
        indexCount == 0 || indexCount > kMaxIndices || (indexCount % 3) != 0 ||
        g_solidWhiteTexture == kInvalidTexture) {
        return false;
    }

    for (uint32_t i = 0; i < indexCount; ++i) {
        if (indices[i] >= vertexCount)
            return false;
    }

    static std::vector<TexturedVertex> converted;
    converted.resize(vertexCount);
    for (uint32_t i = 0; i < vertexCount; ++i) {
        const SolidVertex& source = vertices[i];
        TexturedVertex& destination = converted[i];
        destination.x = source.x;
        destination.y = source.y;
        destination.r = source.r;
        destination.g = source.g;
        destination.b = source.b;
        destination.a = source.a;
        destination.u = 0.5f;
        destination.v = 0.5f;
    }
    return drawIndexedTexturedTriangles(
        g_solidWhiteTexture, converted.data(), vertexCount, indices, indexCount);
}

bool drawTexturedTriangles(TextureId texture, const TexturedVertex* vertices, uint32_t vertexCount)
{
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots || !vertices ||
        vertexCount == 0 || vertexCount % 3 != 0 || vertexCount > kMaxVertices)
        return false;
    TextureRecord& record = g_textures[texture - 1];
    if (!record.used) return false;

    static uint32_t atlasBatchTraceCount = 0;
    static uint32_t solidBatchTraceCount = 0;
    if (record.cpuShadow != nullptr && atlasBatchTraceCount++ < 48) {
        xsdk_log_write("OpenWheels: TTF atlas draw submitted texture=%u vertices=%u indexed=0 firstRGBA=%u,%u,%u,%u uv=%.3f,%.3f",
                       static_cast<unsigned>(texture), static_cast<unsigned>(vertexCount),
                       static_cast<unsigned>(vertices[0].r), static_cast<unsigned>(vertices[0].g),
                       static_cast<unsigned>(vertices[0].b), static_cast<unsigned>(vertices[0].a),
                       vertices[0].u, vertices[0].v);
    } else if (texture == g_solidWhiteTexture && solidBatchTraceCount++ < 48) {
        xsdk_log_write("OpenWheels: solid white-fallback draw submitted vertices=%u indexed=0",
                       static_cast<unsigned>(vertexCount));
    }

    if (!acquireDrawBuffer()) return false;
    const uint32_t byteCount = vertexCount * sizeof(TexturedVertex);
    if (!uploadVertices(vertices, byteCount)) {
        g_drawBufferAcquired = false;
        return false;
    }
    xsdk_gpu_set_shaders(&g_texturedVertexShader, &g_texturedPixelShader);
    xsdk_built_shader_set_literals(&ow_textured_vert);
    xsdk_built_shader_set_literals(&ow_textured_frag);
    xsdk_gpu_set_vertex_constants(OW_TEXTURED_VERT_PUSH, g_mvp, OW_TEXTURED_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_texture(0, &record.texture, &record.sampler);
    xsdk_gpu_set_blend(&g_alphaBlend);
    xsdk_gpu_set_vertices(0, xsdk_gpu_address(currentVertexBuffer()), byteCount);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, vertexCount);
    record.pendingDrawMask |= static_cast<uint8_t>(1u << g_currentDrawBuffer);
    retireDrawBuffer();
    return true;
}

bool drawIndexedCocosTriangles(
    TextureId texture,
    const CocosVertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount)
{
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots ||
        vertices == nullptr || indices == nullptr || vertexCount == 0 ||
        vertexCount > kMaxVertices || indexCount == 0 || indexCount > kMaxIndices ||
        (indexCount % 3) != 0) {
        return false;
    }

    TextureRecord& record = g_textures[texture - 1];
    if (!record.used)
        return false;

    for (uint32_t i = 0; i < indexCount; ++i) {
        if (indices[i] >= vertexCount)
            return false;
    }

    if (!acquireDrawBuffer())
        return false;

    const uint32_t vertexBytes = vertexCount * sizeof(CocosVertex);
    if (!uploadVertices(vertices, vertexBytes) || !uploadIndices(indices, indexCount)) {
        g_drawBufferAcquired = false;
        return false;
    }
    const uint32_t indexAddress = xsdk_gpu_address(currentIndexBuffer());

    // This vertex shader variant fetches Cocos' RGBA bytes as normalized
    // UBYTE4N attributes. No CPU colour expansion or temporary converted
    // vertex vector is needed.
    xsdk_gpu_set_shaders(&g_cocosTexturedVertexShader, &g_texturedPixelShader);
    xsdk_built_shader_set_literals(&ow_textured_vert);
    xsdk_built_shader_set_literals(&ow_textured_frag);
    xsdk_gpu_set_vertex_constants(
        OW_TEXTURED_VERT_PUSH, g_mvp, OW_TEXTURED_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_texture(0, &record.texture, &record.sampler);
    xsdk_gpu_set_blend(&g_alphaBlend);
    xsdk_gpu_set_vertices(0, xsdk_gpu_address(currentVertexBuffer()), vertexBytes);
    xsdk_gpu_draw_indexed(
        XSDK_PRIMITIVE_TRIANGLE_LIST, indexAddress, indexCount, false);
    record.pendingDrawMask |= static_cast<uint8_t>(1u << g_currentDrawBuffer);
    retireDrawBuffer();
    return true;
}

bool drawIndexedTexturedTriangles(
    TextureId texture,
    const TexturedVertex* vertices,
    uint32_t vertexCount,
    const uint16_t* indices,
    uint32_t indexCount)
{
    if (!g_initialized || texture == kInvalidTexture || texture > kTextureSlots ||
        vertices == nullptr || indices == nullptr || vertexCount == 0 ||
        vertexCount > kMaxVertices || indexCount == 0 || indexCount > kMaxIndices ||
        (indexCount % 3) != 0) {
        return false;
    }

    TextureRecord& record = g_textures[texture - 1];
    if (!record.used)
        return false;

    static uint32_t atlasIndexedTraceCount = 0;
    static uint32_t solidIndexedTraceCount = 0;
    if (record.cpuShadow != nullptr && atlasIndexedTraceCount++ < 48) {
        xsdk_log_write("OpenWheels: TTF atlas draw submitted texture=%u vertices=%u indices=%u indexed=1 firstRGBA=%u,%u,%u,%u uv=%.3f,%.3f",
                       static_cast<unsigned>(texture), static_cast<unsigned>(vertexCount),
                       static_cast<unsigned>(indexCount),
                       static_cast<unsigned>(vertices[0].r), static_cast<unsigned>(vertices[0].g),
                       static_cast<unsigned>(vertices[0].b), static_cast<unsigned>(vertices[0].a),
                       vertices[0].u, vertices[0].v);
    } else if (texture == g_solidWhiteTexture && solidIndexedTraceCount++ < 48) {
        xsdk_log_write("OpenWheels: solid white-fallback draw submitted vertices=%u indices=%u indexed=1",
                       static_cast<unsigned>(vertexCount), static_cast<unsigned>(indexCount));
    }

    for (uint32_t i = 0; i < indexCount; ++i) {
        if (indices[i] >= vertexCount)
            return false;
    }

    if (!acquireDrawBuffer()) return false;
    const uint32_t vertexBytes = vertexCount * sizeof(TexturedVertex);
    if (!uploadVertices(vertices, vertexBytes) || !uploadIndices(indices, indexCount)) {
        g_drawBufferAcquired = false;
        return false;
    }
    const uint32_t indexAddress = xsdk_gpu_address(currentIndexBuffer());

    xsdk_gpu_set_shaders(&g_texturedVertexShader, &g_texturedPixelShader);
    xsdk_built_shader_set_literals(&ow_textured_vert);
    xsdk_built_shader_set_literals(&ow_textured_frag);
    xsdk_gpu_set_vertex_constants(OW_TEXTURED_VERT_PUSH, g_mvp, OW_TEXTURED_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_texture(0, &record.texture, &record.sampler);
    xsdk_gpu_set_blend(&g_alphaBlend);
    xsdk_gpu_set_vertices(0, xsdk_gpu_address(currentVertexBuffer()), vertexBytes);
    xsdk_gpu_draw_indexed(XSDK_PRIMITIVE_TRIANGLE_LIST, indexAddress, indexCount, false);
    record.pendingDrawMask |= static_cast<uint8_t>(1u << g_currentDrawBuffer);

    retireDrawBuffer();
    return true;
}

void shutdown()
{
    if (!waitForAllDraws()) return;
    freeResources();
}

} // namespace renderer
} // namespace xbox360
} // namespace openwheels
