#pragma once
// Funções do OpenGL 4.3 que o Windows não declara em GL/gl.h. São buscadas no driver em gl::load().
#include <windows.h>
#include <GL/gl.h>
#include <cstddef>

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
