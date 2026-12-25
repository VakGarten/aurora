#pragma once
#include <cstddef>
#ifdef _WIN32
#include <windows.h>
#include <GL/gl.h>
#define GL_OLD_FUNCTIONS(X)
#else
#define APIENTRY
typedef unsigned GLenum, GLuint;
typedef int GLint, GLsizei;
typedef unsigned char GLboolean, GLubyte;
typedef float GLfloat;
enum : GLenum {
	GL_FALSE = 0, GL_ONE = 1, GL_TRIANGLES = 4, GL_LEQUAL = 0x0203, GL_SRC_ALPHA = 0x0302, GL_ONE_MINUS_SRC_ALPHA = 0x0303, GL_DEPTH_TEST = 0x0B71, GL_BLEND = 0x0BE2,
	GL_UNPACK_ALIGNMENT = 0x0CF5, GL_PACK_ALIGNMENT = 0x0D05, GL_TEXTURE_2D = 0x0DE1, GL_UNSIGNED_BYTE = 0x1401, GL_FLOAT = 0x1406, GL_COLOR = 0x1800, GL_DEPTH = 0x1801,
	GL_RED = 0x1903, GL_RGBA = 0x1908, GL_RENDERER = 0x1F01, GL_VERSION = 0x1F02, GL_NEAREST = 0x2600, GL_LINEAR = 0x2601, GL_TEXTURE_MAG_FILTER = 0x2800,
	GL_TEXTURE_MIN_FILTER = 0x2801, GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803, GL_REPEAT = 0x2901, GL_RGBA8 = 0x8058,
};
#define GL_OLD_FUNCTIONS(X) \
	X(void, glEnable, (GLenum)) \
	X(void, glDisable, (GLenum)) \
	X(void, glDepthFunc, (GLenum)) \
	X(void, glGenTextures, (GLsizei, GLuint*)) \
	X(void, glDeleteTextures, (GLsizei, const GLuint*)) \
	X(void, glBindTexture, (GLenum, GLuint)) \
	X(void, glPixelStorei, (GLenum, GLint)) \
	X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
	X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
	X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
	X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
	X(const GLubyte*, glGetString, (GLenum)) \
	X(void, glDrawArrays, (GLenum, GLint, GLsizei)) \
	X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*))
#endif

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr, GLintptr;
typedef void(APIENTRY* GLDEBUG)(GLenum, GLenum, GLuint, GLenum, GLsizei, const GLchar*, const void*);

enum : GLenum {
	GL_CLAMP_EDGE = 0x812F, GL_TEXTURE_0 = 0x84C0, GL_ARRAY_BUF = 0x8892, GL_UNIFORM_BUF = 0x8A11, GL_STREAM = 0x88E0,
	GL_FRAGMENT = 0x8B30, GL_VERTEX = 0x8B31, GL_COMPILED = 0x8B81, GL_LINKED = 0x8B82, GL_FBO = 0x8D40, GL_READ_FBO = 0x8CA8,
	GL_COLOR_0 = 0x8CE0, GL_DEPTH_AT = 0x8D00, GL_FBO_OK = 0x8CD5, GL_RBO = 0x8D41, GL_DEPTH24 = 0x81A6,
	GL_TEX_R8 = 0x8229, GL_TEX_R32F = 0x822E, GL_TEX_RGBA16F = 0x881A, GL_EQ_ADD = 0x8006, GL_EQ_MAX = 0x8008,
	GL_DEBUG_OUT = 0x92E0, GL_DEBUG_SYNC = 0x8242, GL_DEBUG_ERROR = 0x824C,
};

#define GL_FUNCTIONS(X) \
	GL_OLD_FUNCTIONS(X) \
	X(void, glActiveTexture, (GLenum)) \
	X(void, glGenBuffers, (GLsizei, GLuint*)) \
	X(void, glBindBuffer, (GLenum, GLuint)) \
	X(void, glBindBufferBase, (GLenum, GLuint, GLuint)) \
	X(void, glBufferData, (GLenum, GLsizeiptr, const void*, GLenum)) \
	X(void, glGenVertexArrays, (GLsizei, GLuint*)) \
	X(void, glBindVertexArray, (GLuint)) \
	X(void, glEnableVertexAttribArray, (GLuint)) \
	X(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)) \
	X(GLuint, glCreateShader, (GLenum)) \
	X(void, glShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*)) \
	X(void, glCompileShader, (GLuint)) \
	X(void, glGetShaderiv, (GLuint, GLenum, GLint*)) \
	X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) \
	X(void, glDeleteShader, (GLuint)) \
	X(GLuint, glCreateProgram, ()) \
	X(void, glAttachShader, (GLuint, GLuint)) \
	X(void, glLinkProgram, (GLuint)) \
	X(void, glGetProgramiv, (GLuint, GLenum, GLint*)) \
	X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) \
	X(void, glDeleteProgram, (GLuint)) \
	X(void, glUseProgram, (GLuint)) \
	X(void, glGenFramebuffers, (GLsizei, GLuint*)) \
	X(void, glDeleteFramebuffers, (GLsizei, const GLuint*)) \
	X(void, glBindFramebuffer, (GLenum, GLuint)) \
	X(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) \
	X(GLenum, glCheckFramebufferStatus, (GLenum)) \
	X(void, glDrawBuffers, (GLsizei, const GLenum*)) \
	X(void, glClearBufferfv, (GLenum, GLint, const GLfloat*)) \
	X(void, glGenRenderbuffers, (GLsizei, GLuint*)) \
	X(void, glDeleteRenderbuffers, (GLsizei, const GLuint*)) \
	X(void, glBindRenderbuffer, (GLenum, GLuint)) \
	X(void, glRenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei)) \
	X(void, glFramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint)) \
	X(void, glGenSamplers, (GLsizei, GLuint*)) \
	X(void, glSamplerParameteri, (GLuint, GLenum, GLint)) \
	X(void, glBindSampler, (GLuint, GLuint)) \
	X(void, glBlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
	X(void, glBlendEquation, (GLenum)) \
	X(void, glDebugMessageCallback, (GLDEBUG, const void*))

#define X(ret, name, args) extern ret(APIENTRY* name) args;
GL_FUNCTIONS(X)
#undef X

namespace gl {
bool load();                 // busca todas; false se o driver não tiver alguma
}
