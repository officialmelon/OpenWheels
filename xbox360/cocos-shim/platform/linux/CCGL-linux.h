#pragma once

// Header-only GL type shim for compiling Cocos FileUtils on XSDK.
// FileUtils itself does not call GL; this keeps ccTypes/CCDirector declarations
// from pulling the desktop GLEW headers into the PowerPC target. The actual
// renderer must use the Xenos backend, not these placeholder typedefs.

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

#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif
