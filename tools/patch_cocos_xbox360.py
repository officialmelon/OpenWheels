#!/usr/bin/env python3
"""Apply the narrow Cocos2d-x 3.17.2 XSDK integration patch.

The upstream engine checkout is kept pristine by default. Every edit is guarded
by an exact-match check so an unexpected upstream change fails the build.
"""
from __future__ import annotations

import argparse
from pathlib import Path


def replace_once(text: str, old: str, new: str, label: str) -> str:
    count = text.count(old)
    if count != 1:
        raise RuntimeError(f"{label}: expected one match, found {count}")
    return text.replace(old, new, 1)


def wrap_xbox_function(
    source: str,
    signature: str,
    next_signature: str,
    xbox_body: str,
    label: str,
) -> str:
    """Keep a Cocos function for desktop while replacing its GL body on Xbox."""
    if source.count(signature) != 1:
        raise RuntimeError(f"{label}: expected one function signature")
    start = source.find(signature)
    end = source.find(next_signature, start + len(signature))
    if end < 0:
        raise RuntimeError(f"{label}: next function boundary not found")
    original = source[start:end]
    original_body = original[len(signature):]
    closing_brace = original_body.rfind("}")
    if closing_brace < 0:
        raise RuntimeError(f"{label}: function closing brace not found")
    shared_tail = original_body[closing_brace:]
    original_body = original_body[:closing_brace]
    replacement = (
        signature
        + "#if defined(OW_XBOX360)\n"
        + xbox_body
        + "#else\n"
        + original_body
        + "#endif\n"
        + shared_tail
    )
    return source[:start] + replacement + source[end:]


def patch_renderer(path: Path) -> None:
    source = path.read_text(encoding="utf-8")

    source = replace_once(
        source,
        '#include "2d/CCScene.h"\n',
        '#include "2d/CCScene.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxCocosRendererBridge.h"\n'
        '#endif\n',
        "CCRenderer Xbox bridge include",
    )

    source = replace_once(
        source,
        "void RenderQueue::saveRenderState()\n{\n",
        "void RenderQueue::saveRenderState()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    _isDepthEnabled = false;\n"
        "    _isCullEnabled = false;\n"
        "    _isDepthWrite = false;\n"
        "#else\n",
        "RenderQueue::saveRenderState prologue",
    )
    source = replace_once(
        source,
        "    CHECK_GL_ERROR_DEBUG();\n}\n\nvoid RenderQueue::restoreRenderState()",
        "    CHECK_GL_ERROR_DEBUG();\n"
        "#endif\n"
        "}\n\nvoid RenderQueue::restoreRenderState()",
        "RenderQueue::saveRenderState epilogue",
    )
    source = replace_once(
        source,
        "void RenderQueue::restoreRenderState()\n{\n",
        "void RenderQueue::restoreRenderState()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    // Xenos render state is set by the XSDK renderer per draw.\n"
        "#else\n",
        "RenderQueue::restoreRenderState prologue",
    )
    source = replace_once(
        source,
        "    CHECK_GL_ERROR_DEBUG();\n}\n\n//\n//\n//\nstatic const int DEFAULT_RENDER_QUEUE",
        "    CHECK_GL_ERROR_DEBUG();\n"
        "#endif\n"
        "}\n\n//\n//\n//\nstatic const int DEFAULT_RENDER_QUEUE",
        "RenderQueue::restoreRenderState epilogue",
    )

    source = replace_once(
        source,
        "    glDeleteBuffers(2, _buffersVBO);\n",
        "#if !defined(OW_XBOX360)\n"
        "    glDeleteBuffers(2, _buffersVBO);\n"
        "#endif\n",
        "Renderer destructor VBO cleanup",
    )
    source = replace_once(
        source,
        "    if (Configuration::getInstance()->supportsShareableVAO())\n    {\n"
        "        glDeleteVertexArrays(1, &_buffersVAO);\n"
        "        GL::bindVAO(0);\n"
        "    }\n",
        "#if !defined(OW_XBOX360)\n"
        "    if (Configuration::getInstance()->supportsShareableVAO())\n"
        "    {\n"
        "        glDeleteVertexArrays(1, &_buffersVAO);\n"
        "        GL::bindVAO(0);\n"
        "    }\n"
        "#endif\n",
        "Renderer destructor VAO cleanup",
    )

    source = replace_once(
        source,
        "void Renderer::initGLView()\n{\n",
        "void Renderer::initGLView()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    // XSDK owns display/presentation; there is no Cocos GLView or GL VBO.\n"
        "    _glViewAssigned = true;\n"
        "#else\n",
        "Renderer::initGLView prologue",
    )
    source = replace_once(
        source,
        "    _glViewAssigned = true;\n}\n\nvoid Renderer::setupBuffer()",
        "    _glViewAssigned = true;\n"
        "#endif\n"
        "}\n\nvoid Renderer::setupBuffer()",
        "Renderer::initGLView epilogue",
    )
    source = replace_once(
        source,
        "void Renderer::setupBuffer()\n{\n",
        "void Renderer::setupBuffer()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    // Triangle data is streamed directly to Xenos by XboxRenderer.\n"
        "#else\n",
        "Renderer::setupBuffer prologue",
    )
    source = replace_once(
        source,
        "        setupVBO();\n    }\n}\n\nvoid Renderer::setupVBOAndVAO()",
        "        setupVBO();\n    }\n"
        "#endif\n"
        "}\n\nvoid Renderer::setupVBOAndVAO()",
        "Renderer::setupBuffer epilogue",
    )

    visit_start = "void Renderer::visitRenderQueue(RenderQueue& queue)\n{\n"
    visit_end = "\nvoid Renderer::render()\n"
    start = source.find(visit_start)
    end = source.find(visit_end, start + len(visit_start))
    if start < 0 or end < 0:
        raise RuntimeError("Renderer::visitRenderQueue: method boundary not found")
    original_visit = source[start:end]
    xbox_visit = (
        visit_start
        + "#if defined(OW_XBOX360)\n"
        + "    // The 2D queues retain Cocos' global-Z ordering. 3D queues are not\n"
        + "    // used by this game port and must not enter Cocos' OpenGL state path.\n"
        + "    const auto& zNegQueue = queue.getSubQueue(RenderQueue::QUEUE_GROUP::GLOBALZ_NEG);\n"
        + "    for (const auto& command : zNegQueue) processRenderCommand(command);\n"
        + "    flush();\n"
        + "    const auto& zZeroQueue = queue.getSubQueue(RenderQueue::QUEUE_GROUP::GLOBALZ_ZERO);\n"
        + "    for (const auto& command : zZeroQueue) processRenderCommand(command);\n"
        + "    flush();\n"
        + "    const auto& zPosQueue = queue.getSubQueue(RenderQueue::QUEUE_GROUP::GLOBALZ_POS);\n"
        + "    for (const auto& command : zPosQueue) processRenderCommand(command);\n"
        + "    flush();\n"
        + "#else\n"
        + original_visit[len(visit_start):].rsplit("}", 1)[0]
        + "#endif\n"
        + "}\n"
    )
    source = source[:start] + xbox_visit + source[end:]

    batch_marker = (
        "    batchesTotal++;\n\n"
        "    /************** 2: Copy vertices/indices to GL objects *************/"
    )
    batch_branch = (
        "    batchesTotal++;\n\n"
        "#if defined(OW_XBOX360)\n"
        "    static_assert(sizeof(V3F_C4B_T2F) == sizeof(openwheels::xbox360::cocos::Vertex),\n"
        "                  \"Cocos and Xenos bridge vertex layouts must match\");\n"
        "    const Mat4& projection = Director::getInstance()->getMatrix(\n"
        "        MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);\n"
        "    for (int batchIndex = 0; batchIndex < batchesTotal; ++batchIndex)\n"
        "    {\n"
        "        const TriBatchToDraw& batch = _triBatchesToDraw[batchIndex];\n"
        "        const BlendFunc& blend = batch.cmd->getBlendType();\n"
        "        // Renderer::fillVerticesAndIndices already applies each command's\n"
        "        // model-view transform to the copied vertices. Apply projection only.\n"
        "        const bool drawn = openwheels::xbox360::cocos::drawTriangles(\n"
        "            static_cast<openwheels::xbox360::renderer::TextureId>(batch.cmd->getTextureID()),\n"
        "            reinterpret_cast<const openwheels::xbox360::cocos::Vertex*>(_verts),\n"
        "            static_cast<uint32_t>(_filledVertex),\n"
        "            reinterpret_cast<const uint16_t*>(_indices + batch.offset),\n"
        "            static_cast<uint32_t>(batch.indicesToDraw),\n"
        "            projection.m,\n"
        "            blend.src,\n"
        "            blend.dst);\n"
        "        if (!drawn)\n"
        "            CCLOGERROR(\"OpenWheels Xbox: Xenos triangle batch %d failed\", batchIndex);\n"
        "        else\n"
        "        {\n"
        "            ++_drawnBatches;\n"
        "            _drawnVertices += batch.indicesToDraw;\n"
        "        }\n"
        "    }\n"
        "    _queuedTriangleCommands.clear();\n"
        "    _filledVertex = 0;\n"
        "    _filledIndex = 0;\n"
        "    return;\n"
        "#else\n"
        "    /************** 2: Copy vertices/indices to GL objects *************/"
    )
    source = replace_once(source, batch_marker, batch_branch, "Renderer::drawBatchedTriangles Xenos branch")
    draw_end = (
        "    _queuedTriangleCommands.clear();\n"
        "    _filledVertex = 0;\n"
        "    _filledIndex = 0;\n"
        "}\n\nvoid Renderer::flush()"
    )
    draw_end_xbox = (
        "    _queuedTriangleCommands.clear();\n"
        "    _filledVertex = 0;\n"
        "    _filledIndex = 0;\n"
        "#endif\n"
        "}\n\nvoid Renderer::flush()"
    )
    source = replace_once(source, draw_end, draw_end_xbox, "Renderer::drawBatchedTriangles epilogue")

    source = replace_once(
        source,
        "void Renderer::clear()\n{\n",
        "void Renderer::clear()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    // The XSDK present pass supplies the clear colour and target.\n"
        "#else\n",
        "Renderer::clear prologue",
    )
    source = replace_once(
        source,
        "    RenderState::StateBlock::_defaultState->setDepthWrite(false);\n}\n\nvoid Renderer::setDepthTest(bool enable)",
        "    RenderState::StateBlock::_defaultState->setDepthWrite(false);\n"
        "#endif\n"
        "}\n\nvoid Renderer::setDepthTest(bool enable)",
        "Renderer::clear epilogue",
    )
    source = replace_once(
        source,
        "void Renderer::setDepthTest(bool enable)\n{\n",
        "void Renderer::setDepthTest(bool enable)\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    _isDepthTestFor2D = enable;\n"
        "#else\n",
        "Renderer::setDepthTest prologue",
    )
    source = replace_once(
        source,
        "    _isDepthTestFor2D = enable;\n    CHECK_GL_ERROR_DEBUG();\n}\n\nvoid Renderer::fillVerticesAndIndices",
        "    _isDepthTestFor2D = enable;\n    CHECK_GL_ERROR_DEBUG();\n"
        "#endif\n"
        "}\n\nvoid Renderer::fillVerticesAndIndices",
        "Renderer::setDepthTest epilogue",
    )

    path.write_text(source, encoding="utf-8")


def patch_texture2d(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    # Trace all decoded source formats, including ordinary RGBA PNGs. The
    # hardware report now has a global blue cast, so logging only unusual
    # formats would miss the most common upload path.
    source = replace_once(
        source,
        "bool Texture2D::initWithImage(Image *image, PixelFormat format)\n{\n",
        "bool Texture2D::initWithImage(Image *image, PixelFormat format)\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    static unsigned int xboxTextureTraceCount = 0;\n"
        "    if (image != nullptr && image->getData() != nullptr && xboxTextureTraceCount++ < 512) {\n"
        "        const unsigned char* pixels = image->getData();\n"
        "        const ssize_t length = image->getDataLen();\n"
        '        xsdk_log_write("OpenWheels Xbox: source texture %s format=%d size=%dx%d bytes=%ld first=%02X %02X %02X %02X",\n'
        "            image->getFilePath().c_str(), static_cast<int>(image->getRenderFormat()),\n"
        "            image->getWidth(), image->getHeight(), static_cast<long>(length),\n"
        "            length > 0 ? pixels[0] : 0, length > 1 ? pixels[1] : 0,\n"
        "            length > 2 ? pixels[2] : 0, length > 3 ? pixels[3] : 0);\n"
        "    }\n"
        "#endif\n"
        "#if defined(OW_XBOX360)\n"
        "    // Cocos' RGBA4444 default is a mobile memory optimization. The Xbox\n"
        "    // renderer stores every texture as RGBA8, so preserve the decoded\n"
        "    // 8-bit source channels instead of quantizing them to four bits.\n"
        "    if (image != nullptr && format == PixelFormat::RGBA4444 &&\n"
        "        (image->getRenderFormat() == PixelFormat::RGBA8888 ||\n"
        "         image->getRenderFormat() == PixelFormat::BGRA8888 ||\n"
        "         image->getRenderFormat() == PixelFormat::RGB888)) {\n"
        "        xsdk_log_write(\"OpenWheels Xbox: preserving 8-bit alpha texture source format=%d instead of RGBA4444\",\n"
        "            static_cast<int>(image->getRenderFormat()));\n"
        "        format = image->getRenderFormat();\n"
        "    }\n"
        "#endif\n",
        "Xbox texture diagnostics and RGBA8 preservation",
    )
    source = replace_once(
        source,
        '#include "renderer/CCTexture2D.h"\n',
        '#include <cstdint>\n#include <cstring>\n#include <vector>\n'
        '#include "renderer/CCTexture2D.h"\n',
        "CCTexture2D standard includes",
    )
    source = replace_once(
        source,
        '#include "base/CCNinePatchImageParser.h"\n',
        '#include "base/CCNinePatchImageParser.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxRenderer.h"\n'
        '#include "xsdk/log.h"\n'
        '#endif\n',
        "CCTexture2D Xenos include",
    )

    helper = r'''
#if defined(OW_XBOX360)
    static bool xboxConvertPixelsToRgba(
        const unsigned char* pixels,
        size_t dataLength,
        Texture2D::PixelFormat format,
        int width,
        int height,
        std::vector<uint8_t>& output)
    {
        if (pixels == nullptr || width <= 0 || height <= 0)
            return false;

        const size_t count = static_cast<size_t>(width) * static_cast<size_t>(height);
        size_t sourceBytesPerPixel = 0;
        switch (format)
        {
        case Texture2D::PixelFormat::RGBA8888:
        case Texture2D::PixelFormat::BGRA8888: sourceBytesPerPixel = 4; break;
        case Texture2D::PixelFormat::RGB888: sourceBytesPerPixel = 3; break;
        case Texture2D::PixelFormat::A8:
        case Texture2D::PixelFormat::I8: sourceBytesPerPixel = 1; break;
        case Texture2D::PixelFormat::AI88:
        case Texture2D::PixelFormat::RGB565:
        case Texture2D::PixelFormat::RGBA4444:
        case Texture2D::PixelFormat::RGB5A1: sourceBytesPerPixel = 2; break;
        default: return false; // compressed PVRTC/ETC/ATC/S3TC formats need native block upload.
        }
        if (count > (static_cast<size_t>(-1) / 4) ||
            count > (static_cast<size_t>(-1) / sourceBytesPerPixel) ||
            dataLength < count * sourceBytesPerPixel)
            return false;

        output.resize(count * 4);
        for (size_t i = 0; i < count; ++i)
        {
            const unsigned char* src = pixels + i * sourceBytesPerPixel;
            uint8_t r = 0, g = 0, b = 0, a = 255;
            switch (format)
            {
            case Texture2D::PixelFormat::RGBA8888:
                r = src[0]; g = src[1]; b = src[2]; a = src[3]; break;
            case Texture2D::PixelFormat::BGRA8888:
                b = src[0]; g = src[1]; r = src[2]; a = src[3]; break;
            case Texture2D::PixelFormat::RGB888:
                r = src[0]; g = src[1]; b = src[2]; break;
            case Texture2D::PixelFormat::A8:
                r = g = b = 255; a = src[0]; break;
            case Texture2D::PixelFormat::I8:
                r = g = b = src[0]; break;
            case Texture2D::PixelFormat::AI88:
                r = g = b = src[0]; a = src[1]; break;
            case Texture2D::PixelFormat::RGB565:
            {
                // Cocos packs these formats through uint16_t writes on Xenon.
                // Xenon is big-endian, so the first byte is the word high byte.
                const uint16_t value = (static_cast<uint16_t>(src[0]) << 8) |
                    static_cast<uint16_t>(src[1]);
                r = static_cast<uint8_t>(((value >> 11) & 0x1f) * 255 / 31);
                g = static_cast<uint8_t>(((value >> 5) & 0x3f) * 255 / 63);
                b = static_cast<uint8_t>((value & 0x1f) * 255 / 31);
                break;
            }
            case Texture2D::PixelFormat::RGBA4444:
            {
                // Cocos packs these formats through uint16_t writes on Xenon.
                // Xenon is big-endian, so the first byte is the word high byte.
                const uint16_t value = (static_cast<uint16_t>(src[0]) << 8) |
                    static_cast<uint16_t>(src[1]);
                r = static_cast<uint8_t>(((value >> 12) & 0x0f) * 17);
                g = static_cast<uint8_t>(((value >> 8) & 0x0f) * 17);
                b = static_cast<uint8_t>(((value >> 4) & 0x0f) * 17);
                a = static_cast<uint8_t>((value & 0x0f) * 17);
                break;
            }
            case Texture2D::PixelFormat::RGB5A1:
            {
                // Cocos packs these formats through uint16_t writes on Xenon.
                // Xenon is big-endian, so the first byte is the word high byte.
                const uint16_t value = (static_cast<uint16_t>(src[0]) << 8) |
                    static_cast<uint16_t>(src[1]);
                r = static_cast<uint8_t>(((value >> 11) & 0x1f) * 255 / 31);
                g = static_cast<uint8_t>(((value >> 6) & 0x1f) * 255 / 31);
                b = static_cast<uint8_t>(((value >> 1) & 0x1f) * 255 / 31);
                a = (value & 1) ? 255 : 0;
                break;
            }
            default: return false;
            }
            output[i * 4 + 0] = r;
            output[i * 4 + 1] = g;
            output[i * 4 + 2] = b;
            output[i * 4 + 3] = a;
        }
        return true;
    }
#endif
'''
    source = replace_once(
        source,
        "namespace {\n    typedef Texture2D::PixelFormatInfoMap::value_type PixelFormatInfoMapValue;",
        "namespace {\n" + helper + "\n    typedef Texture2D::PixelFormatInfoMap::value_type PixelFormatInfoMapValue;",
        "CCTexture2D pixel conversion helper",
    )

    source = replace_once(
        source,
        "    if(_name)\n    {\n        GL::deleteTexture(_name);\n    }\n}\n\nvoid Texture2D::releaseGLTexture()",
        "    if(_name)\n    {\n#if defined(OW_XBOX360)\n        openwheels::xbox360::renderer::destroyTexture(_name);\n#else\n        GL::deleteTexture(_name);\n#endif\n    }\n}\n\nvoid Texture2D::releaseGLTexture()",
        "Texture2D destructor Xenos cleanup",
    )
    source = replace_once(
        source,
        "void Texture2D::releaseGLTexture()\n{\n    if(_name)\n    {\n        GL::deleteTexture(_name);\n    }\n    _name = 0;\n}",
        "void Texture2D::releaseGLTexture()\n{\n    if(_name)\n    {\n#if defined(OW_XBOX360)\n        openwheels::xbox360::renderer::destroyTexture(_name);\n#else\n        GL::deleteTexture(_name);\n#endif\n    }\n    _name = 0;\n}",
        "Texture2D releaseGLTexture Xenos cleanup",
    )

    source = replace_once(
        source,
        "bool Texture2D::initWithMipmaps(MipmapInfo* mipmaps, int mipmapsNum, PixelFormat pixelFormat, int pixelsWide, int pixelsHigh)\n{\n",
        "bool Texture2D::initWithMipmaps(MipmapInfo* mipmaps, int mipmapsNum, PixelFormat pixelFormat, int pixelsWide, int pixelsHigh)\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    if (mipmaps == nullptr || mipmapsNum <= 0 || mipmaps[0].address == nullptr || mipmaps[0].len < 0)\n"
        "        return false;\n"
        "    static unsigned int xboxAtlasUploadTraceCount = 0;\n"
        "    if (xboxAtlasUploadTraceCount++ < 256 && mipmaps[0].len > 0) {\n"
        "        const unsigned char* first = static_cast<const unsigned char*>(mipmaps[0].address);\n"
        "        xsdk_log_write(\"OpenWheels Xbox: initWithMipmaps format=%d size=%dx%d levels=%d bytes=%ld first=%02X %02X %02X %02X\",\n"
        "            static_cast<int>(pixelFormat), pixelsWide, pixelsHigh, mipmapsNum,\n"
        "            static_cast<long>(mipmaps[0].len), first[0], 0, 0, 0);\n"
        "    }\n"
        "    std::vector<uint8_t> rgba;\n"
        "    if (!xboxConvertPixelsToRgba(mipmaps[0].address, static_cast<size_t>(mipmaps[0].len),\n"
        "                                 pixelFormat, pixelsWide, pixelsHigh, rgba)) {\n"
        "        xsdk_log_write(\"OpenWheels Xbox: unsupported Cocos texture format %d\", static_cast<int>(pixelFormat));\n"
        "        return false;\n"
        "    }\n"
        "    const auto texture = openwheels::xbox360::renderer::createTextureRGBA(\n"
        "        static_cast<uint32_t>(pixelsWide), static_cast<uint32_t>(pixelsHigh),\n"
        "        rgba.data(), static_cast<uint32_t>(pixelsWide) * 4u,\n"
        "        pixelFormat == Texture2D::PixelFormat::A8 || pixelFormat == Texture2D::PixelFormat::AI88);\n"
        "    if (texture == openwheels::xbox360::renderer::kInvalidTexture) {\n"
        "        xsdk_log_write(\"OpenWheels Xbox: RGBA texture creation failed format=%d size=%dx%d\",\n"
        "            static_cast<int>(pixelFormat), pixelsWide, pixelsHigh);\n"
        "        return false;\n"
        "    }\n"
        "    if (_name != 0)\n"
        "        openwheels::xbox360::renderer::destroyTexture(_name);\n"
        "    _name = static_cast<GLuint>(texture);\n"
        "    _contentSize = Size(static_cast<float>(pixelsWide), static_cast<float>(pixelsHigh));\n"
        "    _pixelsWide = pixelsWide;\n"
        "    _pixelsHigh = pixelsHigh;\n"
        "    // Keep Cocos source format: glyph-atlas updates still arrive in that format.\n"
        "    _pixelFormat = pixelFormat;\n"
        "    _maxS = 1.0f;\n"
        "    _maxT = 1.0f;\n"
        "    _hasMipmaps = false;\n"
        "    return true;\n"
        "#else\n",
        "Texture2D::initWithMipmaps Xenos implementation",
    )
    source = replace_once(
        source,
        "    setGLProgram(GLProgramCache::getInstance()->getGLProgram(GLProgram::SHADER_NAME_POSITION_TEXTURE));\n"
        "    return true;\n"
        "}\n\nbool Texture2D::updateWithData",
        "    setGLProgram(GLProgramCache::getInstance()->getGLProgram(GLProgram::SHADER_NAME_POSITION_TEXTURE));\n"
        "    return true;\n"
        "#endif\n"
        "}\n\nbool Texture2D::updateWithData",
        "Texture2D::initWithMipmaps Xenos implementation epilogue",
    )

    source = replace_once(
        source,
        "bool Texture2D::updateWithData(const void *data,int offsetX,int offsetY,int width,int height)\n{\n",
        "bool Texture2D::updateWithData(const void *data,int offsetX,int offsetY,int width,int height)\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    if (_name == 0 || data == nullptr || width <= 0 || height <= 0)\n"
        "        return false;\n"
        "    static unsigned int xboxAtlasUpdateTraceCount = 0;\n"
        "    if (xboxAtlasUpdateTraceCount++ < 512) {\n"
        "        const unsigned char* first = static_cast<const unsigned char*>(data);\n"
        "        xsdk_log_write(\"OpenWheels Xbox: updateWithData format=%d texture=%u rect=%d,%d %dx%d first=%02X %02X %02X %02X\",\n"
        "            static_cast<int>(_pixelFormat), static_cast<unsigned>(_name), offsetX, offsetY, width, height,\n"
        "            first[0], 0, 0, 0);\n"
        "    }\n"
        "    size_t sourceBytesPerPixel = 0;\n"
        "    switch (_pixelFormat) {\n"
        "    case PixelFormat::RGBA8888: case PixelFormat::BGRA8888: sourceBytesPerPixel = 4; break;\n"
        "    case PixelFormat::RGB888: sourceBytesPerPixel = 3; break;\n"
        "    case PixelFormat::A8: case PixelFormat::I8: sourceBytesPerPixel = 1; break;\n"
        "    case PixelFormat::AI88: case PixelFormat::RGB565: case PixelFormat::RGBA4444: case PixelFormat::RGB5A1: sourceBytesPerPixel = 2; break;\n"
        "    default: return false;\n"
        "    }\n"
        "    const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);\n"
        "    if (pixelCount > static_cast<size_t>(-1) / sourceBytesPerPixel) return false;\n"
        "    if (_pixelFormat == PixelFormat::A8 || _pixelFormat == PixelFormat::AI88) {\n"
        "        static unsigned int xboxAtlasMaskTraceCount = 0;\n"
        "        if (xboxAtlasMaskTraceCount++ < 64) {\n"
        "            const unsigned char* mask = static_cast<const unsigned char*>(data);\n"
        "            size_t nonZero = 0; unsigned int maximum = 0;\n"
        "            for (size_t i = 0; i < pixelCount; ++i) {\n"
        "                const unsigned int value = mask[i * sourceBytesPerPixel + (_pixelFormat == PixelFormat::AI88 ? 1u : 0u)];\n"
        "                if (value != 0) ++nonZero;\n"
        "                if (value > maximum) maximum = value;\n"
        "            }\n"
        "            xsdk_log_write(\"OpenWheels Xbox: glyph mask update texture=%u format=%d rect=%dx%d nonzero=%u/%u max=%u\",\n"
        "                static_cast<unsigned>(_name), static_cast<int>(_pixelFormat), width, height,\n"
        "                static_cast<unsigned>(nonZero), static_cast<unsigned>(pixelCount), maximum);\n"
        "        }\n"
        "    }\n"
        "    std::vector<uint8_t> rgba;\n"
        "    if (!xboxConvertPixelsToRgba(static_cast<const unsigned char*>(data), pixelCount * sourceBytesPerPixel, _pixelFormat, width, height, rgba)) return false;\n"
        "    const bool updated = openwheels::xbox360::renderer::updateTextureRGBA(\n"
        "        _name, static_cast<uint32_t>(offsetX), static_cast<uint32_t>(offsetY),\n"
        "        static_cast<uint32_t>(width), static_cast<uint32_t>(height),\n"
        "        rgba.data(), static_cast<uint32_t>(width) * 4u);\n"
        "    if (!updated) xsdk_log_write(\"OpenWheels Xbox: atlas update failed texture=%u rect=%d,%d %dx%d format=%d\",\n"
        "        static_cast<unsigned>(_name), offsetX, offsetY, width, height, static_cast<int>(_pixelFormat));\n"
        "    return updated;\n"
        "#else\n",
        "Texture2D::updateWithData Xenos implementation",
    )
    source = replace_once(
        source,
        "    return false;\n}\n\nstd::string Texture2D::getDescription() const",
        "    return false;\n"
        "#endif\n"
        "}\n\nstd::string Texture2D::getDescription() const",
        "Texture2D::updateWithData Xenos implementation epilogue",
    )

    source = replace_once(
        source,
        "        initWithMipmaps(image->getMipmaps(), image->getNumberOfMipmaps(), image->getRenderFormat(), imageWidth, imageHeight);\n",
        "        if (!initWithMipmaps(image->getMipmaps(), image->getNumberOfMipmaps(), image->getRenderFormat(), imageWidth, imageHeight))\n"
        "            return false;\n",
        "Texture2D::initWithImage mipmap failure propagation",
    )
    source = replace_once(
        source,
        "        initWithData(tempData, tempDataLen, image->getRenderFormat(), imageWidth, imageHeight, imageSize);\n",
        "        if (!initWithData(tempData, tempDataLen, image->getRenderFormat(), imageWidth, imageHeight, imageSize))\n"
        "            return false;\n",
        "Texture2D::initWithImage compressed failure propagation",
    )
    source = replace_once(
        source,
        "        initWithData(outTempData, outTempDataLen, pixelFormat, imageWidth, imageHeight, imageSize);\n",
        "        if (!initWithData(outTempData, outTempDataLen, pixelFormat, imageWidth, imageHeight, imageSize))\n"
        "        {\n"
        "            if (outTempData != nullptr && outTempData != tempData)\n"
        "                free(outTempData);\n"
        "            return false;\n"
        "        }\n",
        "Texture2D::initWithImage decoded failure propagation",
    )

    for signature, label, call in [
        ("void Texture2D::setTexParameters(const TexParams &texParams)\n{\n",
         "Texture2D setTexParameters",
         "    const auto addressMode = [](GLenum value) {\n"
         "        if (value == GL_REPEAT) return openwheels::xbox360::renderer::kTextureAddressWrap;\n"
         "#ifdef GL_MIRRORED_REPEAT\n"
         "        if (value == GL_MIRRORED_REPEAT) return openwheels::xbox360::renderer::kTextureAddressMirror;\n"
         "#endif\n"
         "        return openwheels::xbox360::renderer::kTextureAddressClamp;\n"
         "    };\n"
         "    _antialiasEnabled = texParams.magFilter != GL_NEAREST;\n"
         "    openwheels::xbox360::renderer::setTextureParameters(\n"
         "        _name, texParams.minFilter != GL_NEAREST, texParams.magFilter != GL_NEAREST,\n"
         "        addressMode(texParams.wrapS), addressMode(texParams.wrapT));\n"
         "    return;\n"),
        ("void Texture2D::setAliasTexParameters()\n{\n",
         "Texture2D setAliasTexParameters",
         "    _antialiasEnabled = false;\n    openwheels::xbox360::renderer::setTextureFiltering(_name, false);\n    return;\n"),
        ("void Texture2D::setAntiAliasTexParameters()\n{\n",
         "Texture2D setAntiAliasTexParameters",
         "    _antialiasEnabled = true;\n    openwheels::xbox360::renderer::setTextureFiltering(_name, true);\n    return;\n"),
    ]:
        if signature not in source:
            raise RuntimeError(f"{label}: signature missing")
        source = source.replace(signature, signature + "#if defined(OW_XBOX360)\n" + call + "#else\n", 1)
    for signature, label in [
        ("void Texture2D::setTexParameters(const TexParams &texParams)\n", "Texture2D setTexParameters epilogue"),
        ("void Texture2D::setAliasTexParameters()\n", "Texture2D setAliasTexParameters epilogue"),
        ("void Texture2D::setAntiAliasTexParameters()\n", "Texture2D setAntiAliasTexParameters epilogue"),
    ]:
        start = source.find(signature)
        end = source.find("\n}\n", start)
        if start < 0 or end < 0:
            raise RuntimeError(f"{label}: method end missing")
        source = source[:end] + "\n#endif" + source[end:]

    source = replace_once(
        source,
        "void Texture2D::generateMipmap()\n{\n",
        "void Texture2D::generateMipmap()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    // The initial Xenos texture path uploads a single base level.\n"
        "    _hasMipmaps = false;\n"
        "#else\n",
        "Texture2D::generateMipmap prologue",
    )
    source = replace_once(
        source,
        "    _hasMipmaps = true;\n#if CC_ENABLE_CACHE_TEXTURE_DATA\n"
        "    VolatileTextureMgr::setHasMipmaps(this, _hasMipmaps);\n#endif\n"
        "}\n\nbool Texture2D::hasMipmaps() const",
        "    _hasMipmaps = true;\n#if CC_ENABLE_CACHE_TEXTURE_DATA\n"
        "    VolatileTextureMgr::setHasMipmaps(this, _hasMipmaps);\n#endif\n"
        "#endif\n"
        "}\n\nbool Texture2D::hasMipmaps() const",
        "Texture2D::generateMipmap epilogue",
    )

    path.write_text(source, encoding="utf-8")




def patch_renderer_init(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    start = "void Renderer::initGLView()\n{\n"
    end = "}\n\nvoid Renderer::setupBuffer()"
    if source.count(start) != 1 or source.count(end) != 1:
        raise RuntimeError("Renderer::initGLView: expected one function body")
    source = source.replace(
        start,
        start
        + "#if defined(OW_XBOX360)\n"
        + "    // Xenos submission owns its vertex/index buffers; no GL context is created.\n"
        + "    _glViewAssigned = true;\n"
        + "#else\n",
        1,
    )
    source = source.replace(
        end,
        "#endif\n}\n\nvoid Renderer::setupBuffer()",
        1,
    )
    path.write_text(source, encoding="utf-8")


def patch_configuration(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    start = "void Configuration::gatherGPUInfo()\n{\n"
    end = "    CHECK_GL_ERROR_DEBUG();\n}\n\nConfiguration* Configuration::getInstance()"
    if source.count(start) != 1 or source.count(end) != 1:
        raise RuntimeError("Configuration::gatherGPUInfo: expected one function body")
    xbox = (
        "#if defined(OW_XBOX360)\n"
        '    _valueDict["gl.vendor"] = Value("Xenos");\n'
        '    _valueDict["gl.renderer"] = Value("Xbox 360");\n'
        '    _valueDict["gl.version"] = Value("XSDK");\n'
        "    _glExtensions = nullptr;\n"
        "    _maxTextureSize = 4096;\n"
        "    _maxTextureUnits = 8;\n"
        "    _supportsETC1 = false;\n"
        "    _supportsS3TC = false;\n"
        "    _supportsATITC = false;\n"
        "    _supportsPVRTC = false;\n"
        "    _supportsNPOT = true;\n"
        # BGRA source assets are converted to RGBA by xboxConvertPixelsToRgba.
        "    _supportsBGRA8888 = true;\n"
        "    _supportsDiscardFramebuffer = false;\n"
        "    _supportsShareableVAO = false;\n"
        "    _supportsOESMapBuffer = false;\n"
        "    _supportsOESDepth24 = false;\n"
        "    _supportsOESPackedDepthStencil = false;\n"
        '    _valueDict["gl.max_texture_size"] = Value(_maxTextureSize);\n'
        '    _valueDict["gl.max_texture_units"] = Value(_maxTextureUnits);\n'
        '    _valueDict["gl.supports_NPOT"] = Value(true);\n'
        "#else\n"
    )
    source = source.replace(start, start + xbox, 1)
    source = source.replace(
        end,
        "    CHECK_GL_ERROR_DEBUG();\n"
        "#endif\n"
        "}\n\nConfiguration* Configuration::getInstance()",
        1,
    )
    path.write_text(source, encoding="utf-8")


def patch_audio_engine(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    # OpenWheels' desktop engine patch replaces the stock Linux/FMOD backend
    # with the portable win32/OpenAL decoder backend. Accept either pristine
    # upstream Cocos or the already-patched OpenWheels engine source.
    linux_backends = (
        '#elif CC_TARGET_PLATFORM == CC_PLATFORM_LINUX\n#include "audio/linux/AudioEngine-linux.h"',
        '#elif CC_TARGET_PLATFORM == CC_PLATFORM_LINUX\n#include "audio/win32/AudioEngine-win32.h"',
    )
    matches = [pattern for pattern in linux_backends if source.count(pattern) == 1]
    if len(matches) != 1:
        counts = [source.count(pattern) for pattern in linux_backends]
        raise RuntimeError(
            "Cocos AudioEngine XSDK backend: expected one Linux backend "
            f"(linux counts: {counts})"
        )
    source = source.replace(
        matches[0],
        '#elif defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxAudioEngine.h"\n'
        + matches[0],
        1,
    )
    path.write_text(source, encoding="utf-8")


def patch_glview(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "        glViewport(0, 0, _screenSize.width, _screenSize.height);\n",
        "#if !defined(OW_XBOX360)\n"
        "        glViewport(0, 0, _screenSize.width, _screenSize.height);\n"
        "#endif\n",
        "CCGLView Xenos viewport",
    )
    path.write_text(source, encoding="utf-8")


def patch_director(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "    experimental::FrameBuffer::clearAllFBOs();\n",
        "#if !defined(OW_XBOX360)\n"
        "    experimental::FrameBuffer::clearAllFBOs();\n"
        "#endif\n",
        "CCDirector skip GL framebuffer cleanup on Xenos",
    )
    old_blend = (
        "void Director::setAlphaBlending(bool on)\n"
        "{\n"
        "    if (on)\n"
        "    {\n"
        "        GL::blendFunc(CC_BLEND_SRC, CC_BLEND_DST);\n"
        "    }\n"
        "    else\n"
        "    {\n"
        "        GL::blendFunc(GL_ONE, GL_ZERO);\n"
        "    }\n"
        "\n"
        "    CHECK_GL_ERROR_DEBUG();\n"
        "}"
    )
    new_blend = (
        "void Director::setAlphaBlending(bool on)\n"
        "{\n"
        "#if defined(OW_XBOX360)\n"
        "    (void)on; // blend state is selected for each Xenos triangle batch\n"
        "#else\n"
        "    if (on)\n"
        "    {\n"
        "        GL::blendFunc(CC_BLEND_SRC, CC_BLEND_DST);\n"
        "    }\n"
        "    else\n"
        "    {\n"
        "        GL::blendFunc(GL_ONE, GL_ZERO);\n"
        "    }\n"
        "\n"
        "    CHECK_GL_ERROR_DEBUG();\n"
        "#endif\n"
        "}"
    )
    source = replace_once(source, old_blend, new_blend, "CCDirector Xenos alpha blend")
    path.write_text(source, encoding="utf-8")






def patch_console(cocos: Path) -> None:
    """Keep normal logging but omit unsupported Unix socket/ioctl facilities.

    CCConsole's optional TCP debug listener does not use AF_UNIX. The Xbox
    sysroot has no sys/un.h or sys/ioctl.h, and its select/read path is enough
    to detect a disconnected client once readBytes treats EOF as failure.
    """
    path = cocos / "cocos/base/CCConsole.cpp"
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "#include <sys/un.h>" + chr(10),
        "",
        "CCConsole unused Unix-domain socket include",
    )
    source = replace_once(
        source,
        "#include <sys/ioctl.h>" + chr(10),
        "#if !defined(OW_XBOX360)" + chr(10)
        + "#include <sys/ioctl.h>" + chr(10)
        + "#endif" + chr(10),
        "CCConsole desktop-only ioctl include",
    )

    # FIONREAD is only a desktop convenience check. On Xbox, select() already
    # marked the socket readable; readBytes() below reports EOF as disconnect.
    loop_start = source.find("void Console::loop()")
    check_start = source.find(
        "#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_WINRT)",
        loop_start,
    )
    check_end = source.find("                    if( ! parseCommand(fd) )", check_start)
    if loop_start < 0 or check_start < 0 or check_end < 0:
        raise RuntimeError("CCConsole Xbox socket-read guard: expected loop block not found")
    source = (
        source[:check_start]
        + "#if !defined(OW_XBOX360)" + chr(10)
        + source[check_start:check_end]
        + "#endif" + chr(10)
        + source[check_end:]
    )

    # Treat a peer closing the TCP socket as a failed read so the client is
    # removed instead of trying to send a response to a closed descriptor.
    read_start = source.find("ssize_t Console::readBytes(")
    read_end = source.find("bool Console::parseCommand(", read_start)
    if read_start < 0 or read_end < 0:
        raise RuntimeError("CCConsole readBytes patch: function boundary not found")
    read_function = source[read_start:read_end]
    read_function = replace_once(
        read_function,
        "        } else if( rc == 0 ) {" + chr(10)
        + "            return 0;" + chr(10),
        "        } else if( rc == 0 ) {" + chr(10)
        + "            return -1;" + chr(10),
        "CCConsole socket EOF handling",
    )
    source = source[:read_start] + read_function + source[read_end:]

    # Cocos' remote debug listener is not used by the title. Keep this
    # unsupported IPv6/socket setup out of the Xbox translation unit.
    source = wrap_xbox_function(
        source,
        "bool Console::listenOnTCP(int port)\n{\n",
        "bool Console::listenOnFileDescriptor",
        "    (void)port;\n    return false;\n",
        "Xbox disable Cocos TCP debug listener",
    )
    source = wrap_xbox_function(
        source,
        "void Console::addClient()\n{\n",
        "void Console::createCommandAllocator()",
        "",
        "Xbox disable Cocos TCP client accept",
    )
    path.write_text(source, encoding="utf-8")



def patch_utils(cocos: Path) -> None:
    """Disable GL readback helpers when Xenos render-target readback is absent."""
    path = cocos / "cocos/base/ccUtils.cpp"
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "md5/md5.h"' + chr(10),
        '#include "../../external/md5/md5.h"' + chr(10),
        "Cocos MD5 dependency include path",
    )
    source = wrap_xbox_function(
        source,
        "void onCaptureScreen(const std::function<void(bool, const std::string&)>& afterCaptured, const std::string& filename)\n{\n",
        "/*\n * Capture screen interface",
        "    (void)filename;\n"
        "    if (afterCaptured) afterCaptured(false, filename);\n",
        "Xbox screen capture reports unsupported without Xenos readback",
    )
    source = wrap_xbox_function(
        source,
        "Image* captureNode(Node* startNode, float scale)\n{ // The best snapshot API, support Scene and any Node\n",
        "std::vector<Node*> findChildren",
        "    (void)startNode;\n"
        "    (void)scale;\n"
        "    return nullptr;\n",
        "Xbox node capture reports unsupported without render targets",
    )
    path.write_text(source, encoding="utf-8")


def patch_camera(cocos: Path) -> None:
    """Keep Cocos' default 2D camera but remove its OpenGL viewport/FBO work.

    Xbox GLView presents a fixed full-screen Xenos target. The renderer bridge
    already applies the Director projection matrix, and render targets are not
    supported yet, so the legacy GL camera state changes must not execute.
    """
    camera = cocos / "cocos/2d/CCCamera.cpp"
    source = camera.read_text(encoding="utf-8")
    camera_functions = [
        (
            "void Camera::clearBackground()\n{\n",
            "void Camera::setFrameBufferObject",
            "    // Xenos presentation clears the fixed 2D target to opaque black.\n",
            "Camera::clearBackground Xenos",
        ),
        (
            "void Camera::apply()\n{\n",
            "void Camera::applyFrameBufferObject",
            "    _viewProjectionUpdated = _transformUpdated;\n",
            "Camera::apply Xenos",
        ),
        (
            "void Camera::applyFrameBufferObject()\n{\n",
            "void Camera::applyViewport",
            "    // RenderTexture/FBO cameras are not supported on this target.\n",
            "Camera::applyFrameBufferObject Xenos",
        ),
        (
            "void Camera::applyViewport()\n{\n",
            "void Camera::setViewport",
            "    // The XSDK GLView is a fixed 1280x720 full-screen target.\n",
            "Camera::applyViewport Xenos",
        ),
        (
            "void Camera::restore()\n{\n",
            "void Camera::restoreFrameBufferObject",
            "    // No GL viewport or render target state was changed.\n",
            "Camera::restore Xenos",
        ),
        (
            "void Camera::restoreFrameBufferObject()\n{\n",
            "void Camera::restoreViewport",
            "    // RenderTexture/FBO cameras are not supported on this target.\n",
            "Camera::restoreFrameBufferObject Xenos",
        ),
        (
            "void Camera::restoreViewport()\n{\n",
            "int Camera::getRenderOrder",
            "    // The Xenos viewport remains the fixed full-screen target.\n",
            "Camera::restoreViewport Xenos",
        ),
    ]
    for signature, next_signature, xbox_body, label in camera_functions:
        source = wrap_xbox_function(
            source, signature, next_signature, xbox_body, label
        )
    camera.write_text(source, encoding="utf-8")

    # Depth and skybox brushes issue OpenGL draw/state commands. OpenWheels is
    # a 2D title; its fixed Xenos target owns the clear and the Cocos triangle
    # bridge owns all scene draws.
    brushes = cocos / "cocos/2d/CCCameraBackgroundBrush.cpp"
    source = brushes.read_text(encoding="utf-8")
    brush_functions = [
        (
            "void CameraBackgroundDepthBrush::drawBackground(Camera* /*camera*/)\n{\n",
            "CameraBackgroundColorBrush::CameraBackgroundColorBrush",
            "    // No depth/stencil buffer exists in the initial 2D Xenos renderer.\n",
            "CameraBackgroundDepthBrush Xenos",
        ),
        (
            "void CameraBackgroundColorBrush::drawBackground(Camera* camera)\n{\n",
            "void CameraBackgroundColorBrush::setColor",
            "    (void)camera;\n"
            "    // The Xenos GLView performs the opaque-black frame clear.\n",
            "CameraBackgroundColorBrush Xenos",
        ),
        (
            "void CameraBackgroundSkyBoxBrush::drawBackground(Camera* camera)\n{\n",
            "bool CameraBackgroundSkyBoxBrush::init",
            "    (void)camera;\n"
            "    // Skyboxes require the 3D OpenGL path, not present on Xbox.\n",
            "CameraBackgroundSkyBoxBrush Xenos",
        ),
    ]
    for signature, next_signature, xbox_body, label in brush_functions:
        source = wrap_xbox_function(
            source, signature, next_signature, xbox_body, label
        )
    brushes.write_text(source, encoding="utf-8")





def patch_label_texture_atlas(cocos: Path) -> None:
    """Route Label's immediate TextureAtlas draws through the Xenos batch bridge."""
    header = cocos / "cocos/renderer/CCTextureAtlas.h"
    source = header.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "    void drawQuads();\n",
        "    void drawQuads();\n"
        "#if defined(OW_XBOX360)\n"
        "    // Cocos Label draws glyph atlases with raw glDrawElements instead of\n"
        "    // submitting TrianglesCommand objects. Route those quads to Xenos.\n"
        "    void drawQuadsXenos(const float* modelViewMatrix, const float* tintColor,\n"
        "                       unsigned int blendSource, unsigned int blendDestination);\n"
        "#endif\n",
        "Xenos texture atlas draw declaration",
    )
    header.write_text(source, encoding="utf-8")

    atlas = cocos / "cocos/renderer/CCTextureAtlas.cpp"
    source = atlas.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "platform/CCGL.h"\n',
        '#include "platform/CCGL.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxCocosRendererBridge.h"\n'
        '#include <vector>\n'
        '#endif\n',
        "Xenos texture atlas bridge include",
    )
    method = (
        "#if defined(OW_XBOX360)\n"
        "void TextureAtlas::drawQuadsXenos(const float* modelViewMatrix, const float* tintColor,\n"
        "                                  unsigned int blendSource, unsigned int blendDestination)\n"
        "{\n"
        "    if (_texture == nullptr || _quads == nullptr || _indices == nullptr ||\n"
        "        modelViewMatrix == nullptr || tintColor == nullptr || _totalQuads <= 0 ||\n"
        "        _totalQuads > _capacity || _totalQuads > 16384)\n"
        "        return;\n"
        "\n"
        "    const Mat4& projection = Director::getInstance()->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);\n"
        "    Mat4 modelView;\n"
        "    memcpy(modelView.m, modelViewMatrix, sizeof(modelView.m));\n"
        "    const Mat4 mvp = projection * modelView;\n"
        "\n"
        "    static std::vector<openwheels::xbox360::cocos::Vertex> converted;\n"
        "    const uint32_t vertexCount = static_cast<uint32_t>(_totalQuads) * 4u;\n"
        "    const uint32_t indexCount = static_cast<uint32_t>(_totalQuads) * 6u;\n"
        "    converted.resize(vertexCount);\n"
        "    const V3F_C4B_T2F* source = reinterpret_cast<const V3F_C4B_T2F*>(_quads);\n"
        "    for (uint32_t i = 0; i < vertexCount; ++i)\n"
        "    {\n"
        "        auto& destination = converted[i];\n"
        "        destination.x = source[i].vertices.x;\n"
        "        destination.y = source[i].vertices.y;\n"
        "        destination.z = source[i].vertices.z;\n"
        "        destination.r = static_cast<uint8_t>(source[i].colors.r * tintColor[0] + 0.5f);\n"
        "        destination.g = static_cast<uint8_t>(source[i].colors.g * tintColor[1] + 0.5f);\n"
        "        destination.b = static_cast<uint8_t>(source[i].colors.b * tintColor[2] + 0.5f);\n"
        "        destination.a = static_cast<uint8_t>(source[i].colors.a * tintColor[3] + 0.5f);\n"
        "        destination.u = source[i].texCoords.u;\n"
        "        destination.v = source[i].texCoords.v;\n"
        "    }\n"
        "    static_assert(sizeof(V3F_C4B_T2F) == sizeof(openwheels::xbox360::cocos::Vertex),\n"
        "                  \"Cocos texture-atlas vertices must match the Xenos bridge layout\");\n"
        "    const bool drawn = openwheels::xbox360::cocos::drawTriangles(\n"
        "        static_cast<openwheels::xbox360::renderer::TextureId>(_texture->getName()),\n"
        "        converted.data(), vertexCount, reinterpret_cast<const uint16_t*>(_indices),\n"
        "        indexCount, mvp.m, blendSource, blendDestination);\n"
        "    if (!drawn)\n"
        "        CCLOGERROR(\"OpenWheels Xbox: glyph TextureAtlas draw failed (%u quads)\",\n"
        "                   static_cast<unsigned>(_totalQuads));\n"
        "}\n"
        "#endif\n\n"
    )
    source = replace_once(
        source,
        "void TextureAtlas::drawNumberOfQuads(ssize_t numberOfQuads)\n{\n",
        method + "void TextureAtlas::drawNumberOfQuads(ssize_t numberOfQuads)\n{\n",
        "Xenos texture atlas draw implementation",
    )
    atlas.write_text(source, encoding="utf-8")

    label = cocos / "cocos/2d/CCLabel.cpp"
    source = label.read_text(encoding="utf-8")
    source = wrap_xbox_function(
        source,
        "void Label::onDrawShadow(GLProgram* glProgram, const Color4F& shadowColor)\n{\n",
        "void Label::onDraw(const Mat4& transform, bool /*transformUpdated*/)\n",
        "    (void)glProgram;\n"
        "    for (auto&& it : _letters) it.second->updateTransform();\n"
        "    const float tint[4] = { shadowColor.r, shadowColor.g, shadowColor.b, shadowColor.a };\n"
        "    for (auto&& batchNode : _batchNodes)\n"
        "        batchNode->getTextureAtlas()->drawQuadsXenos(\n"
        "            _shadowTransform.m, tint, _blendFunc.src, _blendFunc.dst);\n",
        "Xenos Label shadow atlas draw",
    )
    source = wrap_xbox_function(
        source,
        "void Label::onDraw(const Mat4& transform, bool /*transformUpdated*/)\n{\n",
        "void Label::draw(Renderer *renderer, const Mat4 &transform, uint32_t flags)\n",
        "    for (auto&& it : _letters) it.second->updateTransform();\n"
        "    const float tint[4] = { _textColorF.r, _textColorF.g, _textColorF.b, _textColorF.a };\n"
        "    for (auto&& batchNode : _batchNodes)\n"
        "        batchNode->getTextureAtlas()->drawQuadsXenos(\n"
        "            transform.m, tint, _blendFunc.src, _blendFunc.dst);\n",
        "Xenos Label glyph atlas draw",
    )
    label.write_text(source, encoding="utf-8")



def patch_draw_node(cocos: Path) -> None:
    """Route DrawNode triangle buffers through Xenos instead of raw glDrawArrays."""
    path = cocos / "cocos/2d/CCDrawNode.cpp"
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "platform/CCGL.h"\n',
        '#include "platform/CCGL.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxCocosRendererBridge.h"\n'
        '#include <vector>\n'
        '#endif\n',
        "Xenos DrawNode bridge include",
    )
    source = wrap_xbox_function(
        source,
        "void DrawNode::onDraw(const Mat4 &transform, uint32_t /*flags*/)\n{\n",
        "void DrawNode::onDrawGLLine",
        "    if (_buffer == nullptr || _bufferCount <= 0 || (_bufferCount % 3) != 0)\n"
        "        return;\n"
        "\n"
        "    const Mat4& projection = Director::getInstance()->getMatrix(\n"
        "        MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);\n"
        "    static std::vector<openwheels::xbox360::cocos::Vertex> converted;\n"
        "    static std::vector<uint16_t> indices;\n"
        "    const uint32_t total = static_cast<uint32_t>(_bufferCount);\n"
        "    uint32_t first = 0;\n"
        "    while (first < total)\n"
        "    {\n"
        "        uint32_t count = total - first;\n"
        "        if (count > 65532u) count = 65532u;\n"
        "        count -= count % 3u;\n"
        "        if (count == 0) break;\n"
        "\n"
        "        converted.resize(count);\n"
        "        indices.resize(count);\n"
        "        for (uint32_t i = 0; i < count; ++i)\n"
        "        {\n"
        "            const V2F_C4B_T2F& input = _buffer[first + i];\n"
        "            auto& output = converted[i];\n"
        "            Vec3 position(input.vertices.x, input.vertices.y, 0.0f);\n"
        "            transform.transformPoint(&position);\n"
        "            output.x = position.x;\n"
        "            output.y = position.y;\n"
        "            output.z = position.z;\n"
        "            // Match ccShader_PositionColorLengthTexture.vert: premultiply\n"
        "            // vertex RGB by its alpha and the node's displayed opacity.\n"
        "            const uint32_t alphaOpacity =\n"
        "                static_cast<uint32_t>(input.colors.a) * _displayedOpacity;\n"
        "            output.r = static_cast<uint8_t>((\n"
        "                static_cast<uint32_t>(input.colors.r) * alphaOpacity + 32512u) / 65025u);\n"
        "            output.g = static_cast<uint8_t>((\n"
        "                static_cast<uint32_t>(input.colors.g) * alphaOpacity + 32512u) / 65025u);\n"
        "            output.b = static_cast<uint8_t>((\n"
        "                static_cast<uint32_t>(input.colors.b) * alphaOpacity + 32512u) / 65025u);\n"
        "            output.a = static_cast<uint8_t>((alphaOpacity + 127u) / 255u);\n"
        "            // DrawNode's GL program uses texcoords only for antialiasing.\n"
        "            // Xenos uses the white fallback texture, so sample its centre.\n"
        "            output.u = 0.5f;\n"
        "            output.v = 0.5f;\n"
        "            indices[i] = static_cast<uint16_t>(i);\n"
        "        }\n"
        "\n"
        "        if (!openwheels::xbox360::cocos::drawTriangles(\n"
        "                openwheels::xbox360::renderer::kInvalidTexture,\n"
        "                converted.data(), count, indices.data(), count,\n"
        "                projection.m, _blendFunc.src, _blendFunc.dst))\n"
        "        {\n"
        "            CCLOGERROR(\"OpenWheels Xbox: DrawNode Xenos triangle submission failed\");\n"
        "            return;\n"
        "        }\n"
        "        first += count;\n"
        "    }\n",
        "Xenos DrawNode triangle-buffer submission",
    )
    path.write_text(source, encoding="utf-8")



def patch_motion_streak(cocos: Path) -> None:
    """Route MotionStreak's custom GL triangle strip through the Xenos bridge."""
    path = cocos / "cocos/2d/CCMotionStreak.cpp"
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "renderer/CCGLProgramState.h"\n',
        '#include "renderer/CCGLProgramState.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxCocosRendererBridge.h"\n'
        '#include <vector>\n'
        '#endif\n',
        "Xenos MotionStreak bridge include",
    )
    source = wrap_xbox_function(
        source,
        "void MotionStreak::onDraw(const Mat4 &transform, uint32_t /*flags*/)\n{  \n",
        "void MotionStreak::draw(Renderer *renderer",
        "    if (_nuPoints <= 1 || _texture == nullptr || _vertices == nullptr ||\n"
        "        _colorPointer == nullptr || _texCoords == nullptr)\n"
        "        return;\n"
        "\n"
        "    const uint32_t vertexCount = _nuPoints * 2u;\n"
        "    if (vertexCount > 65536u)\n"
        "    {\n"
        "        CCLOGERROR(\"OpenWheels Xbox: MotionStreak has too many vertices: %u\", vertexCount);\n"
        "        return;\n"
        "    }\n"
        "    const uint32_t indexCount = (vertexCount - 2u) * 3u;\n"
        "    static std::vector<openwheels::xbox360::cocos::Vertex> converted;\n"
        "    static std::vector<uint16_t> indices;\n"
        "    converted.resize(vertexCount);\n"
        "    indices.resize(indexCount);\n"
        "\n"
        "    for (uint32_t i = 0; i < vertexCount; ++i)\n"
        "    {\n"
        "        Vec3 position(_vertices[i].x, _vertices[i].y, 0.0f);\n"
        "        transform.transformPoint(&position);\n"
        "        auto& output = converted[i];\n"
        "        output.x = position.x;\n"
        "        output.y = position.y;\n"
        "        output.z = position.z;\n"
        "        const uint32_t opacity = _displayedOpacity;\n"
        "        output.r = static_cast<uint8_t>((static_cast<uint32_t>(_colorPointer[i * 4u]) * opacity + 127u) / 255u);\n"
        "        output.g = static_cast<uint8_t>((static_cast<uint32_t>(_colorPointer[i * 4u + 1u]) * opacity + 127u) / 255u);\n"
        "        output.b = static_cast<uint8_t>((static_cast<uint32_t>(_colorPointer[i * 4u + 2u]) * opacity + 127u) / 255u);\n"
        "        output.a = static_cast<uint8_t>((static_cast<uint32_t>(_colorPointer[i * 4u + 3u]) * opacity + 127u) / 255u);\n"
        "        output.u = _texCoords[i].u;\n"
        "        output.v = _texCoords[i].v;\n"
        "    }\n"
        "\n"
        "    for (uint32_t triangle = 0; triangle < vertexCount - 2u; ++triangle)\n"
        "    {\n"
        "        const uint32_t offset = triangle * 3u;\n"
        "        if ((triangle & 1u) == 0)\n"
        "        {\n"
        "            indices[offset] = static_cast<uint16_t>(triangle);\n"
        "            indices[offset + 1u] = static_cast<uint16_t>(triangle + 1u);\n"
        "        }\n"
        "        else\n"
        "        {\n"
        "            indices[offset] = static_cast<uint16_t>(triangle + 1u);\n"
        "            indices[offset + 1u] = static_cast<uint16_t>(triangle);\n"
        "        }\n"
        "        indices[offset + 2u] = static_cast<uint16_t>(triangle + 2u);\n"
        "    }\n"
        "\n"
        "    const Mat4& projection = Director::getInstance()->getMatrix(\n"
        "        MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);\n"
        "    if (!openwheels::xbox360::cocos::drawTriangles(\n"
        "            _texture->getName(), converted.data(), vertexCount,\n"
        "            indices.data(), indexCount, projection.m, _blendFunc.src, _blendFunc.dst))\n"
        "    {\n"
        "        CCLOGERROR(\"OpenWheels Xbox: MotionStreak Xenos triangle submission failed\");\n"
        "    }\n",
        "Xenos MotionStreak triangle-strip submission",
    )
    path.write_text(source, encoding="utf-8")



def patch_progress_timer(cocos: Path) -> None:
    """Route ProgressTimer's radial/bar custom GL draws through the Xenos bridge."""
    path = cocos / "cocos/2d/CCProgressTimer.cpp"
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "renderer/CCRenderer.h"\n',
        '#include "renderer/CCRenderer.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxCocosRendererBridge.h"\n'
        '#include <vector>\n'
        '#endif\n',
        "Xenos ProgressTimer bridge include",
    )
    source = wrap_xbox_function(
        source,
        "void ProgressTimer::onDraw(const Mat4 &transform, uint32_t /*flags*/)\n{\n",
        "void ProgressTimer::draw(Renderer *renderer",
        "    if (!_sprite || !_vertexData || _vertexDataCount < 3)\n"
        "        return;\n"
        "\n"
        "    const uint32_t vertexCount = static_cast<uint32_t>(_vertexDataCount);\n"
        "    if (vertexCount > 65536u)\n"
        "        return;\n"
        "    static std::vector<openwheels::xbox360::cocos::Vertex> converted;\n"
        "    static std::vector<uint16_t> indices;\n"
        "    converted.resize(vertexCount);\n"
        "\n"
        "    for (uint32_t i = 0; i < vertexCount; ++i)\n"
        "    {\n"
        "        const V2F_C4B_T2F& input = _vertexData[i];\n"
        "        Vec3 position(input.vertices.x, input.vertices.y, 0.0f);\n"
        "        transform.transformPoint(&position);\n"
        "        auto& output = converted[i];\n"
        "        output.x = position.x;\n"
        "        output.y = position.y;\n"
        "        output.z = position.z;\n"
        "        const uint32_t opacity = _displayedOpacity;\n"
        "        output.r = static_cast<uint8_t>((static_cast<uint32_t>(input.colors.r) * opacity + 127u) / 255u);\n"
        "        output.g = static_cast<uint8_t>((static_cast<uint32_t>(input.colors.g) * opacity + 127u) / 255u);\n"
        "        output.b = static_cast<uint8_t>((static_cast<uint32_t>(input.colors.b) * opacity + 127u) / 255u);\n"
        "        output.a = static_cast<uint8_t>((static_cast<uint32_t>(input.colors.a) * opacity + 127u) / 255u);\n"
        "        output.u = input.texCoords.u;\n"
        "        output.v = input.texCoords.v;\n"
        "    }\n"
        "\n"
        "    auto appendStrip = [](uint32_t first, uint32_t count) {\n"
        "        for (uint32_t i = 0; i + 2u < count; ++i)\n"
        "        {\n"
        "            const uint32_t offset = static_cast<uint32_t>(indices.size());\n"
        "            indices.resize(offset + 3u);\n"
        "            if ((i & 1u) == 0)\n"
        "            {\n"
        "                indices[offset] = static_cast<uint16_t>(first + i);\n"
        "                indices[offset + 1u] = static_cast<uint16_t>(first + i + 1u);\n"
        "            }\n"
        "            else\n"
        "            {\n"
        "                indices[offset] = static_cast<uint16_t>(first + i + 1u);\n"
        "                indices[offset + 1u] = static_cast<uint16_t>(first + i);\n"
        "            }\n"
        "            indices[offset + 2u] = static_cast<uint16_t>(first + i + 2u);\n"
        "        }\n"
        "    };\n"
        "\n"
        "    indices.clear();\n"
        "    if (_type == Type::RADIAL)\n"
        "    {\n"
        "        for (uint32_t i = 1; i + 1u < vertexCount; ++i)\n"
        "        {\n"
        "            indices.push_back(0);\n"
        "            indices.push_back(static_cast<uint16_t>(i));\n"
        "            indices.push_back(static_cast<uint16_t>(i + 1u));\n"
        "        }\n"
        "    }\n"
        "    else if (_type == Type::BAR)\n"
        "    {\n"
        "        if (_reverseDirection && vertexCount >= 8u)\n"
        "        {\n"
        "            appendStrip(0, 4);\n"
        "            appendStrip(4, 4);\n"
        "        }\n"
        "        else\n"
        "        {\n"
        "            appendStrip(0, vertexCount);\n"
        "        }\n"
        "    }\n"
        "    if (indices.empty())\n"
        "        return;\n"
        "\n"
        "    const Mat4& projection = Director::getInstance()->getMatrix(\n"
        "        MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);\n"
        "    const BlendFunc& blend = _sprite->getBlendFunc();\n"
        "    if (!openwheels::xbox360::cocos::drawTriangles(\n"
        "            _sprite->getTexture()->getName(), converted.data(), vertexCount,\n"
        "            indices.data(), static_cast<uint32_t>(indices.size()), projection.m,\n"
        "            blend.src, blend.dst))\n"
        "    {\n"
        "        CCLOGERROR(\"OpenWheels Xbox: ProgressTimer Xenos triangle submission failed\");\n"
        "    }\n",
        "Xenos ProgressTimer triangle submission",
    )
    path.write_text(source, encoding="utf-8")


def patch_font_freetype(cocos: Path) -> None:
    """Trace the TTF path used by Label::createWithTTF on the Xbox target."""
    path = cocos / "cocos/2d/CCFontFreeType.cpp"
    source = path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "platform/CCFileUtils.h"\n',
        '#include "platform/CCFileUtils.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "xsdk/log.h"\n'
        '#endif\n',
        "Xbox FreeType diagnostics include",
    )
    source = replace_once(
        source,
        "        s_cacheFontData[fontName].data = FileUtils::getInstance()->getDataFromFile(fontName);    \n",
        "        s_cacheFontData[fontName].data = FileUtils::getInstance()->getDataFromFile(fontName);    \n"
        "#if defined(OW_XBOX360)\n"
        "        { \n"
        "            const std::string resolved = FileUtils::getInstance()->fullPathForFilename(fontName);\n"
        "            xsdk_log_write(\"OpenWheels Xbox: TTF load '%s' resolved='%s' bytes=%llu\",\n"
        "                           fontName.c_str(), resolved.c_str(),\n"
        "                           static_cast<unsigned long long>(s_cacheFontData[fontName].data.getSize()));\n"
        "        }\n"
        "#endif\n",
        "Xbox FreeType resolved font path and byte count",
    )
    source = replace_once(
        source,
        "    if (FT_New_Memory_Face(getFTLibrary(), s_cacheFontData[fontName].data.getBytes(), s_cacheFontData[fontName].data.getSize(), 0, &face ))\n"
        "        return false;\n",
        "    if (FT_New_Memory_Face(getFTLibrary(), s_cacheFontData[fontName].data.getBytes(), s_cacheFontData[fontName].data.getSize(), 0, &face ))\n"
        "    {\n"
        "#if defined(OW_XBOX360)\n"
        "        xsdk_log_write(\"OpenWheels Xbox: FreeType rejected font data for '%s'\",\n"
        "                       fontName.c_str());\n"
        "#endif\n"
        "        return false;\n"
        "    }\n",
        "Xbox FreeType memory face failure",
    )
    source = replace_once(
        source,
        "        if (foundIndex == -1)\n"
        "        {\n"
        "            return false;\n"
        "        }\n",
        "        if (foundIndex == -1)\n"
        "        {\n"
        "#if defined(OW_XBOX360)\n"
        "            xsdk_log_write(\"OpenWheels Xbox: FreeType found no usable character map in '%s'\", fontName.c_str());\n"
        "#endif\n"
        "            return false;\n"
        "        }\n",
        "Xbox FreeType missing character map diagnostic",
    )
    source = replace_once(
        source,
        "        if (FT_Select_Charmap(face, _encoding))\n"
        "        {\n"
        "            return false;\n"
        "        }\n",
        "        if (FT_Select_Charmap(face, _encoding))\n"
        "        {\n"
        "#if defined(OW_XBOX360)\n"
        "            xsdk_log_write(\"OpenWheels Xbox: FreeType failed to select character map for '%s'\", fontName.c_str());\n"
        "#endif\n"
        "            return false;\n"
        "        }\n",
        "Xbox FreeType character map selection diagnostic",
    )
    source = replace_once(
        source,
        "    if (FT_Set_Char_Size(face, fontSizePoints, fontSizePoints, dpi, dpi))\n"
        "        return false;\n",
        "    if (FT_Set_Char_Size(face, fontSizePoints, fontSizePoints, dpi, dpi))\n"
        "    {\n"
        "#if defined(OW_XBOX360)\n"
        "        xsdk_log_write(\"OpenWheels Xbox: FreeType failed to set size %d for '%s'\", fontSizePoints, fontName.c_str());\n"
        "#endif\n"
        "        return false;\n"
        "    }\n",
        "Xbox FreeType character size diagnostic",
    )
    source = replace_once(
        source,
        "        if (s_cacheFontData[fontName].data.isNull())\n"
        "        {\n"
        "            return false;\n"
        "        }\n",
        "        if (s_cacheFontData[fontName].data.isNull())\n"
        "        {\n"
        "#if defined(OW_XBOX360)\n"
        "            xsdk_log_write(\"OpenWheels Xbox: TTF file missing or unreadable: '%s'\",\n"
        "                           fontName.c_str());\n"
        "#endif\n"
        "            return false;\n"
        "        }\n",
        "Xbox missing TTF diagnostic",
    )
    path.write_text(source, encoding="utf-8")


def patch_network(cocos: Path) -> None:
    """Enable Cocos HTTP with certificate-verified XSDK libcurl."""
    network_cmake = cocos / "cocos/network/CMakeLists.txt"
    network_sources = network_cmake.read_text(encoding="utf-8")
    network_sources = replace_once(
        network_sources,
        "else()\n"
        "    set(COCOS_NETWORK_SRC\n"
        "        network/HttpClient.cpp\n"
        "        network/SocketIO.cpp\n"
        "        network/WebSocket.cpp\n"
        "        network/CCDownloader.cpp\n"
        "        network/CCDownloader-curl.cpp\n"
        "        network/Uri.cpp\n"
        "        )\n"
        "endif()\n",
        "else()\n"
        "    set(COCOS_NETWORK_SRC\n"
        "        network/HttpClient.cpp\n"
        "        network/CCDownloader.cpp\n"
        "        network/CCDownloader-curl.cpp\n"
        "        network/Uri.cpp\n"
        "        )\n"
        "endif()\n",
        "Xbox Cocos HTTP-only network module",
    )
    network_cmake.write_text(network_sources, encoding="utf-8")

    downloader = cocos / "cocos/network/CCDownloader-curl.cpp"
    source = downloader.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "            curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, 0);\n"
        "            curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 0);\n",
        "            curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, 2L);\n"
        "            curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 1L);\n"
        "            curl_easy_setopt(handle, CURLOPT_CAINFO, \"game:/assets/cacert.pem\");\n",
        "Xbox Cocos downloader enforces verified TLS",
    )
    downloader.write_text(source, encoding="utf-8")


def patch_clipping_rectangle(cocos: Path) -> None:
    """Route Cocos clipping-node teardown to native Xenos scissor state."""
    header_path = cocos / "cocos/2d/CCClippingRectangleNode.h"
    header = header_path.read_text(encoding="utf-8")
    header = replace_once(
        header,
        "    bool _clippingEnabled;\n",
        "    bool _clippingEnabled;\n"
        "#if defined(OW_XBOX360)\n"
        "    bool _xboxOldScissorEnabled;\n"
        "    Rect _xboxOldScissorRect;\n"
        "#endif\n",
        "Xbox clipping rectangle saved parent state",
    )
    header_path.write_text(header, encoding="utf-8")

    source_path = cocos / "cocos/2d/CCClippingRectangleNode.cpp"
    source = source_path.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "platform/CCGLView.h"\n',
        '#include "platform/CCGLView.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxGLView.h"\n'
        '#endif\n',
        "Xbox clipping GLView include",
    )
    source = wrap_xbox_function(
        source,
        "void ClippingRectangleNode::onBeforeVisitScissor()\n{\n",
        "void ClippingRectangleNode::onAfterVisitScissor",
        "    if (_clippingEnabled) {\n"
        "        auto glView = static_cast<GLViewXSDK*>(Director::getInstance()->getOpenGLView());\n"
        "        if (glView) {\n"
        "            _xboxOldScissorEnabled = glView->isScissorEnabled();\n"
        "            _xboxOldScissorRect = glView->getScissorRect();\n"
        "            float scaleX = _scaleX;\n"
        "            float scaleY = _scaleY;\n"
        "            Node *parent = this->getParent();\n"
        "            while (parent) {\n"
        "                scaleX *= parent->getScaleX();\n"
        "                scaleY *= parent->getScaleY();\n"
        "                parent = parent->getParent();\n"
        "            }\n"
        "            const Point pos = convertToWorldSpace(Point(\n"
        "                _clippingRegion.origin.x, _clippingRegion.origin.y));\n"
        "            glView->setScissorInPoints(pos.x, pos.y,\n"
        "                _clippingRegion.size.width * scaleX,\n"
        "                _clippingRegion.size.height * scaleY);\n"
        "        }\n"
        "    }\n",
        "ClippingRectangleNode native scissor setup",
    )
    source = wrap_xbox_function(
        source,
        "void ClippingRectangleNode::onAfterVisitScissor()\n{\n",
        "void ClippingRectangleNode::visit",
        "    if (_clippingEnabled) {\n"
        "        auto glView = static_cast<GLViewXSDK*>(Director::getInstance()->getOpenGLView());\n"
        "        if (glView) {\n"
        "            if (_xboxOldScissorEnabled) {\n"
        "                glView->setScissorInPoints(\n"
        "                    _xboxOldScissorRect.origin.x,\n"
        "                    _xboxOldScissorRect.origin.y,\n"
        "                    _xboxOldScissorRect.size.width,\n"
        "                    _xboxOldScissorRect.size.height);\n"
        "            } else {\n"
        "                glView->disableScissor();\n"
        "            }\n"
        "        }\n"
        "    }\n",
        "ClippingRectangleNode restore parent scissor",
    )
    source_path.write_text(source, encoding="utf-8")

    ui_layout = cocos / "cocos/ui/UILayout.cpp"
    source = ui_layout.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "base/CCDirector.h"\n',
        '#include "base/CCDirector.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include "platform/xbox360/XboxGLView.h"\n'
        '#endif\n',
        "Xbox UI layout GLView include",
    )
    source = wrap_xbox_function(
        source,
        "void Layout::onAfterVisitScissor()\n{\n",
        "void Layout::scissorClippingVisit",
        "    if (_scissorOldState) {\n"
        "        // Restore the parent layout's clip rectangle when nested.\n"
        "        if (!_clippingOldRect.equals(_clippingRect)) {\n"
        "            auto glView = Director::getInstance()->getOpenGLView();\n"
        "            glView->setScissorInPoints(\n"
        "                _clippingOldRect.origin.x, _clippingOldRect.origin.y,\n"
        "                _clippingOldRect.size.width, _clippingOldRect.size.height);\n"
        "        }\n"
        "    } else {\n"
        "        auto glView = static_cast<GLViewXSDK*>(Director::getInstance()->getOpenGLView());\n"
        "        if (glView)\n"
        "            glView->disableScissor();\n"
        "    }\n",
        "UILayout nested Xenos scissor teardown",
    )
    ui_layout.write_text(source, encoding="utf-8")




def patch_gl_programs(cocos: Path) -> None:
    """Keep Cocos GLProgramState metadata without creating an OpenGL context.

    Sprite/TrianglesCommand still require non-null GLProgramState objects for
    batching metadata. The Xbox Renderer consumes their texture/blend/geometry
    fields but submits Xenos shaders itself. A dummy program with empty
    attribute/uniform maps satisfies Cocos' metadata contract without trying
    to compile desktop GLSL or issuing OpenGL calls at runtime.
    """
    path = cocos / "cocos/renderer/CCGLProgram.cpp"
    source = path.read_text(encoding="utf-8")
    replacements = [
        (
            "GLProgram::~GLProgram()\n{\n",
            "bool GLProgram::initWithByteArrays(const GLchar* vShaderByteArray, const GLchar* fShaderByteArray)\n{\n",
            "    _program = 0;\n"
            "    _vertShader = 0;\n"
            "    _fragShader = 0;\n"
            "    _userUniforms.clear();\n"
            "    _vertexAttribs.clear();\n"
            "    clearHashUniforms();\n"
            "    clearShader();\n",
            "Xbox GLProgram destructor",
        ),
        (
            "bool GLProgram::initWithByteArrays(const GLchar* vShaderByteArray, const GLchar* fShaderByteArray, const std::string& compileTimeHeaders, const std::string& compileTimeDefines)\n{\n",
            "bool GLProgram::initWithFilenames(const std::string& vShaderFilename, const std::string& fShaderFilename)\n{\n",
            "    // Sentinel only: all actual rendering is submitted using Xenos shaders.\n"
            "    (void)vShaderByteArray;\n"
            "    (void)fShaderByteArray;\n"
            "    (void)compileTimeHeaders;\n"
            "    (void)compileTimeDefines;\n"
            "    _program = 1;\n"
            "    _vertShader = 0;\n"
            "    _fragShader = 0;\n"
            "    memset(_builtInUniforms, 0, sizeof(_builtInUniforms));\n"
            "    _userUniforms.clear();\n"
            "    _vertexAttribs.clear();\n"
            "    clearHashUniforms();\n"
            "    return true;\n",
            "Xbox GLProgram dummy initialization",
        ),
        (
            "GLint GLProgram::getAttribLocation(const std::string &attributeName) const\n{\n",
            "GLint GLProgram::getUniformLocation(const std::string &attributeName) const\n{\n",
            "    (void)attributeName;\n"
            "    return -1;\n",
            "Xbox GLProgram attribute lookup",
        ),
        (
            "GLint GLProgram::getUniformLocation(const std::string &attributeName) const\n{\n",
            "void GLProgram::bindAttribLocation(const std::string &attributeName, GLuint index) const\n{\n",
            "    (void)attributeName;\n"
            "    return -1;\n",
            "Xbox GLProgram uniform lookup",
        ),
        (
            "void GLProgram::bindAttribLocation(const std::string &attributeName, GLuint index) const\n{\n",
            "void GLProgram::updateUniforms()\n{\n",
            "    (void)attributeName;\n"
            "    (void)index;\n",
            "Xbox GLProgram bind attribute",
        ),
        (
            "void GLProgram::updateUniforms()\n{\n",
            "bool GLProgram::link()\n{\n",
            "    // Default GLSL uniforms are not used by the Xenos batch renderer.\n",
            "Xbox GLProgram update uniforms",
        ),
        (
            "bool GLProgram::link()\n{\n",
            "void GLProgram::use()\n{\n",
            "    return _program != 0;\n",
            "Xbox GLProgram link",
        ),
        (
            "void GLProgram::use()\n{\n",
            "static std::string logForOpenGLShader(GLuint shader)\n{\n",
            "    // No GL context exists; Renderer submits Xenos shader objects directly.\n",
            "Xbox GLProgram use",
        ),
        (
            "void GLProgram::setUniformsForBuiltins()\n{\n",
            "void GLProgram::setUniformsForBuiltins(const Mat4 &matrixMV)\n{\n",
            "    // Built-in uniform uploads are performed as Xenos vertex constants.\n",
            "Xbox GLProgram built-in uniforms",
        ),
        (
            "void GLProgram::setUniformsForBuiltins(const Mat4 &matrixMV)\n{\n",
            "void GLProgram::reset()\n{\n",
            "    (void)matrixMV;\n"
            "    // The Xenos bridge composes projection and model-view per batch.\n",
            "Xbox GLProgram built-in matrix uniforms",
        ),
        (
            "void GLProgram::reset()\n{\n",
            "inline void GLProgram::clearShader()\n{\n",
            "    _program = 0;\n"
            "    _vertShader = 0;\n"
            "    _fragShader = 0;\n"
            "    memset(_builtInUniforms, 0, sizeof(_builtInUniforms));\n"
            "    _userUniforms.clear();\n"
            "    _vertexAttribs.clear();\n"
            "    clearHashUniforms();\n",
            "Xbox GLProgram reset",
        ),
        (
            "inline void GLProgram::clearShader()\n{\n",
            "inline void GLProgram::clearHashUniforms()\n{\n",
            "    _vertShader = 0;\n"
            "    _fragShader = 0;\n",
            "Xbox GLProgram clear shaders",
        ),
    ]
    for signature, next_signature, xbox_body, label in replacements:
        source = wrap_xbox_function(
            source, signature, next_signature, xbox_body, label
        )
    path.write_text(source, encoding="utf-8")

def patch_render_targets(cocos: Path) -> None:
    """Explicitly disable unsupported OpenGL framebuffer/render-texture services.

    The initial Xenos renderer targets the fixed presentation surface only.
    A RenderTexture must fail creation rather than return an apparently valid
    object backed by the no-op compile shim.
    """
    grabber = cocos / "cocos/2d/CCGrabber.cpp"
    source = grabber.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "    // generate FBO\n"
        "    glGenFramebuffers(1, &_FBO);\n",
        "    // Xenos render-target creation is not available.\n",
        "Xbox Grabber constructor FBO",
    )
    for signature, next_signature, body, label in [
        (
            "void Grabber::grab(Texture2D *texture)\n{\n",
            "void Grabber::beforeRender",
            "    (void)texture;\n",
            "Xbox Grabber grab",
        ),
        (
            "void Grabber::beforeRender(Texture2D* /*texture*/)\n{\n",
            "void Grabber::afterRender",
            "    // No framebuffer is bound on Xbox.\n",
            "Xbox Grabber beforeRender",
        ),
        (
            "void Grabber::afterRender(cocos2d::Texture2D* /*texture*/)\n{\n",
            "Grabber::~Grabber",
            "    // No framebuffer or GL clear state to restore.\n",
            "Xbox Grabber afterRender",
        ),
        (
            "Grabber::~Grabber()\n{\n",
            "NS_CC_END",
            "    // The Xenos renderer owns no Grabber framebuffer resources.\n",
            "Xbox Grabber destructor",
        ),
    ]:
        source = wrap_xbox_function(source, signature, next_signature, body, label)
    grabber.write_text(source, encoding="utf-8")

    render_texture = cocos / "cocos/2d/CCRenderTexture.cpp"
    source = render_texture.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "2d/CCRenderTexture.h"\n',
        '#include "2d/CCRenderTexture.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include <cstdlib>\n'
        '#include <cstring>\n'
        '#include "platform/xbox360/XboxRenderer.h"\n'
        '#include "xsdk/log.h"\n'
        'extern "C" void xsdk_log_write(const char *format, ...);\n'
        '#endif\n',
        "Xbox RenderTexture renderer include",
    )
    render_texture_functions = [
        (
            "RenderTexture::~RenderTexture()\n{\n",
            "void RenderTexture::listenToBackground",
            "    CC_SAFE_RELEASE(_sprite);\n"
            "    CC_SAFE_RELEASE(_textureCopy);\n"
            "    CC_SAFE_DELETE(_UITextureImage);\n",
            "Xbox RenderTexture destructor",
        ),
        (
            "void RenderTexture::listenToBackground(EventCustom* /*event*/)\n{\n",
            "void RenderTexture::listenToForeground",
            "    // Xenos target resources remain allocated while backgrounded.\n",
            "Xbox RenderTexture background",
        ),
        (
            "void RenderTexture::listenToForeground(EventCustom* /*event*/)\n{\n",
            "RenderTexture * RenderTexture::create",
            "    // Context-loss recreation is not implemented on Xbox.\n",
            "Xbox RenderTexture foreground",
        ),
        (
            "bool RenderTexture::initWithWidthAndHeight(int w, int h, Texture2D::PixelFormat format, GLuint depthStencilFormat)\n{\n",
            "void RenderTexture::setupDepthAndStencil",
            "    if (w <= 0 || h <= 0 || format != Texture2D::PixelFormat::RGBA8888 || depthStencilFormat != 0)\n"
            "        return false;\n"
            "    const int pixelWidth = static_cast<int>(w * CC_CONTENT_SCALE_FACTOR());\n"
            "    const int pixelHeight = static_cast<int>(h * CC_CONTENT_SCALE_FACTOR());\n"
            "    if (pixelWidth < 8 || pixelHeight < 8 || pixelWidth > 1280 || pixelHeight > 720)\n"
            "        return false;\n"
            "    const size_t dataLength = static_cast<size_t>(pixelWidth) * static_cast<size_t>(pixelHeight) * 4u;\n"
            "    void* data = std::malloc(dataLength);\n"
            "    if (data == nullptr) return false;\n"
            "    std::memset(data, 0, dataLength);\n"
            "    _texture = new (std::nothrow) Texture2D();\n"
            "    if (_texture == nullptr || !_texture->initWithData(data, dataLength, format, pixelWidth, pixelHeight,\n"
            "            Size(static_cast<float>(pixelWidth), static_cast<float>(pixelHeight))))\n"
            "    {\n"
            "        std::free(data);\n"
            "        CC_SAFE_RELEASE(_texture);\n"
            "        _texture = nullptr;\n"
            "        return false;\n"
            "    }\n"
            "    std::free(data);\n"
            "    if (!openwheels::xbox360::renderer::registerRenderTarget(_texture->getName()))\n"
            "    {\n"
            "        CC_SAFE_RELEASE(_texture);\n"
            "        _texture = nullptr;\n"
            "        return false;\n"
            "    }\n"
            "    _fullRect = _rtTextureRect = Rect(0, 0, static_cast<float>(w), static_cast<float>(h));\n"
            "    _fullviewPort = Rect(0, 0, static_cast<float>(pixelWidth), static_cast<float>(pixelHeight));\n"
            "    _pixelFormat = format;\n"
            "    _depthAndStencilFormat = 0;\n"
            "    _texture->setAntiAliasTexParameters();\n"
            "    setSprite(Sprite::createWithTexture(_texture));\n"
            "    if (_sprite == nullptr)\n"
            "    {\n"
            "        CC_SAFE_RELEASE(_texture);\n"
            "        _texture = nullptr;\n"
            "        return false;\n"
            "    }\n"
            "    _texture->release();\n"
            "    _sprite->setFlippedY(true);\n"
            "    _sprite->setBlendFunc(BlendFunc::ALPHA_PREMULTIPLIED);\n"
            "    _sprite->setOpacityModifyRGB(true);\n"
            "    _autoDraw = false;\n"
            "    addChild(_sprite);\n"
            "    return true;\n",
            "Xbox RenderTexture RGBA target initialization",
        ),
        (
            "void RenderTexture::setupDepthAndStencil(int powW, int powH)\n{\n",
            "void RenderTexture::setSprite",
            "    (void)powW;\n"
            "    (void)powH;\n",
            "Xbox RenderTexture depth stencil",
        ),
        (
            "void RenderTexture::clearStencil(int stencilValue)\n{\n",
            "void RenderTexture::visit",
            "    (void)stencilValue;\n",
            "Xbox RenderTexture clear stencil",
        ),
        (
            "bool RenderTexture::saveToFile(const std::string& fileName, Image::Format format, bool isRGBA, std::function<void (RenderTexture*, const std::string&)> callback)\n{\n",
            "void RenderTexture::onSaveToFile",
            "    (void)fileName;\n"
            "    (void)format;\n"
            "    (void)isRGBA;\n"
            "    (void)callback;\n"
            "    return false;\n",
            "Xbox RenderTexture file readback",
        ),
        (
            "Image* RenderTexture::newImage(bool flipImage)\n{\n",
            "void RenderTexture::onBegin",
            "    (void)flipImage;\n"
            "    return nullptr;\n",
            "Xbox RenderTexture CPU readback",
        ),
        (
            "void RenderTexture::onBegin()\n{\n",
            "void RenderTexture::onEnd",
            "    Director *director = Director::getInstance();\n"
            "    _oldProjMatrix = director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);\n"
            "    director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION, _projectionMatrix);\n"
            "    _oldTransMatrix = director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);\n"
            "    director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW, _transformMatrix);\n"
            "    if (!_keepMatrix)\n"
            "    {\n"
            "        director->setProjection(director->getProjection());\n"
            "        const Size& texSize = _texture->getContentSizeInPixels();\n"
            "        const Size size = director->getWinSizeInPixels();\n"
            "        const float widthRatio = size.width / texSize.width;\n"
            "        const float heightRatio = size.height / texSize.height;\n"
            "        Mat4 orthoMatrix;\n"
            "        Mat4::createOrthographicOffCenter(-1.0f / widthRatio, 1.0f / widthRatio,\n"
            "            -1.0f / heightRatio, 1.0f / heightRatio, -1.0f, 1.0f, &orthoMatrix);\n"
            "        director->multiplyMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION, orthoMatrix);\n"
            "    }\n"
            "    Rect viewport;\n"
            "    viewport.size.width = _fullviewPort.size.width;\n"
            "    viewport.size.height = _fullviewPort.size.height;\n"
            "    const float widthRatio = viewport.size.width / _fullRect.size.width;\n"
            "    const float heightRatio = viewport.size.height / _fullRect.size.height;\n"
            "    viewport.origin.x = (_fullRect.origin.x - _rtTextureRect.origin.x) * widthRatio;\n"
            "    viewport.origin.y = (_fullRect.origin.y - _rtTextureRect.origin.y) * heightRatio;\n"
            "    if (!openwheels::xbox360::renderer::beginRenderTarget(_texture->getName(),\n"
            "            (_clearFlags & GL_COLOR_BUFFER_BIT) != 0))\n"
            "        xsdk_log_write(\"OpenWheels Xbox: RenderTexture requires a colour clear at begin\");\n"
            "    openwheels::xbox360::renderer::setViewport(viewport.origin.x, viewport.origin.y,\n"
            "        viewport.size.width, viewport.size.height);\n",
            "Xbox RenderTexture begin target",
        ),
        (
            "void RenderTexture::onEnd()\n{\n",
            "void RenderTexture::onClear",
            "    Director *director = Director::getInstance();\n"
            "    if (!openwheels::xbox360::renderer::endRenderTarget(_texture->getName()))\n"
            "        xsdk_log_write(\"OpenWheels Xbox: could not resolve Xenos RenderTexture target\");\n"
            "    director->setViewport();\n"
            "    const auto& viewport = Camera::getDefaultViewport();\n"
            "    openwheels::xbox360::renderer::setViewport(viewport._left, viewport._bottom,\n"
            "        viewport._width, viewport._height);\n"
            "    director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION, _oldProjMatrix);\n"
            "    director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW, _oldTransMatrix);\n",
            "Xbox RenderTexture end target",
        ),
        (
            "void RenderTexture::onClear()\n{\n",
            "void RenderTexture::onClearDepth",
            "    if ((_clearFlags & GL_COLOR_BUFFER_BIT) == 0) return;\n"
            "    if ((_clearFlags & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT)) != 0)\n"
            "        xsdk_log_write(\"OpenWheels Xbox: RenderTexture depth/stencil clear is unsupported\");\n"
            "    if (!openwheels::xbox360::renderer::clearRenderTarget(_texture->getName(),\n"
            "            _clearColor.r, _clearColor.g, _clearColor.b, _clearColor.a))\n"
            "        xsdk_log_write(\"OpenWheels Xbox: Xenos RenderTexture colour clear failed\");\n",
            "Xbox RenderTexture colour clear",
        ),
        (
            "void RenderTexture::onClearDepth()\n{\n",
            "void RenderTexture::draw",
            "    // Xenos render targets in this port do not include depth/stencil buffers.\n",
            "Xbox RenderTexture clear depth",
        ),
    ]
    for signature, next_signature, body, label in render_texture_functions:
        source = wrap_xbox_function(source, signature, next_signature, body, label)
    render_texture.write_text(source, encoding="utf-8")

def patch_engine_platform(cocos: Path) -> None:
    """Teach pinned Cocos 3.17.2 to build its engine library for XSDK.

    XSDK deliberately reports CMAKE_SYSTEM_NAME=Generic. The stock Cocos
    detector rejects that platform, and pretending to be Linux selects X11,
    GLFW, OpenGL and FMOD. This selects only POSIX-compatible Cocos pieces
    and the Xbox application/file/view adapters supplied by OpenWheels.
    """
    config_define = cocos / "cmake/Modules/CocosConfigDefine.cmake"
    source = config_define.read_text(encoding="utf-8")
    source = replace_once(
        source,
        ' if(${CMAKE_SYSTEM_NAME} MATCHES "Windows")\n',
        ' if(OW_XBOX360 AND CMAKE_SYSTEM_NAME STREQUAL "Generic")\n'
        '     set(PLATFORM_FOLDER linux)\n'
        ' elseif(${CMAKE_SYSTEM_NAME} MATCHES "Windows")\n',
        "Cocos CMake XSDK target detection",
    )
    source = replace_once(
        source,
        '    if(APPLE)\n'
        '        target_compile_definitions(${target} PUBLIC __APPLE__)\n',
        '    if(OW_XBOX360)\n'
        '        target_compile_definitions(${target} PUBLIC LINUX=1 _GNU_SOURCE OW_XBOX360=1 OW_PLATFORM_XBOX360=1)\n'
        '    elseif(APPLE)\n'
        '        target_compile_definitions(${target} PUBLIC __APPLE__)\n',
        "Cocos engine Xbox compile definitions",
    )
    config_define.write_text(source, encoding="utf-8")

    config_depend = cocos / "cmake/Modules/CocosConfigDepend.cmake"
    source = config_depend.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "    if(WINDOWS)\n",
        "    if(OW_XBOX360)\n"
        "        # XSDK supplies the console runtime; never link host X11/GL/GTK libraries.\n"
        "    elseif(WINDOWS)\n",
        "Cocos engine Xbox system-library selection",
    )
    config_depend.write_text(source, encoding="utf-8")

    platform_cmake = cocos / "cocos/platform/CMakeLists.txt"
    source = platform_cmake.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "elseif(LINUX)\n\n    if(NOT CMAKE_CROSSCOMPILING)\n",
        "elseif(OW_XBOX360)\n"
        "    # Cocos still needs POSIX-compatible headers, common helpers and\n"
        "    # FreeType text rasterization. Window, GLView and FileUtils implementations\n"
        "    # are supplied by OpenWheels' XSDK platform adapters.\n"
        "    set(COCOS_PLATFORM_SPECIFIC_HEADER\n"
        "        platform/linux/CCApplication-linux.h\n"
        "        platform/linux/CCGL-linux.h\n"
        "        platform/linux/CCStdC-linux.h\n"
        "        platform/linux/CCFileUtils-linux.h\n"
        "        platform/linux/CCPlatformDefine-linux.h\n"
        "    )\n"
        "    set(COCOS_PLATFORM_SPECIFIC_SRC\n"
        "        platform/linux/CCStdC-linux.cpp\n"
        "        platform/linux/CCFileUtils-linux.cpp\n"
        "        platform/linux/CCCommon-linux.cpp\n"
        "        platform/linux/CCDevice-linux.cpp\n"
        "    )\n"
        "elseif(LINUX)\n\n    if(NOT CMAKE_CROSSCOMPILING)\n",
        "Cocos engine Xbox platform source selection",
    )
    platform_cmake.write_text(source, encoding="utf-8")

    # cocos2d.h includes the desktop GLFW GLView on Linux. Xbox uses the
    # OpenWheels XboxGLView adapter and must not include that desktop class.
    cocos_header = cocos / "cocos/cocos2d.h"
    source = cocos_header.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '    #include "platform/linux/CCApplication-linux.h"\n'
        '    #include "platform/desktop/CCGLViewImpl-desktop.h"\n'
        '    #include "platform/linux/CCGL-linux.h"\n'
        '    #include "platform/linux/CCStdC-linux.h"\n',
        '    #include "platform/linux/CCApplication-linux.h"\n'
        '#if !defined(OW_XBOX360)\n'
        '    #include "platform/desktop/CCGLViewImpl-desktop.h"\n'
        '#endif\n'
        '    #include "platform/linux/CCGL-linux.h"\n'
        '    #include "platform/linux/CCStdC-linux.h"\n',
        "Cocos Xbox omit desktop GLFW GLView",
    )
    cocos_header.write_text(source, encoding="utf-8")

    # Cocos' Linux GL header pulls in GLEW. The Xbox target has no GLEW or
    # OpenGL runtime; route only this platform header to the declaration shim.
    gl_header = cocos / "cocos/platform/linux/CCGL-linux.h"
    source = gl_header.read_text(encoding="utf-8")
    source = replace_once(
        source,
        '#include "platform/CCPlatformConfig.h"\n'
        '#if CC_TARGET_PLATFORM == CC_PLATFORM_LINUX\n'
        '\n'
        '#include "GL/glew.h"\n'
        '\n'
        '#define CC_GL_DEPTH24_STENCIL8      GL_DEPTH24_STENCIL8\n'
        '\n'
        '#endif // CC_TARGET_PLATFORM == CC_PLATFORM_LINUX\n',
        '#include "platform/CCPlatformConfig.h"\n'
        '#if defined(OW_XBOX360)\n'
        '#include <platform/linux/CCGL-linux.h>\n'
        '#elif CC_TARGET_PLATFORM == CC_PLATFORM_LINUX\n'
        '\n'
        '#include "GL/glew.h"\n'
        '\n'
        '#define CC_GL_DEPTH24_STENCIL8      GL_DEPTH24_STENCIL8\n'
        '\n'
        '#endif // CC_TARGET_PLATFORM == CC_PLATFORM_LINUX\n',
        "Cocos Xbox route Linux GL header to compatibility shim",
    )
    gl_header.write_text(source, encoding="utf-8")

    # The console input provider is OpenWheels' XInput-backed Gamepad layer.
    # Do not compile Cocos' GLFW-based Linux controller implementation.
    base_cmake = cocos / "cocos/base/CMakeLists.txt"
    source = base_cmake.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "elseif(LINUX OR WINDOWS)\n"
        "    set(COCOS_BASE_SPECIFIC_SRC\n"
        "        base/CCController-linux-win32.cpp\n"
        "        )\n",
        "elseif(OW_XBOX360)\n"
        "    set(COCOS_BASE_SPECIFIC_SRC base/CCController-xbox360.cpp)\n"
        "elseif(LINUX OR WINDOWS)\n"
        "    set(COCOS_BASE_SPECIFIC_SRC\n"
        "        base/CCController-linux-win32.cpp\n"
        "        )\n",
        "Cocos Xbox controller source selection",
    )
    base_cmake.write_text(source, encoding="utf-8")
    xbox_controller = cocos / "cocos/base/CCController-xbox360.cpp"
    xbox_controller.write_text(
        '#include "base/CCController.h"\n'
        '#include "base/CCDirector.h"\n'
        '#include "base/CCEventController.h"\n'
        '\n'
        'NS_CC_BEGIN\n'
        '\n'
        'void Controller::startDiscoveryController()\n'
        '{\n'
        '    // Xbox controllers are exposed through OpenWheels XboxGamepad.\n'
        '}\n'
        '\n'
        'void Controller::stopDiscoveryController()\n'
        '{\n'
        '}\n'
        '\n'
        'Controller::Controller()\n'
        '    : _deviceId(-1)\n'
        '    , _controllerTag(TAG_UNSET)\n'
        '    , _impl(nullptr)\n'
        '    , _eventDispatcher(nullptr)\n'
        '    , _connectEvent(nullptr)\n'
        '    , _keyEvent(nullptr)\n'
        '    , _axisEvent(nullptr)\n'
        '{\n'
        '    init();\n'
        '}\n'
        '\n'
        'Controller::~Controller()\n'
        '{\n'
        '    delete _connectEvent;\n'
        '    delete _keyEvent;\n'
        '    delete _axisEvent;\n'
        '}\n'
        '\n'
        'bool Controller::isConnected() const\n'
        '{\n'
        '    return false;\n'
        '}\n'
        '\n'
        'void Controller::registerListeners()\n'
        '{\n'
        '}\n'
        '\n'
        'NS_CC_END\n',
        encoding="utf-8",
    )

    # The game is 2D and uses its own LAN socket layer. Add Cocos HTTP and
    # download services here; xbox360/CMakeLists links their XSDK curl/TLS backend.
    cocos_modules = cocos / "cocos/CMakeLists.txt"
    source = cocos_modules.read_text(encoding="utf-8")
    all_modules = (
        "include(2d/CMakeLists.txt)\n"
        "include(3d/CMakeLists.txt)\n"
        "include(platform/CMakeLists.txt)\n"
        "include(physics/CMakeLists.txt)\n"
        "include(physics3d/CMakeLists.txt)\n"
        "include(math/CMakeLists.txt)\n"
        "include(navmesh/CMakeLists.txt)\n"
        "include(renderer/CMakeLists.txt)\n"
        "include(vr/CMakeLists.txt)\n"
        "include(base/CMakeLists.txt)\n"
        "include(deprecated/CMakeLists.txt)\n"
        "include(ui/CMakeLists.txt)\n"
        "include(network/CMakeLists.txt)\n"
        "include(audio/CMakeLists.txt)\n"
        "include(storage/CMakeLists.txt)\n"
    )
    xbox_modules = (
        "if(OW_XBOX360)\n"
        "    include(2d/CMakeLists.txt)\n"
        "    include(platform/CMakeLists.txt)\n"
        "    include(physics/CMakeLists.txt)\n"
        "    include(math/CMakeLists.txt)\n"
        "    include(renderer/CMakeLists.txt)\n"
        "    include(base/CMakeLists.txt)\n"
        "    include(deprecated/CMakeLists.txt)\n"
        "    include(ui/CMakeLists.txt)\n"
        "    include(network/CMakeLists.txt)\n"
        "    include(audio/CMakeLists.txt)\n"
        "else()\n"
        + all_modules +
        "endif()\n"
    )
    source = replace_once(source, all_modules, xbox_modules, "Cocos Xbox module set")
    extension_include = (
        "if(BUILD_EXTENSIONS)\n"
        "    include(../extensions/CMakeLists.txt)\n"
        "endif(BUILD_EXTENSIONS)\n"
    )
    source = replace_once(
        source,
        extension_include,
        extension_include
        + "if(OW_XBOX360)\n"
        + "    # OpenWheels uses Cocos ScrollView/TableView and GUI controls.\n"
        + "    # Keep Particle3D and physics nodes out: the title uses its own\n"
        + "    # Box2D solver and does not link Cocos' 3D/Chipmunk backends.\n"
        + "    list(FILTER COCOS_EXTENSIONS_SRC INCLUDE REGEX \"/GUI/\")\n"
        + "endif()\n",
        "Cocos Xbox keep only used GUI extension sources",
    )
    cocos_modules.write_text(source, encoding="utf-8")

    ui_cmake = cocos / "cocos/ui/CMakeLists.txt"
    source = ui_cmake.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "if(WINDOWS)\n",
        "if(OW_XBOX360)\n"
        "    # OpenWheels supplies an XAM-backed EditBoxImpl in its platform target.\n"
        "    set(COCOS_UI_SPECIFIC_HEADER)\n"
        "    set(COCOS_UI_SPECIFIC_SRC)\n"
        "elseif(WINDOWS)\n",
        "Cocos Xbox UI backend selection",
    )
    ui_cmake.write_text(source, encoding="utf-8")

    audio_cmake = cocos / "cocos/audio/CMakeLists.txt"
    source = audio_cmake.read_text(encoding="utf-8")
    audio_linux_branches = (
        "elseif(LINUX)\n    set(COCOS_AUDIO_PLATFORM_HEADER\n",
        "elseif(LINUX)\n"
        "    # OpenWheels: the OpenAL backend of win32 (portable C++11 + OpenAL), as cocos2d-x 4 does.\n"
        "    set(COCOS_AUDIO_PLATFORM_HEADER\n",
    )
    audio_matches = [pattern for pattern in audio_linux_branches if source.count(pattern) == 1]
    if len(audio_matches) != 1:
        counts = [source.count(pattern) for pattern in audio_linux_branches]
        raise RuntimeError(
            "Cocos engine Xbox audio source selection: expected one Linux audio branch "
            f"(counts: {counts})"
        )
    source = source.replace(
        audio_matches[0],
        "elseif(OW_XBOX360)\n"
        "    # AudioEngine.cpp includes the XSDK/FAudio implementation selected\n"
        "    # by patch_audio_engine(); do not compile Linux FMOD/OpenAL sources.\n"
        "    set(COCOS_AUDIO_PLATFORM_HEADER)\n"
        "    set(COCOS_AUDIO_PLATFORM_SRC)\n\n"
        + audio_matches[0],
        1,
    )
    audio_cmake.write_text(source, encoding="utf-8")

    cocos_root = cocos / "CMakeLists.txt"
    source = cocos_root.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "set(BUILD_LUA_LIBS ON)\nset(BUILD_JS_LIBS ON)\n",
        "if(OW_XBOX360)\n"
        "  set(BUILD_LUA_LIBS OFF)\n"
        "  set(BUILD_JS_LIBS OFF)\n"
        "else()\n"
        "  set(BUILD_LUA_LIBS ON)\n"
        "  set(BUILD_JS_LIBS ON)\n"
        "endif()\n",
        "Cocos engine disable unused scripting runtimes on Xbox",
    )
    cocos_root.write_text(source, encoding="utf-8")

    external_cmake = cocos / "external/CMakeLists.txt"
    source = external_cmake.read_text(encoding="utf-8")
    xbox_external = (
        "if(OW_XBOX360)\n"
        "    # Do not import x86/ARM desktop archives from v3-deps-158. The\n"
        "    # required codecs/fonts are compiled from source by xbox360/CMakeLists.\n"
        "    add_library(external INTERFACE)\n"
        "    add_subdirectory(tinyxml2)\n"
        "    add_subdirectory(xxhash)\n"
        "    add_subdirectory(xxtea)\n"
        "    add_subdirectory(clipper)\n"
        "    add_subdirectory(edtaa3func)\n"
        "    add_subdirectory(ConvertUTF)\n"
        "    add_subdirectory(poly2tri)\n"
        "    add_subdirectory(md5)\n"
        "    add_subdirectory(unzip)\n"
        "    add_library(ext_box2d INTERFACE)\n"
        '    target_include_directories(ext_box2d INTERFACE "' + "$" + '{OW_BOX2D_ROOT}")\n'

        "    target_link_libraries(external INTERFACE\n"
        "        ext_tinyxml2 ext_xxhash ext_xxtea ext_clipper\n"
        "        ext_edtaa3func ext_convertUTF ext_poly2tri ext_md5 ext_unzip\n"
        "        ext_box2d zlibstatic freetype png_static jpeg-static)\n"
        "    return()\n"
        "endif()\n"
    )
    source = replace_once(
        source,
        "project(external)\n",
        "project(external)\n" + xbox_external,
        "Cocos Xbox source-only external dependencies",
    )
    external_cmake.write_text(source, encoding="utf-8")

    # Link zlib from inside ext_unzip's own directory. CMake disallows the
    # parent external directory from modifying a child-created target unless
    # CMP0079 is enabled globally; keeping ownership local avoids that policy.
    unzip_cmake = cocos / "external/unzip/CMakeLists.txt"
    source = unzip_cmake.read_text(encoding="utf-8")
    source = replace_once(
        source,
        "target_include_directories(${target_name} PUBLIC .)\n",
        "target_include_directories(${target_name} PUBLIC .)\n"
        "if(OW_XBOX360)\n"
        "    target_link_libraries(${target_name} PRIVATE zlibstatic)\n"
        "endif()\n",
        "Cocos Xbox unzip zlib link",
    )
    unzip_cmake.write_text(source, encoding="utf-8")

    # The Linux text rasterizer is usable with packaged fonts, but X11 and
    # Fontconfig are desktop services that do not exist on an Xbox console.
    device = cocos / "cocos/platform/linux/CCDevice-linux.cpp"
    source = device.read_text(encoding="utf-8")
    source = replace_once(source, "#include <X11/Xlib.h>\n", "#include \"xsdk/log.h\"\n", "Xbox Device replace X11 with XSDK logger")
    source = replace_once(
        source, "#include <fontconfig/fontconfig.h>\n", "", "Xbox Device remove Fontconfig"
    )
    source = replace_once(
        source,
        "int Device::getDPI()\n{\n",
        "int Device::getDPI()\n{\n"
        "#if defined(OW_XBOX360)\n"
        "    return 96;\n"
        "#else\n",
        "Xbox Device fixed DPI",
    )
    source = replace_once(
        source,
        "\n}\n\nvoid Device::setAccelerometerEnabled",
        "\n#endif\n}\n\nvoid Device::setAccelerometerEnabled",
        "Xbox Device close DPI conditional",
    )
    source = replace_once(
        source, "        FcInit();\n", "", "Xbox Device remove Fontconfig initialization"
    )
    source = replace_once(
        source, "        FcFini();\n", "", "Xbox Device remove Fontconfig shutdown"
    )
    method_start = "    std::string getFontFile(const char* family_name) {\n"
    method_end = "\n    bool getBitmap("
    start = source.find(method_start)
    end = source.find(method_end, start + len(method_start))
    if start < 0 or end < 0 or source.count(method_start) != 1:
        raise RuntimeError("Xbox Device packaged-font resolver: expected one getFontFile method")
    method = (
        "    std::string getFontFile(const char* family_name) {\n"
        "        std::string fontPath = family_name;\n"
        "        auto cached = fontCache.find(fontPath);\n"
        "        if (cached != fontCache.end())\n"
        "            return cached->second;\n"
        "\n"
        "        // Xbox has no system Fontconfig database. Resolve only files\n"
        "        // shipped with the title; family names map to <family>.ttf.\n"
        "        std::string candidate = fontPath;\n"
        "        std::string lowerCasePath = candidate;\n"
        "        std::transform(lowerCasePath.begin(), lowerCasePath.end(), lowerCasePath.begin(), ::tolower);\n"
        "        if (lowerCasePath.find(\".ttf\") == std::string::npos)\n"
        "            candidate += \".ttf\";\n"
        "        candidate = cocos2d::FileUtils::getInstance()->fullPathForFilename(candidate.c_str());\n"
        "        FILE *f = fopen(candidate.c_str(), \"rb\");\n"
        "        if (f) {\n"
        "            fclose(f);\n"
        "            xsdk_log_write(\"OpenWheels Xbox: resolved font '%s' to '%s'\\n\", fontPath.c_str(), candidate.c_str());\n"
        "            fontCache.insert(std::make_pair(fontPath, candidate));\n"
        "            return candidate;\n"
        "        }\n"
        "        xsdk_log_write(\"OpenWheels Xbox: font file not found: requested '%s', resolved '%s'\\n\", fontPath.c_str(), candidate.c_str());\n"
        "        return fontPath;\n"
        "    }\n"
    )
    source = source[:start] + method + source[end:]
    source = replace_once(
        source,
        "        if ( FT_New_Face(library, fontfile.c_str(), 0, &face) ) {\n"
        "            //no valid font found use default\n"
        "            if ( FT_New_Face(library, \"/usr/share/fonts/truetype/freefont/FreeSerif.ttf\", 0, &face) ) {\n"
        "                return false;\n"
        "            }\n"
        "        }\n",
        "        // System fonts are not available on console; assets must carry the TTF.\n"
        "        const FT_Error xboxFontError = FT_New_Face(library, fontfile.c_str(), 0, &face);\n"
        "        if (xboxFontError) {\n"
        "            xsdk_log_write(\"OpenWheels Xbox: FreeType failed to open '%s' (error %d)\\n\", fontfile.c_str(), static_cast<int>(xboxFontError));\n"
        "            return false;\n"
        "        }\n",
        "Xbox Device require packaged TTF",
    )
    device.write_text(source, encoding="utf-8")


def patch_image(cocos: Path) -> None:
    """Keep PNG RGBA bytes in channel order on the big-endian Xbox CPU.

    Cocos' stock premultipliedAlpha() packs RGBA into a uint32_t using a
    little-endian word layout. On PowerPC big-endian, that writes A,B,G,R
    bytes into the decoded image before Texture2D sees it. Process channels
    individually on Xbox so the texture bridge receives R,G,B,A bytes.
    """
    path = cocos / "cocos/platform/CCImage.cpp"
    source = path.read_text(encoding="utf-8")
    old = (
        "    unsigned int* fourBytes = (unsigned int*)_data;\n"
        "    for(int i = 0; i < _width * _height; i++)\n"
        "    {\n"
        "        unsigned char* p = _data + i * 4;\n"
        "        fourBytes[i] = CC_RGB_PREMULTIPLY_ALPHA(p[0], p[1], p[2], p[3]);\n"
        "    }\n"
    )
    xbox = (
        "#if defined(OW_XBOX360)\n"
        "    for (int i = 0; i < _width * _height; ++i)\n"
        "    {\n"
        "        unsigned char* p = _data + i * 4;\n"
        "        const unsigned int alpha = p[3];\n"
        "        p[0] = static_cast<unsigned char>((static_cast<unsigned int>(p[0]) * (alpha + 1u)) >> 8);\n"
        "        p[1] = static_cast<unsigned char>((static_cast<unsigned int>(p[1]) * (alpha + 1u)) >> 8);\n"
        "        p[2] = static_cast<unsigned char>((static_cast<unsigned int>(p[2]) * (alpha + 1u)) >> 8);\n"
        "    }\n"
        "#else\n"
        + old
        + "#endif\n"
    )
    if source.count(old) != 1:
        raise RuntimeError("Xbox PNG byte-order fix: original packed-word premultiplication not found uniquely")
    source = source.replace(old, xbox, 1)

    # PVRv3 stores its 64-bit pixel-format identifier and 32-bit metadata
    # length/mipmap count in little-endian order. Cocos converts other PVRv3
    # header fields, but originally read these three directly on PowerPC.
    source = replace_once(
        source,
        "    PVR3TexturePixelFormat pixelFormat = static_cast<PVR3TexturePixelFormat>(header->pixelFormat);\n",
        "#if defined(OW_XBOX360)\n"
        "    const unsigned char* pixelFormatBytes = reinterpret_cast<const unsigned char*>(&header->pixelFormat);\n"
        "    uint64_t pixelFormatValue = 0;\n"
        "    for (unsigned int byteIndex = 0; byteIndex < sizeof(header->pixelFormat); ++byteIndex)\n"
        "        pixelFormatValue |= static_cast<uint64_t>(pixelFormatBytes[byteIndex]) << (byteIndex * 8u);\n"
        "    PVR3TexturePixelFormat pixelFormat = static_cast<PVR3TexturePixelFormat>(pixelFormatValue);\n"
        "#else\n"
        "    PVR3TexturePixelFormat pixelFormat = static_cast<PVR3TexturePixelFormat>(header->pixelFormat);\n"
        "#endif\n",
        "Xbox PVRv3 pixel format endian conversion",
    )
    source = replace_once(
        source,
        "    _dataLen = dataLen - (sizeof(PVRv3TexHeader) + header->metadataLength);\n",
        "    const uint32_t metadataLength = CC_SWAP_INT32_LITTLE_TO_HOST(header->metadataLength);\n"
        "    _dataLen = dataLen - (sizeof(PVRv3TexHeader) + metadataLength);\n",
        "Xbox PVRv3 metadata length endian conversion",
    )
    source = replace_once(
        source,
        "    _numberOfMipmaps = header->numberOfMipmaps;\n",
        "    _numberOfMipmaps = CC_SWAP_INT32_LITTLE_TO_HOST(header->numberOfMipmaps);\n",
        "Xbox PVRv3 mip count endian conversion",
    )
    # On a device without PVRTC/ETC hardware, Cocos decodes these PVRv3
    # formats into RGB(A) pixels but leaves _renderFormat describing the
    # compressed source. The Xbox uploader then rejects the decompressed bytes
    # as a compressed format. Publish the actual decoded pixel layout instead.
    source = replace_once(
        source,
        "    if (_unpack)\\n"
        "    {\\n"
        "        _data = _mipmaps[0].address;\\n"
        "        _dataLen = _mipmaps[0].len;\\n"
        "    }\\n",
        "    if (_unpack)\\n"
        "    {\\n"
        "        _data = _mipmaps[0].address;\\n"
        "        _dataLen = _mipmaps[0].len;\\n"
        "#if defined(OW_XBOX360)\\n"
        "        switch (pixelFormat)\\n"
        "        {\\n"
        "        case PVR3TexturePixelFormat::PVRTC2BPP_RGB:\\n"
        "        case PVR3TexturePixelFormat::PVRTC2BPP_RGBA:\\n"
        "        case PVR3TexturePixelFormat::PVRTC4BPP_RGB:\\n"
        "        case PVR3TexturePixelFormat::PVRTC4BPP_RGBA:\\n"
        "            _renderFormat = Texture2D::PixelFormat::RGBA8888;\\n"
        "            break;\\n"
        "        case PVR3TexturePixelFormat::ETC1:\\n"
        "            _renderFormat = Texture2D::PixelFormat::RGB888;\\n"
        "            break;\\n"
        "        default:\\n"
        "            break;\\n"
        "        }\\n"
        "#endif\\n"
        "    }\\n",
        "Xbox PVRv3 decompressed pixel-format correction",
    )
    path.write_text(source, encoding="utf-8")

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--cocos", type=Path, required=True, help="Cocos2d-x 3.17.2 checkout")
    args = parser.parse_args()
    cocos = args.cocos.resolve()
    marker = cocos / ".openwheels-xbox360-patched-v19"
    previous_markers = (
        cocos / ".openwheels-xbox360-patched-v1",
        cocos / ".openwheels-xbox360-patched-v2",
        cocos / ".openwheels-xbox360-patched-v3",
        cocos / ".openwheels-xbox360-patched-v4",
        cocos / ".openwheels-xbox360-patched-v5",
        cocos / ".openwheels-xbox360-patched-v6",
        cocos / ".openwheels-xbox360-patched-v7",
        cocos / ".openwheels-xbox360-patched-v8",
        cocos / ".openwheels-xbox360-patched-v9",
        cocos / ".openwheels-xbox360-patched-v10",
        cocos / ".openwheels-xbox360-patched-v11",
        cocos / ".openwheels-xbox360-patched-v12",
        cocos / ".openwheels-xbox360-patched-v13",
        cocos / ".openwheels-xbox360-patched-v14",
        cocos / ".openwheels-xbox360-patched-v15",
        cocos / ".openwheels-xbox360-patched-v16",
        cocos / ".openwheels-xbox360-patched-v17",
        cocos / ".openwheels-xbox360-patched-v18",
    )
    if marker.is_file():
        print("Cocos XSDK/Xenos patch v19 already applied")
        return
    if any(path.is_file() for path in previous_markers):
        raise RuntimeError(
            "Cocos has an older OpenWheels Xbox patch; run tools/fetch_engine.sh --force "
            "to replace the patched checkout before applying this version"
        )

    renderer = cocos / "cocos/renderer/CCRenderer.cpp"
    texture = cocos / "cocos/renderer/CCTexture2D.cpp"
    glview = cocos / "cocos/platform/CCGLView.cpp"
    director = cocos / "cocos/base/CCDirector.cpp"
    audio = cocos / "cocos/audio/AudioEngine.cpp"
    gl_program = cocos / "cocos/renderer/CCGLProgram.cpp"
    configuration = cocos / "cocos/base/CCConfiguration.cpp"
    camera = cocos / "cocos/2d/CCCamera.cpp"
    camera_brush = cocos / "cocos/2d/CCCameraBackgroundBrush.cpp"
    grabber = cocos / "cocos/2d/CCGrabber.cpp"
    render_texture = cocos / "cocos/2d/CCRenderTexture.cpp"
    clipping_rectangle = cocos / "cocos/2d/CCClippingRectangleNode.cpp"
    clipping_rectangle_header = cocos / "cocos/2d/CCClippingRectangleNode.h"
    ui_layout = cocos / "cocos/ui/UILayout.cpp"
    network_downloader = cocos / "cocos/network/CCDownloader-curl.cpp"
    image = cocos / "cocos/platform/CCImage.cpp"
    required = (renderer, texture, glview, director, audio, gl_program, configuration, camera, camera_brush, grabber, render_texture, clipping_rectangle, clipping_rectangle_header, ui_layout, network_downloader, image, cocos / "cocos/renderer/CCTextureAtlas.cpp", cocos / "cocos/renderer/CCTextureAtlas.h", cocos / "cocos/2d/CCLabel.cpp", cocos / "cocos/2d/CCDrawNode.cpp", cocos / "cocos/2d/CCMotionStreak.cpp",
        cocos / "cocos/2d/CCProgressTimer.cpp")
    engine_required = (
        cocos / "cmake/Modules/CocosConfigDefine.cmake",
        cocos / "cmake/Modules/CocosConfigDepend.cmake",
        cocos / "cocos/platform/CMakeLists.txt",
        cocos / "cocos/audio/CMakeLists.txt",
        cocos / "cocos/platform/linux/CCDevice-linux.cpp",
        cocos / "cocos/2d/CCFontFreeType.cpp",
        cocos / "external/CMakeLists.txt",
    )
    if not all(path.is_file() for path in required + engine_required):
        raise SystemExit(f"not a complete Cocos2d-x + v3-deps-158 source tree: {cocos}")
    patch_renderer(renderer)
    patch_renderer_init(renderer)
    patch_texture2d(texture)
    patch_image(cocos)
    patch_glview(glview)
    patch_director(director)
    patch_configuration(configuration)
    patch_console(cocos)
    patch_utils(cocos)
    patch_audio_engine(audio)
    patch_gl_programs(cocos)
    patch_camera(cocos)
    patch_render_targets(cocos)
    patch_clipping_rectangle(cocos)
    patch_engine_platform(cocos)
    patch_network(cocos)
    patch_font_freetype(cocos)
    patch_label_texture_atlas(cocos)
    patch_draw_node(cocos)
    patch_motion_streak(cocos)
    patch_progress_timer(cocos)
    marker.write_text("Cocos2d-x 3.17.2 OpenWheels Xbox patch v18\n", encoding="utf-8")
    print("Applied XSDK/Xenos renderer, direct Cocos Label, DrawNode, MotionStreak and ProgressTimer triangle draws, fast CPU-shadowed mutable font-atlas uploads, glyph diagnostics, FreeType initialization diagnostics, Xenon-endian packed-pixel decoding, RGBA8 source preservation, PVRTC/ETC PVRv3 decoded-format correction, big-endian PNG and PVRv3, Cocos 2D camera, HTTP/TLS, engine platform, capability, view, director and audio patches")


if __name__ == "__main__":
    main()
