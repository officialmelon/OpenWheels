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
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_NONE 0
#define GL_SCISSOR_TEST 0x0C11
#define GL_SCISSOR_BOX 0x0C10
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_EXTENSIONS 0x1F03
#define GL_MAX_TEXTURE_SIZE 0x0D33
#define GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS 0x8B4D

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
static inline void glGenBuffers(GLsizei count, GLuint* buffers) { if (buffers) for (GLsizei i = 0; i < count; ++i) buffers[i] = 0; }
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

#ifdef __cplusplus
}
#endif
