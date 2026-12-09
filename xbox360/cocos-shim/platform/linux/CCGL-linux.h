#pragma once

// Compile-only OpenGL compatibility declarations for Cocos2d-x 3.17.2.
// The Xbox runtime does not use this shim as a renderer: patched Cocos
// submission, texture upload, view/present and frame lifecycle route through
// XboxRenderer/XSDK. These no-op functions only keep unused desktop fallback
// methods well-formed in the Cocos translation units that are shared with
// Xenos. Do not add a new runtime rendering path here.

#include <stddef.h>

typedef unsigned int GLenum;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef signed char GLbyte;
typedef short GLshort;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLubyte;
typedef unsigned short GLushort;
typedef unsigned int GLuint;
typedef float GLfloat;
typedef float GLclampf;
typedef double GLdouble;
typedef char GLchar;
typedef ptrdiff_t GLintptr;
typedef ptrdiff_t GLsizeiptr;
typedef void GLvoid;

#ifndef GL_FALSE
#define GL_FALSE 0
#define GL_TRUE 1
#endif
#ifndef GL_NO_ERROR
#define GL_NO_ERROR 0
#endif
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif

// Framebuffer/renderbuffer enums are present for Cocos compile compatibility.
// The Xbox Xenos backend does not implement GL render targets yet.
#define GL_RGBA4 0x8056
#define GL_RENDERBUFFER 0x8D41
#define GL_RENDERBUFFER_BINDING 0x8CA7
#define GL_FRAMEBUFFER 0x8D40
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_FRAMEBUFFER_UNSUPPORTED 0x8CDD
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_STENCIL_ATTACHMENT 0x8D20

// Fixed-function constants retained by Cocos headers. They are data values only;
// the Xbox runtime maps the supported subset through XboxRenderer.
#define GL_ZERO 0
#define GL_ONE 1
#define GL_SRC_COLOR 0x0300
#define GL_ONE_MINUS_SRC_COLOR 0x0301
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DST_ALPHA 0x0304
#define GL_ONE_MINUS_DST_ALPHA 0x0305
#define GL_DST_COLOR 0x0306
#define GL_ONE_MINUS_DST_COLOR 0x0307
#define GL_SRC_ALPHA_SATURATE 0x0308
#define GL_NEVER 0x0200
#define GL_LESS 0x0201
#define GL_EQUAL 0x0202
#define GL_GREATER 0x0204
#define GL_NOTEQUAL 0x0205
#define GL_GEQUAL 0x0206
#define GL_ALWAYS 0x0207
#define GL_FRONT 0x0404
#define GL_BACK 0x0405
#define GL_FRONT_AND_BACK 0x0408
#define GL_CW 0x0900
#define GL_CCW 0x0901
#define GL_KEEP 0x1E00
#define GL_REPLACE 0x1E01
#define GL_INCR 0x1E02
#define GL_DECR 0x1E03
#define GL_INVERT 0x150A
#define GL_INCR_WRAP 0x8507
#define GL_DECR_WRAP 0x8508
#define GL_CONSTANT_COLOR 0x8001
#define GL_ONE_MINUS_CONSTANT_COLOR 0x8002
#define GL_CONSTANT_ALPHA 0x8003
#define GL_ONE_MINUS_CONSTANT_ALPHA 0x8004

#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_WRITEMASK 0x0B72
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_STATIC_DRAW 0x88E4
#define GL_STREAM_DRAW 0x88E0
#define GL_WRITE_ONLY 0x88B9
#define GL_POINTS 0x0000
#define GL_LINES 0x0001
#define GL_LINE_LOOP 0x0002
#define GL_LINE_STRIP 0x0003
#define GL_TRIANGLE_FAN 0x0006
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_SHORT 0x1403
#define GL_UNSIGNED_INT 0x1405
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_BLEND 0x0BE2
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_STENCIL_BUFFER_BIT 0x00000400
#define GL_LEQUAL 0x0203
#define GL_PERSPECTIVE_CORRECTION_HINT 0x0C50
#define GL_NICEST 0x1102
#define GL_BGRA 0x80E1
#define GL_RGBA 0x1908
#define GL_RGB 0x1907
#define GL_ALPHA 0x1906
#define GL_LUMINANCE 0x1909
#define GL_LUMINANCE_ALPHA 0x190A
#define GL_UNSIGNED_SHORT_4_4_4_4 0x8033
#define GL_UNSIGNED_SHORT_5_5_5_1 0x8034
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#define GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG 0x8C01
#define GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG 0x8C03
#define GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG 0x8C00
#define GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG 0x8C02
#define GL_ETC1_RGB8_OES 0x8D64
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#define GL_ATC_RGB_AMD 0x8C92
#define GL_ATC_RGBA_EXPLICIT_ALPHA_AMD 0x8C93
#define GL_ATC_RGBA_INTERPOLATED_ALPHA_AMD 0x87EE
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_LINEAR_MIPMAP_NEAREST 0x2701
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_NEAREST_MIPMAP_LINEAR 0x2702
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_REPEAT 0x2901
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_NONE 0
#define GL_SCISSOR_TEST 0x0C11
#define GL_SCISSOR_BOX 0x0C10
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_EXTENSIONS 0x1F03
#define GL_MAX_TEXTURE_SIZE 0x0D33
#define GL_MAX_VERTEX_ATTRIBS 0x8869
#define GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS 0x8B4D


/* Legacy shader/state constants used only by Cocos metadata/fallback code. */
#define GL_ACTIVE_ATTRIBUTES 0x8B89
#define GL_ACTIVE_ATTRIBUTE_MAX_LENGTH 0x8B8A
#define GL_ACTIVE_UNIFORMS 0x8B86
#define GL_ACTIVE_UNIFORM_MAX_LENGTH 0x8B87
#define GL_COLOR_CLEAR_VALUE 0x0C22
#define GL_COMPILE_STATUS 0x8B81
#define GL_DEPTH_CLEAR_VALUE 0x0B73
#define GL_FLOAT_MAT4 0x8B5C
#define GL_FLOAT_VEC2 0x8B50
#define GL_FLOAT_VEC3 0x8B51
#define GL_FLOAT_VEC4 0x8B52
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_FUNC_ADD 0x8006
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_INT 0x1404
#define GL_LINK_STATUS 0x8B82
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_QCOM 0x8D65
#define GL_SAMPLER_2D 0x8B5E
#define GL_SAMPLER_CUBE 0x8B60
#define GL_SHADER_SOURCE_LENGTH 0x8B88
#define GL_STENCIL_CLEAR_VALUE 0x0B91
#define GL_STENCIL_TEST 0x0B90

// Legacy stencil/alpha-test enums for Cocos fallback compilation only.
// The Xbox Xenos renderer currently has no stencil/alpha-test implementation.
#define GL_STENCIL_FUNC 0x0B92
#define GL_STENCIL_VALUE_MASK 0x0B93
#define GL_STENCIL_FAIL 0x0B94
#define GL_STENCIL_PASS_DEPTH_FAIL 0x0B95
#define GL_STENCIL_PASS_DEPTH_PASS 0x0B96
#define GL_STENCIL_REF 0x0B97
#define GL_STENCIL_WRITEMASK 0x0B98
#define GL_ALPHA_TEST 0x0BC0
#define GL_ALPHA_TEST_FUNC 0x0BC1
#define GL_ALPHA_TEST_REF 0x0BC2
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE_CUBE_MAP 0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X 0x8515
#define GL_VERTEX_SHADER 0x8B31

#ifdef __cplusplus
extern "C" {
#endif

static inline GLboolean glIsEnabled(GLenum) { return GL_FALSE; }
static inline void glGetBooleanv(GLenum, GLboolean* value) { if (value) *value = GL_FALSE; }
static inline void glGetFloatv(GLenum, GLfloat* values) { if (values) { values[0] = 0.0f; values[1] = 0.0f; values[2] = 0.0f; values[3] = 0.0f; } }
static inline void glGetIntegerv(GLenum, GLint* value) { if (value) *value = 0; }
static inline const GLubyte* glGetString(GLenum) { return (const GLubyte*)""; }
static inline GLenum glGetError(void) { return GL_NO_ERROR; }
static inline void glEnable(GLenum) {}
static inline void glDisable(GLenum) {}
static inline void glDepthMask(GLboolean) {}
static inline void glClear(GLbitfield) {}
static inline void glClearColor(GLclampf, GLclampf, GLclampf, GLclampf) {}
static inline void glClearDepth(GLdouble) {}
static inline void glDepthFunc(GLenum) {}
static inline void glHint(GLenum, GLenum) {}
static inline void glViewport(GLint, GLint, GLsizei, GLsizei) {}
static inline void glScissor(GLint, GLint, GLsizei, GLsizei) {}
static inline void glPixelStorei(GLenum, GLint) {}
static inline void glGenTextures(GLsizei count, GLuint* textures) { if (textures) for (GLsizei i = 0; i < count; ++i) textures[i] = 0; }
static inline void glDeleteTextures(GLsizei, const GLuint*) {}
static inline void glBindTexture(GLenum, GLuint) {}
static inline void glTexParameteri(GLenum, GLenum, GLint) {}
static inline void glCompressedTexImage2D(GLenum, GLint, GLenum, GLsizei, GLsizei, GLint, GLsizei, const GLvoid*) {}
static inline void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid*) {}
static inline void glTexSubImage2D(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid*) {}
static inline void glGenerateMipmap(GLenum) {}
static inline void glGenRenderbuffers(GLsizei count, GLuint* renderbuffers) { if (renderbuffers) for (GLsizei i = 0; i < count; ++i) renderbuffers[i] = 0; }
static inline GLboolean glIsRenderbuffer(GLuint) { return GL_FALSE; }
static inline void glDeleteRenderbuffers(GLsizei, const GLuint*) {}
static inline void glBindRenderbuffer(GLenum, GLuint) {}
static inline void glRenderbufferStorage(GLenum, GLenum, GLsizei, GLsizei) {}
static inline void glGenFramebuffers(GLsizei count, GLuint* framebuffers) { if (framebuffers) for (GLsizei i = 0; i < count; ++i) framebuffers[i] = 0; }
static inline void glDeleteFramebuffers(GLsizei, const GLuint*) {}
static inline void glBindFramebuffer(GLenum, GLuint) {}
static inline void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint) {}
static inline void glFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint) {}
static inline GLenum glCheckFramebufferStatus(GLenum) { return GL_FRAMEBUFFER_UNSUPPORTED; }
static inline void glGenBuffers(GLsizei count, GLuint* buffers) { if (buffers) for (GLsizei i = 0; i < count; ++i) buffers[i] = 0; }
static inline GLboolean glIsBuffer(GLuint) { return GL_FALSE; }
static inline void glDeleteBuffers(GLsizei, const GLuint*) {}
static inline void glBindBuffer(GLenum, GLuint) {}
static inline void glBufferData(GLenum, GLsizeiptr, const GLvoid*, GLenum) {}
static inline void glBufferSubData(GLenum, GLintptr, GLsizeiptr, const GLvoid*) {}
static inline GLvoid* glMapBuffer(GLenum, GLenum) { return 0; }
static inline GLboolean glUnmapBuffer(GLenum) { return GL_TRUE; }
static inline void glGenVertexArrays(GLsizei count, GLuint* arrays) { if (arrays) for (GLsizei i = 0; i < count; ++i) arrays[i] = 0; }
static inline void glDeleteVertexArrays(GLsizei, const GLuint*) {}
static inline void glBindVertexArray(GLuint) {}
static inline void glEnableVertexAttribArray(GLuint) {}
static inline void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const GLvoid*) {}
static inline GLint glGetUniformLocation(GLuint, const GLchar*) { return -1; }
static inline void glLineWidth(GLfloat) {}
static inline void glDrawElements(GLenum, GLsizei, GLenum, const GLvoid*) {}
static inline void glDrawArrays(GLenum, GLint, GLsizei) {}


/*
 * These legacy GL entry points are compile-only compatibility declarations.
 * GLProgram is patched to create inert metadata objects, while all supported
 * frame rendering, textures, scissor and blending go through XboxRenderer.
 * They must never be treated as a functioning OpenGL implementation.
 */
static inline void glActiveTexture(GLenum) {}
static inline void glAlphaFunc(GLenum, GLclampf) {}
static inline void glAttachShader(GLuint, GLuint) {}
static inline void glBindAttribLocation(GLuint, GLuint, const GLchar*) {}
static inline void glBlendEquation(GLenum) {}
static inline void glBlendFunc(GLenum, GLenum) {}
static inline void glClearStencil(GLint) {}
static inline void glColorMask(GLboolean, GLboolean, GLboolean, GLboolean) {}
static inline void glCompileShader(GLuint) {}
static inline GLuint glCreateProgram(void) { return 1; }
static inline GLuint glCreateShader(GLenum) { return 1; }
static inline void glCullFace(GLenum) {}
static inline void glDeleteProgram(GLuint) {}
static inline void glDeleteShader(GLuint) {}
static inline void glDisableVertexAttribArray(GLuint) {}
static inline void glFrontFace(GLenum) {}
static inline void glGetActiveAttrib(GLuint, GLuint, GLsizei, GLsizei* length, GLint* size, GLenum* type, GLchar* name) {
    if (length) *length = 0;
    if (size) *size = 0;
    if (type) *type = 0;
    if (name) *name = '\0';
}
static inline void glGetActiveUniform(GLuint, GLuint, GLsizei, GLsizei* length, GLint* size, GLenum* type, GLchar* name) {
    if (length) *length = 0;
    if (size) *size = 0;
    if (type) *type = 0;
    if (name) *name = '\0';
}
static inline GLint glGetAttribLocation(GLuint, const GLchar*) { return -1; }
static inline void glGetProgramInfoLog(GLuint, GLsizei, GLsizei* length, GLchar* infoLog) {
    if (length) *length = 0;
    if (infoLog) *infoLog = '\0';
}
static inline void glGetProgramiv(GLuint, GLenum pname, GLint* params) {
    if (params) *params = (pname == GL_LINK_STATUS) ? GL_TRUE : 0;
}
static inline void glGetShaderInfoLog(GLuint, GLsizei, GLsizei* length, GLchar* infoLog) {
    if (length) *length = 0;
    if (infoLog) *infoLog = '\0';
}
static inline void glGetShaderSource(GLuint, GLsizei, GLsizei* length, GLchar* source) {
    if (length) *length = 0;
    if (source) *source = '\0';
}
static inline void glGetShaderiv(GLuint, GLenum pname, GLint* params) {
    if (params) *params = (pname == GL_COMPILE_STATUS) ? GL_TRUE : 0;
}
static inline void glLinkProgram(GLuint) {}
static inline void glPointSize(GLfloat) {}
static inline void glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*) {}
static inline void glStencilFunc(GLenum, GLint, GLuint) {}
static inline void glStencilMask(GLuint) {}
static inline void glStencilOp(GLenum, GLenum, GLenum) {}
static inline void glUniform1f(GLint, GLfloat) {}
static inline void glUniform1fv(GLint, GLsizei, const GLfloat*) {}
static inline void glUniform1i(GLint, GLint) {}
static inline void glUniform1iv(GLint, GLsizei, const GLint*) {}
static inline void glUniform2f(GLint, GLfloat, GLfloat) {}
static inline void glUniform2fv(GLint, GLsizei, const GLfloat*) {}
static inline void glUniform2i(GLint, GLint, GLint) {}
static inline void glUniform2iv(GLint, GLsizei, const GLint*) {}
static inline void glUniform3f(GLint, GLfloat, GLfloat, GLfloat) {}
static inline void glUniform3fv(GLint, GLsizei, const GLfloat*) {}
static inline void glUniform3i(GLint, GLint, GLint, GLint) {}
static inline void glUniform3iv(GLint, GLsizei, const GLint*) {}
static inline void glUniform4f(GLint, GLfloat, GLfloat, GLfloat, GLfloat) {}
static inline void glUniform4fv(GLint, GLsizei, const GLfloat*) {}
static inline void glUniform4i(GLint, GLint, GLint, GLint, GLint) {}
static inline void glUniform4iv(GLint, GLsizei, const GLint*) {}
static inline void glUniformMatrix2fv(GLint, GLsizei, GLboolean, const GLfloat*) {}
static inline void glUniformMatrix3fv(GLint, GLsizei, GLboolean, const GLfloat*) {}
static inline void glUniformMatrix4fv(GLint, GLsizei, GLboolean, const GLfloat*) {}
static inline void glUseProgram(GLuint) {}

#ifdef __cplusplus
}
#endif
