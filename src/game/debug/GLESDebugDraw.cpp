#include "GLESDebugDraw.h"

#include <algorithm>
#include <cmath>
#include <vector>

#if defined(OW_XBOX360)
#include "base/CCDirector.h"
#include "platform/xbox360/XboxRenderer.h"
#endif

USING_NS_CC;

// The game's copy of the cocos2d-x test-bed GLES-Render. Differences from the 3.17.2 test-bed:
// every outline/fill uses alpha 0.7 (the test-bed uses 1 and 0.5), DrawAABB keeps alpha 1, and the
// circle vertex buffers come from a plain new[] (the test-bed uses new (std::nothrow)).
// The destructor is implicit (deleting destructor @005beae4).

namespace
{
const float kDebugDrawAlpha = 0.7f;
} // namespace

#if defined(OW_XBOX360)
namespace {
using XenosVertex = openwheels::xbox360::renderer::SolidVertex;

Vec2 xboxDebugTransformPoint(const Vec2& source)
{
    Director* director = Director::getInstance();
    const Mat4& modelView =
        director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);
    Vec3 point(source.x, source.y, 0.0f);
    modelView.transformPoint(&point);
    return Vec2(point.x, point.y);
}

XenosVertex xboxDebugVertex(const Vec2& point, float r, float g, float b, float a)
{
    const Vec2 transformed = xboxDebugTransformPoint(point);
    return {transformed.x, transformed.y, r, g, b, a};
}

void xboxDebugAppendTriangle(
    std::vector<XenosVertex>& out,
    const Vec2& a, const Vec2& b, const Vec2& c,
    float r, float g, float bcol, float alpha)
{
    out.push_back(xboxDebugVertex(a, r, g, bcol, alpha));
    out.push_back(xboxDebugVertex(b, r, g, bcol, alpha));
    out.push_back(xboxDebugVertex(c, r, g, bcol, alpha));
}

void xboxDebugAppendLine(
    std::vector<XenosVertex>& out,
    const Vec2& a, const Vec2& b,
    float r, float g, float bcol, float alpha,
    float width = 1.0f)
{
    Vec2 direction = b - a;
    const float length = direction.length();
    if (length <= 1e-6f)
        return;

    direction *= (1.0f / length);
    const Vec2 normal(-direction.y * width * 0.5f,
                       direction.x * width * 0.5f);
    const Vec2 a0 = a + normal;
    const Vec2 a1 = a - normal;
    const Vec2 b0 = b + normal;
    const Vec2 b1 = b - normal;

    xboxDebugAppendTriangle(out, a0, b0, b1, r, g, bcol, alpha);
    xboxDebugAppendTriangle(out, a0, b1, a1, r, g, bcol, alpha);
}

void xboxDebugSubmit(const std::vector<XenosVertex>& vertices)
{
    if (vertices.empty())
        return;

    const Mat4& projection =
        Director::getInstance()->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    openwheels::xbox360::renderer::setMvp(projection.m);
    (void)openwheels::xbox360::renderer::setBlendFunction(
        GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    constexpr size_t kMaxBatch = 65532;
    size_t offset = 0;
    while (offset + 2 < vertices.size()) {
        size_t count = std::min(kMaxBatch, vertices.size() - offset);
        count -= count % 3;
        if (count == 0)
            break;
        if (!openwheels::xbox360::renderer::drawSolidTriangles(
                vertices.data() + offset, static_cast<uint32_t>(count))) {
            CCLOGERROR("OpenWheels Xbox: Box2D debug drawing failed");
            break;
        }
        offset += count;
    }
}
} // namespace
#endif



// @005bdfbc
GLESDebugDraw::GLESDebugDraw()
    : mRatio(1.0f)
{
    initShader();
}

// @005bdff8
void GLESDebugDraw::initShader()
{
#if defined(OW_XBOX360)
    mShaderProgram = nullptr;
    mColorLocation = -1;
#else
    mShaderProgram = GLProgramCache::getInstance()->getGLProgram(GLProgram::SHADER_NAME_POSITION_U_COLOR);
    mColorLocation = glGetUniformLocation(mShaderProgram->getProgram(), "u_color");
#endif
}

// @005be144
GLESDebugDraw::GLESDebugDraw(float32 ratio)
    : mRatio(ratio)
{
    initShader();
}

// @005be188
void GLESDebugDraw::DrawPolygon(const b2Vec2* oldVertices, int vertexCount, const b2Color& color)
{
#if defined(OW_XBOX360)
    if (!oldVertices || vertexCount < 2)
        return;
    std::vector<XenosVertex> triangles;
    triangles.reserve(static_cast<size_t>(vertexCount) * 6);
    for (int i = 0; i < vertexCount; ++i) {
        const int next = (i + 1) % vertexCount;
        const Vec2 a(oldVertices[i].x * mRatio, oldVertices[i].y * mRatio);
        const Vec2 b(oldVertices[next].x * mRatio, oldVertices[next].y * mRatio);
        xboxDebugAppendLine(triangles, a, b, color.r, color.g, color.b, kDebugDrawAlpha);
    }
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    b2Vec2* vertices = new b2Vec2[vertexCount];
    for (int i = 0; i < vertexCount; i++) {
        vertices[i] = oldVertices[i];
        vertices[i] *= mRatio;
    }
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, kDebugDrawAlpha);
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, vertices);
    glDrawArrays(GL_LINE_LOOP, 0, vertexCount);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, vertexCount);
    delete[] vertices;
#endif
}


// @005be294
void GLESDebugDraw::DrawSolidPolygon(const b2Vec2* oldVertices, int vertexCount, const b2Color& color)
{
#if defined(OW_XBOX360)
    if (!oldVertices || vertexCount < 2)
        return;
    std::vector<XenosVertex> triangles;
    if (vertexCount >= 3) {
        const Vec2 first(oldVertices[0].x * mRatio, oldVertices[0].y * mRatio);
        for (int i = 1; i + 1 < vertexCount; ++i) {
            const Vec2 b(oldVertices[i].x * mRatio, oldVertices[i].y * mRatio);
            const Vec2 c(oldVertices[i + 1].x * mRatio, oldVertices[i + 1].y * mRatio);
            xboxDebugAppendTriangle(
                triangles, first, b, c,
                color.r * 0.5f, color.g * 0.5f, color.b * 0.5f, kDebugDrawAlpha);
        }
    }
    for (int i = 0; i < vertexCount; ++i) {
        const int next = (i + 1) % vertexCount;
        const Vec2 a(oldVertices[i].x * mRatio, oldVertices[i].y * mRatio);
        const Vec2 b(oldVertices[next].x * mRatio, oldVertices[next].y * mRatio);
        xboxDebugAppendLine(triangles, a, b, color.r, color.g, color.b, kDebugDrawAlpha);
    }
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    b2Vec2* vertices = new b2Vec2[vertexCount];
    for (int i = 0; i < vertexCount; i++) {
        vertices[i] = oldVertices[i];
        vertices[i] *= mRatio;
    }
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r * 0.5f, color.g * 0.5f, color.b * 0.5f,
                                             kDebugDrawAlpha);
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, vertices);
    glDrawArrays(GL_TRIANGLE_FAN, 0, vertexCount);
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, kDebugDrawAlpha);
    glDrawArrays(GL_LINE_LOOP, 0, vertexCount);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(2, vertexCount * 2);
    delete[] vertices;
#endif
}


// @005be3e0
void GLESDebugDraw::DrawCircle(const b2Vec2& center, float32 radius, const b2Color& color)
{
#if defined(OW_XBOX360)
    constexpr int kSegments = 16;
    std::vector<XenosVertex> triangles;
    triangles.reserve(kSegments * 6);
    Vec2 previous(
        (center.x + radius) * mRatio,
        center.y * mRatio);
    for (int i = 1; i <= kSegments; ++i) {
        const float angle = 2.0f * b2_pi * static_cast<float>(i) / kSegments;
        const Vec2 next(
            (center.x + radius * std::cos(angle)) * mRatio,
            (center.y + radius * std::sin(angle)) * mRatio);
        xboxDebugAppendLine(triangles, previous, next,
                            color.r, color.g, color.b, kDebugDrawAlpha);
        previous = next;
    }
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    const float32 k_segments = 16.0f;
    int vertexCount = 16;
    const float32 k_increment = 2.0f * b2_pi / k_segments;
    float32 theta = 0.0f;
    GLfloat* glVertices = new GLfloat[vertexCount * 2];
    for (int i = 0; i < k_segments; ++i) {
        b2Vec2 v = center + radius * b2Vec2(cosf(theta), sinf(theta));
        glVertices[i * 2] = v.x * mRatio;
        glVertices[i * 2 + 1] = v.y * mRatio;
        theta += k_increment;
    }
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, kDebugDrawAlpha);
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, glVertices);
    glDrawArrays(GL_LINE_LOOP, 0, vertexCount);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, vertexCount);
    delete[] glVertices;
#endif
}


// @005be518
void GLESDebugDraw::DrawSolidCircle(const b2Vec2& center, float32 radius, const b2Vec2& axis,
                                    const b2Color& color)
{
#if defined(OW_XBOX360)
    constexpr int kSegments = 16;
    std::vector<XenosVertex> triangles;
    triangles.reserve(kSegments * 9 + 6);
    const Vec2 centerPoint(center.x * mRatio, center.y * mRatio);
    Vec2 previous((center.x + radius) * mRatio, center.y * mRatio);
    const Vec2 first = previous;
    for (int i = 1; i <= kSegments; ++i) {
        const float angle = 2.0f * b2_pi * static_cast<float>(i) / kSegments;
        const Vec2 next(
            (center.x + radius * std::cos(angle)) * mRatio,
            (center.y + radius * std::sin(angle)) * mRatio);
        xboxDebugAppendTriangle(
            triangles, centerPoint, previous, next,
            color.r * 0.5f, color.g * 0.5f, color.b * 0.5f, kDebugDrawAlpha);
        xboxDebugAppendLine(triangles, previous, next,
                            color.r, color.g, color.b, kDebugDrawAlpha);
        previous = next;
    }
    (void)first;
    const b2Vec2 axisEnd = center + radius * axis;
    xboxDebugAppendLine(
        triangles,
        centerPoint,
        Vec2(axisEnd.x * mRatio, axisEnd.y * mRatio),
        color.r, color.g, color.b, kDebugDrawAlpha);
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    const float32 k_segments = 16.0f;
    int vertexCount = 16;
    const float32 k_increment = 2.0f * b2_pi / k_segments;
    float32 theta = 0.0f;
    GLfloat* glVertices = new GLfloat[vertexCount * 2];
    for (int i = 0; i < k_segments; ++i) {
        b2Vec2 v = center + radius * b2Vec2(cosf(theta), sinf(theta));
        glVertices[i * 2] = v.x * mRatio;
        glVertices[i * 2 + 1] = v.y * mRatio;
        theta += k_increment;
    }
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r * 0.5f, color.g * 0.5f, color.b * 0.5f,
                                             kDebugDrawAlpha);
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, glVertices);
    glDrawArrays(GL_TRIANGLE_FAN, 0, vertexCount);
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, kDebugDrawAlpha);
    glDrawArrays(GL_LINE_LOOP, 0, vertexCount);
    DrawSegment(center, center + radius * axis, color);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(2, vertexCount * 2);
    delete[] glVertices;
#endif
}


// @005be6f8
void GLESDebugDraw::DrawSegment(const b2Vec2& p1, const b2Vec2& p2, const b2Color& color)
{
#if defined(OW_XBOX360)
    std::vector<XenosVertex> triangles;
    xboxDebugAppendLine(
        triangles,
        Vec2(p1.x * mRatio, p1.y * mRatio),
        Vec2(p2.x * mRatio, p2.y * mRatio),
        color.r, color.g, color.b, kDebugDrawAlpha);
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, kDebugDrawAlpha);
    GLfloat glVertices[] = {
        p1.x * mRatio, p1.y * mRatio,
        p2.x * mRatio, p2.y * mRatio,
    };
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, glVertices);
    glDrawArrays(GL_LINES, 0, 2);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, 2);
#endif
}


// @005be7f0
void GLESDebugDraw::DrawTransform(const b2Transform& xf)
{
    b2Vec2 p1 = xf.p, p2;
    const float32 k_axisScale = 0.4f;
    p2 = p1 + k_axisScale * xf.q.GetXAxis();
    DrawSegment(p1, p2, b2Color(1, 0, 0));

    p2 = p1 + k_axisScale * xf.q.GetYAxis();
    DrawSegment(p1, p2, b2Color(0, 1, 0));
}

// @005be8dc
void GLESDebugDraw::DrawPoint(const b2Vec2& p, float32 size, const b2Color& color)
{
#if defined(OW_XBOX360)
    const float half = std::max(1.0f, size) * 0.5f;
    const Vec2 center(p.x * mRatio, p.y * mRatio);
    const Vec2 tl(center.x - half, center.y + half);
    const Vec2 tr(center.x + half, center.y + half);
    const Vec2 bl(center.x - half, center.y - half);
    const Vec2 br(center.x + half, center.y - half);
    std::vector<XenosVertex> triangles;
    triangles.reserve(6);
    xboxDebugAppendTriangle(triangles, tl, tr, bl, color.r, color.g, color.b, kDebugDrawAlpha);
    xboxDebugAppendTriangle(triangles, bl, tr, br, color.r, color.g, color.b, kDebugDrawAlpha);
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, kDebugDrawAlpha);
    GLfloat glVertices[] = {p.x * mRatio, p.y * mRatio};
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, glVertices);
    glDrawArrays(GL_POINTS, 0, 1);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, 1);
#endif
}


// @005be9c0
void GLESDebugDraw::DrawString(int x, int y, const char* string, ...)
{
    // Unsupported (as in the test-bed).
}

// @005be9e4
void GLESDebugDraw::DrawAABB(b2AABB* aabb, const b2Color& color)
{
#if defined(OW_XBOX360)
    if (!aabb)
        return;
    const Vec2 a(aabb->lowerBound.x * mRatio, aabb->lowerBound.y * mRatio);
    const Vec2 b(aabb->upperBound.x * mRatio, aabb->lowerBound.y * mRatio);
    const Vec2 c(aabb->upperBound.x * mRatio, aabb->upperBound.y * mRatio);
    const Vec2 d(aabb->lowerBound.x * mRatio, aabb->upperBound.y * mRatio);
    std::vector<XenosVertex> triangles;
    triangles.reserve(24);
    xboxDebugAppendLine(triangles,a,b,color.r,color.g,color.b,1.0f);
    xboxDebugAppendLine(triangles,b,c,color.r,color.g,color.b,1.0f);
    xboxDebugAppendLine(triangles,c,d,color.r,color.g,color.b,1.0f);
    xboxDebugAppendLine(triangles,d,a,color.r,color.g,color.b,1.0f);
    xboxDebugSubmit(triangles);
#else
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();
    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, 1);
    GLfloat glVertices[] = {
        aabb->lowerBound.x * mRatio, aabb->lowerBound.y * mRatio,
        aabb->upperBound.x * mRatio, aabb->lowerBound.y * mRatio,
        aabb->upperBound.x * mRatio, aabb->upperBound.y * mRatio,
        aabb->lowerBound.x * mRatio, aabb->upperBound.y * mRatio,
    };
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, glVertices);
    glDrawArrays(GL_LINE_LOOP, 0, 4);
    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, 4);
#endif
}

void GLESDebugDraw::DrawAABB(b2AABB* aabb, const b2Color& color)
{
    mShaderProgram->use();
    mShaderProgram->setUniformsForBuiltins();

    mShaderProgram->setUniformLocationWith4f(mColorLocation, color.r, color.g, color.b, 1);

    GLfloat glVertices[] = {
        aabb->lowerBound.x * mRatio, aabb->lowerBound.y * mRatio,
        aabb->upperBound.x * mRatio, aabb->lowerBound.y * mRatio,
        aabb->upperBound.x * mRatio, aabb->upperBound.y * mRatio,
        aabb->lowerBound.x * mRatio, aabb->upperBound.y * mRatio,
    };
    glVertexAttribPointer(GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, glVertices);
    glDrawArrays(GL_LINE_LOOP, 0, 4);

    CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, 4);
}
